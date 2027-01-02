#!/usr/bin/env python3
"""Finds the English texts of the interface that a language does not translate.

The program translates a text when its English is a key of the language
(SerialPrograms/Source/AIPlaysAll/Resources/lang/<code>.json plus every
lang/<code>/*.json). A text without a key stays English, without a sound:
--language-test in the program checks that the languages agree with each
other, but not that a new text of the code is in them at all. This script
does that, without a build, by reading the C++ source.

What it looks for:

1. tr_ui("...") anywhere in SerialPrograms/Source, and the small wrappers that
   only call tr_ui (QString T(const char* english){ return tr_ui(english); }),
   in the file that defines them. And tr_later("..."): a text in a table that
   is translated where it is shown (AIPlaysAll_ErrorHelp.cpp).
2. In AIPlaysAll's own code: a text given whole to QLabel, QPushButton,
   QCheckBox, QRadioButton, QGroupBox, QAction, setText, setToolTip,
   setWindowTitle, setPlaceholderText, setTitle, addMenu, addAction, addTab,
   insertTab and setTabText (the filter of the program translates those).
3. The texts of the options of a program (OPTION_NAME("<b>Label:</b>...", ...)
   in a list of members), in every file of which the language already
   translates at least one such text: the programs that are translated must
   stay translated whole. Test, developer and ML programs are left out.

Japanese and Chinese came later than the other four: what they do not have
yet is reported (a warning on GitHub), but does not fail --strict. See LAGGING.

Texts that stay English on purpose (names, test texts, what OCR reads) are
in lang/english-only.txt, one per line, written as in a C++ string ("\\n" for a
line break).

    python3 .github/scripts/check_translations.py            report, exit 0
    python3 .github/scripts/check_translations.py --strict   exit 1 if any text is missing in a
                                                             language that is not in LAGGING
    python3 .github/scripts/check_translations.py --json missing.json
        also writes {"<code>": {"English": "", ...}} to fill in

Only the standard library; Python 3.8 or newer.
"""

import argparse
import json
import os
import re
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SOURCE = os.path.join(REPO, "SerialPrograms", "Source")
OWN = os.path.join(SOURCE, "AIPlaysAll")
LANG = os.path.join(OWN, "Resources", "lang")
ENGLISH_ONLY = os.path.join(LANG, "english-only.txt")
LANGUAGES = ["nl", "de", "fr", "es", "ja", "zh"]
#  What is missing here is a warning only (AIPlaysAll_Language.cpp, may_lag_behind()).
LAGGING = {"ja", "zh"}

#  Folders whose programs nobody but a developer sees.
SKIPPED_PARTS = ("/TestPrograms/", "/DevPrograms/", "/InferenceTraining/", "/ML/", "/Tests/")


#  ---------------------------------------------------------------------
#  C++ string literals
#  ---------------------------------------------------------------------

LITERAL = re.compile(r'(?:u8|L|u|U)?"((?:[^"\\\n]|\\.)*)"')
SPACE = re.compile(r"\s*")
SIMPLE_ESCAPES = {"n": "\n", "t": "\t", '"': '"', "\\": "\\", "'": "'", "r": "\r", "0": "\0", "a": "\a"}


def unescape(body):
    """The text of a C++ string literal. \\x.. and octal escapes are bytes of
    UTF-8, as the compiler sees them."""
    out = bytearray()
    i = 0
    while i < len(body):
        c = body[i]
        if c != "\\" or i + 1 >= len(body):
            out += c.encode("utf-8")
            i += 1
            continue
        n = body[i + 1]
        if n == "x":
            j = i + 2
            while j < len(body) and body[j] in "0123456789abcdefABCDEF":
                j += 1
            out.append(int(body[i + 2:j], 16) & 0xFF)
            i = j
        elif n in "01234567" and i + 2 < len(body) and body[i + 2] in "01234567":
            j = i + 1
            while j < len(body) and j < i + 4 and body[j] in "01234567":
                j += 1
            out.append(int(body[i + 1:j], 8) & 0xFF)
            i = j
        elif n == "u":
            out += chr(int(body[i + 2:i + 6], 16)).encode("utf-8")
            i += 6
        elif n == "U":
            out += chr(int(body[i + 2:i + 10], 16)).encode("utf-8")
            i += 10
        else:
            out += SIMPLE_ESCAPES.get(n, n).encode("utf-8")
            i += 2
    return out.decode("utf-8", errors="replace")


def literals_at(text, pos):
    """One or more string literals next to each other from pos on (C++ joins
    them), as (text, end), or None."""
    parts = []
    while True:
        p = SPACE.match(text, pos).end()
        #  A comment between two parts.
        while text.startswith("//", p):
            p = text.find("\n", p)
            p = len(text) if p < 0 else SPACE.match(text, p).end()
        m = LITERAL.match(text, p)
        if not m:
            break
        parts.append(unescape(m.group(1)))
        pos = m.end()
    if not parts:
        return None
    return "".join(parts), pos


def whole_argument(text, end):
    """True when the literal ends the argument: a ',', ')' or '}' follows."""
    m = re.compile(r"\s*([,)}])").match(text, end)
    return m is not None


def skip_argument(text, pos):
    """The position after the first argument of a call (after its comma)."""
    depth = 0
    while pos < len(text):
        c = text[pos]
        if c == '"':
            m = LITERAL.match(text, pos)
            pos = m.end() if m else pos + 1
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            if depth == 0:
                return pos
            depth -= 1
        elif c == "," and depth == 0:
            return pos + 1
        pos += 1
    return pos


def strip_comments(text):
    """The source with its comments as spaces (line numbers stay)."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == '"':
            m = LITERAL.match(text, i)
            if m:
                out.append(m.group(0))
                i = m.end()
                continue
        if c == "'" and i + 2 < n:
            m = re.compile(r"'(?:[^'\\\n]|\\.)+'").match(text, i)
            if m:
                out.append(m.group(0))
                i = m.end()
                continue
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
            continue
        if text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
            continue
        out.append(c)
        i += 1
    return "".join(out)


#  ---------------------------------------------------------------------
#  The texts of the code
#  ---------------------------------------------------------------------

TR_WRAPPER = re.compile(
    r"QString\s+(\w+)\s*\(\s*const\s+(?:char\s*\*|QString\s*&)\s*(\w+)\s*\)\s*\{\s*return\s+tr_ui\s*\(\s*\2\s*\)"
)
WIDGET_CALL = re.compile(
    r"\b(?:new\s+)?(?:QLabel|QPushButton|QCheckBox|QRadioButton|QGroupBox|QAction)\s*[({]"
    r"|(?:->|\.)(?:setText|setToolTip|setWindowTitle|setPlaceholderText|setTitle|addMenu|addAction)\s*\("
    r"|(?P<second>(?:->|\.)(?:addTab|insertTab|setTabText)\s*\()"
)
OPTION_MEMBER = re.compile(r"(?:[,:]\s*|^\s*)([A-Z][A-Z0-9_]{2,})\s*[({]", re.M)


class Found:
    def __init__(self):
        self.texts = {}             # text -> first place ("file:line")
        self.option_files = {}      # file -> [(text, place)]

    def add(self, text, place):
        self.texts.setdefault(text, place)


def has_letters(text):
    return re.search(r"[A-Za-z]{2}", text) is not None


def source_files():
    for folder, dirs, files in os.walk(SOURCE):
        dirs[:] = sorted(d for d in dirs if d != "Resources")
        for name in sorted(files):
            if name.endswith((".cpp", ".h")):
                yield os.path.join(folder, name)


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


def scan():
    found = Found()
    for path in source_files():
        with open(path, encoding="utf-8", errors="replace") as f:
            text = strip_comments(f.read())
        rel = os.path.relpath(path, SOURCE).replace(os.sep, "/")
        skipped = any(part in "/" + rel for part in SKIPPED_PARTS)

        #  1. tr_ui and its wrappers.
        names = ["tr_ui", "tr_later"] + [m.group(1) for m in TR_WRAPPER.finditer(text)]
        calls = re.compile(r"(?<![\w.>:])(?:" + "|".join(re.escape(n) for n in names) + r")\s*\(")
        if "tr_ui" in text:
            for m in calls.finditer(text):
                r = literals_at(text, m.end())
                if r and whole_argument(text, r[1]) and has_letters(r[0]):
                    found.add(r[0], "%s:%d" % (rel, line_of(text, m.start())))

        #  2. Widgets of AIPlaysAll's own code.
        if rel.startswith("AIPlaysAll/") and not skipped:
            for m in WIDGET_CALL.finditer(text):
                pos = skip_argument(text, m.end()) if m.group("second") else m.end()
                r = literals_at(text, pos)
                if r and whole_argument(text, r[1]) and has_letters(r[0]):
                    found.add(r[0], "%s:%d" % (rel, line_of(text, m.start())))

        #  3. The options of a program.
        if not skipped:
            for m in OPTION_MEMBER.finditer(text):
                r = literals_at(text, m.end())
                if r and whole_argument(text, r[1]) and has_letters(r[0]):
                    found.option_files.setdefault(rel, []).append(
                        (r[0], "%s:%d" % (rel, line_of(text, m.start())))
                    )
    return found


#  ---------------------------------------------------------------------
#  The languages
#  ---------------------------------------------------------------------

def read_language(code):
    words = {}
    files = [os.path.join(LANG, code + ".json")]
    part_folder = os.path.join(LANG, code)
    if os.path.isdir(part_folder):
        files += [os.path.join(part_folder, n) for n in sorted(os.listdir(part_folder)) if n.endswith(".json")]
    for path in files:
        with open(path, encoding="utf-8") as f:
            for key, value in json.load(f).items():
                if not key.startswith("@") and isinstance(value, str) and value:
                    words[key] = value
    return words


def read_english_only():
    texts = set()
    if not os.path.exists(ENGLISH_ONLY):
        return texts
    with open(ENGLISH_ONLY, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if not line or line.startswith("#"):
                continue
            texts.add(unescape(line))
    return texts


def translated(words, text):
    #  The program also looks up the text without the spaces around it.
    return text in words or text.strip() in words


def missing_texts(found, words, english_only):
    """{text: place} of what this language does not translate."""
    wanted = dict(found.texts)
    for rel, options in found.option_files.items():
        if any(translated(words, t) for t, _ in options):
            for t, place in options:
                wanted.setdefault(t, place)
    return {
        t: place for t, place in wanted.items()
        if not translated(words, t) and t not in english_only and t.strip() not in english_only
    }


def cpp_escape(text):
    return text.replace("\\", "\\\\").replace("\n", "\\n").replace("\t", "\\t").replace('"', '\\"')


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--strict", action="store_true", help="exit 1 when a text is missing")
    parser.add_argument("--json", metavar="FILE", help="write the missing texts per language to FILE")
    parser.add_argument("--limit", type=int, default=60, help="texts to list per language (default 60)")
    args = parser.parse_args()

    found = scan()
    english_only = read_english_only()
    options = sum(len(v) for v in found.option_files.values())
    print("Texts in the code: %d (tr_ui and widgets), %d option texts in %d files."
          % (len(found.texts), options, len(found.option_files)))

    total = 0
    everything = {}
    for code in LANGUAGES:
        words = read_language(code)
        missing = missing_texts(found, words, english_only)
        everything[code] = missing
        if code not in LAGGING:
            total += len(missing)
        print("\n%s: %d texts, %d missing%s"
              % (code, len(words), len(missing), " (a warning only)" if missing and code in LAGGING else ""))
        for t in sorted(missing, key=lambda k: (missing[k], k))[:args.limit]:
            print('  %s  "%s"' % (missing[t], cpp_escape(t)[:110]))
        if len(missing) > args.limit:
            print("  ... and %d more" % (len(missing) - args.limit))

    #  On GitHub: a note on the line of the code, once per text.
    if os.environ.get("GITHUB_ACTIONS") == "true":
        per_text = {}
        for code, missing in everything.items():
            for t, place in missing.items():
                per_text.setdefault((place, t), []).append(code)
        for (place, t), codes in sorted(per_text.items())[:50]:
            path, line = place.rsplit(":", 1)
            print("::%s file=SerialPrograms/Source/%s,line=%s,title=Not translated::No %s translation for \"%s\""
                  % ("error" if args.strict and not LAGGING.issuperset(codes) else "warning", path, line, "/".join(codes), cpp_escape(t)[:150]))

    if args.json:
        with open(args.json, "w", encoding="utf-8", newline="\n") as f:
            json.dump({c: {t: "" for t in sorted(m)} for c, m in everything.items()}, f, ensure_ascii=False, indent=1)
            f.write("\n")

    if total:
        print(
            "\nA text above stays English in that language. Put its translation in a small file of this change,\n"
            "lang/<code>/<subject>.json with the same name in every language (see CLAUDE.md, Translations),\n"
            "or, if it must stay English (a name, a test text, a word OCR reads), add it to lang/english-only.txt."
        )
        if args.strict:
            return 1
    else:
        print("\nEvery text of the code is in %s."
              % ", ".join(c for c in LANGUAGES if c not in LAGGING or not everything[c]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
