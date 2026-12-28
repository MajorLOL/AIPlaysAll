#!/usr/bin/env python3
"""A phone's live H.264 that is not there, for the tests: what scrcpy's server sends with its own framing
(GET /v1/video.h264), made from a file of plain H.264 (Annex B, with an access unit delimiter before each picture,
as `ffmpeg ... -x264-params aud=1 -f h264` writes it). Instead of the relay of scrcpy's server.

    python fake_h264.py <file.h264>

First the codec (b"h264"), then that a video starts (12 bytes: bit 63, width, height), then the SPS and PPS as a
config packet (bit 62), then each picture as a packet (bit 61 on a key frame), again and again from the start.

FAKE_H264_DELAY     seconds between the pictures (0.033)
FAKE_H264_LOOPS     how often the file is sent (0: go on)
FAKE_H264_SIZE      "WxH" that the video says it is (432x540)
FAKE_H264_FAIL      say this on the error output and end at once
FAKE_H264_LOG       a line is added to this file each time it starts
"""

import os
import struct
import sys
import time

SESSION = 1 << 31               #  (of the first 32 bits)
CONFIG = 1 << 62
KEY = 1 << 61


def start_of_video(width, height):
    """What scrcpy's server sends before the packets: the codec, and that a video of this size starts."""
    return b"h264" + struct.pack(">III", SESSION, width, height)


def nal_units(data):
    """(start, end, type) of each NAL unit after a 3- or 4-byte start code."""
    found = []
    i = 0
    while True:
        at = data.find(b"\x00\x00\x01", i)
        if at < 0:
            break
        found.append(at + 3)
        i = at + 3
    units = []
    for n, start in enumerate(found):
        end = found[n + 1] - 3 if n + 1 < len(found) else len(data)
        if end > start and data[end - 1] == 0:
            end -= 1           #  (the zero of a 4-byte start code belongs to the next one)
        units.append((start, end, data[start] & 0x1F))
    return units


def packets(data):
    """[(config, key, bytes)]: SPS and PPS together as config, and each access unit (from one delimiter to the next)."""
    out = []
    unit = []
    for start, end, kind in nal_units(data):
        nal = b"\x00\x00\x00\x01" + data[start:end]
        if kind == 9:              #  access unit delimiter: a new picture
            if unit:
                out.append(unit)
            unit = []
            continue
        unit.append((kind, nal))
    if unit:
        out.append(unit)
    result = []
    for unit in out:
        config = b"".join(nal for kind, nal in unit if kind in (7, 8))
        rest = b"".join(nal for kind, nal in unit if kind not in (7, 8))
        if config:
            result.append((True, False, config))
        if rest:
            result.append((False, any(kind == 5 for kind, _ in unit), rest))
    return result


def main(argv):
    log = os.environ.get("FAKE_H264_LOG")
    if log:
        with open(log, "a", encoding="utf-8") as handle:
            handle.write("start\n")
    if os.environ.get("FAKE_H264_FAIL"):
        sys.stderr.write(os.environ["FAKE_H264_FAIL"] + "\n")
        return 1
    with open(argv[0], "rb") as handle:
        stream = packets(handle.read())
    width, height = (int(v) for v in os.environ.get("FAKE_H264_SIZE", "432x540").split("x"))
    delay = float(os.environ.get("FAKE_H264_DELAY", "0.033"))
    loops = int(os.environ.get("FAKE_H264_LOOPS", "0"))
    out = sys.stdout.buffer
    out.write(start_of_video(width, height))
    pts = 0
    loop = 0
    #  Paced by the clock, not by the sleeps: a sleep can take longer than asked (macOS in CI, 12 December 2026:
    #  8 pictures a second came instead of 30, each in a read of its own). A picture that is late goes at once.
    sent = 0
    start = time.monotonic()
    while loops == 0 or loop < loops:
        loop += 1
        for config, key, data in stream:
            flags = CONFIG if config else (pts | (KEY if key else 0))
            out.write(struct.pack(">QI", flags, len(data)) + data)
            out.flush()
            if not config:
                pts += 33333
                sent += 1
                ahead = start + sent * delay - time.monotonic()
                if ahead > 0:
                    time.sleep(ahead)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except BrokenPipeError:
        sys.exit(0)
