#!/usr/bin/env python3
"""Keeps std::thread and std::async out of the code of the phone and the stream.

    check_threads.py

On Windows, Qt 6.9 and newer can mix up a thread that ends with one of its own
(QTBUG-131892), and then a Stop hangs for good. These files start their threads as
a PoolThread (AIPlaysAll_PoolThread.h), which never ends. A file that is changed
over to it gets a line in FILES.

Exit code 0: everything is right.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE = os.path.join(ROOT, "SerialPrograms", "Source", "AIPlaysAll")

#  AIPlaysAll_<name>.cpp and .h, as far as they exist.
FILES = (
    # The phone
    "Mobile", "PhoneUsb", "PhoneView", "PokemonGoBot", "PokemonGoLoop", "PokemonGoPhone",
    # The stream
    "Commentary", "DirectStream", "DirectStreamScene", "Speaker", "StreamPanel",
    "TwitchChannel", "TwitchStream",
    # The picture of a 3DS
    "3DSLink", "3DSLive",
)

#  (std::thread::id and std::this_thread start nothing.)
LOOSE = re.compile(r"\bstd::(?:thread\b(?!\s*::)|jthread\b|async\b)")


def loose_threads(text):
    """The numbers of the lines that use one, comments left out."""
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group().count("\n"), text, flags=re.DOTALL)
    return [n for n, line in enumerate(text.split("\n"), 1) if LOOSE.search(line.split("//")[0])]


def self_check():
    assert loose_threads("a\nstd::thread x([]{});\n") == [2]
    assert loose_threads("auto y = std::async(std::launch::async, f);") == [1]
    assert loose_threads("std::vector<std::thread> many;\nstd::jthread z;") == [1, 2]
    assert loose_threads("std::thread::id id = std::this_thread::get_id();") == []
    assert loose_threads("//  as std::thread\n/* std::thread\n */ PoolThread a;") == []


def main():
    self_check()
    wrong = 0
    for name in FILES:
        found = False
        for ending in (".h", ".cpp"):
            path = os.path.join(SOURCE, "AIPlaysAll_" + name + ending)
            if not os.path.exists(path):
                continue
            found = True
            with open(path, encoding="utf-8") as file:
                text = file.read()
            shown = os.path.relpath(path, ROOT).replace(os.sep, "/")
            for line in loose_threads(text):
                wrong += 1
                print(f"::error file={shown},line={line}::A thread of its own: use PoolThread (AIPlaysAll_PoolThread.h)")
        if not found:
            wrong += 1
            print(f"::error::AIPlaysAll_{name} is gone: change FILES in .github/scripts/check_threads.py")
    if wrong:
        print(f"{wrong} places are not right. Why: see AIPlaysAll_PoolThread.h.")
        return 1
    print(f"No loose threads in the code of the phone and the stream ({len(FILES)} parts).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
