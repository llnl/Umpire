"""Tests for the Umpire rad-bat project adapter."""

import tempfile
import unittest
from pathlib import Path

from build_and_test import BuildError, enabled


class EnabledTests(unittest.TestCase):
    def _enabled(self, contents, name="ENABLE_TESTS"):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "host-config.cmake"
            path.write_text(contents, encoding="utf-8")
            return enabled(path, name)

    def test_reads_exact_set_variable_and_immediate_value(self):
        self.assertTrue(self._enabled('set(ENABLE_TESTS ON CACHE BOOL "")\n'))
        self.assertFalse(
            self._enabled('set(ENABLE_TESTS OFF CACHE BOOL "ON is not the value")\n')
        )

    def test_ignores_comments_and_similarly_named_variables(self):
        self.assertFalse(self._enabled('# set(ENABLE_TESTS ON CACHE BOOL "")\n'))
        self.assertFalse(
            self._enabled('set(PROJECT_ENABLE_TESTS ON CACHE BOOL "")\n')
        )

    def test_accepts_spacing_quotes_and_cmake_boolean_forms(self):
        self.assertTrue(self._enabled('  set ( ENABLE_TESTS "yes" CACHE BOOL "")\n'))
        self.assertFalse(self._enabled('set(ENABLE_TESTS FALSE CACHE BOOL "")\n'))

    def test_rejects_conflicting_or_non_boolean_assignments(self):
        with self.assertRaisesRegex(BuildError, "conflicting"):
            self._enabled(
                "set(ENABLE_TESTS ON CACHE BOOL \"\")\n"
                "set(ENABLE_TESTS OFF CACHE BOOL \"\")\n"
            )
        with self.assertRaisesRegex(BuildError, "not a recognized"):
            self._enabled('set(ENABLE_TESTS MAYBE CACHE BOOL "")\n')


if __name__ == "__main__":
    unittest.main()
