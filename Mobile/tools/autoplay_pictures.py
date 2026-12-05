#!/usr/bin/env python3
"""Makes the pictures of docs/GO-AUTOPLAY-STEPS.md from the pictures a real run saved.

python3 tools/autoplay_pictures.py <the program's PokemonGo/pictures folder>

Takes the screen of each step (SHOT and MORE of autoplay_guide.py) from the g_*.png pictures that the
program saved during a run, makes it small (400 pixels wide, JPEG) and paints black what is private: the clock
and status bar, the name and photo of a PokéStop (they tell where the player is), the trainer's avatar
and name on the map, and the names and avatars of friends. Writes docs/images/go-autoplay/<name>.jpg;
then run tools/autoplay_guide.py.

Only pictures that the program saved of a real screen. Look at every result before committing it: a
name in a place that is not painted black below stays readable.
"""
import os
import sys

import cv2

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import autoplay_guide as AG  # noqa: E402

WIDTH = 400
STATUS = (0.0, 0.0, 1.0, 0.035)          # the phone's clock and icons
TRAINER = (0.0, 0.86, 0.27, 1.0)        # the trainer's avatar, level and name at the bottom left of the map
STOP_NAME = (0.04, 0.06, 0.78, 0.115)    # the name of the PokéStop on the Team GO Rocket screens
STOP = [(0.02, 0.06, 0.8, 0.21), (0.24, 0.27, 0.76, 0.69)]   # the name and the photo on the screen of a stop
FRIENDS = [(0.04, 0.17, 0.26, 0.38), (0.0, 0.46, 1.0, 1.0)]  # your avatar and the rows of friends
PROFILE = [(0.0, 0.0, 1.0, 0.5)]         # a friend's avatar
MAP_PICTURES = ("g_map_none", "g_pokemon_kaart", "g_look1", "g_look2", "g_stuck")

# What is painted black, by picture (parts of the picture: x0, y0, x1, y1); every picture also loses its status bar.
COVER = {
    "g_gifts_start": FRIENDS,
    "g_friend_profile": PROFILE,
    "g_rocket": [STOP_NAME],
    "g_rocket_s0": [STOP_NAME],
    "g_pokemon_na_tik": STOP,
}


def cover(img, box):
    """Paints a part of the picture black."""
    h, w = img.shape[:2]
    x0, y0, x1, y1 = int(box[0] * w), int(box[1] * h), int(box[2] * w), int(box[3] * h)
    img[y0:y1, x0:x1] = 0


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    folder = sys.argv[1]
    os.makedirs(AG.IMAGES, exist_ok=True)
    names = list(dict.fromkeys(list(AG.SHOT.values()) + [x for v in AG.MORE.values() for x in v]))
    for name in names:
        img = cv2.imread(os.path.join(folder, name + ".png"))
        if img is None:
            print(f"{name}.png: not in {folder} - skipped")
            continue
        boxes = [STATUS] + COVER.get(name, []) + ([TRAINER] if name in MAP_PICTURES else [])
        for box in boxes:
            cover(img, box)
        h, w = img.shape[:2]
        img = cv2.resize(img, (WIDTH, round(h * WIDTH / w)), interpolation=cv2.INTER_AREA)
        cv2.imwrite(os.path.join(AG.IMAGES, name + ".jpg"), img, [cv2.IMWRITE_JPEG_QUALITY, 80])
        print(f"{name}.jpg")
    return 0


if __name__ == "__main__":
    sys.exit(main())
