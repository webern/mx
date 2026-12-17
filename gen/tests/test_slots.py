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
        context = plate_context(self.plates, self.note)
        self.assertEqual(len({frozenset(s) for s in context["slots"]}), 1)
        entries = [e for p in context["flattened"] for e in p["slot_map"]]
        self.assertEqual(len({frozenset(e) for e in entries}), 1)
        self.assertEqual(context["slots"][0]["name"]["pascal"], "NoteChoice")


class Targets(unittest.TestCase):
    """The targets in the repository do not flatten anything."""

    def test_slots_mirror_the_fields(self):
        """Each field is its own slot."""
        for path in (CPP_CONFIG, GO_CONFIG, C_CONFIG, SCHEMA_CONFIG):
            plates, _ = build_for(path)
            for plate in plates.complex_types:
                with self.subTest(config=path.parent.name, type=plate.name.wire):
                    self.assertEqual(
                        [(s.name, s.kind, s.type_ref, s.cardinality) for s in plate.slots],
                        [(f.name, f.kind, f.type_ref, f.cardinality) for f in plate.fields],
                    )
                    self.assertEqual(plate.flattened, [])


if __name__ == "__main__":
    unittest.main()
