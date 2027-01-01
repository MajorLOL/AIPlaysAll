"""Sinnoh Story Generator, battle simulation: the wild Pokemon of Diamond

From: https://github.com/PokemonAutomation/

Writes wild.json: per map of the program that has grass (or a cave), how often a wild
Pokemon comes and which, as [species, level, percent].

    python3 wild.py <pret/pokediamond> <story.json of "sinnoh_storygen story-json"> > wild.json
"""
import collections
import json
import re
import struct
import sys
from pathlib import Path

#  The chance of each of the twelve places of a table.
PLACES = [20, 20, 10, 10, 10, 10, 5, 5, 4, 4, 1, 1]
#  Maps that the story does not name.
MORE = {"ROUTE_211_WEST": "Route211West"}

diamond = Path(sys.argv[1])
story = json.loads(Path(sys.argv[2]).read_text())

names = dict(re.findall(r"#define SPECIES_(\w+)\s+(\d+)", (diamond / "include/constants/species.h").read_text()))
species = {int(number): name for name, number in names.items()}
maps = {map_["diamond"]: name for name, map_ in story["maps"].items()} | MORE

tables = {}
for row, name in re.findall(r"\{ (NARC_area[^\n]*?) \}, // MAP_(\w+)", (diamond / "arm9/src/map_header.c").read_text()):
    number = re.search(r"narc_(\d+)_bin", row.split(",")[8])
    if number:
        data = (diamond / f"files/fielddata/encountdata/d_enc_data/narc_{number[1]}.bin").read_bytes()
        rate = struct.unpack_from("<I", data)[0]
        land = collections.Counter()
        for place, percent in enumerate(PLACES):
            level, who = struct.unpack_from("<II", data, 4 + 8 * place)
            land[species.get(who, who), level] += percent
        tables[name] = {"rate": rate, "land": [[*who, percent] for who, percent in land.items()]}

print(json.dumps({program: tables[name] for name, program in maps.items() if tables.get(name, {"rate": 0})["rate"]}))
