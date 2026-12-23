#!/usr/bin/env python3
"""Checks a release tag and prints its release notes.

    python3 .github/release/release_notes.py v1.2.3            # checks, prints the notes
    python3 .github/release/release_notes.py v1.2.3 --check    # checks only

A tag is releasable when
  * its version (the tag without the leading "v") is the one CMakeLists.txt sets in
    project(litepaint VERSION x.y.z), because that is the version the program reports; and
  * CHANGELOG.md has a "## [x.y.z]" section with something in it.

The release workflow runs this first, so a mistake costs seconds and not a build on both platforms.
The notes are the body of that changelog section. Exit status: 0 fine, 1 not releasable (the reason is
on stderr), 2 bad use.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def cmake_version(text):
    m = re.search(r"project\(\s*litepaint\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)", text)
    return m.group(1) if m else None


def changelog_section(text, version):
    """The body of the "## [version]" section, or None when there is none."""
    lines = text.replace("\r\n", "\n").split("\n")
    start = None
    for i, line in enumerate(lines):
        if re.match(r"^##\s+\[" + re.escape(version) + r"\](\s|$)", line):
            start = i + 1
            break
    if start is None:
        return None
    body = []
    for line in lines[start:]:
        # The next section, or the link references that close the file ("[1.0.0]: https://...").
        if re.match(r"^##\s", line) or re.match(r"^\[[^\]]+\]:\s*\S", line):
            break
        body.append(line)
    return "\n".join(body).strip()


def check(tag, cmake_text, changelog_text):
    """(notes, None) when releasable, else (None, why)."""
    version = tag[1:] if tag.startswith("v") else tag
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        return None, f"the tag '{tag}' is not vX.Y.Z (a pre-release suffix is not supported by the installer's version)"
    built = cmake_version(cmake_text)
    if built is None:
        return None, "could not find project(litepaint VERSION x.y.z) in CMakeLists.txt"
    if built != version:
        return None, (f"the tag is {version} but CMakeLists.txt says {built}: the program would report {built}. "
                      f"Set project(litepaint VERSION {version}) and tag again")
    notes = changelog_section(changelog_text, version)
    if notes is None:
        return None, f"CHANGELOG.md has no '## [{version}]' section: move what is under Unreleased into one"
    if not notes:
        return None, f"the '## [{version}]' section of CHANGELOG.md is empty"
    return notes, None


def main(argv):
    args = [a for a in argv[1:] if a != "--check"]
    if len(args) != 1:
        print(__doc__, file=sys.stderr)
        return 2
    notes, why = check(args[0], (ROOT / "CMakeLists.txt").read_text(encoding="utf-8"),
                       (ROOT / "CHANGELOG.md").read_text(encoding="utf-8"))
    if why:
        print(f"release_notes: {why}", file=sys.stderr)
        return 1
    if "--check" not in argv:
        print(notes)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
