"""Readable guide to the AutoStory's chapters, made from story_spec.py.

python3 chapter_guide.py [--out ../../../../docs/FRLG-AUTOSTORY.md] [--check]

For each segment (the "Start at segment" option of the program): its name as
the option shows it, where the player stands when it starts (where the
segment before it saved), and what it does. The plan pictures of
guide/START-POSITIONS.md are shown where that page has the segment.

Needs only Python 3 (no decompilation): the places are the map names of the
spec, so "where it starts" is the map of the last save, not the tile. For
the exact tile, see guide/START-POSITIONS.md.

--check: write nothing, exit 1 if the guide in the repository is not what
this script makes (story_spec.py changed and the guide was not made again).
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import story_spec  # noqa: E402

REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
DEFAULT_OUT = os.path.join(REPO, "docs", "FRLG-AUTOSTORY.md")
POSITIONS = os.path.join(HERE, "guide", "START-POSITIONS.md")
#  Pictures someone adds by hand for a segment: docs/images/frlg-autostory/<SEGMENT>.png (or .jpg).
#  They must not show the game's own graphics (Nintendo's / Game Freak's).
PICTURES = os.path.join(REPO, "docs", "images", "frlg-autostory")

ALL = list(story_spec.STARTERS)
STARTER_NAME = {"BULBASAUR": "Bulbasaur", "SQUIRTLE": "Squirtle", "CHARMANDER": "Charmander"}

CHAPTER_NAMES = {
    0: "Pallet Town to the Pokédex",
    1: "Viridian Forest and Brock",
    2: "Mt. Moon, Bill and Misty",
    3: "S.S. Anne and Lt. Surge",
    4: "Rock Tunnel and Erika",
    5: "Rocket Hideout and Pokémon Tower",
    6: "Snorlax, Safari Zone and Koga",
    7: "Silph Co. and Sabrina",
    8: "Cinnabar Island and Blaine",
    9: "Giovanni and Victory Road",
    10: "Elite Four and Champion",
    11: "Master Ball, Zapdos and Articuno",
    12: "Sevii Islands 1-3 and Moltres",
    13: "The League again for prize money",
    14: "Pokédex: 60 species",
    15: "National Pokédex and EXP. SHARE",
    16: "The Ruby",
    17: "The Sapphire",
    18: "Suicune",
    19: "Mewtwo",
    20: "Pokédex collection",
}


# ---------------------------------------------------------------- names
def place(map_id):
    """MAP_VIRIDIAN_CITY_POKEMON_CENTER_1F -> Viridian City Pokémon Center."""
    if not map_id:
        return "?"
    name = map_id[4:] if map_id.startswith("MAP_") else map_id
    name = name.replace("HEAL_LOCATION_", "")
    words = []
    for w in name.split("_"):
        m = re.fullmatch(r"ROUTE(\d+)", w)
        if m:
            words.append("Route " + m.group(1))
        elif re.fullmatch(r"B?\d+F|\d+R", w):
            words.append(w)
        elif w in ("SS",):
            words.append("S.S.")
        elif w == "MT":
            words.append("Mt.")
        elif w == "POKEMON":
            words.append("Pokémon")
        else:
            words.append(w.capitalize())
    text = " ".join(words)
    text = text.replace("Pokémon Center 1F", "Pokémon Center").replace("Pokémon Center 2F", "Pokémon Center (upstairs)")
    text = text.replace("Players House", "Player's House").replace("Rivals House", "Rival's House")
    text = text.replace("Professor Oaks Lab", "Professor Oak's Lab").replace("Diglett S Cave", "Diglett's Cave")
    return text


def readable(label):
    """A step label for people: kept when it is already words."""
    if not label:
        return ""
    if "_" in label:
        return ""
    if " " in label or re.fullmatch(r"[A-Z][a-z]+", label):
        return label
    return ""


def words(label):
    """CamelCase -> words: "BadgeGuard1" -> "Badge guard 1"."""
    text = re.sub(r"(?<=[a-z])(?=[A-Z0-9])|(?<=[0-9])(?=[A-Z])", " ", label or "").replace("_", " ")
    return text[:1].upper() + text[1:].lower() if text else ""


def heal_location(name):
    return place(name.replace("HEAL_LOCATION_", "MAP_"))


def plural(variants):
    names = [STARTER_NAME.get(v, v.capitalize()) for v in variants]
    return " and ".join(names) if len(names) <= 2 else ", ".join(names[:-1]) + " and " + names[-1]


# ---------------------------------------------------------------- steps
#  Lines left out of the steps that are only done if needed (the POKeDEX
#  collection has many): the way there and back, not what is done.
QUIET_IF_NEEDED = ("Heal at", "Save the game", "Walk to", "Talk in", "Ferry", "Seagallop", "Fly to")
#  At most this many lines per segment.
MAX_LINES = 12
class Walker:
    """Goes through a segment's steps: what they do (lines) and the last map."""

    def __init__(self, map_id, base):
        self.map = map_id
        self.base = set(base)       # the starters the segment is played with
        self.events = []        # (text, variants or None)
        self.heal_before_save = False

    def add(self, text, variants):
        if not text:
            return
        key = (text, tuple(variants) if variants else None)
        if key in self.events and text != "Save the game":
            return
        if self.events and self.events[-1] == key:
            return
        self.events.append(key)

    def at(self, map_id):
        if map_id:
            self.map = map_id
            self.heal_before_save = False

    def steps(self, steps, variants=None, maybe=False):
        i = 0
        while i < len(steps):
            if "only" not in steps[i]:
                self.step(steps[i], variants, maybe)
                i += 1
                continue
            #  A run of only(...) blocks: when every starter gets the same
            #  lines from it, they are said once, without a starter.
            j = i
            while j < len(steps) and "only" in steps[j]:
                j += 1
            run = steps[i:j]
            i = j
            per = []
            for v in sorted(self.base if variants is None else set(variants), key=ALL.index):
                sub = Walker(self.map, [v])
                for blk in run:
                    if v in blk["only"]["variants"] and not any(st.get("stop") for st in blk["only"]["steps"]):
                        sub.steps(blk["only"]["steps"], None, maybe)
                per.append(sub)
            if per and all(p.events == per[0].events for p in per):
                for text, _ in per[0].events:
                    self.add(text, variants)
                if per[0].map != self.map:
                    self.map = per[0].map
                    self.heal_before_save = per[0].heal_before_save
                continue
            for blk in run:
                self.step(blk, variants, maybe)

    def step(self, s, variants, maybe):
        label = s.get("label")
        pre = "If needed: " if maybe else ""

        def add(text):
            if maybe and text and text.startswith(QUIET_IF_NEEDED):
                return
            self.add(pre + text if text else text, variants)

        if "only" in s:
            v = s["only"]["variants"]
            if any(st.get("stop") for st in s["only"]["steps"]):
                return
            inner = [x for x in v if variants is None or x in variants]
            self.steps(s["only"]["steps"], inner if set(inner) != self.base else variants, maybe)
            return
        if "goto" in s:
            self.at(s["goto"]["map"])
            add("Walk to " + place(s["goto"]["map"]))
        elif "talk" in s:
            t = s["talk"]
            self.at(t["map"])
            if t.get("mode") == "battle":
                add("Battle: " + (readable(label) or words(label)))
            else:
                add(readable(label))
        elif "cutscene" in s:
            add(readable(label))
        elif "battle" in s:
            add("Battle: " + label if label else "Battle")
        elif "rival1" in s:
            add("Battle: the rival")
        elif "heal" in s:
            self.at(s["heal"])
            add("Heal at the " + place(s["heal"]))
            self.heal_before_save = True
        elif "save" in s:
            add("Save the game")
        elif "grind" in s:
            g = s["grind"]
            self.at(g["pc"])
            who = "a team member" if g.get("slot") is not None else "the lead"
            level = g.get("level")
            text = "Train on " + place(g["map"])
            if level and not g.get("raise"):
                text += " until " + who + " is level " + str(level)
            add(text)
            self.heal_before_save = True
        elif "catch" in s:
            c = s["catch"]
            self.at(c["map"])
            species = c["species"] if isinstance(c["species"], list) else [c["species"]]
            add("Catch " + " or ".join(x.capitalize() for x in species) + " in " + place(c["map"]))
        elif "teach" in s:
            add("Teach " + s["teach"]["move"].replace("_", " ").title())
        elif "buy" in s:
            add(readable(label) or "Buy at the " + "Poké Mart")
        elif "fly" in s:
            add("Fly to " + heal_location(s["fly"]))
            self.at(s["fly"].replace("HEAL_LOCATION_", "MAP_"))
        elif "dex" in s:
            self.at(s["dex"]["map"])
            add("Catch new species in " + place(s["dex"]["map"]) + " (Pokédex)")
        elif "elevator" in s:
            self.at(s["elevator"]["dest"][0])
            add("Elevator to " + place(s["elevator"]["dest"][0]))
        elif "boulder" in s:
            add("Push a boulder onto its switch")
        elif "probe" in s or "switch_puzzle" in s:
            add("Puzzle: " + (readable(label) or words(label or "switches").lower()))
        elif "hall_of_fame" in s:
            add("Oak, Hall of Fame, credits")
        elif "legendary" in s or "roam" in s:
            add(readable(label) or "Catch the legendary Pokémon")
            if "roam" in s:
                self.at(s["roam"]["map"])
        elif "rematch" in s:
            add("Rematch: " + (readable(label) or label or "trainer"))
        elif "seagallop" in s:
            add("Seagallop ferry")
        elif "pos" in s:
            self.at(s["pos"]["map"])
        elif "joined" in s:
            self.steps(s["joined"]["steps"], variants, maybe)
        elif "collect_segment" in s:
            self.steps(s["collect_segment"]["steps"], variants, maybe)
        elif "unless_fly" in s:
            self.steps(s["unless_fly"], variants, True)
        elif "if_left" in s:
            self.steps(s["if_left"]["steps"], variants, True)
        else:
            for key in ("unless_dex", "rod_wanted", "unless_owned", "unless_boxes", "unless_no_stones",
                        "unless_no_levels", "unless_stones_in_bag", "unless_collection"):
                if key in s:
                    self.steps(s[key]["steps"], variants, True)
                    return
            for v in s.values():
                if isinstance(v, dict) and isinstance(v.get("steps"), list):
                    self.steps(v["steps"], variants, True)
                    return
            text = readable(label)
            if text:
                add(text)


def segment_variants(seg):
    """The starters a segment is played with (fly_only(): Charmander only)."""
    tops = seg["steps"]
    if len(tops) == 2 and all("only" in t for t in tops) and any(
            any("stop" in st for st in t["only"]["steps"]) for t in tops):
        for t in tops:
            if not any("stop" in st for st in t["only"]["steps"]):
                return list(t["only"]["variants"])
    return list(ALL)


def merge_variants(events, base):
    """Lines that every starter has the same way lose their note."""
    out = []
    for text, variants in events:
        if variants and out and out[-1][0] == text and out[-1][1]:
            joined = sorted(set(out[-1][1]) | set(variants), key=ALL.index)
            out[-1] = (text, None if set(joined) == set(base) else tuple(joined))
            continue
        out.append((text, variants))
    return out


# ---------------------------------------------------------------- pictures
def start_positions():
    """START-POSITIONS.md (made from the decompilation by start_positions.py):
    for each segment, where step 1 starts (place, tile, facing, whether the
    game can be saved there) and its picture."""
    starts = {}
    if not os.path.exists(POSITIONS):
        return starts
    segment = None
    with open(POSITIONS, encoding="utf-8") as f:
        for line in f:
            m = re.match(r"## (C\d+_\S+)", line)
            if m:
                segment = m.group(1)
                continue
            if segment is None:
                continue
            m = re.match(r"\| \*\*1\*\* \| ([^|]+) \| \((\d+), (\d+)\) \| (\w+|-) \| ([^|]+) \|", line)
            if m:
                starts.setdefault(segment, {}).update({
                    "place": m.group(1).strip(), "x": int(m.group(2)), "y": int(m.group(3)),
                    "facing": m.group(4), "no_save": "No save here" in m.group(5),
                })
                continue
            m = re.match(r"!\[(\S+) step 1(?:, [\d, ]+)?\]\((\S+)\)", line.strip())
            if m and segment == m.group(1):
                starts.setdefault(segment, {})["picture"] = m.group(2)
    return starts


def tidy_place(text):
    """START-POSITIONS.md's place names ("Pewter City Pokemon Center 1F")."""
    text = text.replace("Pokemon", "Pokémon")
    text = re.sub(r"Pokémon Center 1F$", "Pokémon Center", text)
    for a, b in (("Players House", "Player's House"), ("Rivals House", "Rival's House"),
                 ("Professor Oaks Lab", "Professor Oak's Lab"), ("Mt Moon", "Mt. Moon"),
                 ("SSAnne", "S.S. Anne"), ("Ss Anne", "S.S. Anne")):
        text = text.replace(a, b)
    return text


def own_picture(seg_id):
    for ext in (".png", ".jpg"):
        if os.path.exists(os.path.join(PICTURES, seg_id + ext)):
            return "images/frlg-autostory/" + seg_id + ext
    return None


# ---------------------------------------------------------------- page
def anchor(seg_id):
    return seg_id.lower()


def build():
    segs = story_spec.SEGMENTS
    starts = start_positions()
    positions_rel = "../SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/"
    first = segs[0]["start"]
    start_place = place(first["map"])
    start_note = "the bedroom, where a new game starts"
    rows = []
    for seg in segs:
        variants = segment_variants(seg)
        w = Walker(None, variants)
        w.steps(seg["steps"])
        events = merge_variants(w.events, variants)
        rows.append({
            "seg": seg, "variants": variants, "events": events,
            "starts_at": start_place, "start_note": start_note,
        })
        if w.map:
            start_place = place(w.map)
            start_note = "in front of the nurse" if w.heal_before_save and "Pokémon Center" in start_place else ""

    L = []
    L.append("# FireRed/LeafGreen AutoStory: the chapters")
    L.append("")
    L.append("<!-- Made by SerialPrograms/Scripts/PokemonFRLG/AutoStory/chapter_guide.py from story_spec.py. "
             "Do not edit by hand: change the spec or the script and run it again. -->")
    L.append("")
    L.append("What the AutoStory program does in each part of the story, and where the player is when that part "
             "starts. Use it to find where to go on after a stop or an error.")
    L.append("")
    L.append("Each part is a **segment**. Its name here is the name in the program's option **Start at segment** "
             "(for example `C1_05_BROCK: Defeat Brock (Boulder Badge)`). Every segment ends by saving the game, "
             "and the next segment starts there. A segment can also save on the way (\"save\" below, and after "
             "healing at a Pokémon Center with *Save after healing* on): the program then goes on from that "
             "step of the segment.")
    L.append("")
    L.append("## Going on after a stop or an error")
    L.append("")
    L.append("1. **Usually you change nothing.** After every save the program sets *Start at segment* and "
             "*Start at step* to that save itself. Press Start again and it goes on from the last save. This "
             "also holds when you press Stop while the game is still showing \"saved the game\".")
    L.append("2. **To check where the last save was**, look at the end of the log: \"The last save of this run: "
             "segment C2_05_BILL, step 9\". Every save also writes \"Saved. To go on from this save later: start "
             "at segment ..., step ...\".")
    L.append("3. **Your own picture of every save** is in the program's folder under "
             "`Screenshots/AutoStory/saves/<segment>.jpg`: the game's save window (place, badges, play time) "
             "at the last save of that segment. Compare it with the game when you are not sure.")
    L.append("4. With **Check the start against the program's last save** on (the default), a start that is "
             "not the last save stops at once and says which segment and step the last save was.")
    L.append("5. **Saved by hand somewhere else?** Find the place in the list below, choose that segment with "
             "*Start at step* 1, and turn off *Check the start against the program's last save*. The game must "
             "be saved where that segment starts. For the exact tile and the way to face, see "
             "[Start positions](" + positions_rel + "START-POSITIONS.md) (Charmander).")
    L.append("")
    L.append("Chapters 13 and later are played with Charmander only so far (they need FLY). Lines marked with a "
             "starter are only done with that starter.")
    L.append("")
    L.append("Pictures: the plans come from [Start positions](" + positions_rel + "START-POSITIONS.md): drawn "
             "from the game data (light = floor, gray = blocked, green = grass, blue = water, orange = door; the "
             "red arrow is the player). Screenshots of the game itself are not in the repository (the graphics "
             "are Nintendo's and Game Freak's); your own are in `Screenshots/AutoStory/saves/`.")
    L.append("")
    L.append("## Chapters")
    L.append("")
    chapters = []
    for r in rows:
        c = r["seg"]["chapter"]
        if not chapters or chapters[-1][0] != c:
            chapters.append((c, []))
        chapters[-1][1].append(r)
    for c, rs in chapters:
        name = CHAPTER_NAMES.get(c, "")
        L.append("- [Chapter %d%s](#chapter-%d) (%d segment%s, from `%s`)" % (
            c, ": " + name if name else "", c, len(rs), "" if len(rs) == 1 else "s", rs[0]["seg"]["id"]))
    L.append("")

    for c, rs in chapters:
        name = CHAPTER_NAMES.get(c, "")
        L.append('<a id="chapter-%d"></a>' % c)
        L.append("")
        L.append("## Chapter %d%s" % (c, ": " + name if name else ""))
        L.append("")
        L.append("| Start at segment | Starts at | What it does |")
        L.append("|---|---|---|")
        for r in rs:
            seg = r["seg"]
            option = seg["id"] + ": " + seg["title"]
            known = starts.get(seg["id"], {})
            if "place" in known:
                where = "%s, tile (%d, %d)%s" % (
                    tidy_place(known["place"]), known["x"], known["y"],
                    ", facing " + known["facing"] if known["facing"] != "-" else "")
                if known["no_save"]:
                    where += ". *No save here*: the segment before goes on into this one; start from that one"
            else:
                where = r["starts_at"] + (" (" + r["start_note"] + ")" if r["start_note"] else "")
            pic = own_picture(seg["id"])
            if pic:
                where += '<br><img src="%s" width="200" alt="%s">' % (pic, seg["id"])
            elif "picture" in known:
                where += '<br><img src="%s%s" width="200" alt="Plan of where %s starts">' % (
                    positions_rel, known["picture"], seg["id"])
            events = list(r["events"])
            #  Every segment ends with a save: that one is said once, above.
            if events and events[-1][0] == "Save the game":
                events.pop()
            parts = []
            for text, variants in events:
                text = "save" if text == "Save the game" else text
                parts.append(text + (" *(" + plural(variants) + ")*" if variants else ""))
            if len(parts) > MAX_LINES:
                parts = parts[:MAX_LINES] + ["and %d more" % (len(parts) - MAX_LINES)]
            what = "; ".join(parts) if parts else seg["title"]
            if set(r["variants"]) != set(ALL):
                what = "*Only with " + plural(r["variants"]) + ".* " + what
            L.append('| <a id="%s"></a>`%s` | %s | %s |' % (
                anchor(seg["id"]), option.replace("|", "/"), where, what.replace("|", "/")))
        L.append("")
    return "\r\n".join(L).rstrip("\r\n") + "\r\n"


def main():
    args = sys.argv[1:]
    out = DEFAULT_OUT
    if "--out" in args:
        out = args[args.index("--out") + 1]
    text = build()
    if "--check" in args:
        try:
            with open(out, encoding="utf-8", newline="") as f:
                same = f.read() == text
        except OSError:
            same = False
        if not same:
            print(out + " is not up to date: run chapter_guide.py.")
            sys.exit(1)
        print(out + " is up to date.")
        return
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="") as f:
        f.write(text)
    print("Wrote " + out)


if __name__ == "__main__":
    main()
