#!/usr/bin/env python3
"""
Records every route search of the Python FRLG AutoStory generator, so the C++
port of engine.py can do the same searches and be compared with it.

Runs generate.py as usual (same arguments), with Engine.route() wrapped: each
call writes the world state, the question and the answer to a JSON-lines file.

  python3 trace_engine.py --trace routes.jsonl --decomp /path/to/pokefirered \
      --out /tmp/out --no-images

Lines:
  {"state": N, "value": {...}}       a world state (written once, when it changes)
  {"q": {...}, "a": [...] or null}   a route search under the last state

The C++ side (frlg_storygen check-routes routes.jsonl) prints the answer in
the same canonical form (json.dumps with sort_keys and no spaces), so a
search is the same when the two strings are.
"""

import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GENERATOR = os.path.normpath(os.path.join(HERE, "..", "..", "..", "Scripts", "PokemonFRLG", "AutoStory"))
sys.path.insert(0, GENERATOR)

import engine       # noqa: E402
import generate     # noqa: E402


def canon(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"))


def state_json(st):
    def tiles(d):
        return {mid: sorted([x, y] for (x, y) in s) for mid, s in d.items() if s}
    return {
        "flags": sorted(st.flags),
        "vars": {k: int(v) for k, v in st.vars.items()},
        "defeated": sorted([m, k] for (m, k) in st.defeated),
        "object_overrides": st.object_overrides,
        "tile_overrides": {mid: sorted([x, y, ov] for (x, y), ov in d.items()) for mid, d in st.tile_overrides.items()},
        "abilities": {k: bool(v) for k, v in st.abilities.items()},
        "extra_blocked": tiles(st.extra_blocked),
        "cut_done": tiles(st.cut_done),
        "smash_done": tiles(getattr(st, "smash_done", {})),
        "ice_cracked": tiles(getattr(st, "ice_cracked", {})),
        "map_vars": st.map_vars,
        "repel_left": st.repel_left,
    }


def edge_json(edge):
    out = {}
    for k, v in edge.items():
        if isinstance(v, set):
            v = sorted(v)
        elif isinstance(v, tuple):
            v = list(v)
        out[k] = v
    return out


def main():
    ap = argparse.ArgumentParser(add_help=False)
    ap.add_argument("--trace", required=True)
    args, rest = ap.parse_known_args()
    f = open(args.trace, "w")
    last = {"state": None, "n": -1, "calls": 0}
    original = engine.Engine.route

    def route(self, start, goals, start_facing=None, max_nodes=2_000_000, allowed_maps=None):
        s = canon(state_json(self.state))
        if s != last["state"]:
            last["state"] = s
            last["n"] += 1
            f.write('{"state":%d,"value":%s}\n' % (last["n"], s))
        if isinstance(goals, engine.MapGoals):
            g = {"maps": sorted(goals.maps)}
        else:
            g = {"tiles": sorted({(t[0], t[1], t[2]) for t in goals})}
        q = {
            "start": list(start), "goals": g, "facing": start_facing, "max_nodes": max_nodes,
            "allowed": sorted(allowed_maps) if allowed_maps is not None else None,
        }
        result = original(self, start, goals, start_facing, max_nodes, allowed_maps)
        a = None if result is None else [[edge_json(e), list(n)] for e, n in result]
        f.write('{"q":%s,"a":%s}\n' % (canon(q), canon(a)))
        last["calls"] += 1
        return result

    engine.Engine.route = route
    sys.argv = [os.path.join(GENERATOR, "generate.py")] + rest
    try:
        generate.main()
    finally:
        f.close()
        print("trace: %d route searches, %d world states" % (last["calls"], last["n"] + 1), file=sys.stderr)


if __name__ == "__main__":
    main()
