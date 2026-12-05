#!/usr/bin/env python3
"""Turn a tester's picture into a test case of TesterPictures.

    python3 add_picture.py FRLG/save-hang-slow-text ErrorDumps/StoryFailed_2026-12-04.png \
        --why "..." --from "external tester, Discord, 4 Dec 2026" --fixed-in "#273" \
        --check frlg_yes_arrow=true --check frlg_no_arrow=false

    python3 add_picture.py FRLG/growl-as-flail Video.mp4 --at -2.5 \
        --check 'frlg_fight_moves=["GROWL","TACKLE","",""]'

The source is a picture (ErrorDumps/*.png, a frame the program saved) or a
video (the Video.mp4 of a debug report): --at is the second to take, from the
start, or from the end when negative (default: the last frame). Videos need
ffmpeg. The picture is kept as PNG next to the case.

It refuses a picture that is not 16:9: that is a screenshot of the program's
window or of a part of it, and the readers look at whole capture frames. A
Pokemon GO case (GO/<what-went-wrong>) is a screenshot of the phone instead,
upright, as the bot keeps it (PokemonGo/pictures/g_stuck.png and the others):

    python3 add_picture.py GO/stuck-on-gift PokemonGo/pictures/g_send_stuck.png \
        --check go_gift_screen=true --check go_map=false
Without --check it writes the case with every check set to null: fill in
what a person sees on the picture before committing (the test fails on null).

Only pictures a tester sent for a report and agreed to share go in here.
"""

import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))

CHECKS = [
    "black_screen",
    "frlg_white_dialog",
    "frlg_selection_dialog",
    "frlg_yes_arrow",
    "frlg_no_arrow",
    "frlg_battle_menu",
    "frlg_battle_dialog",
    "frlg_battle_text_box",
    "frlg_option_menu",
    "frlg_fight_moves",
]

#  The checks of a Pokemon GO case (GO/...): the readers of the bot of the phone.
GO_CHECKS = [
    "go_map",
    "go_encounter",
    "go_dimmed",
    "go_stop_spun",
    "go_bag_full",
    "go_gift_screen",
    "go_quest_gold",
    "go_versus",
    "go_fight_hud",
]

VIDEO_EXTENSIONS = (".mp4", ".mkv", ".mov", ".avi", ".webm")


def png_size(path):
    with open(path, "rb") as f:
        head = f.read(24)
    if head[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    return struct.unpack(">II", head[16:24])


def frame_from(source, at, out_png):
    """Write the frame of "source" (picture or video) as PNG to out_png."""
    is_video = source.lower().endswith(VIDEO_EXTENSIONS)
    if not is_video and source.lower().endswith(".png") and at is None:
        shutil.copyfile(source, out_png)
        return
    if shutil.which("ffmpeg") is None:
        sys.exit("ffmpeg is needed for a video or a picture that is not PNG.")
    command = ["ffmpeg", "-v", "error", "-y"]
    if is_video:
        if at is None:
            command += ["-sseof", "-0.2"]
        elif at < 0:
            command += ["-sseof", str(at)]
        else:
            command += ["-ss", str(at)]
    command += ["-i", source, "-frames:v", "1", out_png]
    subprocess.run(command, check=True)


def parse_check(text):
    if "=" not in text:
        sys.exit(f"--check {text}: write it as name=value, e.g. frlg_yes_arrow=true")
    name, value = text.split("=", 1)
    if name not in CHECKS:
        sys.exit(f"Unknown check {name}; there are: {', '.join(CHECKS)}")
    try:
        return name, json.loads(value)
    except json.JSONDecodeError:
        sys.exit(f"--check {text}: the value is not JSON (true, false, \"text\", [...], {{...}}).")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("name", help="the case, under TesterPictures: <game>/<what-went-wrong>")
    parser.add_argument("source", help="the picture or the video")
    parser.add_argument("--at", type=float, default=None, help="second of the video (negative: from the end)")
    parser.add_argument("--why", default="", help="what went wrong, and in which build")
    parser.add_argument("--from", dest="source_of", default="", help="who sent it and when (no tester names unless they asked)")
    parser.add_argument("--fixed-in", default="", help="the PR of the fix, e.g. #273")
    parser.add_argument("--check", action="append", default=[], help="name=value, as many as needed")
    parser.add_argument("--force", action="store_true", help="overwrite a case that exists")
    args = parser.parse_args()

    case = os.path.join(HERE, args.name)
    json_path = case + ".json"
    png_path = case + ".png"
    if os.path.exists(json_path) and not args.force:
        sys.exit(f"{json_path} exists; --force to overwrite.")
    os.makedirs(os.path.dirname(case), exist_ok=True)

    with tempfile.TemporaryDirectory() as scratch:
        frame = os.path.join(scratch, "frame.png")
        frame_from(args.source, args.at, frame)
        size = png_size(frame)
        if size is None:
            sys.exit("The frame could not be read as PNG.")
        width, height = size
        phone = args.name.replace("\\", "/").startswith("GO/")
        if phone and width >= height:
            sys.exit(
                f"The picture is {width} x {height}: a Pokemon GO case is a screenshot of the phone, "
                "upright (PokemonGo/pictures/ of the program's user files)."
            )
        if not phone and abs(width / height - 16 / 9) > 0.01:
            sys.exit(
                f"The picture is {width} x {height}, not 16:9: it looks like a screenshot of the "
                "program's window. Use the ErrorDumps picture or the debug report's Video.mp4."
            )
        shutil.copyfile(frame, png_path)

    checks = dict(parse_check(text) for text in args.check)
    if not checks:
        checks = {name: None for name in (GO_CHECKS if phone else CHECKS)}
    data = {
        "why": args.why,
        "from": args.source_of,
        "fixed_in": args.fixed_in,
        "checks": checks,
    }
    with open(json_path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, indent=4, ensure_ascii=False)
        f.write("\n")
    megabytes = os.path.getsize(png_path) / 1e6
    print(f"Wrote {os.path.relpath(png_path, HERE)} ({width} x {height}, {megabytes:.1f} MB) and {os.path.relpath(json_path, HERE)}.")
    if any(value is None for value in checks.values()):
        print("Fill in each check (or remove it) before committing: null fails the test.")


if __name__ == "__main__":
    main()
