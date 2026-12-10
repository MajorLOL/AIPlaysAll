#!/usr/bin/env python3
"""
Writes a made-up SerialPrograms.log for log_video_check.py and
frlg_storygen log-video-check to read (the CI has no real log): cameras
started, d-pad presses with the walk seen finished a little later (a
picture that falls behind a little more each hour), frame counts, a byte
order mark, mixed line ends and a line that is not UTF-8 text.

  python3 make_video_log.py <out.log> <seed>
"""
import datetime
import random
import sys

rng = random.Random(int(sys.argv[2]))
out = open(sys.argv[1], "w", newline="", encoding="utf-8")
t = datetime.datetime(2026, 12, 8, 23, 10, 5, 123456)


def line(body, end="\r\n"):
    out.write(t.strftime("%Y-%m-%d %H:%M:%S.%f") + " - [Program]: " + body + end)


out.write("﻿")
for camera in range(3):
    line("Starting Camera: HD60 X")
    lag = 0.0
    for _ in range(rng.randint(300, 900)):
        t += datetime.timedelta(microseconds=rng.randint(5_000_000, 40_000_000))
        lag += rng.uniform(0, 0.02) * camera
        direction = rng.choice(["left", "right", "up", "down"])
        tiles = rng.choice([2, 3, 4])
        hold = tiles * 130
        line("issue_dpad(): %s, delay = 0ms, hold = %dms" % (direction, hold), rng.choice(["\r\n", "\n"]))
        t += datetime.timedelta(microseconds=int((hold + 200 + lag + rng.gauss(0, 15)) * 1000))
        seen = tiles if rng.random() > 0.05 else tiles - 1
        line("Walked %s: %d of %d - ok" % (direction if rng.random() > 0.03 else "up", seen, tiles))
        if rng.random() < 0.05:
            line("VideoSource::report_source_frame(): Count = %s" % format(rng.choice([3600, 3601, 3599, 3480, 3589]), ","))
        if rng.random() < 0.01:
            out.write("not a log line \xe9\n")
out.close()
