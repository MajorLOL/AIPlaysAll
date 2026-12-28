#!/usr/bin/env python3
"""A phone that is not there: what `adb` would say, for the tests of the agent (and of AIPlaysAll's
connection to it). Every call is written to the file in FAKE_ADB_LOG, one line each.

FAKE_SCRCPY_DIR     a folder: scrcpy's server is played too. `adb forward tcp:P ...` writes P there, and
                    `adb shell ... app_process ... com.genymobile.scrcpy.Server ...` listens on P as the server
                    would: its dummy byte, then the H.264 of FAKE_SCRCPY_H264 with scrcpy's framing (see
                    fake_h264.py), silence for the sound, or for control what it is sent, kept in touch.bin.
FAKE_INPUT_FAIL_FILE  while this file is there, `input` is refused as by an Android that takes no touches from a computer."""

import os
import re
import struct
import sys
import zlib


def png(width, height, colour):
    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)
    row = b"\x00" + bytes(colour) * width
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(row * height))
            + chunk(b"IEND", b""))


REFUSED = ("Exception occurred while executing 'swipe':\n"
           "java.lang.SecurityException: Injecting input events requires the caller (or the source of the instrumentation, if any) "
           "to have the INJECT_EVENTS permission.\n"
           "\tat com.android.server.input.InputManagerService.injectInputEventToTarget(InputManagerService.java:900)\n")


def refuses(command):
    path = os.environ.get("FAKE_INPUT_FAIL_FILE")
    return bool(path) and os.path.exists(path) and command.lstrip("{ ").startswith("input ")


SESSION_LINE = re.compile(r"^\{ (.*) ; \} </dev/null 2>&1; echo (\S+) \$\?$")


def session(log, off_file):
    """`adb shell` with no command: a shell that reads its commands, one a line (the agent's
    ShellSession). Each is written to the log as `adb shell <command>` would be. A phone that goes
    off ends it, as it ends a real one."""
    for line in sys.stdin:
        if off_file and os.path.exists(off_file):
            sys.stdout.write("error: device offline\n")
            sys.stdout.flush()
            return 1
        found = SESSION_LINE.match(line.rstrip("\r\n"))
        if not found:
            sys.stdout.write("sh: not a line of the agent: %s\n" % line.strip())
            sys.stdout.flush()
            continue
        command, mark = found.groups()
        if log:
            with open(log, "a", encoding="utf-8") as handle:
                handle.write("shell " + command + "\n")
        code = 0
        if os.environ.get("FAKE_SHELL_FAIL") and command.startswith(os.environ["FAKE_SHELL_FAIL"]):
            sys.stdout.write("Error: the command failed\n")
            code = 1
        if refuses(command):
            sys.stdout.write(REFUSED)
            code = 255
        sys.stdout.write("%s %d\n" % (mark, code))
        sys.stdout.flush()
    return 0


def answer_of(name, default):
    """What the answer is in the environment variable `name`: `default` when it is not set, nothing at all when it says "<empty>" (an environment variable
    that is set to the empty text does not exist on Windows, so a test cannot use that for an answer of nothing)."""
    value = os.environ.get(name, default)
    return "" if value == "<empty>" else value


def from_file(variable, default):
    """The text in the file that the variable names when that file is there (a test changes what the phone says while the agent runs), else the default."""
    path = os.environ.get(variable)
    if path and os.path.exists(path):
        with open(path, encoding="utf-8") as handle:
            return handle.read().rstrip("\n")
    return default


def scrcpy_server(folder, args):
    """scrcpy's server on the phone, as far as the agent sees it through its forward."""
    import socket
    import time
    with open(os.path.join(folder, "forward"), encoding="utf-8") as handle:
        port = int(handle.read().strip())
    listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(("127.0.0.1", port))
    listener.listen(1)
    listener.settimeout(30)
    try:
        connection, _ = listener.accept()
    except OSError:
        return 1
    listener.close()
    connection.sendall(b"\x00")
    try:
        if "control=true" in args:
            while True:
                data = connection.recv(4096)
                if not data:
                    break
                with open(os.path.join(folder, "touch.bin"), "ab") as handle:
                    handle.write(data)
        elif "send_frame_meta=true" in args:
            sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
            import fake_h264
            with open(os.environ["FAKE_SCRCPY_H264"], "rb") as handle:
                stream = fake_h264.packets(handle.read())
            connection.sendall(fake_h264.start_of_video(432, 540))
            pts = 0
            while True:
                for config, key, data in stream:
                    flags = fake_h264.CONFIG if config else (pts | (fake_h264.KEY if key else 0))
                    connection.sendall(struct.pack(">QI", flags, len(data)) + data)
                    if not config:
                        pts += 33333
                        time.sleep(0.033)
        else:
            while True:
                connection.sendall(bytes(19200))
                time.sleep(0.1)
    except OSError:
        pass
    return 0


def main(argv):
    log = os.environ.get("FAKE_ADB_LOG")
    rest = argv[2:] if argv[:1] == ["-s"] else argv
    off_file = os.environ.get("FAKE_ADB_FAIL_FILE")
    if rest == ["shell"]:
        if os.environ.get("FAKE_ADB_FAIL") or (off_file and os.path.exists(off_file)):
            sys.stderr.write("error: device offline\n")
            return 1
        return session(log, off_file)
    if log:
        with open(log, "a", encoding="utf-8") as handle:
            handle.write(" ".join(argv) + "\n")
    args = list(argv)
    if args[:2] == ["-s", args[1] if len(args) > 1 else ""]:
        args = args[2:]
    if os.environ.get("FAKE_ADB_FAIL") or (off_file and os.path.exists(off_file)):
        sys.stderr.write("error: device offline\n")
        return 1
    if args[:1] == ["shell"] and refuses(" ".join(args[1:])):
        sys.stderr.write(REFUSED)
        return 255
    scrcpy = os.environ.get("FAKE_SCRCPY_DIR")
    if scrcpy and args[:1] == ["forward"] and len(args) >= 3 and args[1].startswith("tcp:"):
        with open(os.path.join(scrcpy, "forward"), "w", encoding="utf-8") as handle:
            handle.write(args[1][4:])
        return 0
    if scrcpy and args[:1] == ["shell"] and "com.genymobile.scrcpy.Server" in args:
        return scrcpy_server(scrcpy, args)
    if args[:2] == ["exec-out", "screencap"] and "-p" in args:
        #  Some noise before the picture, as a real adb can give.
        sys.stdout.buffer.write(b"noise\n" + png(48, 96, (200, 30, 30)))
    elif args[:2] == ["exec-out", "screencap"]:
        #  The raw picture: width, height, format (1 = RGBA), colour space, then the pixels.
        sys.stdout.buffer.write(struct.pack("<IIII", 48, 96, 1, 0) + bytes((200, 30, 30, 255)) * (48 * 96))
    elif args[:2] == ["exec-out", "screenrecord"]:
        #  A moving test picture as H.264, when ffmpeg can make one (a test of the whole live pipeline).
        import subprocess
        try:
            return subprocess.call(["ffmpeg", "-loglevel", "error", "-f", "lavfi", "-i", "testsrc=size=270x480:rate=30",
                                    "-t", "20", "-pix_fmt", "yuv420p", "-f", "h264", "-"])
        except FileNotFoundError:
            sys.stderr.write("error: no ffmpeg to make a picture with\n")
            return 1
    elif args[:2] == ["shell", "monkey"]:
        #  The command that starts the game: it does not come back while the game starts (FAKE_MONKEY_HANG), or it fails.
        #  (a test that has to change it while the agent runs puts it in a file: "fail:<what it says>" or "hang:<seconds>")
        monkey = os.environ.get("FAKE_MONKEY_FILE")
        if monkey and os.path.exists(monkey):
            with open(monkey, encoding="utf-8") as handle:
                mode, _, value = handle.read().strip().partition(":")
            if mode == "hang":
                os.environ["FAKE_MONKEY_HANG"] = value
            elif mode == "fail":
                os.environ["FAKE_MONKEY_FAIL"] = value
        if os.environ.get("FAKE_MONKEY_HANG"):
            import time
            time.sleep(float(os.environ["FAKE_MONKEY_HANG"]))
        if os.environ.get("FAKE_MONKEY_FAIL"):
            sys.stderr.write(os.environ["FAKE_MONKEY_FAIL"] + "\n")
            return 1
    elif args[:4] == ["shell", "pm", "list", "packages"]:
        #  The apps that are installed (FAKE_PACKAGES: the lines of the answer, "|" for a new line; a Play Store one and an app of another store when it is not set).
        lines = answer_of("FAKE_PACKAGES", "package:com.nianticlabs.pokemongo.ares|package:com.example.pokemongo.fan|package:com.nianticlabs.pokemongo")
        sys.stdout.write("\n".join(lines.split("|")) + "\n")
    elif args[:3] == ["shell", "dumpsys", "battery"]:
        #  What `dumpsys battery` says (FAKE_BATTERY: the lines of the answer, "|" for a new line; a battery of 31.2 degrees when it is not set).
        lines = answer_of("FAKE_BATTERY", "Current Battery Service state:|  AC powered: false|  USB powered: true|  level: 80|  temperature: 312|  technology: Li-ion")
        sys.stdout.write("\n".join(lines.split("|")) + "\n")
    elif args[:3] == ["shell", "dumpsys", "power"]:
        #  What `dumpsys power` says (FAKE_POWER: the lines of the answer, "|" for a new line; a screen that is on when it is not set).
        #  (a test that has to change it while the agent runs puts the answer in the file FAKE_POWER_FILE)
        lines = answer_of("FAKE_POWER", "POWER MANAGER (power)|Power Manager State:|  mWakefulness=Awake|  mWakefulnessChanging=false")
        lines = from_file("FAKE_POWER_FILE", lines)
        sys.stdout.write("\n".join(lines.split("|")) + "\n")
    elif args[:3] == ["shell", "dumpsys", "window"]:
        #  What `dumpsys window` says (FAKE_WINDOW: the lines of the answer, "|" for a new line; no lock screen when it is not set).
        #  (and in FAKE_WINDOW_FILE when it has to change while the agent runs)
        lines = answer_of("FAKE_WINDOW", "WINDOW MANAGER POLICY STATE (dumpsys window policy)|  mKeyguardShowing=false|  mCurrentFocus=Window{1 u0 com.nianticlabs.pokemongo}")
        lines = from_file("FAKE_WINDOW_FILE", lines)
        sys.stdout.write("\n".join(lines.split("|")) + "\n")
    elif args[:3] == ["shell", "wm", "dismiss-keyguard"]:
        pass
    elif args[:3] == ["shell", "wm", "size"] and len(args) == 4:
        #  `wm size WxH` and `wm size reset`: the override is kept in the file FAKE_WM_FILE when there is one (an empty file: no override).
        path = os.environ.get("FAKE_WM_FILE")
        if path:
            with open(path, "w", encoding="utf-8") as handle:
                handle.write("" if args[3] == "reset" else args[3])
    elif args[:2] == ["shell", "wm"]:
        #  What `wm size` says: the screen of the phone and, when it was changed, the override (the file FAKE_WM_FILE says it when there is one).  The lines
        #  end with \n, or with \r\n as an adb through a terminal ends them when FAKE_CRLF is set (written as bytes: the same on every system).
        path = os.environ.get("FAKE_WM_FILE")
        if path and os.path.exists(path):
            with open(path, encoding="utf-8") as handle:
                override = handle.read().strip()
            text = "Physical size: 1080x2340\n" + ("Override size: %s\n" % override if override else "")
        else:
            text = "Physical size: 1080x2340\nOverride size: 1000x2200\n"
        if os.environ.get("FAKE_CRLF"):
            text = text.replace("\n", "\r\n")
        sys.stdout.buffer.write(text.encode())
    elif args[:3] == ["shell", "getprop", "ro.product.model"]:
        sys.stdout.write("FakePhone\n")
    elif args[:3] == ["shell", "getprop", "ro.build.version.release"]:
        sys.stdout.write("14\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
