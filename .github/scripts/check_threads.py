#!/usr/bin/env python3
"""Keeps std::thread and std::async out of the program.

    check_threads.py

On Windows, Qt 6.9 and newer can mix up a thread that ends with one of its own
(QTBUG-131892), and then a Stop hangs for good. Work that needs a thread of its own
starts it as a PoolThread (AIPlaysAll_PoolThread.h), which never ends; other work goes
on a pool of GlobalThreadPools.h.

Exit code 0: everything is right.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FOLDERS = ("Common", "SerialPrograms/Source")
ENDINGS = (".cpp", ".h", ".tpp", ".mm")

#  These may have one. The first two are the wrapper that knows about the fault; the others
#  are tests in the folders of Pokemon Automation, which the program itself never runs.
LEFT_OUT = (
    "Common/Cpp/Concurrency/Backends/Thread_StdThread.tpp",
    "Common/Cpp/Concurrency/Backends/Thread_StdThreadDetach.tpp",
    "Common/Cpp/Concurrency/VirtualClock_Tests.cpp",
    "Common/Cpp/ListenerSet.cpp",
    "Common/Cpp/Sockets/Sockets_Tests.cpp",
    "SerialPrograms/Source/CommonFramework/AudioPipeline/SinkPipeline_Tests.cpp",
)

TEXT = re.compile(r'"(?:\\.|[^"\\])*"')
#  (std::thread::id and std::this_thread start nothing.)
LOOSE = re.compile(r"\bstd::(?:thread\b(?!\s*::)|jthread\b|async\b)")


def loose_threads(text):
    """The numbers of the lines that use one, comments and texts left out."""
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group().count("\n"), text, flags=re.DOTALL)
    return [n for n, line in enumerate(text.split("\n"), 1) if LOOSE.search(TEXT.sub('""', line).split("//")[0])]


def self_check():
    assert loose_threads("a\nstd::thread x([]{});\n") == [2]
    assert loose_threads("auto y = std::async(std::launch::async, f);") == [1]
    assert loose_threads("std::vector<std::thread> many;\nstd::jthread z;") == [1, 2]
    assert loose_threads("std::thread::id id = std::this_thread::get_id();") == []
    assert loose_threads("//  as std::thread\n/* std::thread\n */ PoolThread a;") == []
    assert loose_threads('say("no std::thread, \\"std::async\\"");') == []
    assert loose_threads('say("http://x"); std::thread y;') == [1]


def files():
    for folder in FOLDERS:
        for where, _, names in os.walk(os.path.join(ROOT, folder)):
            for name in names:
                if name.endswith(ENDINGS):
                    path = os.path.join(where, name)
                    yield path, os.path.relpath(path, ROOT).replace(os.sep, "/")


def main():
    self_check()
    wrong = 0
    seen = 0
    left_out = set()
    for path, shown in files():
        seen += 1
        with open(path, encoding="utf-8", errors="replace") as file:
            lines = loose_threads(file.read())
        if shown in LEFT_OUT:
            if lines:
                left_out.add(shown)
            continue
        for line in lines:
            wrong += 1
            print(f"::error file={shown},line={line}::A thread of its own: use PoolThread (AIPlaysAll_PoolThread.h)")
    for shown in LEFT_OUT:
        if shown not in left_out:
            wrong += 1
            print(f"::error::{shown} has none any more: take it off LEFT_OUT in .github/scripts/check_threads.py")
    if wrong:
        print(f"{wrong} places are not right. Why: see AIPlaysAll_PoolThread.h.")
        return 1
    print(f"No loose threads in {seen} files.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
