#!/usr/bin/env python3
"""
Emerald Autostory generator (part 1: the truck to Roxanne).

The FRLG generator's route engine and story builder
(../../PokemonFRLG/AutoStory/engine.py, story.py) on the pret/pokeemerald
map data (rse_data.py, rse_engine.py), with the story of story_spec_emerald.py.

Writes:
  PokemonRSE_AutoStoryData.h    C++ data for the program (the same types as
                                FRLG's PokemonFRLG_AutoStoryScript.h)
  story.json                    everything, for inspection
  STORY.md                      overview per segment

Usage:
  python3 generate.py --decomp /path/to/pokeemerald --out ./out
"""

import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import rse_data                                     # noqa: E402  (also puts the FRLG folder on sys.path)
import rse_engine                                   # noqa: E402
import story as frlg_story                          # noqa: E402
import story_spec_emerald                           # noqa: E402

#  FRLG's generate.py (this file has the same name): loaded from its path.
import importlib.util                               # noqa: E402
_spec = importlib.util.spec_from_file_location(
    "frlg_generate", os.path.join(HERE, "..", "..", "PokemonFRLG", "AutoStory", "generate.py"))
frlg_generate = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(frlg_generate)

#  The FRLG builder imports Engine/WorldState from engine.py: the same classes.
StoryError = frlg_story.StoryError


class Builder(frlg_story.Builder):
    """The FRLG builder, with the few steps Emerald needs on top."""

    def run_step(self, step, out):
        if step.get("starter_pick"):
            #  The bag on Route 101 (special ChooseStarter): the C++ moves the
            #  cursor to its starter and answers YES.
            out.append({"type": "PRESS", "label": step.get("label", "Starter"), "text": "STARTER",
                        "p0": 1, "p1": 0})
            return
        if "cutscene" in step and step.get("answer") not in (None, "yes"):
            #  Questions answered in this order ("NO,YES"), the last one for
            #  the rest.
            c = step["cutscene"]
            out.append({"type": "CUTSCENE", "label": step.get("label", "Cutscene"), "p0": c[0], "p1": c[1],
                        "text": step["answer"].upper()})
            return
        super().run_step(step, out)
        if "save" in step and out and out[-1]["type"] == "SAVE":
            #  p1 = 1: the party has a Pokemon (the start menu has POKeMON:
            #  the C++ needs to know the rows of the start menu).
            out[-1]["p1"] = 1 if "FLAG_SYS_POKEMON_GET" in self.state.flags else 0


def to_rse(path):
    """The FRLG header writer's output, in the PokemonRSE namespace with the
    script types taken from FRLG."""
    with open(path, newline="") as f:
        text = f.read()
    text = text.replace("Pokemon FRLG Autostory Data", "Pokemon RSE Autostory Data (Emerald)")
    text = text.replace("SerialPrograms/Scripts/PokemonFRLG/AutoStory/generate.py",
                        "SerialPrograms/Scripts/PokemonRSE/AutoStory/generate.py")
    text = text.replace("from the pret/pokefirered map data and story_spec.py",
                        "from the pret/pokeemerald map data and story_spec_emerald.py")
    text = text.replace("PokemonAutomation_PokemonFRLG_AutoStoryData_H", "PokemonAutomation_PokemonRSE_AutoStoryData_H")
    text = text.replace("namespace PokemonFRLG{\r\nnamespace AutoStoryData{",
                        "namespace PokemonRSE{\r\nnamespace AutoStoryData{\r\n\r\n"
                        "using PokemonFRLG::StoryRun;\r\nusing PokemonFRLG::StoryLeg;\r\n"
                        "using PokemonFRLG::StoryStep;\r\nusing PokemonFRLG::StorySegment;\r\n"
                        "using PokemonFRLG::StoryScript;\r\nusing PokemonFRLG::RunKind;\r\n"
                        "using PokemonFRLG::LegEnd;\r\nusing PokemonFRLG::MapPreview;\r\n"
                        "using PokemonFRLG::StepType;")
    with open(path, "w", newline="") as f:
        f.write(text)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--decomp", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--variants", default=",".join(story_spec_emerald.STARTERS))
    args = ap.parse_args()

    decomp = rse_data.Decomp(args.decomp)
    gd = rse_engine.GameData(decomp)
    spec = story_spec_emerald.spec()
    results = {}
    os.makedirs(args.out, exist_ok=True)
    failed = False
    for variant in args.variants.split(","):
        b = Builder(decomp, gd, variant)
        try:
            segs = b.build(spec)
        except StoryError as e:
            print("ERROR: %s" % e, file=sys.stderr)
            failed = True
            continue
        results[variant] = (b.legs, segs)
        steps = sum(len(s["steps"]) for s in segs)
        walk = sum(sum(n * (2 if k == "JUMP" else 1) for d, n, k in l["runs"]) for l in b.legs)
        checked = sum(l["encounter_steps"] + l["trainer_steps"] for l in b.legs)
        print("%-8s %3d segments, %4d steps, %4d legs, %5d tiles walked, %4d checked steps" % (
            variant, len(segs), steps, len(b.legs), walk, checked))
        for w in b.warnings:
            print("  WARNING: %s" % w)
    if failed:
        sys.exit(1)
    with open(os.path.join(args.out, "story.json"), "w") as f:
        json.dump({v: {"legs": [{k: val for k, val in l.items() if k != "points"} for l in legs], "segments": segs}
                   for v, (legs, segs) in results.items()}, f, indent=1)
    header = os.path.join(args.out, "PokemonRSE_AutoStoryData.h")
    frlg_generate.write_cpp(results, header, decomp)
    to_rse(header)
    #  STORY.md: the FRLG writer reads the BULBASAUR variant.
    first = story_spec_emerald.STARTERS[0]
    if first in results:
        frlg_generate.write_markdown({"BULBASAUR": results[first]}, os.path.join(args.out, "STORY.md"), {})
        md = os.path.join(args.out, "STORY.md")
        text = open(md).read().replace("# FRLG Autostory: all segments", "# Emerald Autostory: all segments (TREECKO)")
        text = text.replace("pret/pokefirered", "pret/pokeemerald").replace("`story_spec.py`", "`story_spec_emerald.py`")
        open(md, "w").write(text)


if __name__ == "__main__":
    main()
