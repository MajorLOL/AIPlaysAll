#!/usr/bin/env python3
"""The chapters in docs/LA-AUTOSTORY.md, written from the story of the program.

The story of the Auto Story of Legends: Arceus is the table in
PokemonLA_AutoStoryData.cpp. This writes what every segment does between the two
marks in the guide, so that the guide never says something else than the program.

    python3 .github/scripts/la_story_guide.py            write the chapters
    python3 .github/scripts/la_story_guide.py --check    only look whether they are up to date
"""

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "SerialPrograms/Source/VideoGames/PokemonLA/Programs/AutoStory/PokemonLA_AutoStoryData.cpp"
GUIDE = ROOT / "docs/LA-AUTOSTORY.md"
BEGIN = "<!-- chapters: written by .github/scripts/la_story_guide.py, do not edit by hand -->"
END = "<!-- end of the chapters -->"

TEXT = r'"((?:[^"\\]|\\.)*)"'
AREAS = {
    "VILLAGE": "Jubilife Village",
    "FIELDLANDS": "Obsidian Fieldlands",
    "MIRELANDS": "Crimson Mirelands",
    "COASTLANDS": "Cobalt Coastlands",
    "HIGHLANDS": "Coronet Highlands",
    "ICELANDS": "Alabaster Icelands",
}


def text(quoted):
    return json.loads('"' + quoted + '"')


def read_story(source):
    places = {
        m[1]: (text(m[2]), m[3])
        for m in re.finditer(r'\{"(\w+)",\s*' + TEXT + r",\s*Area::(\w+),", source)
    }
    missions = [(int(m[1]), text(m[2])) for m in re.finditer(r"\{(\d+),\s+" + TEXT + r"\},", source)]
    segments = []
    pattern = re.compile(
        r'\{"(M\d+_\w+)",\s*' + TEXT + r",\s*(\d+),\s*\{"
        r"|\{([A-Z]+),\s*" + TEXT + r",\s*" + TEXT + r",\s*" + TEXT + r",\s*(\d+),\s*" + TEXT + r"\}"
    )
    for m in pattern.finditer(source):
        if m[1]:
            segments.append({"id": m[1], "title": text(m[2]), "mission": int(m[3]), "steps": []})
        else:
            segments[-1]["steps"].append(
                {"type": m[4], "label": text(m[5]), "place": text(m[6]), "text": text(m[7]), "number": int(m[8])}
            )
    return places, missions, segments


def place_name(places, place):
    name, area = places[place]
    area = AREAS.get(area, "")
    return name if not area or name == area else f"{name} ({area})"


def step_text(step):
    kind = step["type"]
    if kind == "TRAIN":
        return f"{step['label']} (level {step['number']})"
    if kind == "BALLS":
        return f"Have {step['number']} balls"
    if kind == "NOBLE":
        return f"{step['label']}: balms, dodging, and the battles in between"
    if kind == "SAVE":
        return "*save*"
    return step["label"]


def chapters(source):
    places, missions, segments = read_story(source)
    if len(missions) != 18 or len(segments) < 18 or any(not s["steps"] for s in segments):
        raise SystemExit("The story in PokemonLA_AutoStoryData.cpp could not be read.")
    lines = []
    at = None
    for number, title in missions:
        of_mission = [s for s in segments if s["mission"] == number]
        lines += [
            "",
            f"### Mission {number}: {title}",
            "",
            "| Start at segment | Starts at | What it does |",
            "|---|---|---|",
        ]
        for segment in of_mission:
            start = "the beach, in a new game" if at is None else place_name(places, at)
            steps = segment["steps"]
            what = [step_text(s) for s in (steps[:-1] if steps[-1]["type"] == "SAVE" else steps)]
            if steps[-1]["type"] == "SAVE":
                saves = ""
            elif segment is segments[-1]:
                saves = ". The end"
            else:
                saves = ". *No save here*: goes on into the next segment"
            lines.append(f"| `{segment['id']}: {segment['title']}` | {start} | {'; '.join(what)}{saves} |")
            for step in steps:
                at = step["place"] or at
    return "\n".join(lines) + "\n\n"


def main():
    with open(GUIDE, encoding="utf-8", newline="") as file:
        guide = file.read()
    newline = "\r\n" if "\r\n" in guide else "\n"
    plain = guide.replace("\r\n", "\n")
    begin = plain.index(BEGIN) + len(BEGIN)
    end = plain.index(END)
    source = DATA.read_text(encoding="utf-8")
    new = plain[:begin] + "\n" + chapters(source) + plain[end:]
    if new == plain:
        print("The guide has the chapters of the program.")
        return 0
    if "--check" in sys.argv[1:]:
        print("::error file=docs/LA-AUTOSTORY.md::The chapters are not those of the program."
              " Run: python3 .github/scripts/la_story_guide.py")
        return 1
    with open(GUIDE, "w", encoding="utf-8", newline="") as file:
        file.write(new.replace("\n", newline))
    print("The chapters are written.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
