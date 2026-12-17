"""Work out what each complex plate stores once its small shared types are
flattened into it.

The fields of a complex plate keep the grammar of the schema. A note has one
field for its choice of grace, cue or normal note, that choice has groups,
and those groups have the pitch. A target that gives each of these types its
own object has to go through all of them to reach the pitch. A target may
prefer to keep the members of the small types directly in the note, and
[target] flatten-types lists the groups and choices it wants to treat so.

For such a target this module fills in two lists on every complex plate:

  - `slots`: what the plate stores. Each listed type is replaced by its own
    members, at every depth. Elements of the same name in different branches
    of a choice are never present together, so they share one slot.
  - `flattened`: every place where a listed type was replaced, with a map
    from the members of the type to the slots that hold them. The same type
    can be in several places with the members between different neighbours, so
    where its first member is does not tell where the others are.

A choice has one thing to store besides its members, which is the alternative
that is active. The members cannot tell, because alternatives share them and
an alternative may have none present. So a listed choice gets a slot of its
own to record it.

This runs on the finished plates and reads only the schema facts in them. A
list that cannot be flattened is reported like any other projection error.
"""

from __future__ import annotations

from dataclasses import dataclass, replace

from gen.names import Name
from gen.plates.model import (
    Alternative,
    ChoicePlate,
    ComplexPlate,
    ContentField,
    FlattenedPlace,
    GroupLikePlate,
    PlateRef,
    Plates,
    Slot,
    SlotMapEntry,
    attribute_members,
)

# A field of a complex or group plate, or an alternative of a choice plate.
_PlateMember = ContentField | Alternative

# Tells slots apart: whether it records an alternative, the kind of member it
# holds, and the wire name. An element and a group may share a wire name.
_SlotKey = tuple[bool, str, str]


def add_slots(plates: Plates, flatten_types: tuple[str, ...]) -> list[str]:
    """Fill in `slots` and `flattened` on every complex plate, and return what
    is wrong with the list. The plates are only usable if nothing is."""
    by_wire = {p.name.wire: p for p in plates.groups}
    errors = [
        f"[target] flatten-types {wire}: no group or choice by that name"
        for wire in flatten_types
        if wire not in by_wire
    ]
    listed = {wire: by_wire[wire] for wire in flatten_types if wire in by_wire}
    for plate in [*plates.complex_types, *plates.groups]:
        errors += _reference_errors(plate, listed)
    if errors:
        return errors
    for plate in plates.complex_types:
        errors += _flatten_plate(plate, listed)
    return errors


def _members_of(plate: ComplexPlate | GroupLikePlate) -> list[_PlateMember]:
    """The fields of a complex or group plate, or the alternatives of a choice."""
    return plate.alternatives if isinstance(plate, ChoicePlate) else plate.fields


def _reference_errors(
    plate: ComplexPlate | GroupLikePlate, listed: dict[str, GroupLikePlate]
) -> list[str]:
    """What stops the listed types that `plate` refers to from being replaced
    by their members there."""
    errors = []
    owner = plate.name.wire
    for member in _members_of(plate):
        wire = member.type_ref.wire
        if wire not in listed:
            continue
        if member.cardinality != "required":
            errors.append(
                f"[target] flatten-types {wire}: it is {member.cardinality} in "
                f"'{owner}', and only a required member can be flattened"
            )
        if not isinstance(plate, ComplexPlate) and owner not in listed:
            errors.append(
                f"[target] flatten-types {wire}: it is a member of '{owner}', "
                f"which has to be listed too"
            )
    return errors


def _flatten_plate(plate: ComplexPlate, listed: dict[str, GroupLikePlate]) -> list[str]:
    """Fill in one plate and return what is wrong with it."""
    if not any(f.type_ref.wire in listed for f in plate.fields):
        plate.slots = [_member_slot(f) for f in plate.fields]
        return []
    flattener = _Flattener(plate, listed)
    for field in plate.fields:
        flattener.add_member(field, _Position())
    plate.slots = list(flattener.slots.values())
    plate.flattened = flattener.flattened
    return flattener.errors


def _member_slot(member: _PlateMember) -> Slot:
    """The slot that holds a field or an alternative."""
    return Slot(
        name=member.name,
        kind=member.kind,
        type_ref=member.type_ref,
        cardinality=member.cardinality,
        presence=member.presence,
    )


def _alternative_slot(choice: ChoicePlate, ref: PlateRef) -> Slot:
    """The slot that records which alternative of `choice` is active."""
    count = len(choice.alternatives)
    return Slot(
        name=choice.name,
        kind=choice.kind,
        type_ref=ref,
        cardinality="required",
        records_alternative=True,
        alternatives=count,
        # The alternatives are numbered from 0, so the largest number to hold
        # is one less than the count.
        bits=(count - 1).bit_length(),
    )


@dataclass(frozen=True)
class _Position:
    """Where the walk through a plate's content is.

    `path` has the names of the fields that lead here, and `owner` is the wire
    name of the innermost listed type, or empty in the plate itself.
    `branches` has a (path of the choice, number of the alternative) pair for
    each choice passed through, outermost first."""

    path: tuple[Name, ...] = ()
    owner: str = ""
    branches: tuple[tuple[tuple[Name, ...], int], ...] = ()

    def enter(self, member: _PlateMember) -> _Position:
        """The position inside the listed type that `member` refers to."""
        return replace(self, path=self.path + (member.name,), owner=member.type_ref.wire)

    def branch(self, number: int) -> _Position:
        """The position in one alternative of the choice that was entered."""
        return replace(self, branches=self.branches + ((self.path, number),))

    def excludes(self, other: _Position) -> bool:
        """True when the content at the two positions is never present
        together. That is so when the first difference between the branches
        taken is a different alternative of the same choice."""
        for (choice, number), (other_choice, other_number) in zip(
            self.branches, other.branches
        ):
            if choice != other_choice:
                return False
            if number != other_number:
                return True
        return False


class _Flattener:
    """Collects the slots and the flattened places of one complex plate."""

    def __init__(self, plate: ComplexPlate, listed: dict[str, GroupLikePlate]):
        self.plate_wire = plate.name.wire
        self.attributes = attribute_members(plate.members_view())
        self.listed = listed
        self.slots: dict[_SlotKey, Slot] = {}
        self.flattened: list[FlattenedPlace] = []
        self.errors: list[str] = []
        # Every position that uses a slot, the first one first.
        self._users: dict[_SlotKey, list[_Position]] = {}

    def add_member(self, member: _PlateMember, at: _Position) -> SlotMapEntry:
        """Store a member, or the members of its type if the type is listed.
        Returns the entry for it in the map of the type that has the member."""
        target = self.listed.get(member.type_ref.wire)
        if target is None:
            slot = self._store(_member_slot(member), at)
            return SlotMapEntry(member=member.name, slot=slot.name)
        inside = at.enter(member)
        self._add_place(target, member.type_ref, inside)
        return SlotMapEntry(member=member.name, place=list(inside.path))

    def _add_place(self, target: GroupLikePlate, ref: PlateRef, at: _Position) -> None:
        """Store the members of a listed type and record the place. The places
        inside it are recorded by add_member, and so come before it."""
        place = FlattenedPlace(type_ref=ref, path=list(at.path))
        if isinstance(target, ChoicePlate):
            place.alternative_slot = self._store(_alternative_slot(target, ref), at).name
            place.slot_map = [
                self.add_member(alternative, at.branch(number))
                for number, alternative in enumerate(target.alternatives)
            ]
        else:
            place.slot_map = [self.add_member(field, at) for field in target.fields]
        self.flattened.append(place)

    def _store(self, slot: Slot, at: _Position) -> Slot:
        """The slot to use for `slot` at this position: one that is there
        already if they can share it, otherwise a new one."""
        key = (slot.records_alternative, slot.kind, slot.name.wire)
        users = self._users.setdefault(key, [])
        stored = self.slots.get(key)
        if stored is None:
            self._check_name(slot, at)
            stored = self.slots[key] = slot
        else:
            self._check_sharing(stored, slot, users, at)
        users.append(at)
        return stored

    def _check_sharing(
        self, stored: Slot, slot: Slot, users: list[_Position], at: _Position
    ) -> None:
        """Two members can share a slot if they are stored the same way and
        are never present together."""
        if stored.type_ref.wire != slot.type_ref.wire:
            problem = "has two different types"
        elif (stored.cardinality == "vector") != (slot.cardinality == "vector"):
            problem = "is a list in one place and a single value in another"
        elif not all(at.excludes(user) for user in users):
            problem = "can be present twice at once"
        else:
            return
        self._report(users[0], at, f"{slot.kind} '{slot.name.wire}' {problem}")

    def _check_name(self, slot: Slot, at: _Position) -> None:
        """A target names its storage after the slots and the attributes, so a
        new slot must not be spelled like an earlier one, or like an attribute,
        in any of the naming conventions."""
        taken = [(attribute, at) for attribute in self.attributes]
        taken += [(other, self._users[key][0]) for key, other in self.slots.items()]
        for other, position in taken:
            same = [
                spelling
                for convention, spelling in slot.name.cased.items()
                if other.name.cased[convention] == spelling
            ]
            if same:
                self._report(
                    position,
                    at,
                    f"{other.kind} '{other.name.wire}' and {slot.kind} "
                    f"'{slot.name.wire}' are both named '{same[0]}'",
                )

    def _report(self, first: _Position, second: _Position, problem: str) -> None:
        """Add an error, under the listed type that brought the member in."""
        wire = second.owner or first.owner or self.plate_wire
        self.errors.append(
            f"[target] flatten-types {wire}: in '{self.plate_wire}', {problem}"
        )
