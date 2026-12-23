import unittest

from release_notes import changelog_section, check, cmake_version

CMAKE = "cmake_minimum_required(VERSION 3.21)\nproject(litepaint VERSION 1.2.3 LANGUAGES CXX)\n"
LOG = """# Changelog

## [Unreleased]

### Added

- later

## [1.2.3] - 2027-01-02

### Fixed

- one thing

## [1.2.0] - 2026-12-01

- older

[Unreleased]: https://example.com/compare/v1.2.3...HEAD
[1.2.3]: https://example.com/releases/v1.2.3
"""


class ReleaseNotes(unittest.TestCase):
    def test_cmake_version(self):
        self.assertEqual(cmake_version(CMAKE), "1.2.3")
        self.assertIsNone(cmake_version("project(other VERSION 1.0.0)"))

    def test_section_stops_at_the_next_section(self):
        self.assertEqual(changelog_section(LOG, "1.2.3"), "### Fixed\n\n- one thing")

    def test_last_section_stops_at_link_references(self):
        log = "## [0.1.0] - d\n\n- first\n\n[0.1.0]: https://example.com\n"
        self.assertEqual(changelog_section(log, "0.1.0"), "- first")

    def test_missing_and_crlf(self):
        self.assertIsNone(changelog_section(LOG, "9.9.9"))
        self.assertEqual(changelog_section(LOG.replace("\n", "\r\n"), "1.2.3"), "### Fixed\n\n- one thing")

    def test_a_version_is_not_a_prefix_of_another(self):
        self.assertIsNone(changelog_section("## [1.2.30] - d\n\n- x\n", "1.2.3"))

    def test_good_tag(self):
        notes, why = check("v1.2.3", CMAKE, LOG)
        self.assertIsNone(why)
        self.assertIn("one thing", notes)

    def test_tag_without_v(self):
        self.assertIsNone(check("1.2.3", CMAKE, LOG)[1])

    def test_refusals(self):
        self.assertIn("CMakeLists.txt says 1.2.3", check("v1.2.4", CMAKE, LOG)[1])
        self.assertIn("no '## [1.2.3]'", check("v1.2.3", CMAKE, "## [Unreleased]\n- x\n")[1])
        self.assertIn("empty", check("v1.2.3", CMAKE, "## [1.2.3] - d\n\n## [1.2.0] - d\n- y\n")[1])
        self.assertIn("not vX.Y.Z", check("v1.2.3-rc1", CMAKE, LOG)[1])
        self.assertIn("could not find", check("v1.2.3", "project(x)", LOG)[1])


if __name__ == "__main__":
    unittest.main()
