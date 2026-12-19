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

A listed type also stores its members in an object of its own while it is
built on its own, so it gets the same two lists, as if it were a complex type
whose only content is itself. A place then also says, for each slot of the
listed type's own, which slot of the plate holds the same thing. Every other
group and choice has one slot for each field or alternative.

A choice has one thing to store besides its members, which is the alternative
that is active. The members cannot tell, because alternatives share them and
an alternative may have none present. So a listed choice gets a slot of its
own to record it. A choice whose record has no bits set is on its first
alternative, so that has to be the one that its default value holds.

This runs on the finished plates and reads only the schema facts in them. A
list that cannot be flattened is reported like any other projection error.
"""

from __future__ import annotations

import dataclasses
from collections.abc import Callable
from dataclasses import dataclass, replace

from gen.names import Name
from gen.plates.model import (
    Alternative,
    ChoicePlate,
    ComplexPlate,
    ContentField,
    FlattenedPlace,
    GroupLikePlate,
    InnerPlace,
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

# Spells a name as the identifier of a field of the target.
FieldIdent = Callable[[Name], str]


def add_slots(
    plates: Plates, flatten_types: tuple[str, ...], field_ident: FieldIdent
) -> list[str]:
    """Fill in `slots` and `flattened` on every complex, group and choice
    plate, mark the listed types, and return what is wrong with the list. The
    plates are only usable if nothing is."""
    by_wire = {p.name.wire: p for p in plates.groups}
    errors = [
        f"[target] flatten-types {wire}: no group or choice by that name"
        for wire in flatten_types
        if wire not in by_wire
    ]
    listed = {wire: by_wire[wire] for wire in flatten_types if wire in by_wire}
    for plate in [*plates.complex_types, *plates.groups]:
        errors += _reference_errors(plate, listed)
    errors += _default_errors(listed)
    if errors:
        return errors
    _mark_listed(plates, listed)
    flatteners = []
    for plate in plates.groups:
        if plate.name.wire in listed:
            flatteners.append(_Flattener(plate, listed, field_ident))
            flatteners[-1].add_own()
        else:
            plate.slots = [_member_slot(m) for m in _members_of(plate)]
    for plate in plates.complex_types:
        if any(f.type_ref.wire in listed for f in plate.fields):
            flatteners.append(_Flattener(plate, listed, field_ident))
            for field in plate.fields:
                flatteners[-1].add_member(field, _Position())
        else:
            plate.slots = [_member_slot(f) for f in plate.fields]
    for flattener in flatteners:
        errors += flattener.finish()
    if errors:
        return errors
    # Every listed type has its own slots now, which the places refer to.
    for flattener in flatteners:
        flattener.add_place_slots()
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


def _default_errors(listed: dict[str, GroupLikePlate]) -> list[str]:
    """A listed choice records its alternative in bits that are all clear in
    the default value, which is alternative 0."""
    return [
        f"[target] flatten-types {wire}: its default value is alternative "
        f"'{alternative.name.wire}', and a listed choice has to default to "
        f"its first alternative"
        for wire, plate in listed.items()
        if isinstance(plate, ChoicePlate)
        for number, alternative in enumerate(plate.alternatives)
        if alternative.default_alt and number != 0
    ]


def _mark_listed(plates: Plates, listed: dict[str, GroupLikePlate]) -> None:
    """Set `is_flattened` on the listed plates and on every reference to
    them, wherever in the plates it is."""
    for plate in listed.values():
        plate.is_flattened = True
    seen: set[int] = set()
    pending: list[object] = [
        *plates.value_types, *plates.complex_types, *plates.groups, *plates.roots
    ]
    while pending:
        item = pending.pop()
        if isinstance(item, (list, tuple)):
            pending.extend(item)
            continue
        if not dataclasses.is_dataclass(item) or isinstance(item, Name) or id(item) in seen:
            continue
        seen.add(id(item))
        if isinstance(item, PlateRef):
            item.is_flattened = item.wire in listed
            continue
        pending.extend(getattr(item, f.name) for f in dataclasses.fields(item))


def _member_slot(member: _PlateMember, ident: str | None = None) -> Slot:
    """The slot that holds a field or an alternative."""
    return Slot(
        name=member.name,
        kind=member.kind,
        type_ref=member.type_ref,
        cardinality=member.cardinality,
        ident=member.ident if ident is None else ident,
        presence=member.presence,
        min1=member.min1,
        max=member.max,
    )


def _alternative_slot(choice: ChoicePlate, ref: PlateRef, ident: str) -> Slot:
    """The slot that records which alternative of `choice` is active."""
    count = len(choice.alternatives)
    # The alternatives are numbered from 0, so the largest number to hold is
    # one less than the count. The IR replaces a choice that has one
    # alternative with the alternative (gen/ir/resolve.py), so a choice plate
    # has two or more. The slot gets one bit at least anyway: a target names
    # its bits, and a slot without any would give it nothing to name.
    bits = max(1, (count - 1).bit_length())
    return Slot(
        name=choice.name,
        kind=choice.kind,
        type_ref=ref,
        cardinality="required",
        ident=ident,
        records_alternative=True,
        alternatives=count,
        bits=bits,
        bit_numbers=list(range(bits)),
    )


def _plate_ref(plate: GroupLikePlate) -> PlateRef:
    """A reference to a listed group or choice, as its fields have."""
    return PlateRef(
        wire=plate.name.wire,
        category=plate.kind,
        ident=plate.ident,
        name=plate.name,
        kind=plate.kind,
        is_flattened=True,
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
    """Collects the slots and the flattened places of one complex plate, or
    the own ones of one listed type."""

    def __init__(
        self,
        plate: ComplexPlate | GroupLikePlate,
        listed: dict[str, GroupLikePlate],
        field_ident: FieldIdent,
    ):
        self.plate = plate
        self.plate_wire = plate.name.wire
        members = plate.members_view() if isinstance(plate, ComplexPlate) else []
        self.attributes = attribute_members(members)
        self.listed = listed
        self.field_ident = field_ident
        self.slots: dict[_SlotKey, Slot] = {}
        self.flattened: list[FlattenedPlace] = []
        self.errors: list[str] = []
        # Every position that uses a slot, the first one first.
        self._users: dict[_SlotKey, list[_Position]] = {}
        # A listed type's own storage is all of the listed type.
        self._own = not isinstance(plate, ComplexPlate)

    def add_own(self) -> None:
        """Store the members of the listed plate itself, at the place with
        the empty path."""
        self._add_place(self.plate, _plate_ref(self.plate), _Position(owner=self.plate_wire))

    def finish(self) -> list[str]:
        """Give the plate what was collected, and return what is wrong."""
        self.plate.slots = list(self.slots.values())
        self.plate.flattened = self.flattened
        if self._own and isinstance(self.plate, ChoicePlate):
            # The own place stores the alternative first.
            self.plate.alternative_slot = self.plate.slots[0]
        return self.errors

    def add_place_slots(self) -> None:
        """Fill in the `slots` and `inner` of every place. A slot of the
        plate holds what the listed type's own slot with the same key holds:
        the plate has one slot for each key, and so has the type."""
        for place in self.flattened:
            target = self.listed[place.type_ref.wire]
            place.slots = [self.slots[_key(slot)] for slot in target.slots]
            place.inner = [InnerPlace(path=e.place) for e in place.slot_map if e.place]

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
            ident = self.field_ident(target.name)
            place.alternative_slot = self._store(_alternative_slot(target, ref, ident), at).name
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
        key = _key(slot)
        users = self._users.setdefault(key, [])
        stored = self.slots.get(key)
        if stored is None:
            self._check_name(slot, at)
            slot.from_flattened = self._own or bool(at.owner)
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
        elif stored.cardinality != slot.cardinality:
            problem = "is required in one place and optional in another"
        elif (stored.min1, stored.max) != (slot.min1, slot.max):
            problem = "has different bounds in two places"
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


def _key(slot: Slot) -> _SlotKey:
    """What tells `slot` apart from the other slots of its plate."""
    return (slot.records_alternative, slot.kind, slot.name.wire)
