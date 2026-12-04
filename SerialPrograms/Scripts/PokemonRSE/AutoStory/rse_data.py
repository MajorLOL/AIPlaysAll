"""
Loads Pokemon Emerald map data from the pret/pokeemerald decompilation, in
the shape the FRLG generator expects (../../PokemonFRLG/AutoStory/frlg_data.py).

pokefirered was made from pokeemerald, so the map files are the same
(data/maps/<Map>/map.json, data/layouts/layouts.json, map.bin). What
differs:

  metatile attributes   16 bits, not 32 (src/fieldmap.c, UNPACK_BEHAVIOR):
                        bits 0-7 behavior, bits 12-15 layer type
  wild encounters       no encounter type in the attributes: a tile has
                        them when its behavior has TILE_FLAG_HAS_ENCOUNTERS
                        (src/metatile_behavior.c, sTileBitAttributes);
                        land if it is not surfable, water if it is
  primary tileset       512 metatiles (include/fieldmap.h), not 640
  map previews          none (FRLG's forest and cave pictures)

Only these are changed here; the rest is frlg_data's code.
"""

import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "PokemonFRLG", "AutoStory"))

import frlg_data                                    # noqa: E402
from frlg_data import DIRS, OPPOSITE, Layout, MapData   # noqa: E402,F401

NUM_METATILES_IN_PRIMARY = 512

#  TILE_ENCOUNTER_* as the FRLG engine counts them (tile()[4]).
ENCOUNTER_NONE = 0
ENCOUNTER_LAND = 1
ENCOUNTER_WATER = 2


class Behaviors(frlg_data.Behaviors):
    """MB_* of include/constants/metatile_behaviors.h. A name that Emerald
    does not have (FRLG's MB_FALL_WARP, MB_SPIN_*...) is -1: no tile has it."""

    def __init__(self, root):
        super().__init__(root)
        #  Emerald writes them as an enum, not as #defines.
        if not self.by_name:
            path = os.path.join(root, "include/constants/metatile_behaviors.h")
            value = 0
            for line in open(path):
                m = re.match(r"\s*(MB_\w+)\s*(?:=\s*(0x[0-9A-Fa-f]+|\d+))?\s*,", line)
                if not m:
                    continue
                if m.group(2):
                    value = int(m.group(2), 0)
                self.by_name[m.group(1)] = value
                self.by_id.setdefault(value, m.group(1))
                value += 1
        #  Emerald's names for what the FRLG engine calls (src/field_control_avatar.c,
        #  src/field_fadetransition.c): the outdoor door the player walks up
        #  into (TryDoorWarp), and the step-on door that the player leaves
        #  with one step south when arriving on it (Task_ExitNonAnimDoor).
        self.by_name.setdefault("MB_WARP_DOOR", self.by_name["MB_ANIMATED_DOOR"])
        self.by_name.setdefault("MB_CAVE_DOOR", self.by_name["MB_NON_ANIMATED_DOOR"])

    def __getattr__(self, item):
        if item.startswith("MB_"):
            return self.by_name.get(item, -1)
        raise AttributeError(item)


class Tileset(frlg_data.Tileset):
    def __init__(self, root, symbol, folder):
        self.symbol = symbol
        self.folder = folder
        base = os.path.join(root, folder)
        with open(os.path.join(base, "metatile_attributes.bin"), "rb") as f:
            raw = f.read()
        self.attributes = list(struct.unpack("<%dH" % (len(raw) // 2), raw))
        with open(os.path.join(base, "metatiles.bin"), "rb") as f:
            raw = f.read()
        self.metatiles = list(struct.unpack("<%dH" % (len(raw) // 2), raw))


class EmeraldMapData(MapData):
    def tile(self, x, y):
        """(metatile, collision, elevation, behavior, encounter type)."""
        block = self.layout.block(x, y)
        metatile = block & 0x3FF
        collision = (block >> 10) & 0x3
        elevation = (block >> 12) & 0xF
        behavior = self.decomp.metatile_attributes(self.layout, metatile) & 0xFF
        return metatile, collision, elevation, behavior, self.decomp.encounter_type(behavior)

    def terrain(self, x, y):
        """FRLG's terrain (0 normal, 1 grass, 2 water) from the behavior."""
        behavior = self.tile(x, y)[3]
        if self.decomp.surfable(behavior):
            return 2
        if behavior in (self.decomp.behaviors.MB_TALL_GRASS, self.decomp.behaviors.MB_LONG_GRASS):
            return 1
        return 0


class Decomp(frlg_data.Decomp):
    def __init__(self, root):
        self.root = root
        self.behaviors = Behaviors(root)
        self._tile_flags = self._parse_tile_flags()
        import json
        with open(os.path.join(root, "data/layouts/layouts.json")) as f:
            layouts = json.load(f)["layouts"]
        self.layouts = {}
        for info in layouts:
            if "id" in info and "blockdata_filepath" in info:
                self.layouts[info["id"]] = Layout(root, info)
        self._tileset_folders = self._parse_tileset_folders()
        self.previews = {}
        self._tilesets = {}
        self.maps = {}
        maps_dir = os.path.join(root, "data/maps")
        for folder in sorted(os.listdir(maps_dir)):
            path = os.path.join(maps_dir, folder, "map.json")
            if not os.path.exists(path):
                continue
            with open(path) as f:
                info = json.load(f)
            if info.get("layout") not in self.layouts:
                continue
            m = EmeraldMapData(self, folder, info)
            self.maps[m.id] = m

    def _parse_tile_flags(self):
        """behavior -> TILE_FLAG_* bits (src/metatile_behavior.c)."""
        text = open(os.path.join(self.root, "src/metatile_behavior.c")).read()
        flags = {}
        for name, bits in re.findall(r"\[(MB_\w+)\]\s*=\s*([^,\n]+),", text):
            value = self.behaviors.by_name.get(name)
            if value is None:
                continue
            flags[value] = (1 if "HAS_ENCOUNTERS" in bits else 0) | (2 if "SURFABLE" in bits else 0)
        return flags

    def surfable(self, behavior):
        return (self._tile_flags.get(behavior, 0) & 2) != 0

    def encounter_type(self, behavior):
        f = self._tile_flags.get(behavior, 0)
        if (f & 1) == 0:
            return ENCOUNTER_NONE
        return ENCOUNTER_WATER if (f & 2) else ENCOUNTER_LAND

    def _parse_tileset_folders(self):
        headers = open(os.path.join(self.root, "src/data/tilesets/headers.h")).read()
        metatiles = open(os.path.join(self.root, "src/data/tilesets/metatiles.h")).read()
        attr_paths = dict(re.findall(
            r'const u16 (gMetatileAttributes_\w+)\[\] = INCBIN_U16\("([^"]+)/metatile_attributes\.bin"\)',
            metatiles,
        ))
        result = {}
        for symbol, attr_symbol in re.findall(
            r"const struct Tileset (gTileset_\w+) =\s*\{.*?\.metatileAttributes = (gMetatileAttributes_\w+)",
            headers, re.S,
        ):
            if attr_symbol in attr_paths:
                result[symbol] = attr_paths[attr_symbol]
        return result

    def tileset(self, symbol):
        if symbol not in self._tilesets:
            self._tilesets[symbol] = Tileset(self.root, symbol, self._tileset_folders[symbol])
        return self._tilesets[symbol]

    def metatile_attributes(self, layout, metatile):
        if metatile < NUM_METATILES_IN_PRIMARY:
            ts = self.tileset(layout.primary)
            index = metatile
        else:
            ts = self.tileset(layout.secondary)
            index = metatile - NUM_METATILES_IN_PRIMARY
        if index < len(ts.attributes):
            return ts.attributes[index]
        return 0

    def warp_preview(self, src_map_id, dst_map_id):
        return None
