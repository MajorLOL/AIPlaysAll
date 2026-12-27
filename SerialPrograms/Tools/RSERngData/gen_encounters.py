#!/usr/bin/env python3
"""Writes PokemonRSE_RngData.h: the wild Pokemon of Ruby, Sapphire and Emerald.

Part of AIPlaysAll. The numbers are facts of the games, read from the decompiled
games pret/pokeemerald and pret/pokeruby (clone both; nothing of them is in this
repository):

    python3 gen_encounters.py <pokeemerald> <pokeruby> <PokemonRSE_RngData.h>

One line per place and way to meet a Pokemon, with the games it holds for. Left out:
the Safari Zone (it cannot be saved there), the Battle Frontier, and the tables that
Altering Cave only gets from an event.
"""

import json
import re
import sys
from pathlib import Path

KINDS = [
    ("land_mons", None, "GRASS"),
    ("water_mons", None, "WATER"),
    ("rock_smash_mons", None, "ROCK_SMASH"),
    ("fishing_mons", (0, 2), "OLD_ROD"),
    ("fishing_mons", (2, 5), "GOOD_ROD"),
    ("fishing_mons", (5, 10), "SUPER_ROD"),
]
GAMES = {"R": 1, "S": 2, "E": 4}
#  Met or given only once: not in the tables of wild Pokemon.
STATIC = """treecko torchic mudkip rayquaza kyogre groudon regirock regice registeel latias latios ho-oh lugia
    deoxys mew kecleon voltorb electrode sudowoodo beldum lileep anorith castform chikorita cyndaquil totodile""".split()
SLUGS = {"nidoran_f": "nidoran-f", "nidoran_m": "nidoran-m", "ho_oh": "ho-oh", "mr_mime": "mr-mime"}


def slug(name):
    name = name.replace("SPECIES_", "").lower()
    return SLUGS.get(name, name.replace("_", "-"))


def item(name):
    name = name.replace("ITEM_", "")
    special = {"NONE": "", "KINGS_ROCK": "King's Rock", "TINY_MUSHROOM": "TinyMushroom",
               "NEVER_MELT_ICE": "NeverMeltIce", "TWISTED_SPOON": "TwistedSpoon", "SILVER_POWDER": "SilverPowder",
               "BLACK_GLASSES": "BlackGlasses", "BRIGHT_POWDER": "BrightPowder", "DEEP_SEA_TOOTH": "DeepSeaTooth",
               "DEEP_SEA_SCALE": "DeepSeaScale"}
    return special.get(name, name.replace("_", " ").title())


def place(name):
    name = name.replace("_", " ")
    name = re.sub(r"(?<=[a-z])(?=[A-Z0-9])", " ", name)
    return name.replace("Mt ", "Mt. ").replace("Ss ", "S.S. ")


def tables(root):
    names = {}
    for path in root.glob("data/maps/*/map.json"):
        data = json.loads(path.read_text(encoding="utf-8"))
        names[data["id"]] = data["name"]
    groups = json.loads((root / "src/data/wild_encounters.json").read_text(encoding="utf-8"))["wild_encounter_groups"]
    for table in next(x for x in groups if x["label"] == "gWildMonHeaders")["encounters"]:
        yield names[table["map"]], table


def slots_text(mons):
    parts = []
    for mon in mons:
        low, high = sorted((mon["min_level"], mon["max_level"]))
        parts.append(f"{slug(mon['species'])} {low}" + (f"-{high}" if high != low else ""))
    return ",".join(parts)


def read_species(path):
    text = path.read_text(encoding="latin-1")
    ret = {}
    for match in re.finditer(r"\[SPECIES_(\w+)\] =\s*\{(.*?)\n    \}", text, re.S):
        body = match.group(2)
        catch = re.search(r"\.catchRate = (\d+)", body)
        if not catch:
            continue
        one = re.search(r"\.(?:itemCommon|item1)\s*= (\w+)", body).group(1)
        two = re.search(r"\.(?:itemRare|item2)\s*= (\w+)", body).group(1)
        types = re.findall(r"TYPE_(\w+)", body)
        ret[slug(match.group(1))] = (int(catch.group(1)), item(one), item(two), "WATER" in types or "BUG" in types)
    return ret


def main():
    emerald, ruby, out = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])

    lines = {}      # (place, kind, rate, slots) -> games
    order = []
    used = set(STATIC)
    for root in (emerald, ruby):
        seen = set()
        for name, table in tables(root):
            if root == emerald:
                games = "E"
            else:
                games = "S" if table["base_label"].endswith("Sapphire") else "R"
            if "SafariZone" in name or "BattleFrontier" in name or "BattlePyramid" in name or "BattlePike" in name:
                continue
            if (name, games) in seen:       # Altering Cave
                continue
            seen.add((name, games))
            for key, part, kind in KINDS:
                if key not in table:
                    continue
                mons = table[key]["mons"]
                if part:
                    mons = mons[part[0]:part[1]]
                used.update(slug(x["species"]) for x in mons)
                rate = table[key]["encounter_rate"] if kind == "ROCK_SMASH" else 0
                line = (place(name), kind, rate, slots_text(mons))
                if line not in lines:
                    order.append(line)
                    lines[line] = 0
                lines[line] |= GAMES[games]

    kinds = [x[2] for x in KINDS]
    order.sort(key=lambda x: ([int(y) if y.isdigit() else y for y in re.split(r"(\d+)", x[0])], kinds.index(x[1]), -lines[x]))

    in_emerald = read_species(emerald / "src/data/pokemon/species_info.h")
    in_ruby = read_species(ruby / "src/data/pokemon/base_stats.h")

    text = []
    text.append("""/*  RSE RNG Data
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  GENERATED by SerialPrograms/Tools/RSERngData/gen_encounters.py from the numbers of the
 *  decompiled games (pret/pokeemerald and pret/pokeruby). Do not edit by hand.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_RngData_H
#define PokemonAutomation_PokemonRSE_RngData_H

#include <stdint.h>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{
namespace RngData{

//  The ways to meet a wild Pokemon.
enum Kind : uint8_t{ GRASS, WATER, ROCK_SMASH, OLD_ROD, GOOD_ROD, SUPER_ROD };

//  "games": 1 = Ruby, 2 = Sapphire, 4 = Emerald. "rate": only for Rock Smash. "slots": the Pokemon and its levels,
//  from the most common slot on.
struct Place{
    const char* name;
    Kind kind;
    uint8_t games;
    uint8_t rate;
    const char* slots;
};
inline constexpr Place PLACES[] = {
""")
    for line in order:
        name, kind, rate, slots = line
        text.append(f'    {{"{name}", {kind}, {lines[line]}, {rate}, "{slots}"}},\n')
    text.append("""};

//  What a wild one can hold: half of them the common item, and 1 in 20 the rare one. The same item twice: always.
//  The three games have the same ones.
struct Species{
    const char* slug;
    uint8_t catch_rate;
    bool water_or_bug;
    const char* common;
    const char* rare;
};
inline constexpr Species SPECIES[] = {
""")
    for name in sorted(used):
        e, r = in_emerald[name], in_ruby[name]
        assert e == r, (name, e, r)
        text.append(f'    {{"{name}", {e[0]}, {str(e[3]).lower()}, "{e[1]}", "{e[2]}"}},\n')
    text.append("""};


}
}
}
}
#endif
""")
    out.write_bytes("".join(text).replace("\n", "\r\n").encode("utf-8"))
    print(f"{len(order)} places, {len(used)} species, {out.stat().st_size} bytes")


if __name__ == "__main__":
    main()
