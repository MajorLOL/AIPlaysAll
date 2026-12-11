#!/usr/bin/env python3
"""The section "What's new" of a pre-release: what changed since the last
published build, short and in English, for the testers.

    release_notes.py <owner/repo> <previous tag or ""> <commit>

It prints the section (the heading "## What's new" and its points) and
nothing else. The workflow "aiplaysall-windows.yml" puts it at the top of
the release; the program shows the points before it installs a build and
after it was updated (Source/AIPlaysAll/AIPlaysAll_Update.cpp reads them).

Where the points come from:
  - Every commit between the previous tag and this commit, with its pull
    request when it has one (a commit pushed to main without a pull request
    counts as well: GitHub's own generated notes leave those out).
  - From a pull request: the points of its section "## For testers" when
    it has one, each starting with "Fixed:", "New:", "Changed:" or
    "Thanks:" (a tester's run on real hardware, docs/HARDWARE-STATUS.md); else
    its title as it is (a title says what changed, but not reliably
    whether it was a fix: no guess is made).
  - A name that is new on the list of the testers (docs/TESTERS.md, which
    the program shows in About) since the previous tag gets a point
    "Thanks: <name>, for testing <what>", unless a point of a pull request
    already thanks that name.
  - In the order fixes, new, changed, thanks, then the plain titles.

The points stay one flat list of "* Kind: text (#N)": builds that are
already installed read only the points under "## What's new" and stop at
the next heading, so no sub-headings.

Needs "gh" (GH_TOKEN in the workflow). Exits with 1 when GitHub cannot be
read; the workflow then falls back to GitHub's generated notes.
"""

import base64
import json
import re
import subprocess
import sys

KINDS = ("Fixed", "New", "Changed", "Thanks", "")
MAX_POINTS = 40      # The program shows at most 40 points of a build.
MAX_LENGTH = 300     # And at most 300 characters of a point.

POINT = re.compile(r"^\s*[-*+]\s+(.*\S)\s*$")
HEADING = re.compile(r"^#{1,6}\s*(.*?)\s*$")
KIND = re.compile(r"^(fixed|fix|new|added|changed|change|thanks|thank you|tested)\s*:\s*(.+)$", re.IGNORECASE)
PR_IN_TITLE = re.compile(r"\s*\(#(\d+)\)\s*$")
TESTER = re.compile(r"^\s*[-*]\s+\*\*(.+?)\*\*\s*(?::\s*(.*?))?\s*$")
TESTERS_FILE = "docs/TESTERS.md"


def gh(path):
    out = subprocess.run(
        ["gh", "api", path], check=True, capture_output=True, text=True
    ).stdout
    return json.loads(out)


def kind_of_word(word):
    word = word.lower()
    if word.startswith("fix"):
        return "Fixed"
    if word in ("new", "added"):
        return "New"
    if word.startswith("thank") or word == "tested":
        return "Thanks"
    return "Changed"


def clean(text):
    text = re.sub(r"\*\*|__|`", "", text)
    text = re.sub(r"\s+", " ", text).strip().rstrip(".")
    return text


def tester_points(body):
    """The points of the section "For testers" of a pull request's text."""
    points = []
    inside = False
    for raw in (body or "").replace("\r", "").split("\n"):
        heading = HEADING.match(raw)
        if heading:
            inside = heading.group(1).strip().lower().rstrip(":") in (
                "for testers",
                "release note",
                "release notes",
            )
            continue
        if not inside:
            continue
        point = POINT.match(raw)
        if not point:
            continue
        text = clean(point.group(1))
        match = KIND.match(text)
        if match:
            points.append((kind_of_word(match.group(1)), clean(match.group(2))))
        elif text and not text.startswith("<!--"):
            points.append(("", text))
    return points


def points_of_change(title, body):
    """The points of one change: its section "For testers", else its title."""
    points = tester_points(body)
    if points:
        return points
    title = clean(title)
    match = KIND.match(title)
    if match:
        return [(kind_of_word(match.group(1)), clean(match.group(2)))]
    return [("", title)]


def section(changes):
    """changes: (number or None, [(kind, text)]) in the order they came in.
    The section as text: fixes first, then what is new, what changed, and
    the points without a kind."""
    lines = []
    for kind in KINDS:
        for number, points in changes:
            for point_kind, text in points:
                if point_kind != kind or not text:
                    continue
                suffix = " (#%d)" % number if number else ""
                label = kind + ": " if kind else ""
                lines.append(
                    "* %s%s%s" % (label, text[: MAX_LENGTH - len(label) - 10], suffix)
                )
    lines = lines[:MAX_POINTS]
    if not lines:
        return ""
    return "## What's new\n\n" + "\n".join(lines) + "\n"


def testers(text):
    """The testers of a text of the form of docs/TESTERS.md: (name, what)
    for each line "- **name**: what" under "## The list", outside comments.
    The same rules as parse_testers() in AIPlaysAll_Testers.cpp."""
    result = []
    inside = False
    in_comment = False
    for line in (text or "").replace("\r", "").split("\n"):
        if in_comment:
            in_comment = "-->" not in line
            continue
        if line.strip().startswith("<!--"):
            in_comment = "-->" not in line
            continue
        heading = HEADING.match(line)
        if heading:
            inside = heading.group(1).strip().lower() == "the list"
            continue
        if not inside:
            continue
        match = TESTER.match(line)
        if match and match.group(1).strip():
            result.append((match.group(1).strip(), (match.group(2) or "").strip().rstrip(".")))
    return result


def testers_at(repo, ref):
    """The testers in docs/TESTERS.md at a tag or commit; [] when it is not there."""
    try:
        item = gh("repos/%s/contents/%s?ref=%s" % (repo, TESTERS_FILE, ref))
    except subprocess.CalledProcessError:
        return []
    try:
        return testers(base64.b64decode(item.get("content", "")).decode("utf-8"))
    except (ValueError, UnicodeDecodeError):
        return []


def new_tester_points(before, after, changes):
    """The points "Thanks:" for the names in "after" that are not in
    "before", leaving out a name that a point of "changes" already thanks."""
    known = {name.lower() for name, _ in before}
    thanked = " ".join(
        text.lower() for _, points in changes for kind, text in points if kind == "Thanks"
    )
    points = []
    for name, what in after:
        if name.lower() in known or name.lower() in thanked:
            continue
        known.add(name.lower())
        if what:
            points.append(("Thanks", "%s, for testing %s" % (name, what)))
        else:
            points.append(("Thanks", "%s, for testing" % name))
    return points


def changes_since(repo, previous, commit):
    if previous:
        commits = gh("repos/%s/compare/%s...%s" % (repo, previous, commit)).get(
            "commits", []
        )
    else:
        commits = [gh("repos/%s/commits/%s" % (repo, commit))]
    changes = []
    seen = set()
    for item in commits:
        sha = item["sha"]
        message = item["commit"]["message"]
        subject = message.split("\n", 1)[0]
        if len(item.get("parents", [])) > 1:
            continue  # A merge commit: what it brings is listed on its own.
        pulls = []
        try:
            pulls = [
                p
                for p in gh("repos/%s/commits/%s/pulls" % (repo, sha))
                if p.get("merged_at")
            ]
        except subprocess.CalledProcessError:
            pass
        if not pulls:
            match = PR_IN_TITLE.search(subject)
            if match:
                try:
                    pulls = [gh("repos/%s/pulls/%s" % (repo, match.group(1)))]
                except subprocess.CalledProcessError:
                    pulls = []
        if pulls:
            pull = pulls[0]
            number = pull["number"]
            if number in seen:
                continue
            seen.add(number)
            changes.append((number, points_of_change(pull["title"], pull.get("body"))))
        else:
            changes.append((None, points_of_change(PR_IN_TITLE.sub("", subject), "")))
    if previous:
        thanks = new_tester_points(
            testers_at(repo, previous), testers_at(repo, commit), changes
        )
        if thanks:
            changes.append((None, thanks))
    return changes


def main(argv):
    if len(argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    repo, previous, commit = argv[1], argv[2], argv[3]
    try:
        changes = changes_since(repo, previous, commit)
    except (subprocess.CalledProcessError, KeyError, ValueError) as error:
        print("release_notes.py: GitHub could not be read: %s" % error, file=sys.stderr)
        return 1
    sys.stdout.write(section(changes))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
