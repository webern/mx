"""Tests for [target] flatten-types and the slots it produces.

The small schemas here all have one type, `note`, whose content is given by
each test. Its wire names follow the generator's rule for types that the
schema does not name: the first choice in `note` is `note-choice`, and the
sequences in that choice are `note-choice-group`, `note-choice-group-2`, and
so on.

Run with: python3 -m unittest gen.tests.test_slots
"""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from gen import config as cfg
from gen.config import Config, ConfigError
from gen.ir import model as ir
from gen.ir.build import build_ir
from gen.plates import PlatesError, build_plates
from gen.plates.slots import add_slots
from gen.press.context import plate_context
from gen.tests.test_plates import C_CONFIG, CPP_CONFIG, GO_CONFIG, REPO, build_for, tiny_ir
from gen.xsd import parse

SCHEMA_CONFIG = REPO / "gen" / "schema" / "config.toml"

# The groups and choices that hold the head of a note: whether it is a grace,
# cue or normal note, its pitch or rest, its duration and its ties. The
# editorial group is beside them, and <forward> has one too.
NOTE_CHAIN = (
    "note-choice",
    "note-choice-group",
    "note-choice-group-2",
    "note-choice-group-3",
    "note-choice-group-choice",
    "note-choice-group-choice-group",
    "note-choice-group-choice-group-2",
    "full-note-group",
    "full-note-group-choice",
    "editorial-voice-group",
)


def element(name: str, card: str = "required", type_name: str = "pitch") -> ir.Element:
    """An element of a complex type, or of `up-down`, the one value type."""
    bounds = {"required": (1, 1), "optional": (0, 1), "vector": (0, ir.UNBOUNDED)}
    category = "value" if type_name == "up-down" else "complex"
    return ir.Element(name, ir.Ref(type_name, category), card, *bounds[card])


def note_ir(content: list, groups: dict[str, ir.Particle] | None = None) -> ir.Ir:
    """The tiny IR with this content in `note` and these schema groups."""
    m = tiny_ir()
    note = next(c for c in m.complex_types if c.name == "note")
    note.content = ir.Sequence(content)
    m.groups = [ir.Group(name, body) for name, body in (groups or {}).items()]
    return m


def note_plate(m: ir.Ir, *flatten_types: str):
    """The `note` plate with these types flattened."""
    config = Config()
    config.target.flatten_types = flatten_types
    return build_plates(m, config).plate("note")


def slot_names(plate) -> list[str]:
    """The wire name of each slot, in order."""
    return [s.name.wire for s in plate.slots]


def wires(names) -> str:
    """A path of names as one string."""
    return "/".join(n.wire for n in names)


def slot_maps(plate) -> dict[str, dict[str, str]]:
    """Every slot map of the plate, by the path of its place. A member maps to
    the name of its slot, or to the path of its own place after a '>'."""
    return {
        wires(place.path): {
            e.member.wire: ">" + wires(e.place) if e.slot is None else e.slot.wire
            for e in place.slot_map
        }
        for place in plate.flattened
    }


class FlattenedGroups(unittest.TestCase):
    """A listed group is replaced by its members."""

    GROUPS = {"editorial": ir.Sequence([element("level", "optional"), element("voice")])}

    def test_members_take_the_place_of_the_group(self):
        """The slots keep the order of the schema."""
        m = note_ir([element("pitch"), ir.GroupRef("editorial"), element("dot")], self.GROUPS)
        plate = note_plate(m, "editorial-group")
        self.assertEqual(slot_names(plate), ["pitch", "level", "voice", "dot"])
        self.assertEqual([s.cardinality for s in plate.slots][1], "optional")
        self.assertEqual(
            slot_maps(plate), {"editorial": {"level": "level", "voice": "voice"}}
        )
        self.assertEqual(plate.flattened[0].type_ref.wire, "editorial-group")
        self.assertIsNone(plate.flattened[0].alternative_slot)

    def test_fields_are_unchanged(self):
        """The view that keeps the grammar still has the group."""
        m = note_ir([element("pitch"), ir.GroupRef("editorial")], self.GROUPS)
        plate = note_plate(m, "editorial-group")
        self.assertEqual([f.name.wire for f in plate.fields], ["pitch", "editorial"])

    def test_listed_group_has_its_own_slots(self):
        """It stores its fields as if it were a complex type, and every one
        of its slots is from a listed type."""
        m = note_ir([element("pitch"), ir.GroupRef("editorial")], self.GROUPS)
        config = Config()
        config.target.flatten_types = ("editorial-group",)
        group = build_plates(m, config).plate("editorial-group")
        self.assertTrue(group.is_flattened)
        self.assertEqual(slot_names(group), ["level", "voice"])
        self.assertTrue(all(s.from_flattened for s in group.slots))
        self.assertEqual([p.path for p in group.flattened], [[]])

    def test_unlisted_group_is_one_slot(self):
        """A group that is not listed is stored as it was."""
        m = note_ir([element("pitch"), ir.GroupRef("editorial")], self.GROUPS)
        plate = note_plate(m)
        self.assertEqual(slot_names(plate), ["pitch", "editorial"])
        self.assertEqual(plate.slots[1].kind, "group")
        self.assertEqual(plate.flattened, [])


class FlattenedChoices(unittest.TestCase):
    """A listed choice also records which alternative is active."""

    def test_choice_gets_a_slot_for_its_alternative(self):
        """It comes before the members, and counts the alternatives."""
        m = note_ir([ir.Choice([element("pitch"), element("rest"), element("unpitched")])])
        plate = note_plate(m, "note-choice")
        self.assertEqual(slot_names(plate), ["note-choice", "pitch", "rest", "unpitched"])
        recorded = plate.slots[0]
        self.assertTrue(recorded.records_alternative)
        self.assertEqual((recorded.alternatives, recorded.bits), (3, 2))
        self.assertFalse(any(s.records_alternative for s in plate.slots[1:]))
        self.assertIs(plate.flattened[0].alternative_slot, recorded.name)

    def test_bits_hold_the_largest_alternative(self):
        """Four alternatives are numbered 0 to 3, which fits in two bits. A
        fifth needs a third bit."""
        for count, bits in ((2, 1), (3, 2), (4, 2), (5, 3)):
            m = note_ir([ir.Choice([element(f"mark{i}") for i in range(count)])])
            self.assertEqual(note_plate(m, "note-choice").slots[0].bits, bits, count)

    def test_one_alternative_still_has_a_bit(self):
        """The IR never makes a choice with one alternative, but if it did,
        its slot would still have a bit for a target to name."""
        m = note_ir([ir.Choice([element("pitch"), element("rest")])])
        plates = build_plates(m, Config())
        choice = plates.plate("note-choice")
        choice.alternatives = choice.alternatives[:1]
        self.assertEqual(add_slots(plates, ("note-choice",), lambda name: name.wire), [])
        recorded = choice.alternative_slot
        self.assertEqual((recorded.alternatives, recorded.bits, recorded.bit_numbers), (1, 1, [0]))

    def test_name_in_exclusive_branches_is_stored_once(self):
        """Both groups map the shared element to the same slot."""
        cue = ir.Sequence([element("cue"), element("duration")])
        normal = ir.Sequence([element("duration"), element("tie", "vector")])
        plate = note_plate(
            note_ir([ir.Choice([cue, normal])]),
            "note-choice", "note-choice-group", "note-choice-group-2",
        )
        self.assertEqual(slot_names(plate), ["note-choice", "cue", "duration", "tie"])
        self.assertEqual(
            slot_maps(plate),
            {
                "choice/group": {"cue": "cue", "duration": "duration"},
                "choice/group-2": {"duration": "duration", "tie": "tie"},
                "choice": {"group": ">choice/group", "group-2": ">choice/group-2"},
            },
        )

    def test_one_type_in_two_places_has_a_map_for_each(self):
        """The group and the choice inside it are in both branches, and the
        two places share every slot."""
        pitch_or_rest = ir.Choice([element("pitch"), element("rest")])
        groups = {"head": ir.Sequence([element("chord", "optional"), pitch_or_rest])}
        cue = ir.Sequence([element("cue"), ir.GroupRef("head")])
        plate = note_plate(
            note_ir([ir.Choice([cue, ir.GroupRef("head")])], groups),
            "note-choice", "note-choice-group", "head-group", "head-group-choice",
        )
        self.assertEqual(
            slot_names(plate),
            ["note-choice", "cue", "chord", "head-group-choice", "pitch", "rest"],
        )
        maps = slot_maps(plate)
        self.assertEqual(maps["choice/group/head/choice"], {"pitch": "pitch", "rest": "rest"})
        self.assertEqual(maps["choice/group/head/choice"], maps["choice/head/choice"])
        self.assertEqual(maps["choice/group/head"]["chord"], "chord")
        self.assertEqual(maps["choice/head"]["chord"], "chord")

    def test_places_come_after_the_places_inside_them(self):
        """So that each map can refer to the ones before it."""
        inner = ir.Sequence([element("cue"), ir.Choice([element("pitch"), element("rest")])])
        plate = note_plate(
            note_ir([ir.Choice([element("grace"), inner])]),
            "note-choice", "note-choice-group", "note-choice-group-choice",
        )
        self.assertEqual(
            [wires(p.path) for p in plate.flattened],
            ["choice/group/choice", "choice/group", "choice"],
        )


class Validation(unittest.TestCase):
    """A list that cannot be flattened is a build error."""

    def assert_error(self, m: ir.Ir, flatten_types: tuple[str, ...], expected: str):
        """Building fails, and one of the errors is this one."""
        with self.assertRaises(PlatesError) as caught:
            note_plate(m, *flatten_types)
        self.assertIn(f"[target] flatten-types {expected}", caught.exception.errors)

    def test_only_groups_and_choices_can_be_listed(self):
        """Neither a misspelled name, a complex type nor a value type can."""
        for wire in ("note-choise", "pitch", "up-down"):
            self.assert_error(
                tiny_ir(), (wire,), f"{wire}: no group or choice by that name"
            )

    def test_optional_and_repeated_references(self):
        """Neither has one set of members that is always there."""
        for low, high, card in ((0, 1, "optional"), (1, ir.UNBOUNDED, "vector")):
            self.assert_error(
                note_ir([ir.Choice([element("pitch"), element("rest")], low, high)]),
                ("note-choice",),
                f"note-choice: it is {card} in 'note', and only a required member "
                f"can be flattened",
            )

    def test_reference_from_an_unlisted_group(self):
        """The members would have no complex type to go to."""
        group = ir.Sequence([element("rest"), element("dot")])
        m = note_ir([ir.Choice([element("pitch"), group])])
        self.assert_error(
            m,
            ("note-choice-group",),
            "note-choice-group: it is a member of 'note-choice', which has to be listed too",
        )

    def test_name_that_can_be_present_twice(self):
        """Two choices in a row are independent of each other."""
        m = note_ir(
            [
                ir.Choice([element("pitch"), element("rest")]),
                ir.Choice([element("cue"), element("pitch")]),
            ]
        )
        self.assert_error(
            m,
            ("note-choice", "note-choice-2"),
            "note-choice-2: in 'note', element 'pitch' can be present twice at once",
        )

    def test_name_is_compared_with_every_earlier_place(self):
        """The first pitch is in a branch of its own. The other two are in the
        other branch, and can be present together."""
        both = ir.Sequence(
            [
                ir.Choice([element("pitch"), element("rest")]),
                ir.Choice([element("cue"), element("pitch")]),
            ]
        )
        self.assert_error(
            note_ir([ir.Choice([element("pitch"), both])]),
            (
                "note-choice", "note-choice-group",
                "note-choice-group-choice", "note-choice-group-choice-2",
            ),
            "note-choice-group-choice-2: in 'note', element 'pitch' can be present "
            "twice at once",
        )

    def test_name_also_outside_the_choice(self):
        """The error is under the listed type, whichever comes first."""
        choice = ir.Choice([element("pitch"), element("rest")])
        for content in ([choice, element("pitch")], [element("pitch"), choice]):
            self.assert_error(
                note_ir(content),
                ("note-choice",),
                "note-choice: in 'note', element 'pitch' can be present twice at once",
            )

    def test_name_with_two_types(self):
        """One slot has one type."""
        group = ir.Sequence([element("mark", type_name="up-down"), element("dot")])
        m = note_ir([ir.Choice([element("mark"), group])])
        self.assert_error(
            m,
            ("note-choice", "note-choice-group"),
            "note-choice-group: in 'note', element 'mark' has two different types",
        )

    def test_name_that_is_both_a_list_and_a_single_value(self):
        """They are stored in different ways."""
        group = ir.Sequence([element("tie", "vector"), element("dot")])
        m = note_ir([ir.Choice([element("tie"), group])])
        self.assert_error(
            m,
            ("note-choice", "note-choice-group"),
            "note-choice-group: in 'note', element 'tie' is a list in one place and a "
            "single value in another",
        )

    def test_two_slots_with_one_name(self):
        """An element may happen to be named like a listed choice."""
        m = note_ir([ir.Choice([element("pitch"), element("rest")]), element("note-choice")])
        self.assert_error(
            m,
            ("note-choice",),
            "note-choice: in 'note', choice 'note-choice' and element 'note-choice' are "
            "both named 'NoteChoice'",
        )

    def test_slot_with_the_name_of_an_attribute(self):
        """The attributes of the element are stored beside the slots. A listed
        choice and a group inside it can each be named like one."""
        groups = {"head": ir.Sequence([element("cue"), element("dot")])}
        for wire, kind, spelling in (
            ("note-choice", "choice", "NoteChoice"),
            ("head", "group", "Head"),
        ):
            m = note_ir([ir.Choice([element("pitch"), ir.GroupRef("head")])], groups)
            note = next(c for c in m.complex_types if c.name == "note")
            note.attributes = [ir.Attr(wire, ir.Ref("string", "primitive"), False)]
            self.assert_error(
                m,
                ("note-choice",),
                f"note-choice: in 'note', attribute '{wire}' and {kind} '{wire}' are "
                f"both named '{spelling}'",
            )

    def test_name_that_is_required_and_optional(self):
        """A required member is stored in a different way from an optional
        one."""
        group = ir.Sequence([element("pitch", "optional"), element("dot")])
        m = note_ir([ir.Choice([element("pitch"), group])])
        self.assert_error(
            m,
            ("note-choice", "note-choice-group"),
            "note-choice-group: in 'note', element 'pitch' is required in one place and "
            "optional in another",
        )

    def test_name_with_two_bounds(self):
        """A list that has a maximum in one place and not in the other."""
        ref = ir.Ref("pitch", "complex")
        capped = ir.Element("tie", ref, "vector", 0, 2)
        cue = ir.Sequence([element("cue"), capped])
        normal = ir.Sequence([element("dot"), element("tie", "vector")])
        self.assert_error(
            note_ir([ir.Choice([cue, normal])]),
            ("note-choice", "note-choice-group", "note-choice-group-2"),
            "note-choice-group-2: in 'note', element 'tie' has different bounds in two "
            "places",
        )

    def test_choice_that_defaults_to_another_alternative(self):
        """An empty record is alternative 0, which has to be the default."""
        empty = ir.Sequence([element("dot", "optional"), element("cue", "optional")])
        m = note_ir([ir.Choice([element("pitch"), empty])])
        self.assert_error(
            m,
            ("note-choice",),
            "note-choice: its default value is alternative 'group', and a listed choice "
            "has to default to its first alternative",
        )

    def test_config_key_is_an_array_of_strings(self):
        """The loader reads the key and rejects any other type."""
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "config.toml"
            path.write_text('[target]\nflatten-types = ["note-choice"]\n', encoding="utf-8")
            self.assertEqual(cfg.load(path).target.flatten_types, ("note-choice",))
            path.write_text('[target]\nflatten-types = "note-choice"\n', encoding="utf-8")
            with self.assertRaises(ConfigError):
                cfg.load(path)


class MusicXml(unittest.TestCase):
    """The note chain of the real schema, flattened."""

    @classmethod
    def setUpClass(cls):
        config = cfg.load(CPP_CONFIG)
        config.target.flatten_types = NOTE_CHAIN
        cls.plates = build_plates(build_ir(parse(config.xsd), source=config.xsd.stem), config)
        cls.note = cls.plates.plate("note")

    def test_note_slots(self):
        """The shared elements are there once each, in schema order."""
        self.assertEqual(
            slot_names(self.note),
            [
                "note-choice", "grace", "note-choice-group-choice", "chord",
                "full-note-group-choice", "pitch", "unpitched", "rest", "tie", "cue",
                "duration", "instrument", "footnote", "level", "voice", "type", "dot",
                "accidental", "time-modification", "stem", "notehead", "notehead-text",
                "staff", "beam", "notations", "lyric", "play", "listen",
            ],
        )

    def test_note_alternatives(self):
        """Grace, cue or normal; a grace note that is a cue or not; and pitch,
        unpitched or rest."""
        self.assertEqual(
            [(s.alternatives, s.bits) for s in self.note.slots if s.records_alternative],
            [(3, 2), (2, 1), (3, 2)],
        )

    def test_note_flags(self):
        """The elements that say something only by being there."""
        self.assertEqual(
            [s.name.wire for s in self.note.slots if s.presence], ["chord", "cue"]
        )

    def test_note_places(self):
        """The four kinds of note each have the head of the note, and all four
        find it in the same slots."""
        self.assertEqual(len(self.note.flattened), 16)
        for wire in ("full-note-group", "full-note-group-choice"):
            places = [p for p in self.note.flattened if p.type_ref.wire == wire]
            self.assertEqual(len(places), 4, wire)
            slots = [[e.slot for e in p.slot_map if e.slot is not None] for p in places]
            self.assertTrue(all(s == slots[0] for s in slots), wire)

    def test_maps_refer_to_what_is_there(self):
        """Every slot and every place that a map names exists."""
        names = {s.name.wire for s in self.note.slots}
        maps = slot_maps(self.note)
        self.assertEqual(len(maps), len(self.note.flattened))
        for path, slot_map in maps.items():
            for member, where in slot_map.items():
                known = where[1:] in maps if where.startswith(">") else where in names
                self.assertTrue(known, f"{path}: {member}")

    def test_forward(self):
        """<forward> has the editorial group as well, with its own map."""
        self.assertEqual(
            slot_maps(self.plates.plate("forward")),
            {
                "editorial-voice": {
                    "footnote": "footnote", "level": "level", "voice": "voice"
                }
            },
        )

    def test_templates_can_read_the_slots(self):
        """Every slot and map entry has the same keys, which a template needs."""
        def keys(item: dict) -> frozenset:
            # A quoted companion is there only when the value is a string.
            return frozenset(k for k in item if not k.endswith("_q"))

        context = plate_context(self.plates, self.note)
        self.assertEqual(len({keys(s) for s in context["slots"]}), 1)
        entries = [e for p in context["flattened"] for e in p["slot_map"]]
        self.assertEqual(len({keys(e) for e in entries}), 1)
        self.assertEqual(context["slots"][0]["name"]["pascal"], "NoteChoice")
        self.assertEqual(context["slots"][0]["ident"], "noteChoice")
        self.assertEqual(
            [b["value"] for b in context["slots"][0]["bit_numbers"]], [0, 1]
        )

    def test_listed_types_are_marked(self):
        """The plates of the listed types, and every reference to them."""
        listed = [p for p in self.plates.groups if p.is_flattened]
        self.assertEqual(sorted(p.name.wire for p in listed), sorted(NOTE_CHAIN))
        refs = {f.name.wire: f.type_ref.is_flattened for f in self.note.fields}
        self.assertTrue(refs["choice"] and refs["editorial-voice"])
        self.assertFalse(refs["instrument"] or refs["type"])

    def test_note_slots_from_the_chain(self):
        """The slots that came from a listed type, which a target may want
        to put first."""
        self.assertEqual(
            [s.name.wire for s in self.note.slots if s.from_flattened],
            [
                "note-choice", "grace", "note-choice-group-choice", "chord",
                "full-note-group-choice", "pitch", "unpitched", "rest", "tie", "cue",
                "duration", "footnote", "level", "voice",
            ],
        )

    def test_own_slots_of_a_listed_choice(self):
        """A listed choice stores its own alternative and the members of its
        alternatives, all of which are from a listed type."""
        choice = self.plates.plate("note-choice")
        self.assertEqual(
            slot_names(choice),
            [
                "note-choice", "grace", "note-choice-group-choice", "chord",
                "full-note-group-choice", "pitch", "unpitched", "rest", "tie", "cue",
                "duration",
            ],
        )
        self.assertTrue(all(s.from_flattened for s in choice.slots))
        self.assertIs(choice.alternative_slot, choice.slots[0])
        self.assertEqual(choice.flattened[-1].path, [])
        self.assertEqual(len(choice.flattened), 15)

    def test_own_place_maps_each_slot_to_itself(self):
        """The place with the empty path is the type in its own storage."""
        for plate in self.plates.groups:
            if plate.is_flattened:
                own = plate.flattened[-1]
                self.assertEqual(own.path, [], plate.name.wire)
                self.assertEqual(own.slots, plate.slots, plate.name.wire)

    def test_place_slots_follow_the_type_order(self):
        """Entry i of a place is the note's slot for slot i of the type."""
        place = next(p for p in self.note.flattened if wires(p.path) == "choice")
        own = self.plates.plate("note-choice").slots
        self.assertEqual([s.name.wire for s in place.slots], [s.name.wire for s in own])
        self.assertTrue(all(s in self.note.slots for s in place.slots))

    def test_place_inner(self):
        """The places of the members that are of a listed type, in the order
        of the members."""
        place = next(p for p in self.note.flattened if wires(p.path) == "choice")
        self.assertEqual(
            [wires(i.path) for i in place.inner],
            ["choice/grace-note-group", "choice/cue-note-group", "choice/normal-note-group"],
        )
        leaf = next(p for p in self.note.flattened if wires(p.path) == "editorial-voice")
        self.assertEqual(leaf.inner, [])


class Targets(unittest.TestCase):
    """The C++ target flattens the note chain. The other targets in the
    repository do not flatten anything."""

    def test_slots_mirror_the_fields(self):
        """Each field is its own slot, except in the two types that have a
        member of the note chain."""
        for path in (CPP_CONFIG, GO_CONFIG, C_CONFIG, SCHEMA_CONFIG):
            plates, config = build_for(path)
            for plate in plates.complex_types:
                if config.target.flatten_types and plate.name.wire in ("note", "forward"):
                    continue
                with self.subTest(config=path.parent.name, type=plate.name.wire):
                    self.assertEqual(
                        [(s.name, s.kind, s.type_ref, s.cardinality) for s in plate.slots],
                        [(f.name, f.kind, f.type_ref, f.cardinality) for f in plate.fields],
                    )
                    self.assertEqual(plate.flattened, [])

    def test_cpp_flattens_the_note_chain(self):
        """The list in the C++ config is the one these tests are about."""
        self.assertEqual(cfg.load(CPP_CONFIG).target.flatten_types, NOTE_CHAIN)
        for path in (GO_CONFIG, C_CONFIG, SCHEMA_CONFIG):
            self.assertEqual(cfg.load(path).target.flatten_types, (), path.parent.name)

    def test_unlisted_groups_mirror_their_members(self):
        """Each field or alternative of a group or choice is its own slot."""
        config = cfg.load(CPP_CONFIG)
        config.target.flatten_types = ()
        plates = build_plates(build_ir(parse(config.xsd), source=config.xsd.stem), config)
        for plate in plates.groups:
            members = getattr(plate, "fields", None) or plate.alternatives
            with self.subTest(type=plate.name.wire):
                self.assertFalse(plate.is_flattened)
                self.assertEqual(
                    [(s.name, s.ident, s.cardinality) for s in plate.slots],
                    [(m.name, m.ident, m.cardinality) for m in members],
                )
                self.assertFalse(any(s.from_flattened for s in plate.slots))


class ReachedDeps(unittest.TestCase):
    """The types that the code of a plate reaches. The C++ target includes
    their headers in the source of the plate. A type that is missing breaks
    that build, but one that is there for no reason only makes it slower, so
    these lists are exact."""

    GROUPS = FlattenedGroups.GROUPS

    @staticmethod
    def reached(plates, wire: str) -> list[str]:
        context = plate_context(plates, plates.plate(wire))
        return [r["wire"] for r in context["reached_deps"]]

    def test_flattened_group_and_its_members(self):
        """A plate reaches the group that it stores flattened, and the types
        of the group's members, which only its slots name."""
        m = note_ir([ir.GroupRef("editorial")], self.GROUPS)
        config = Config()
        config.target.flatten_types = ("editorial-group",)
        plates = build_plates(m, config)
        note = plates.plate("note")
        self.assertEqual([r.wire for r in note.structural_deps], ["editorial-group", "up-down"])
        self.assertEqual(self.reached(plates, "note"), ["editorial-group", "pitch", "up-down"])

    def test_flattened_group_inside_another(self):
        """A flattened group that is inside another one is reached, though
        no field of the plate names it."""
        groups = {
            "outer": ir.Sequence([element("dot"), ir.GroupRef("editorial")]),
            **self.GROUPS,
        }
        m = note_ir([ir.GroupRef("outer")], groups)
        config = Config()
        config.target.flatten_types = ("outer-group", "editorial-group")
        plates = build_plates(m, config)
        note = plates.plate("note")
        self.assertEqual([r.wire for r in note.structural_deps], ["outer-group", "up-down"])
        self.assertEqual(
            self.reached(plates, "note"), ["editorial-group", "outer-group", "pitch", "up-down"]
        )

    def test_group_that_is_not_flattened(self):
        """A group that is stored as itself is reached, and not its members."""
        m = note_ir([ir.GroupRef("editorial")], self.GROUPS)
        plates = build_plates(m, Config())
        self.assertEqual(self.reached(plates, "note"), ["editorial-group", "up-down"])

    def test_members_of_the_base(self):
        """A derived plate reaches its base, and the types of the members
        that it gets from the base."""
        base = ir.ComplexType(
            "base-type", "empty",
            attributes=[ir.Attr("direction", ir.Ref("up-down", "value"))],
        )
        derived = ir.ComplexType(
            "derived-type", "derived", base="base-type",
            attributes=[ir.Attr("size", ir.Ref("token", "primitive"))],
            deps=["base-type"],
        )
        m = tiny_ir()
        m.complex_types += [base, derived]
        plates = build_plates(m, Config())
        self.assertEqual(
            [r.wire for r in plates.plate("derived-type").structural_deps], ["base-type"]
        )
        self.assertEqual(self.reached(plates, "derived-type"), ["base-type", "up-down"])
        context = plate_context(plates, plates.plate("derived-type"))
        self.assertEqual(context["deps_besides_base"], [])


if __name__ == "__main__":
    unittest.main()
