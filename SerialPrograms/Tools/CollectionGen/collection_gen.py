#!/usr/bin/env python3
"""Writes Resources/collection/collection.json: which Pokemon every game has, and how to get each.

Part of AIPlaysAll. The page "Collection" reads the file (AIPlaysAll_CollectionData.h).

    python3 collection_gen.py <folder for the downloads> <collection.json>

The numbers of the Pokedexes, the evolutions and the wild Pokemon are PokeAPI's (BSD 3-Clause, see
CREDITS.md), from one fixed version of its data. PokeAPI has no wild Pokemon of Brilliant Diamond
and Shining Pearl, Legends: Arceus, Scarlet and Violet, and Legends: Z-A. For those, this file
says only that a Pokemon is in the game, and which version has it (EXCLUSIVE, below).
"""

import csv
import json
import os
import sys
import urllib.request

POKEAPI = "acf7a9d3a061c6865648e8dc6ce970ae664962fc"
SOURCE = "https://raw.githubusercontent.com/PokeAPI/pokeapi/" + POKEAPI + "/data/v2/csv/"

#  PokeAPI's names that the program writes differently.
SLUGS = {"farfetchd": "farfetch-d", "sirfetchd": "sirfetch-d"}

#  What the page says of a method. A method that is not here counts as WILD.
METHODS = {
    "surf": "water", "surf-spots": "water", "overworld-water": "water", "overworld-water-special": "water",
    "wanderer-water": "water", "chase-water": "water", "seaweed": "water",
    "old-rod": "fish", "good-rod": "fish", "super-rod": "fish", "super-rod-spots": "fish",
    "feebas-tile-fishing": "fish", "bubbling-spots": "fish", "sos-from-bubbling-spot": "fish",
    "gift": "gift", "gift-egg": "gift", "pokemon-ranger": "event", "colosseum-bonus-disc-jpn": "event",
    "colosseum-bonus-disc-us": "event", "pokemon-channel-pal": "event",
    "static": "static", "pokeflute": "static", "squirt-bottle": "static", "wailmer-pail": "static", "devon-scope": "static",
    "roaming-grass": "roams", "roaming-water": "roams",
    "npc-trade": "npc", "headbutt": "tree", "headbutt-low": "tree", "headbutt-normal": "tree", "headbutt-high": "tree",
    "honey-tree": "tree", "berry-trees": "tree", "rock-smash": "rock",
    "max-raid": "raid", "dynamax-adventure": "adventure", "snag": "snag", "snag-rematch": "snag",
}
#  The easiest way first.
ORDER = ["wild", "water", "fish", "tree", "rock", "gift", "static", "raid", "snag", "npc", "adventure", "roams", "event"]
#  Conditions that a player has to arrange: such a place comes after the others.
SPECIAL = {"swarm-yes": "swarm", "radar-on": "radar", "radio-hoenn": "radio", "radio-sinnoh": "radio"}
TIMES = {"time-morning": "morning", "time-day": "day", "time-night": "night"}


def versions(names, lists, **more):
    return [dict({"id": i, "name": name, "lists": lists}, **more) for i, name in names]


#  "groups": PokeAPI's version groups whose evolutions count (the last one goes first). "upto": the
#  last national number that the game knows. "only": just the Pokemon of its lists are in the game.
GAMES = [
    {"key": "PokemonRBY", "name": "Red / Blue / Yellow", "upto": 151, "groups": [1, 2], "breed": False,
     "versions": versions([("red", "Red"), ("blue", "Blue"), ("yellow", "Yellow")], [("Kanto", 2)])},
    {"key": "PokemonGSC", "name": "Gold / Silver / Crystal", "upto": 251, "groups": [1, 2, 3, 4],
     "versions": versions([("gold", "Gold"), ("silver", "Silver"), ("crystal", "Crystal")], [("Johto", 3)])},
    {"key": "PokemonRSE", "name": "Ruby / Sapphire / Emerald", "upto": 386, "groups": [1, 3, 5, 6],
     "versions": versions([("ruby", "Ruby"), ("sapphire", "Sapphire"), ("emerald", "Emerald")], [("Hoenn", 4)])},
    {"key": "PokemonFRLG", "name": "FireRed / LeafGreen", "upto": 386, "groups": [1, 3, 5, 7], "clock": False,
     "versions": versions([("firered", "FireRed"), ("leafgreen", "LeafGreen")], [("Kanto", 2)])},
    {"key": "PokemonColosseum", "name": "Colosseum", "upto": 386, "groups": [1, 3, 5, 12], "breed": False,
     "versions": versions([("colosseum", "Colosseum")], [])},
    {"key": "PokemonXD", "name": "XD", "upto": 386, "groups": [1, 3, 5, 13], "breed": False,
     "versions": versions([("xd", "XD")], [])},
    {"key": "PokemonDS", "name": "Nintendo DS", "upto": 493, "groups": [1, 3, 5, 8],
     "versions": versions([("diamond", "Diamond"), ("pearl", "Pearl")], [("Sinnoh", 5)]) +
     versions([("platinum", "Platinum")], [("Sinnoh", 6)], groups=[1, 3, 5, 8, 9]) +
     versions([("heartgold", "HeartGold"), ("soulsilver", "SoulSilver")], [("Johto", 7)], groups=[1, 3, 5, 8, 9, 10]) +
     versions([("black", "Black"), ("white", "White")], [("Unova", 8)], upto=649, groups=[1, 3, 5, 8, 11]) +
     versions([("black-2", "Black 2"), ("white-2", "White 2")], [("Unova", 9)], upto=649, groups=[1, 3, 5, 8, 11, 14])},
    {"key": "PokemonXY", "name": "X / Y", "upto": 721, "groups": [1, 3, 5, 8, 11, 15],
     "versions": versions([("x", "X"), ("y", "Y")], [("Central Kalos", 12), ("Coastal Kalos", 13), ("Mountain Kalos", 14)])},
    {"key": "PokemonUSUM", "name": "Ultra Sun / Ultra Moon", "upto": 807, "groups": [1, 3, 5, 8, 11, 15, 16, 17, 18],
     "versions": versions([("ultra-sun", "Ultra Sun"), ("ultra-moon", "Ultra Moon")], [("Alola", 21)])},
    {"key": "PokemonLGPE", "name": "Let's Go", "upto": 151, "groups": [1, 19], "breed": False, "also": ["meltan", "melmetal"],
     "versions": versions([("lets-go-pikachu", "Let's Go, Pikachu!"), ("lets-go-eevee", "Let's Go, Eevee!")], [("Kanto", 26)])},
    {"key": "PokemonSwSh", "name": "Sword / Shield", "only": True, "groups": [1, 3, 5, 8, 11, 15, 17, 20, 21, 22],
     "versions": [
         {"id": "sword", "name": "Sword", "from": ["sword", "the-isle-of-armor-sword", "the-crown-tundra-sword"],
          "lists": [("Galar", 27), ("Isle of Armor", 28), ("Crown Tundra", 29)]},
         {"id": "shield", "name": "Shield", "from": ["shield", "the-isle-of-armor-shield", "the-crown-tundra-shield"],
          "lists": [("Galar", 27), ("Isle of Armor", 28), ("Crown Tundra", 29)]}]},
    #  Their maps and wild Pokemon are those of Diamond and Pearl, apart from the Grand Underground.
    {"key": "PokemonBDSP", "name": "Brilliant Diamond / Shining Pearl", "upto": 493, "groups": [1, 3, 5, 8, 20, 23], "here": True,
     "versions": [
         {"id": "brilliant-diamond", "name": "Brilliant Diamond", "from": ["diamond"], "lists": [("Sinnoh", 5), ("National", 1)]},
         {"id": "shining-pearl", "name": "Shining Pearl", "from": ["pearl"], "lists": [("Sinnoh", 5), ("National", 1)]}]},
    {"key": "PokemonLA", "name": "Legends: Arceus", "only": True, "here": True, "breed": False, "groups": [1, 3, 5, 8, 20, 24],
     "versions": versions([("legends-arceus", "Legends: Arceus")], [("Hisui", 30)])},
    {"key": "PokemonSV", "name": "Scarlet / Violet", "only": True, "here": True, "groups": [1, 3, 5, 8, 11, 15, 17, 20, 23, 25, 26, 27],
     "versions": versions([("scarlet", "Scarlet"), ("violet", "Violet")], [("Paldea", 31), ("Kitakami", 32), ("Blueberry", 33)])},
    {"key": "PokemonLZA", "name": "Legends: Z-A", "only": True, "here": True, "breed": False,
     "groups": [1, 3, 5, 8, 11, 15, 17, 20, 23, 24, 25, 26, 27, 30, 31],
     "versions": versions([("legends-za", "Legends: Z-A")], [("Lumiose City", 34), ("Hyperspace", 35)])},
]

#  The games without wild Pokemon in PokeAPI: what only one version has (Serebii's lists, 1 January
#  2027; a Pokemon of which only a form is exclusive is not in them).
EXCLUSIVE = {
    "brilliant-diamond": """caterpie metapod butterfree ekans arbok growlithe arcanine seel dewgong scyther electabuzz murkrow
        gligar scizor elekid raikou entei suicune larvitar pupitar tyranitar ho-oh seedot nuzleaf shiftry mawile zangoose
        solrock kecleon cranidos rampardos honchkrow stunky skuntank electivire gliscor dialga""",
    "shining-pearl": """weedle kakuna beedrill sandshrew sandslash vulpix ninetales slowpoke slowbro magmar pinsir articuno zapdos
        moltres slowking misdreavus teddiursa ursaring stantler magby lugia lotad lombre ludicolo sableye seviper lunatone
        bagon shelgon salamence shieldon bastiodon mismagius glameow purugly magmortar palkia""",
    "scarlet": """gligar gliscor larvitar pupitar tyranitar cranidos rampardos drifloon drifblim stunky skuntank deino zweilous
        hydreigon skrelp dragalge oranguru cramorant stonjourner armarouge great-tusk scream-tail brute-bonnet flutter-mane
        slither-wing sandy-shocks roaring-moon koraidon walking-wake gouging-fire raging-bolt""",
    "violet": """aipom ambipom misdreavus mismagius gulpin swalot bagon shelgon salamence shieldon bastiodon clauncher clawitzer
        passimian morpeko dreepy drakloak dragapult eiscue ceruledge iron-treads iron-bundle iron-hands iron-jugulis
        iron-moth iron-thorns iron-valiant miraidon iron-leaves iron-boulder iron-crown""",
}

#  Of these a game gives only one: who has one of them gets the others by trading or in a new game.
ONE_OF = {
    "PokemonRBY": ["bulbasaur charmander squirtle", "omanyte kabuto", "hitmonlee hitmonchan"],
    "PokemonGSC": ["chikorita cyndaquil totodile"],
    "PokemonRSE": ["treecko torchic mudkip", "lileep anorith", "chikorita cyndaquil totodile"],
    "PokemonFRLG": ["bulbasaur charmander squirtle", "omanyte kabuto", "hitmonlee hitmonchan", "raikou entei suicune"],
    "PokemonDS": ["turtwig chimchar piplup", "chikorita cyndaquil totodile", "snivy tepig oshawott"],
    "PokemonXY": ["chespin fennekin froakie", "bulbasaur charmander squirtle", "tyrunt amaura"],
    "PokemonUSUM": ["rowlet litten popplio"],
    "PokemonSwSh": ["grookey scorbunny sobble", "glastrier spectrier", "regieleki regidrago"],
    "PokemonBDSP": ["turtwig chimchar piplup"],
    "PokemonSV": ["sprigatito fuecoco quaxly"],
}
#  What PokeAPI does not have.
MORE = {
    "PokemonXY": {"aerodactyl": ["gift", "Glittering Cave", 0, ""]},
    "PokemonLA": {slug: ["here", "", 0, ""] for slug in ("arceus", "phione", "manaphy")},
}
#  What PokeAPI gives both versions, and only the other one has: a place, or the item to evolve it.
NOT_THERE = {"lets-go-pikachu": ["persian"], "lets-go-eevee": ["arcanine"]}
NO_ITEM = {"sword": ["Sweet Apple"], "shield": ["Tart Apple"]}
#  Places without an English name in PokeAPI.
PLACES = {"mirage-island": "Mirage Island", "kalos-berry-fields": "Berry fields"}
#  Only Zubat is there: the others were for events that were never held.
ALTERING_CAVE = ("Altering Cave", "zubat")
#  (Yellow gives all three, and its Pikachu; the remakes' other versions are as above.)
NOT_ONE_OF = {("yellow", "bulbasaur charmander squirtle")}


def rows(folder, name):
    path = os.path.join(folder, name + ".csv")
    if not os.path.exists(path):
        with urllib.request.urlopen(SOURCE + name + ".csv") as reply, open(path, "wb") as file:
            file.write(reply.read())
    with open(path, encoding="utf-8", newline="") as file:
        return list(csv.DictReader(file))


class Data:
    def __init__(self, folder):
        self.species = {int(r["id"]): r for r in rows(folder, "pokemon_species")}
        self.slug = {i: SLUGS.get(r["identifier"], r["identifier"]) for i, r in self.species.items()}
        self.number = {slug: i for i, slug in self.slug.items()}
        self.dex = {}
        for r in rows(folder, "pokemon_dex_numbers"):
            self.dex.setdefault(int(r["pokedex_id"]), []).append((int(r["pokedex_number"]), int(r["species_id"])))
        self.items = {int(r["item_id"]): r["name"] for r in rows(folder, "item_names") if r["local_language_id"] == "9"}
        self.order = {int(r["id"]): int(r["order"]) for r in rows(folder, "version_groups")}
        self.evolutions = {}
        for r in rows(folder, "pokemon_evolution"):
            self.evolutions.setdefault(int(r["evolved_species_id"]), []).append(r)
        self.triggers = {r["id"]: r["identifier"] for r in rows(folder, "evolution_triggers")}
        self.encounters = self.read_encounters(folder)

    def read_encounters(self, folder):
        """{version: {species: [(kind, place, chance, note)]}}, the best first."""
        pokemon = {r["id"]: int(r["species_id"]) for r in rows(folder, "pokemon")}
        names = {r["id"]: r["identifier"] for r in rows(folder, "versions")}
        method = {r["id"]: r["identifier"] for r in rows(folder, "encounter_methods")}
        slots = {r["id"]: (method[r["encounter_method_id"]], int(r["rarity"] or 0)) for r in rows(folder, "encounter_slots")}
        places = {r["id"]: PLACES[r["identifier"]] for r in rows(folder, "locations") if r["identifier"] in PLACES}
        places.update({r["location_id"]: r["name"] for r in rows(folder, "location_names") if r["local_language_id"] == "9"})
        areas = {r["id"]: places.get(r["location_id"], "") for r in rows(folder, "location_areas")}
        values = {r["id"]: r["identifier"] for r in rows(folder, "encounter_condition_values")}
        conditions = {}
        for r in rows(folder, "encounter_condition_value_map"):
            conditions.setdefault(r["encounter_id"], set()).add(values[r["encounter_condition_value_id"]])

        #  The chance of a place is the sum of its slots, for each set of conditions.
        chances = {}
        for r in rows(folder, "encounters"):
            how, rarity = slots[r["encounter_slot_id"]]
            when = conditions.get(r["id"], set())
            if any(c.startswith("slot2-") and c != "slot2-none" for c in when):
                continue    #  A game of the Game Boy Advance in the DS.
            if areas[r["location_area_id"]] == ALTERING_CAVE[0] and self.slug[pokemon[r["pokemon_id"]]] != ALTERING_CAVE[1]:
                continue
            note = ""
            for c in sorted(when):
                note = SPECIAL.get(c, note)
            times = {TIMES[c] for c in when if c in TIMES}
            key = (names[r["version_id"]], pokemon[r["pokemon_id"]], METHODS.get(how, "wild"), areas[r["location_area_id"]], note)
            sums = chances.setdefault(key, {})
            at = (how, r["location_area_id"], tuple(sorted(when)), tuple(sorted(times)))
            sums[at] = sums.get(at, 0) + rarity
        out = {}
        for (version, species, kind, place, note), sums in chances.items():
            #  What is always there, and the best of the rest.
            best = 0
            always = {}
            for (how, area, when, times), chance in sums.items():
                if not when:
                    always[(how, area)] = chance
            for (how, area, when, times), chance in sums.items():
                best = max(best, chance + (always.get((how, area), 0) if when else 0))
            at_times = [set(times) for (how, area, when, times) in sums]
            if not note and at_times and all(at_times):
                seen = set().union(*at_times)
                note = seen.pop() if len(seen) == 1 else ""
            out.setdefault(version, {}).setdefault(species, []).append((kind, place, min(best, 100), note))
        for found in out.values():
            for entries in found.values():
                entries.sort(key=lambda e: (e[3] in SPECIAL.values(), ORDER.index(e[0]), -e[2], e[1]))
        return out

    def evolution(self, species, groups, clock=True):
        """How it evolves in a game: (from, kind, value)."""
        parent = self.species[species]["evolves_from_species_id"]
        if not parent:
            return None
        best = None
        for r in self.evolutions.get(species, []):
            group = int(r["version_group_id"])
            if group not in groups or (r["time_of_day"] and not clock):
                continue
            #  (A form of Alola, Galar or Hisui evolves in its own way: the usual form first.)
            rank = (self.order[group], r["is_default"] == "1" or not r["region_id"], not r["location_id"], -int(r["id"]))
            if best is None or rank > best[0]:
                best = (rank, r)
        if best is None:
            return None
        r = best[1]
        trigger = self.triggers[r["evolution_trigger_id"]]
        item = self.items.get(int(r["trigger_item_id"])) if r["trigger_item_id"] else None
        held = self.items.get(int(r["held_item_id"])) if r["held_item_id"] else None
        if trigger == "trade":
            return (int(parent), "trade-item", held) if held else (int(parent), "trade", "")
        if item:
            return int(parent), "item", item
        if held:
            return int(parent), "hold", held
        if trigger == "level-up" and r["minimum_level"]:
            return int(parent), "level", int(r["minimum_level"])
        if r["minimum_happiness"] or r["minimum_affection"]:
            return int(parent), "friendship", ""
        return int(parent), "special", ""


def game_lists(data, game, version):
    lists = []
    had = set()
    for name, dex in version["lists"]:
        upto = version.get("upto", game.get("upto", 99999))
        members = [s for _, s in sorted(data.dex[dex]) if s not in had and (dex != 1 or s <= upto)]
        had.update(members)
        lists.append([name, members])
    return lists, had


def ways_of_version(data, game, version, had):
    """{species: [records]} of what can be had in this version without another one."""
    groups = set(version.get("groups", game["groups"]))
    upto = version.get("upto", game.get("upto", 0))
    others = set()
    for other, names in EXCLUSIVE.items():
        if other != version["id"] and any(v["id"] == other for v in game["versions"]):
            others.update(data.number[slug] for slug in names.split())

    get = {}
    for source in version.get("from", [version["id"]]):
        for species, entries in data.encounters.get(source, {}).items():
            if game.get("here"):
                #  Diamond's and Pearl's: only what is simply in the wild there.
                entries = [e for e in entries if e[0] in ("wild", "water", "fish") and not e[3]]
                if species in others:
                    entries = []
            if entries and data.slug[species] not in NOT_THERE.get(version["id"], []):
                get.setdefault(species, []).extend(entries)
    for entries in get.values():
        entries.sort(key=lambda e: (e[3] in SPECIAL.values(), ORDER.index(e[0]), -e[2], e[1]))
        del entries[2:]
    get = {species: [["at"] + list(e) for e in entries] for species, entries in get.items()}
    for slug, entry in MORE.get(game["key"], {}).items():
        get.setdefault(data.number[slug], [["at"] + entry])

    def known(species):
        if data.slug[species] in game.get("also", []):
            return True
        return species in had or species in get if game.get("only") else species <= upto

    if game.get("here"):
        #  In the game, but PokeAPI does not say where.
        for species in sorted(had):
            row = data.species[species]
            if species in get or species in others:
                continue
            if row["is_mythical"] == "1":
                get[species] = [["at", "event", "", 0, ""]]
            elif not row["evolves_from_species_id"] or int(row["evolves_from_species_id"]) not in had:
                get[species] = [["at", "here", "", 0, ""]]

    changed = True
    while changed:
        changed = False
        for species in data.species:
            if not known(species) or species in others:
                continue
            step = data.evolution(species, groups, game.get("clock", True))
            if step and step[0] in get and step[2] not in NO_ITEM.get(version["id"], []):
                record = ["evolve", data.slug[step[0]], step[1], step[2]]
                if species not in get:
                    get[species] = [record]
                    changed = True
                elif not any(r[0] == "evolve" for r in get[species]):
                    get[species].append(record)
            parent = data.species[species]["evolves_from_species_id"]
            if parent and species in get and game.get("breed", True):
                parent = int(parent)
                row = data.species[parent]
                if known(parent) and parent not in get and row["is_legendary"] == "0" and row["is_mythical"] == "0":
                    get[parent] = [["breed", data.slug[species]]]
                    changed = True
    if game.get("here"):
        #  An evolved one whose way is not known either.
        for species in sorted(had):
            if species not in get and species not in others:
                get[species] = [["at", "here", "", 0, ""]]
    return get


def main():
    folder, target = sys.argv[1:3]
    os.makedirs(folder, exist_ok=True)
    data = Data(folder)
    games = []
    for game in GAMES:
        found = []
        for version in game["versions"]:
            lists, had = game_lists(data, game, version)
            found.append((version, lists, had, ways_of_version(data, game, version, had)))
        out = []
        for version, lists, had, get in found:
            more = sorted(s for s in get if s not in had)
            if more:
                lists.append(["Also in this game" if lists else "Pokédex", more])
            listed = [s for _, members in lists for s in members]
            records = {}
            for species in listed:
                entries = get.get(species)
                if entries is None:
                    entries = [["version", v["id"]] for v, _, _, theirs in found if species in theirs]
                if not entries and data.species[species]["is_mythical"] == "1":
                    entries = [["at", "event", "", 0, ""]]
                if entries:
                    records[data.slug[species]] = entries
            groups = [
                group.split() for group in ONE_OF.get(game["key"], [])
                if (version["id"], group) not in NOT_ONE_OF and all(slug in records for slug in group.split())
            ]
            out.append({
                "id": version["id"],
                "name": version["name"],
                "lists": [[name, [data.slug[s] for s in members]] for name, members in lists],
                "get": records,
                "one_of": groups,
            })
        games.append({"key": game["key"], "name": game["name"], "versions": out})
    with open(target, "w", encoding="utf-8", newline="\n") as file:
        file.write('{"source":"PokeAPI ' + POKEAPI + ' (Tools/CollectionGen)",\n')
        file.write('"national":' + json.dumps([data.slug[i] for i in sorted(data.slug)], separators=(",", ":")) + ",\n")
        chain = {data.slug[i]: data.slug[int(r["evolves_from_species_id"])] for i, r in sorted(data.species.items()) if r["evolves_from_species_id"]}
        file.write('"evolves_from":' + json.dumps(chain, separators=(",", ":")) + ",\n")
        file.write('"games":[\n')
        for number, game in enumerate(games):
            file.write('{"key":%s,"name":%s,"versions":[\n' % (json.dumps(game["key"]), json.dumps(game["name"])))
            for index, version in enumerate(game["versions"]):
                file.write(json.dumps(version, ensure_ascii=False, separators=(",", ":")))
                file.write(",\n" if index + 1 < len(game["versions"]) else "\n")
            file.write("]}" + (",\n" if number + 1 < len(games) else "\n"))
        file.write("]}\n")


if __name__ == "__main__":
    main()
