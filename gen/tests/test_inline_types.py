"""Tests for [target] inline-types in the Plates projection.

A reference to a type listed in inline-types carries PlateRef.inline, so a
target can store small composites in place. The list must name composites;
a typo or a value type is a build error.

Run with: python3 -m unittest gen.tests.test_inline_types
"""

from __future__ import annotations

import unittest

from gen.config import Config
from gen.plates import PlatesError, build_plates
from gen.tests.test_plates import CPP_CONFIG, build_for, tiny_ir


class InlineTypes(unittest.TestCase):
    """PlateRef.inline follows the list, and the list is validated."""

    def _pitch_field(self, config: Config):
        """The note plate's pitch field under `config`."""
        plates = build_plates(tiny_ir(), config)
        return {f.name.wire: f for f in plates.plate("note").fields}["pitch"]

    def test_listed_type_is_marked_inline(self):
        """A reference to a listed composite carries inline."""
        config = Config()
        config.target.inline_types = ("pitch",)
        self.assertTrue(self._pitch_field(config).type_ref.inline)

    def test_unlisted_type_is_not_inline(self):
        """Without the list, nothing is inline."""
        self.assertFalse(self._pitch_field(Config()).type_ref.inline)

    def test_unknown_type_fails_loud(self):
        """A name that is not a type is a build error."""
        config = Config()
        config.target.inline_types = ("pitchh",)
        with self.assertRaises(PlatesError) as caught:
            build_plates(tiny_ir(), config)
        self.assertIn("inline-types pitchh", caught.exception.errors[0])

    def test_value_type_fails_loud(self):
        """A value type cannot be listed: it is never boxed."""
        config = Config()
        config.target.inline_types = ("up-down",)
        with self.assertRaises(PlatesError):
            build_plates(tiny_ir(), config)


    def test_group_and_choice_references_are_marked_inline(self):
        """Group and choice fields are built apart from element fields;
        they follow the list too."""
        plates, config = build_for(CPP_CONFIG)
        listed = set(config.target.inline_types)
        refs = []
        for plate in list(plates.complex_types) + list(plates.groups):
            refs += [f.type_ref for f in getattr(plate, "fields", [])]
        grouped = [r for r in refs if r.category in ("group", "choice")]
        self.assertTrue(any(r.inline for r in grouped))
        for ref in grouped:
            self.assertEqual(ref.inline, ref.wire in listed, ref.wire)


if __name__ == "__main__":
    unittest.main()
