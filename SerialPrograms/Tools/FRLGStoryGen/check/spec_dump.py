#!/usr/bin/env python3
"""
Writes story_spec.spec() of the Python generator as JSON lines, so the C++
port of the story (frlg_storygen check-spec) can be compared with it:

  python3 spec_dump.py spec.jsonl
  python3 spec_dump.py --emerald spec.jsonl    (story_spec_emerald.py)

Line 1 is "initial_state", then one line per segment, each as
json.dumps(value, separators=(",", ":")): keys in their own order, so the
C++ has to build every object in the same order as the Python does.
"""

import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "..", "Scripts", "PokemonFRLG", "AutoStory")))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "..", "Scripts", "PokemonRSE", "AutoStory")))


def main():
    args = sys.argv[1:]
    if args and args[0] == "--emerald":
        import story_spec_emerald as story_spec   # noqa: E402
        args = args[1:]
    else:
        import story_spec   # noqa: E402
    spec = story_spec.spec()
    with open(args[0], "w", newline="\n") as f:
        f.write(json.dumps(spec["initial_state"], separators=(",", ":")) + "\n")
        for seg in spec["segments"]:
            f.write(json.dumps(seg, separators=(",", ":")) + "\n")
    print("%d segments" % len(spec["segments"]), file=sys.stderr)


if __name__ == "__main__":
    main()
