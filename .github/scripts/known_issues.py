#!/usr/bin/env python3
"""The section "Known issues" of a pre-release: what is known to be broken in
this build, from docs/KNOWN-ISSUES.md at the commit of the build.

    known_issues.py <owner/repo> <commit> [<file>]

It prints the heading "## Known issues" and the points under the heading
"Known issues" of the file, or nothing when there are none. The workflow
"aiplaysall-windows.yml" puts it right after "What's new" (release_notes.py).
The program reads only the points under "What's new" and stops at the next
heading, so this section shows on the release page and not in the program's
list of changes.

The file is read with "git show <commit>:docs/KNOWN-ISSUES.md", so this works
in a sparse checkout. With <file>, that file is read instead (for a test).
A missing file is no error: nothing is printed. Links relative to docs/
become links to the file at that commit, so that they work on the release page.
"""

import re
import subprocess
import sys

PATH = "docs/KNOWN-ISSUES.md"
MAX_POINTS = 30
MAX_LENGTH = 400

POINT = re.compile(r"^\s*[-*+]\s+(.*\S)\s*$")
HEADING = re.compile(r"^#{1,6}\s*(.*?)\s*$")
LINK = re.compile(r"\]\((?!https?:|mailto:|#)([^)\s]+)\)")


def absolute_links(text, repo, commit):
    """](FRLG-AUTOSTORY.md) -> ](https://github.com/<repo>/blob/<commit>/docs/FRLG-AUTOSTORY.md)"""
    def to_url(match):
        parts = ["docs"]
        for part in match.group(1).split("/"):
            if part == "..":
                if parts:
                    parts.pop()
            elif part not in ("", "."):
                parts.append(part)
        return "](https://github.com/%s/blob/%s/%s)" % (repo, commit, "/".join(parts))
    return LINK.sub(to_url, text)


def points(text):
    found = []
    inside = False
    for raw in text.replace("\r", "").split("\n"):
        heading = HEADING.match(raw)
        if heading:
            inside = heading.group(1).strip().lower().rstrip(":") == "known issues"
            continue
        if not inside:
            continue
        point = POINT.match(raw)
        if point:
            found.append(point.group(1)[:MAX_LENGTH])
        elif found and raw.startswith(("  ", "\t")) and raw.strip():
            found[-1] = (found[-1] + " " + raw.strip())[:MAX_LENGTH]
    return found[:MAX_POINTS]


def section(text, repo, commit):
    lines = [absolute_links(line, repo, commit) for line in points(text)]
    if not lines:
        return ""
    return "## Known issues\n\n" + "\n".join("* " + line for line in lines) + "\n"


def main(argv):
    if len(argv) not in (3, 4):
        print(__doc__, file=sys.stderr)
        return 2
    repo, commit = argv[1], argv[2]
    if len(argv) == 4:
        with open(argv[3], encoding="utf-8") as f:
            text = f.read()
    else:
        try:
            text = subprocess.run(
                ["git", "show", "%s:%s" % (commit, PATH)],
                check=True, capture_output=True, text=True, encoding="utf-8",
            ).stdout
        except subprocess.CalledProcessError:
            return 0
    sys.stdout.write(section(text, repo, commit))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
