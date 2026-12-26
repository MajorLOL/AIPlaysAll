#!/usr/bin/env python3
"""Checks the files of repairs for the screens of the games (docs/RECOGNITION.md).

    check_recognition.py [--since <git ref>] [--published <names.txt>] [file.json ...]
    check_recognition.py --cases Mobile/tests/fixtures/recognition_cases.json

Without files: every file in SerialPrograms/Source/AIPlaysAll/Resources/recognition.
The program leaves out a repair that is not right and plays on; here every one has
to be right before it is published. The rules are those of read_book() in
AIPlaysAll_Recognition.cpp; what may never be touched is read from
AIPlaysAll_PhoneRules.cpp, AIPlaysAll_PokemonGoRepairs.cpp and
AIPlaysAll_PokemonGoNav.cpp. The program and this script are held to the same cases:
--cases here, --mobile-test there.

--since: a file that changed since then has to have a higher number.
--published: the names of the files on the release, one a line (publish_recognition.sh
names): a changed file has to have a higher number than those too.

Exit code 0: everything is right.
"""

import argparse
import datetime
import json
import math
import os
import re
import subprocess
import sys
import unicodedata

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE = os.path.join(ROOT, "SerialPrograms", "Source", "AIPlaysAll")
FOLDER = os.path.join(SOURCE, "Resources", "recognition")

FORMAT = 1
MOST_BYTES = 512 * 1024
MOST_REPAIRS = 200
MOST_CONDITIONS = 16
APART = 0.02  # two colours nearer to each other than this are one place
COMMON = {"id", "kind", "why", "until"}

GAMES = {
    "pokemon-go": {
        "screens": {
            "areneScreen", "eggScreen", "encounterScreen", "mapScreen", "menusScreen",
            "pokestopScreen", "rewardScreen", "rocketScreen", "summaryScreen", "unknown",
        },
        "moments": {"start", "menus"},
        "play_screens": {"mapScreen", "encounterScreen", "pokestopScreen"},
        "buttons": {"green", "orange", "x"},
        "numbers": {
            "sight.pokemon": (0.05, 0.95),
            "sight.weak": (0.05, 0.95),
            "sight.tile": (0.05, 0.95),
            "sight.vote": (0.05, 0.95),
            "class.sure": (0.2, 0.95),
        },
        #  The rules of the phone that count for its repairs (the battles are the person's own choice).
        "rules": {"no_purchase", "no_account", "no_transfer", "no_upgrade", "no_trade", "no_discard"},
    },
}


class Wrong(Exception):
    pass


# ---- the words

def plain(word):
    return "".join(c.upper() for c in unicodedata.normalize("NFD", word) if c.isalnum())


def phrase_of(text):
    return [p for p in (plain(word) for word in text.split()) if p]


def mistakes(a, b):
    """How many letters differ, one is missing or one is too many (Levenshtein)."""
    row = list(range(len(b) + 1))
    for i, letter in enumerate(a, 1):
        corner, row[0] = row[0], i
        for j, other in enumerate(b, 1):
            corner, row[j] = row[j], min(corner + (letter != other), row[j] + 1, row[j - 1] + 1)
    return row[-1]


def same_word(read, meant):
    """One letter may be read wrong in a word of 6 letters or more, two from 10 on."""
    most = 2 if len(meant) >= 10 else 1 if len(meant) >= 6 else 0
    return read == meant or (most > 0 and mistakes(read, meant) <= most)


def is_said(read, phrase):
    """Are these words somewhere in what was read, one after the other, or written as one word (POWERUP)?"""
    length = len(phrase)
    if not length:
        return False
    for i in range(len(read) - length + 1):
        if all(same_word(read[i + k], phrase[k]) for k in range(length)):
            return True
    return length > 1 and any(same_word(word, "".join(phrase)) for word in read)


def phone_words(text):
    """The words of AIPlaysAll_PhoneRules.cpp: small letters and digits, a space for the rest."""
    text = "".join(c for c in unicodedata.normalize("NFD", text) if not unicodedata.combining(c)).lower()
    return " " + " ".join(re.findall(r"[a-z0-9]+", text)) + " "


class PhoneRules:
    def __init__(self):
        with open(os.path.join(SOURCE, "AIPlaysAll_PhoneRules.cpp"), encoding="utf-8") as file:
            code = file.read()
        agree = re.search(r"AGREE\[\] = \{(.*?)nullptr", code, re.S)
        table = re.search(r"const Rule RULES\[\] = \{(.*?)\n\};", code, re.S)
        if not agree or not table:
            raise SystemExit("AIPlaysAll_PhoneRules.cpp is not what this script knows: AGREE or RULES is not found")
        texts = r'"((?:[^"\\]|\\.)*)"'
        self.costs = self.list_of("AIPlaysAll_PokemonGoRepairs.cpp", "COSTS")
        self.danger = self.list_of("AIPlaysAll_PokemonGoNav.cpp", "DANGER_WORDS")
        self.agree = re.findall(texts, agree.group(1))
        self.rules = {}
        for flag, why, rest in re.findall(
            r'\{&PhoneRules::(\w+),\s*' + texts + r',(.*?)\}\}(?=,\s*(?:\{&|$))', table.group(1), re.S
        ):
            lists = [re.findall(texts, part) for part in re.findall(r"\{([^{}]*)", rest + "}")]
            if len(lists) != 3 or not lists[0] or not lists[1]:
                raise SystemExit("AIPlaysAll_PhoneRules.cpp is not what this script knows: " + flag)
            self.rules[flag] = (why, lists[0], lists[1], lists[2] or self.agree)

    @staticmethod
    def list_of(name, words):
        with open(os.path.join(SOURCE, name), encoding="utf-8") as file:
            found = re.search(r"const char\* const " + words + r"\[\] = \{([^}]*)\};", file.read())
        out = re.findall(r'"([^"]+)"', found.group(1)) if found else []
        if not out:
            raise SystemExit(f"{name} is not what this script knows: {words} is not found")
        return out

    def kept_off(self, flags):
        """What a button of a repair may not say."""
        out = [phrase_of(words) for flag, rule in self.rules.items() if flag in flags for words in rule[1]]
        return out + [[word] for word in self.costs]

    def keeps(self, flags, read):
        """Why these words of the game may not be read as other ones; empty: they may."""
        why = self.refuses(flags, read, "")
        if why:
            return why
        words = phrase_of(read)
        for phrase in self.kept_off(flags):
            if is_said(phrase, words):
                return "it is a part of " + " ".join(phrase)
        if any(word.startswith(danger) for word in words for danger in self.danger):
            return "the program keeps off a button that says that"
        return ""

    def refuses(self, flags, button, screen):
        missing = flags - set(self.rules)
        if missing:
            raise SystemExit("AIPlaysAll_PhoneRules.cpp has no rule " + ", ".join(sorted(missing)))
        touched = phone_words(button if button.strip() else "OK")
        seen = phone_words(screen)
        for flag, (why, buttons, screens, agree) in self.rules.items():
            if flag not in flags:
                continue
            if any(word in touched for word in buttons):
                return why
            if any(word in seen for word in screens) and any(word in touched for word in agree):
                return why
        label = phrase_of(button)
        for phrase in self.kept_off(flags):
            if is_said(label, phrase):
                return "a button that says " + " ".join(phrase) + " is kept off"
        return ""


# ---- the values

def shown(name):
    """A name of the file as it goes into a message."""
    return re.sub(r"[^A-Za-z0-9_.-]", "?", str(name)[:40])


def only(o, known, what):
    for key in o:
        if key not in known:
            raise Wrong(f'the program does not know "{shown(key)}" of {what}')


def text_of(o, key, most=80):
    value = o.get(key)
    if not isinstance(value, str) or not 1 <= len(value.strip()) <= most:
        raise Wrong(f'"{key}" is not a text of 1 to {most} letters')
    value = value.strip()
    #  (the log of the program is shown as a text with markup)
    if any(c == "<" or unicodedata.category(c) in ("Cc", "Cf", "Zl", "Zp") for c in value):
        raise Wrong(f'"{key}" has a sign in it that does not belong in a text')
    return value


def number_of(value, low, high, what):
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value) or not low <= value <= high:
        raise Wrong(f"{what} is not a number from {low} to {high}")
    return value


def list_of(value, least, most, what):
    if not isinstance(value, list) or not least <= len(value) <= most:
        raise Wrong(f"{what} is not a list of {least}" + ("" if least == most else f" to {most}"))
    return value


def spot_of(value, what):
    return [number_of(v, 0, 1, what) for v in list_of(value, 2, 2, what)]


def area_of(value, what):
    x0, y0, x1, y1 = [number_of(v, 0, 1, what) for v in list_of(value, 4, 4, what)]
    if x0 >= x1 or y0 >= y1:
        raise Wrong(what + " has no size")


def phrases_of(o, key):
    if key not in o:
        return []
    out = []
    for item in list_of(o[key], 1, MOST_CONDITIONS, f'"{key}"'):
        if not isinstance(item, str) or len(item) > 80 or not phrase_of(item):
            raise Wrong(f'"{key}" has something in it that is not words')
        out.append(phrase_of(item))
    return out


def when_of(repair):
    """Of "if": its words, whether it has words at all, and at how many places its colours are."""
    o = repair.get("if")
    if not isinstance(o, dict):
        raise Wrong('"if" is not there')
    only(o, {"words", "not_words", "area", "pixels"}, '"if"')
    words = phrases_of(o, "words")
    not_words = phrases_of(o, "not_words")
    if "area" in o:
        area_of(o["area"], '"area"')
    places = []
    if "pixels" in o:
        for pixel in list_of(o["pixels"], 1, MOST_CONDITIONS, '"pixels"'):
            if not isinstance(pixel, dict):
                raise Wrong('"pixels" has something in it that is not a colour at a place')
            only(pixel, {"at", "color", "off"}, "a colour")
            x, y = spot_of(pixel.get("at"), '"at"')
            for value in list_of(pixel.get("color"), 3, 3, '"color"'):
                number_of(value, 0, 255, '"color"')
            if "off" in pixel:
                number_of(pixel["off"], 1, 50, '"off"')
            if all(abs(x - at[0]) >= APART or abs(y - at[1]) >= APART for at in places):
                places.append((x, y))
    if sum(len(word) for phrase in words for word in phrase) < 6 and len(places) < 2:
        raise Wrong('"if" says too little: 6 letters of words or 2 colours at two places at least')
    return words, bool(words or not_words), len(places)


# ---- a repair

def check_action(action, game, words, rules):
    if not isinstance(action, dict) or len(action) != 1:
        raise Wrong('"do" has something in it that is not one thing to do')
    only(action, {"tap_word", "tap_button", "tap", "back", "wait"}, '"do"')
    key, value = next(iter(action.items()))
    if key == "tap_word":
        word = " ".join(phrase_of(text_of(action, key)))
        if not word:
            raise Wrong('"tap_word" has no letters')
        why = rules.refuses(game["rules"], word, " ".join(" ".join(phrase) for phrase in words))
        if why:
            raise Wrong(f'a tap on "{word}" may not be made ({why})')
    elif key == "tap_button":
        if text_of(action, key) not in game["buttons"]:
            raise Wrong(f'the program does not know the button "{value}"')
    elif key == "tap":
        spot_of(value, '"tap"')
    elif value is not True:
        raise Wrong(f'"{key}" is not true')


def check_repair(repair, game, rules):
    if not isinstance(repair, dict):
        raise Wrong("it is not a JSON object")
    if not isinstance(repair.get("id"), str) or not re.fullmatch(r"[a-z0-9][a-z0-9-]{2,59}", repair["id"]):
        raise Wrong('its "id" is not a name of small letters, digits and -')
    text_of(repair, "why", 300)
    if "until" in repair and not (
        isinstance(repair["until"], str) and re.fullmatch(r"[0-9]\.[0-9]{1,2}\.[0-9]{1,2}(\.[0-9]{1,4})?", repair["until"])
    ):
        raise Wrong('"until" is not a build like 0.3.24 or 0.3.24.2')
    kind = text_of(repair, "kind")
    if kind == "card":
        only(repair, COMMON | {"if", "on", "do"}, "a card")
        words, _, places = when_of(repair)
        on = list_of(repair["on"], 1, MOST_CONDITIONS, '"on"') if "on" in repair else []
        for name in on:
            if not isinstance(name, str) or name not in game["screens"] | game["moments"]:
                raise Wrong(f'the program does not know the screen "{shown(name)}"')
        if game["play_screens"] & set(on) and places < 2:
            raise Wrong("a card over a screen where the game is played needs 2 colours at two places at least")
        for action in list_of(repair.get("do"), 1, 8, '"do"'):
            check_action(action, game, words, rules)
    elif kind == "words":
        only(repair, COMMON | {"read", "means", "with"}, "words")
        read = phrase_of(text_of(repair, "read"))
        means = text_of(repair, "means").upper().split()
        phrases_of(repair, "with")
        if sum(len(word) for word in read) < 4:
            raise Wrong('"read" says too little: 4 letters at least')
        if phrase_of(" ".join(means)) == read:
            raise Wrong('"read" and "means" are the same')
        why = rules.keeps(game["rules"], " ".join(read))
        if why:
            raise Wrong(f'"{" ".join(read)}" may not be given another name ({why})')
        why = rules.refuses(game["rules"], " ".join(means), "")
        if why:
            raise Wrong(f'"{" ".join(means)}" may not be another name of anything ({why})')
    elif kind == "screen":
        only(repair, COMMON | {"if", "is"}, "a screen")
        _, reads, places = when_of(repair)
        if text_of(repair, "is") not in game["screens"]:
            raise Wrong(f'the program does not know the screen "{repair["is"]}"')
        if reads:
            raise Wrong("a screen is known by its colours, not by words")
        if places < 2:
            raise Wrong("a screen needs 2 colours at two places at least")
    elif kind == "place":
        only(repair, COMMON | {"if", "from", "to"}, "a place")
        when_of(repair)
        area_of(repair.get("from"), '"from"')
        spot_of(repair.get("to"), '"to"')
    elif kind == "number":
        only(repair, COMMON | {"name", "value"}, "a number")
        name = text_of(repair, "name")
        if name not in game["numbers"]:
            raise Wrong(f'the program does not know the number "{name}"')
        number_of(repair.get("value"), *game["numbers"][name], '"value"')
    else:
        raise Wrong(f'the program does not know the kind "{kind}"')


# ---- a file

def check_file(data, rules):
    """What is wrong with the file (a list of lines)."""
    if not isinstance(data, dict):
        return ["it is not a JSON object"]
    only_known = {"format", "game", "number", "date", "repairs", "what"}
    wrong = [f'the program does not know "{shown(key)}"' for key in data if key not in only_known]
    if data.get("format") != FORMAT or isinstance(data.get("format"), bool):
        wrong.append(f"its format is not {FORMAT}")
    game = GAMES.get(data.get("game")) if isinstance(data.get("game"), str) else None
    if game is None:
        wrong.append("its game is not one of " + ", ".join(sorted(GAMES)))
    number = data.get("number")
    if isinstance(number, bool) or not isinstance(number, int) or not 1 <= number <= 999999:
        wrong.append("its number is not one from 1 to 999999")
    try:
        if not isinstance(data.get("date"), str) or not re.fullmatch(r"\d{4}-\d\d-\d\d", data["date"]):
            raise ValueError
        datetime.date.fromisoformat(data["date"])
    except ValueError:
        wrong.append("its date is not a day like 2026-12-26")
    repairs = data.get("repairs")
    if not isinstance(repairs, list) or len(repairs) > MOST_REPAIRS:
        wrong.append(f"it has no list of at most {MOST_REPAIRS} repairs")
    if wrong:
        return wrong
    ids = set()
    for index, repair in enumerate(repairs, 1):
        name = repair.get("id") if isinstance(repair, dict) else None
        try:
            check_repair(repair, game, rules)
            if name in ids:
                raise Wrong('there are two with this "id"')
            ids.add(name)
        except Wrong as why:
            wrong.append(f"{shown(name) if name else f'repair {index}'}: {why}")
    return wrong


def no_twice(pairs):
    out = {}
    for key, value in pairs:
        if key in out:
            raise ValueError(f'"{key}" is there twice')
        out[key] = value
    return out


def no_constant(name):
    raise ValueError(name + " is not JSON")


def load(raw):
    if len(raw) > MOST_BYTES:
        raise ValueError(f"it is bigger than {MOST_BYTES // 1024} KB")
    return json.loads(raw.decode("utf-8"), object_pairs_hook=no_twice, parse_constant=no_constant)


def before(ref, path):
    """The file as it was at `ref`; None: it was not there."""
    name = os.path.relpath(os.path.abspath(path), ROOT).replace(os.sep, "/")
    subprocess.run(["git", "-C", ROOT, "rev-parse", "--verify", "--quiet", ref + "^{commit}"], check=True, stdout=subprocess.DEVNULL)
    there = subprocess.run(["git", "-C", ROOT, "show", f"{ref}:{name}"], capture_output=True)
    return there.stdout if there.returncode == 0 else None


def check_cases(path, rules):
    with open(path, "rb") as file:
        cases = load(file.read())
    failures = 0
    count = 0
    for case in cases["repairs"]:
        count += 1
        wrong = check_file(
            {"format": 1, "game": "pokemon-go", "number": 1, "date": "2026-12-26", "repairs": [case["repair"]]}, rules
        )
        if (not wrong) != case["ok"]:
            failures += 1
            print(f'::error::{case["name"]}: ' + ("is not right: " + "; ".join(wrong) if wrong else "should not be right"))
    for case in cases["files"]:
        count += 1
        wrong = check_file(case["file"], rules)
        if (not wrong) != case["ok"]:
            failures += 1
            print(f'::error::{case["name"]}: ' + ("is not right: " + "; ".join(wrong) if wrong else "should not be right"))
    print(f"{count - failures} of {count} cases are right.")
    return failures


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("files", nargs="*")
    parser.add_argument("--cases", help="hold this script to the cases of the program")
    parser.add_argument("--since", help="a file that changed since this commit has to have a higher number")
    parser.add_argument("--published", help="a file with the names of the files on the release, one a line")
    arguments = parser.parse_args()

    rules = PhoneRules()
    if arguments.cases:
        return 1 if check_cases(arguments.cases, rules) else 0

    published = {}
    if arguments.published:
        with open(arguments.published, encoding="utf-8") as file:
            for match in re.finditer(r"^([a-z0-9-]+)-([0-9]+)\.json$", file.read(), re.M):
                published[match[1]] = max(published.get(match[1], 0), int(match[2]))
    files = arguments.files or sorted(
        os.path.join(FOLDER, name) for name in os.listdir(FOLDER) if name.endswith(".json")
    )
    failed = False
    for path in files:
        name = os.path.basename(path)
        try:
            with open(path, "rb") as file:
                raw = file.read()
            data = load(raw)
            wrong = check_file(data, rules)
        except (OSError, ValueError, RecursionError) as why:
            data, wrong = None, [f"it cannot be read: {why}"]
        if not wrong and not arguments.files and name != data["game"] + ".json":
            wrong.append(f'its name is not {data["game"]}.json')
        if not wrong and arguments.since:
            old = before(arguments.since, path)
            if old is None or old != raw:
                try:
                    least = int(load(old)["number"]) if old is not None else 0
                except (ValueError, KeyError, TypeError):
                    least = 0
                least = max(least, published.get(data["game"], 0))
                if data["number"] <= least:
                    wrong.append(
                        f'it changed, but its number is still {data["number"]}: programs that have number {least} '
                        f"would not fetch it. Make it {least + 1}, and give it the date of today."
                    )
        for line in wrong:
            failed = True
            print(f"::error file={os.path.relpath(path, ROOT)}::{name}: {line}")
        if not wrong:
            print(f'{name}: number {data["number"]} of {data["date"]}, {len(data["repairs"])} repairs: right.')
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
