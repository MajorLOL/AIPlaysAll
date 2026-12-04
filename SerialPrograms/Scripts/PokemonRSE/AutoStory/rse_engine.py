"""
The FRLG route engine (../../PokemonFRLG/AutoStory/engine.py) on Emerald's
data. Only GameData changes: the parts of it that read FRLG-only files
(Silph Co.'s card key doors, the Pokemon Mansion's switches) are empty, and
the wild encounters are read from Emerald's src/data/wild_encounters.json,
which also has groups without a map (the Battle Pyramid...).
"""

import json
import os
import re

import rse_data                                     # noqa: F401  (sets sys.path)
import engine as frlg_engine
from engine import EngineError

#  Re-exported for the story builder.
Engine = frlg_engine.Engine
WorldState = frlg_engine.WorldState


class GameData(frlg_engine.GameData):
    def __init__(self, decomp):
        self.d = decomp
        root = decomp.root
        with open(os.path.join(root, "src/data/wild_encounters.json")) as f:
            groups = json.load(f)["wild_encounter_groups"]
        self.land_encounters = set()
        self.water_encounters = set()
        self.wild_species = {}
        self.land_slugs = {}
        #  Shares per game: FRLG's [FireRed, LeafGreen] pairs. Emerald has
        #  one game: both entries are Emerald's.
        self.land_share = {}
        self.water_share = {}
        self.fish_share = {}
        self.rock_share = {}
        self.wild_max_level = {}
        self.land_rate = {}
        self.water_rate = {}
        self.rock_rate = {}
        slot_share = None
        for g in groups:
            if not g.get("for_maps", True):
                continue
            for field in g.get("fields", []):
                if field["type"] == "land_mons":
                    slot_share = field["encounter_rates"]
        if not slot_share or sum(slot_share) != 100:
            raise EngineError("wild_encounters.json: no land_mons encounter_rates that add up to 100")
        for g in groups:
            if not g.get("for_maps", True):
                continue
            for e in g["encounters"]:
                if "map" not in e:
                    continue
                for kind, rates in (("land_mons", self.land_rate), ("water_mons", self.water_rate),
                                    ("rock_smash_mons", self.rock_rate)):
                    if kind in e:
                        rates[e["map"]] = max(rates.get(e["map"], 0), e[kind]["encounter_rate"])
                if "land_mons" in e:
                    self.land_encounters.add(e["map"])
                    sp = self.wild_species.setdefault((e["map"], e.get("base_label", "")), [])
                    for slot, mon in enumerate(e["land_mons"]["mons"]):
                        sp.append(mon["species"])
                        slug = mon["species"][8:].lower().replace("_", "-")
                        self.land_slugs.setdefault(e["map"], set()).add(slug)
                        self.wild_max_level[e["map"]] = max(self.wild_max_level.get(e["map"], 0), mon["max_level"])
                        share = self.land_share.setdefault(e["map"], {}).setdefault(slug, [0, 0])
                        share[0] += slot_share[slot]
                        share[1] += slot_share[slot]
                if "water_mons" in e:
                    self.water_encounters.add(e["map"])
        #  Flags set by EventScript_ResetAllMapFlags (new game).
        text = open(os.path.join(root, "data/scripts/new_game.inc")).read()
        m = re.search(r"EventScript_ResetAllMapFlags::(.*?)\n\tend", text, re.S)
        self.initial_flags = set(re.findall(r"setflag (FLAG_\w+)", m.group(1))) if m else set()
        #  Coordinate trigger scripts that only set vars/flags and return.
        self.harmless_scripts = set()
        quiet = {"lockall", "releaseall", "lock", "release", "setvar", "setflag", "clearflag",
                 "addvar", "end", "return", "subvar", "copyvar"}
        for mid, mp in decomp.maps.items():
            p = os.path.join(root, "data/maps", mp.folder, "scripts.inc")
            if not os.path.exists(p):
                continue
            label = None
            ok = True
            for line in open(p):
                line = line.split("@")[0].rstrip()
                if not line.strip():
                    continue
                if not line.startswith((" ", "\t")) and line.endswith(":"):
                    if label and ok:
                        self.harmless_scripts.add(label)
                    label = line.rstrip(":")
                    ok = True
                    continue
                cmd = line.strip().split()[0]
                if cmd not in quiet:
                    ok = False
            if label and ok:
                self.harmless_scripts.add(label)
        self.metatile_ids = {}
        for line in open(os.path.join(root, "include/constants/metatile_labels.h")):
            mm = re.match(r"#define\s+(METATILE_\w+)\s+(0x[0-9A-Fa-f]+|\d+)", line)
            if mm:
                self.metatile_ids[mm.group(1)] = int(mm.group(2), 0)
        self.setmetatile_labels = {}
        for folder in ("data/scripts",):
            for fn in sorted(os.listdir(os.path.join(root, folder))):
                if fn.endswith(".inc"):
                    self._parse_setmetatile(os.path.join(root, folder, fn))
        for mid, mp in decomp.maps.items():
            p = os.path.join(root, "data/maps", mp.folder, "scripts.inc")
            if os.path.exists(p):
                self._parse_setmetatile(p)
        self.silph_doors = {}
        self.mansion = {}
        self.dark_maps = set()
        for mid, mp in decomp.maps.items():
            p = os.path.join(root, "data/maps", mp.folder, "map.json")
            with open(p) as f:
                if json.load(f).get("requires_flash"):
                    self.dark_maps.add(mid)


def double_battle_scripts(decomp):
    """The object scripts that start a double battle (trainerbattle_double).
    With one Pokemon in the party such a trainer does not see the player at
    all (src/trainer_see.c, CheckTrainer(): GetMonsStateToDoubles_2()), so
    part 1 (one Pokemon) walks past them."""
    out = set()
    for mid, mp in decomp.maps.items():
        p = os.path.join(decomp.root, "data/maps", mp.folder, "scripts.inc")
        if not os.path.exists(p):
            continue
        label = None
        for line in open(p):
            t = line.split("@")[0].rstrip()
            if t.endswith("::"):
                label = t[:-2]
                continue
            if label and t.strip().startswith("trainerbattle_double"):
                out.add(label)
    return out


_world_objects = WorldState.objects


def _objects_one_pokemon(self, m):
    doubles = getattr(self.gd, "double_scripts", None)
    if doubles is None:
        doubles = self.gd.double_scripts = double_battle_scripts(self.gd.d)
    objs = _world_objects(self, m)
    for o in objs:
        if o["trainer"] and o["script"] in doubles:
            o["trainer"] = False
            o["sight"] = 0
    return objs


WorldState.objects = _objects_one_pokemon
