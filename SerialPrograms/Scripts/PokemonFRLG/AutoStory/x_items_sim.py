#!/usr/bin/env python3
"""
X items instead of training levels (the AutoStory option "X items instead
of training", experimental): which X items to use in which big fight, and
how far the level targets come down with them.

battle_sim.py's battles, with the lead's X items used the way the program
uses them (PokemonFRLG_AutoStoryBattle.cpp): only against one chosen
Pokemon of the trainer's party (the one that hurts the lead least), one
item a turn while the lead's HP is above half, then the usual moves. A turn
spent on an item is a free hit for the foe, so used against every Pokemon
they lose more fights than they win (tried: Charmander needs about the same
levels, Bulbasaur and Squirtle more).

For each training of story_spec.LEVELS from Erika on (the X items are sold
on the 5th floor of the Celadon Department Store, so nothing before Erika),
it finds the lowest level at which every big fight up to the next training
is won at least "--want" of the time, each with the best plan: no item, or
one of PLANS against one of the trainer's Pokemon. Never above the planned
level. The League is left out: there the whole team plays and switches,
and a switch loses the boosts.

Prints story_spec.LEVELS_X and X_ITEM_PLANS, and the C++ table of
PokemonFRLG_AutoStoryXItems.h (paste them in by hand: the story buys the
items of X_ITEM_PLANS, the program uses them by the C++ table).

The values in the repository: --runs 200 --want 0.7 (about 7 minutes on
four cores).

Usage: python3 x_items_sim.py --decomp /path/to/pokefirered [--runs 300] [--want 0.7]
"""

import argparse
import inspect
import multiprocessing
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import battle_sim as B             # noqa: E402
from story_spec import LEVELS      # noqa: E402

#  The plans tried: the letters are the items in the order they are used
#  (S X SPECIAL, A X ATTACK, P X SPEED, D X DEFEND; story_x_item_name() in
#  the C++).
LETTER = {"S": "ITEM_X_SPECIAL", "A": "ITEM_X_ATTACK", "P": "ITEM_X_SPEED", "D": "ITEM_X_DEFEND"}
PLANS = ["SS", "SSP", "SSSS", "AA", "AAP", "SSD"]
KEYS = ["ERIKA", "KOGA", "SABRINA", "BLAINE", "GIOVANNI"]
#  A plan must win this much more often than no items at all.
BETTER_BY = 0.03

_DATA = None


def _battle_with_target():
    """battle_sim.battle(), the X items used only against party[target]."""
    src = inspect.getsource(B.battle)
    src = src.replace("def battle(data, lead, party, items, rng, max_turns=200, smart=True, setup=(), heals=None):",
                      "def battle_target(data, lead, party, items, rng, max_turns=200, smart=True, setup=(), "
                      "heals=None, target=-1):")
    src = src.replace("for spec in party:", "for _index, spec in enumerate(party):")
    src = src.replace("player_item(lead, setup, heals)", "(player_item(lead, setup, heals) if _index == target else None)")
    ns = dict(vars(B))
    exec(src, ns)
    return ns["battle_target"]


BATTLE_TARGET = _battle_with_target()


def win_rate(data, starter, level, trainer, runs, cut, plan, target):
    t = data.trainers[trainer]
    specs = data.parties[t["party"]]
    species, moves = B.lead_moves(data, "SPECIES_" + starter, level, cut_at=level if cut else None)
    rng = random.Random(level * 1000 + target)
    setup = [LETTER[c] for c in plan]
    wins = 0
    for _ in range(runs):
        lead = B.Mon(data, species, level, moves, B.random_ivs(rng), rng.choice(B.NATURES))
        party = [B.trainer_mon(data, p) for p in specs]
        if BATTLE_TARGET(data, lead, party, t["items"], rng, smart=t["smart"], setup=setup, target=target):
            wins += 1
    return wins / runs


def best_plan(args):
    """(rate, plan, target species slug) at this level; plan "" = no item."""
    starter, level, trainer, runs, cut = args
    data = _DATA
    none = win_rate(data, starter, level, trainer, runs, cut, "", -1)
    best = (none, "", "")
    specs = data.parties[data.trainers[trainer]["party"]]
    for target, spec in enumerate(specs):
        for plan in PLANS:
            rate = win_rate(data, starter, level, trainer, runs, cut, plan, target)
            if rate > best[0] + (BETTER_BY if best[1] == "" else 0):
                best = (rate, plan, spec["species"][8:].lower().replace("_", "-"))
    return best


def _init(decomp):
    global _DATA
    _DATA = B.Data(decomp)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--decomp", required=True)
    ap.add_argument("--runs", type=int, default=300)
    ap.add_argument("--want", type=float, default=0.7)
    ap.add_argument("--below", type=int, default=12, help="how far below the plan to look")
    args = ap.parse_args()
    data = B.Data(args.decomp)
    keys_order = [k for k, _, _ in B.FIGHTS]
    levels_x = {}
    table = []
    with multiprocessing.Pool(initializer=_init, initargs=(args.decomp,)) as pool:
        for starter in ["BULBASAUR", "SQUIRTLE", "CHARMANDER"]:
            for key in KEYS:
                fights = [(label, tr.format(rival=B.RIVAL[starter])) for k, label, tr in B.FIGHTS if k == key]
                planned = LEVELS[key][starter]
                cut = keys_order.index(key) >= keys_order.index(B.CUT_AT_KEY)
                found = None
                for level in range(max(5, planned - args.below), planned + 1):
                    plans = pool.map(best_plan, [(starter, level, tr, args.runs, cut) for _, tr in fights])
                    if all(rate >= args.want for rate, _, _ in plans) or level == planned:
                        found = (level, plans)
                        break
                level, plans = found
                if level < planned:
                    levels_x.setdefault(key, {})[starter] = level
                print("%-10s %-8s planned %2d  with X items %2d" % (starter, key, planned, level), flush=True)
                for (label, _), (rate, plan, species) in zip(fights, plans):
                    print("    %-22s %3d%%  %s" % (label, round(rate * 100),
                                                     ("%s against %s" % (plan, species)) if plan else "no item"))
                    if plan:
                        table.append((starter, label, species, plan))
    print()
    print("LEVELS_X = {")
    for key in KEYS:
        if key in levels_x:
            print("    %-10s %s," % ('"%s":' % key, "{" + ", ".join('"%s": %d' % kv for kv in levels_x[key].items()) + "}"))
    print("}")
    print()
    print("X_ITEM_PLANS = {")
    for starter in ["BULBASAUR", "SQUIRTLE", "CHARMANDER"]:
        print('    "%s": [' % starter)
        for st, label, species, plan in table:
            if st == starter:
                print('        ("%s", "%s", "%s"),' % (label, species, plan))
        print("    ],")
    print("}")
    print()
    for starter, label, species, plan in table:
        print('    {"%s", "%s", "%s", "%s"},' % (starter, label, species, plan))


if __name__ == "__main__":
    main()
