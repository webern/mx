"""Tests for [target] attribute-set-min in the Plates projection.

A complex type with at least that many optional attributes carries
ComplexPlate.attribute_set, so a target can store only the attributes that are
present. The set records presence in a 32-bit word, so a marked type with more
than 32 optional attributes is a build error.

Run with: python3 -m unittest gen.tests.test_attribute_set
"""

from __future__ import annotations

import unittest

from gen.config import Config
from gen.ir import model as ir
from gen.plates import PlatesError, build_plates
from gen.tests.test_plates import CPP_CONFIG, build_for, tiny_ir


def ir_with_note_attributes(optional: int, required: int = 0) -> ir.Ir:
    """The tiny IR, with `note` given this many attributes of each kind."""
    m = tiny_ir()
    note = next(c for c in m.complex_types if c.name == "note")
    note.attributes = [
        ir.Attr(f"needed-{i}", ir.Ref("decimal", "primitive"), required=True)
        for i in range(required)
    ] + [ir.Attr(f"extra-{i}", ir.Ref("decimal", "primitive")) for i in range(optional)]
    return m


def config_with_min(minimum: int | None, inheritance: bool = True) -> Config:
    """A config that differs from the defaults only in these settings."""
    config = Config()
    config.target.attribute_set_min = minimum
    config.target.inheritance = inheritance
    return config


class AttributeSets(unittest.TestCase):
    """ComplexPlate.attribute_set follows the count of optional attributes."""

    def _note_uses_set(self, m: ir.Ir, config: Config) -> bool:
        return build_plates(m, config).plate("note").attribute_set

    def test_at_the_threshold_uses_a_set(self):
        """The minimum itself is enough."""
        self.assertTrue(self._note_uses_set(ir_with_note_attributes(3), config_with_min(3)))

    def test_below_the_threshold_does_not(self):
        """One fewer is not enough."""
        self.assertFalse(self._note_uses_set(ir_with_note_attributes(2), config_with_min(3)))

    def test_required_attributes_do_not_count(self):
        """A required attribute is always present, so it is stored as a member."""
        m = ir_with_note_attributes(2, required=5)
        self.assertFalse(self._note_uses_set(m, config_with_min(3)))

    def test_without_the_key_no_type_uses_a_set(self):
        """The feature is off unless a target asks for it."""
        self.assertFalse(self._note_uses_set(ir_with_note_attributes(40), config_with_min(None)))

    def test_32_optional_attributes_fit(self):
        """The limit itself is allowed."""
        self.assertTrue(self._note_uses_set(ir_with_note_attributes(32), config_with_min(3)))

    def test_more_than_32_optional_attributes_fails_loud(self):
        """The error names the type and its count."""
        with self.assertRaises(PlatesError) as caught:
            build_plates(ir_with_note_attributes(33), config_with_min(3))
        self.assertIn("'note' has 33 optional attributes", caught.exception.errors[0])

    def test_inherited_attributes_count_only_when_flattened(self):
        """A derived type that inherits has its own storage apart from its
        base's. One that is flattened stores them all."""
        m = ir_with_note_attributes(3)
        m.complex_types.append(
            ir.ComplexType(
                "grand-note",
                "derived",
                base="note",
                attributes=[ir.Attr("size", ir.Ref("decimal", "primitive"))],
                deps=["note"],
            )
        )
        inherits = build_plates(m, config_with_min(4, inheritance=True))
        self.assertFalse(inherits.plate("grand-note").attribute_set)
        flattens = build_plates(m, config_with_min(4, inheritance=False))
        self.assertTrue(flattens.plate("grand-note").attribute_set)

    def test_cpp_target(self):
        """In the real schema, a note has many and a pitch has none."""
        plates, config = build_for(CPP_CONFIG)
        self.assertIsNotNone(config.target.attribute_set_min)
        self.assertTrue(plates.plate("note").attribute_set)
        self.assertFalse(plates.plate("pitch").attribute_set)


if __name__ == "__main__":
    unittest.main()
