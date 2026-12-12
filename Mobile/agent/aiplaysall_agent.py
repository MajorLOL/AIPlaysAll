#!/usr/bin/env python3
"""AIPlaysAll agent: the hands and eyes of an Android phone, for a Raspberry Pi.

AIPlaysAll (the program on the computer) does the thinking: it looks at the picture of the phone and
decides where to tap. This small program on the Raspberry Pi, that has the phone on a USB cable, does
only what it is asked: a picture of the screen, a tap, a swipe, a key. It is the "microcontroller" of a
phone, the way a Pico is that of a Nintendo Switch.

It speaks HTTP with JSON, on the local network, and wants a token (made the first time it starts, kept
in ~/.aiplaysall-agent/token) in the header "Authorization: Bearer <token>". What it can do is the list of
the endpoints below, and the arguments are checked before an `adb` command is made (on the Pi a list of
arguments, never a line for a shell; on the phone only checked numbers, key names and plain text). The
taps, swipes and keys go through one `adb shell` that stays open (ShellSession): faster than a new one each.

    GET  /  or  /status                 a page for a browser on the network: what runs, the screen, today's
                                        counters (no token for the page itself; it asks for the token and
                                        reads the endpoints below with it)
    GET  /v1/ping                       {"ok": true}                            (no token)
    GET  /v1/pin?nonce=<32-128 hex>     (agent 0.7.0, no token) the TLS port and the SHA-256 of this agent's certificate,
                                        with proof = HMAC-SHA256(token, "aiplaysall-pin:" + nonce + ":" + fingerprint):
                                        AIPlaysAll knows the token (it wrote it on the SD card), so it can check that the
                                        answer comes from this agent without sending the token, and then talks to it only
                                        over TLS with exactly that certificate ("pinned"). 404 without TLS.
    GET  /v1/info                       the phone: model, android, width, height
    GET  /v1/screen                     the screen as a PNG
    GET  /v1/heat                       {phone, pi}: the temperature of the phone's battery and of the processor of the
                                        machine the agent runs on, in degrees Celsius (null for what cannot be read)
    GET  /v1/power?only=awake|locked    {awake, locked}: is the screen of the phone on (`dumpsys power`), and does it show the
                                        lock screen (`dumpsys window`); `only` asks for one of the two
    GET  /v1/display?only=wm|files      the shape of the screen as Android draws it: {wm} is what `wm size` says (the physical size and the
                                        override), {record, allow, no_adapt, paths} what the Pi keeps for the change of the display (the record of
                                        what was changed, the two switch files); `only` asks for one of the two parts
    POST /v1/display {action, ...}      "record" {set, time, model, was} writes down what is going to be changed (~/gamebot_wm_override.json),
                                        "size" {size: "WxH"} sets the size of the display (`wm size`: refused unless the record names that size,
                                        and while ~/gamebot_no_display_change exists), "reset" puts it back (`wm size reset`), "forget" removes
                                        the record
    POST /v1/unlock                     asks Android to take away the swipe lock screen (`wm dismiss-keyguard`; a PIN or a
                                        pattern stays)
    GET  /v1/video?fps=10&width=540     the screen live: JPEG pictures in a multipart/x-mixed-replace stream (from
                                        `screenrecord`, or from scrcpy's server with --video-source scrcpy)
    GET  /v1/video.h264?fps=60&size=1360   the screen live as scrcpy's server sends it (agent 0.6.0, needs scrcpy's server):
                                        H.264 with scrcpy's own framing, passed on as it comes (nothing is unpacked on
                                        the Pi): 12 bytes first (codec "h264", width, height: big-endian 32-bit), then
                                        each packet as 8 bytes of PTS and flags (bit 63: SPS/PPS, bit 62: key frame)
                                        and 4 bytes of length before its bytes. `size` is the longest side. Each
                                        connection has a server of its own on the phone.
    POST /v1/update  {commit}           updates this agent from AIPlaysAll, without a login on the Pi: the clone it was
                                        installed from is set to `commit` (the 40 hex digits of the commit AIPlaysAll was
                                        built from; git checks that the files are that commit), then its install-agent.sh
                                        runs, in a unit of its own (systemd-run, so the restart of the agent does not end
                                        it). Without `commit` (an older AIPlaysAll, a build of your own): the newest main.
                                        Since 0.5.2 root runs it (the service aiplaysall-update, from root's clone in
                                        /opt/aiplaysall): the agent writes the commit to ~/aiplaysall-agent/update-commit
                                        and may start only that service. An older installation: systemd-run with sudo.
                                        {started, running}; 409: why it cannot.
    GET  /v1/update                     {running, log}: whether an update runs, and the end of its log
    GET  /v1/audio                      the sound of the phone live: raw PCM, 16-bit little-endian, 48000 Hz, two channels
                                        (header X-Audio-Format), from scrcpy's server; Android 11+. One listener at a time.
    (agent 0.6.0: a tap, a swipe, a key and a text go through scrcpy's server when it is there, as the touches of
    scrcpy itself, without the ~70 ms that `input` takes to start on the phone each time; `input` when it is not)
    POST /v1/tap     {x, y, ms, kind}   a press of ms milliseconds (120); kind "tap": a plain `input tap` (finger down and
                                        up at once), "motion": finger down, ms, finger up as touch events (Android 11+)
    POST /v1/swipe   {x1, y1, x2, y2, ms}
    POST /v1/swipes  {strokes: [[x1, y1, x2, y2, ms], ...]}   one after the other, in ONE adb command
    POST /v1/touch   {events: [[action, x, y], ...]}   touch events one after another in ONE adb command (action DOWN,
                                        MOVE or UP; Android 11+): a finger that is held, moved and let go, as a throw of a ball
                                        needs; answers {out}: what the phone wrote (an old phone says it does not know them)
    POST /v1/finger  {events: [[DOWN, x, y], [MOVE, x, y, ms], [WAIT, ms], [UP, x, y]]}   a REAL finger (agent 0.5.6): a
                                        touch screen of its own that scrcpy's server adds through /dev/uhid, for screens
                                        that take no made-up touch; answers {reports}; 501 without scrcpy's server.
                                        (Made for the Daily Adventure Incense, whose card did not take it either: unused)
    POST /v1/key     {key: "BACK"}      or {keycode: 4}
    POST /v1/text    {text: "..."}      letters, digits and . , _ @ : / + - & and spaces
    POST /v1/wake                       wakes the screen
    POST /v1/app     {action, package}  the Pokemon GO app (a package like com.nianticlabs.pokemongo): "stop" closes it,
                                        "start" starts it without waiting for the game to be up (monkey can take half a
                                        minute), "state" says how that start is going ({running, code, error}), "end" lets
                                        go of the start command that still runs, "list" (no package) says which Pokemon GO
                                        apps are installed ({packages}: the Play Store one first)
    GET  /v1/bot?lines=40               the Pokemon GO bot (gamebot.py, installed in the home folder as the service
                                        spin-stop): installed, running, its options, the end of its log, the
                                        counters of today, the GO Battle League matches of today, and the
                                        test that runs or ran last
    POST /v1/bot/start {options, throw_target, daily_time, daily_max_min, daily_now,
                        battle_app, battle_league, battle_count}
                                        sets what is asked in the bot's control file and starts it
    POST /v1/bot/stop                   stops it
    GET  /v1/bot/tests                  the parts of the bot that can be run on their own (its chapters.py)
    POST /v1/bot/test {key, options...} stops the bot and runs one part of it, as /v1/bot/start sets it
    POST /v1/bot/test/stop              ends that test
    GET  /v1/models                     the models of the Pokemon GO bot for AIPlaysAll that this Pi has (make-models.sh
                                        makes them): {folder, files: [{name, size}]}, every file or none
    GET  /v1/models/file?name=predictor.onnx   one of them, as bytes
    GET  /v1/bot/file?name=battle_team.json   one of the files the bot keeps of its battles (battle_team.json,
                                        battle_seen.json, battle_minigame.json), read only; 404 when it is not there

Only the standard library is used, so it runs on the Pi as it is. Part of AIPlaysAll
(https://github.com/MajorLOL/AIPlaysAll); MIT license like the rest of this folder.
"""

import argparse
import base64
import hashlib
import hmac
import importlib.util
import json
import os
import queue
import re
import secrets
import socket
import socketserver
import ssl
import struct
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

VERSION = "0.7.0"
#  What this agent can do that the first one (0.1.0) could not; AIPlaysAll asks for these before a program of its own plays.
FEATURES = ("tap_kind", "app", "bot_file", "touch", "app_list", "heat", "power", "display", "models", "audio", "update", "screen_jpeg", "finger", "video_h264", "scrcpy_touch", "tls")
DISPLAY_SIZE = re.compile(r"[1-9][0-9]{2,4}x[1-9][0-9]{2,4}\Z")      #  the argument of `wm size`: two whole numbers, nothing else
DISPLAY_WAS = re.compile(r"[0-9]{1,5}x[0-9]{1,5}\Z")
DISPLAY_RECORD_BYTES = 64 * 1024
DEFAULT_PORT = 8765
DEFAULT_TLS_PORT = 8768     #  the same endpoints over TLS (agent 0.7.0); its certificate is pinned through /v1/pin
PIN_NONCE = re.compile(r"[0-9a-f]{32,128}\Z")
TLS_HANDSHAKE_SECONDS = 10
MAX_BODY = 64 * 1024
MAX_STROKES = 50
MAX_TOUCHES = 64
TOUCH_ACTIONS = ("DOWN", "MOVE", "UP")
MAX_COORDINATE = 20000
MAX_MS = 10000
MAX_TEXT = 200
ADB_TIMEOUT = 30

#  The live picture (see VideoPipeline).
RECORD_SECONDS = 170        #  `screenrecord` stops after 180 s by itself: it is started again before that
VIDEO_FPS = (1, 30, 10)     #  lowest, highest, default (pictures a second)
VIDEO_WIDTH = (100, 2000, 540)
VIDEO_IDLE_SECONDS = 5      #  the pipeline stops this long after the last viewer left
VIDEO_FIRST_PICTURE_SECONDS = 12
VIDEO_REPEAT_SECONDS = 1.0  #  a screen that does not change gives no new picture: the last one is sent again
VIDEO_SCRCPY_TRIES = 2      #  runs of scrcpy's server without a picture before the pipeline goes back to screenrecord

#  scrcpy's server as the live picture (--video-source scrcpy): the server of scrcpy 2.0 or newer, the same file
#  and version as its release (scrcpy-server-vX.Y), pushed to the phone and started there with app_process. It
#  gives H.264 without the 180 s limit of `screenrecord` and with less delay; the agent reads it over an adb
#  forward and gives it to ffmpeg as screenrecord's video. No window and no control: the touches stay `input`.
SCRCPY_DEVICE_PATH = "/data/local/tmp/aiplaysall-scrcpy-server.jar"
SCRCPY_SERVER_FILE = os.path.expanduser("~/aiplaysall-agent/scrcpy-server")
SCRCPY_CONNECT_SECONDS = 10     #  how long the server may take to start listening on the phone
SCRCPY_BIT_RATE = 6000000
SCRCPY_VERSION = re.compile(r"^[0-9]+\.[0-9]+(\.[0-9]+)?\Z")

#  The live picture as H.264 for the computer (GET /v1/video.h264, agent 0.6.0): scrcpy's server sends it with its own
#  framing (scrcpy_server_args framed=True) and this agent passes the bytes on: no ffmpeg and no JPEG on the Pi, and
#  AIPlaysAll unpacks it (far cheaper there than a JPEG of each picture, and as many pictures as the screen changes).
H264_FPS = (1, 60, 60)              #  lowest, highest, default: scrcpy's max_fps
H264_SIZE = (200, 2400, 1360)       #  the longest side of the video (scrcpy's max_size)
H264_BIT_RATE = 8000000
H264_FIRST_SECONDS = 12             #  how long the first bytes may take (the server starts on the phone)
H264_FORMAT = "scrcpy;codec=h264;meta=codec,frame"

#  The touches through scrcpy's server (agent 0.6.0): one server with control only stays on the phone, and a tap is a
#  few bytes on its socket, put in by the server as the touches of scrcpy itself (InputManager, as `input` does it),
#  without `input` starting on the phone for each one (~70 ms on a Galaxy Z Fold3).  It starts with the first touch
#  (that one and the ones while it starts go through `input`) and ends after a while without touches.
SCRCPY_CONTROL_IDLE = 300           #  s without a touch: the server ends
SCRCPY_CONTROL_RETRY = 30           #  s after a server that did not start or broke: `input` for this long
SCRCPY_INJECT_KEYCODE = 0
SCRCPY_INJECT_TEXT = 1
SCRCPY_INJECT_TOUCH = 2
SCRCPY_GET_CLIPBOARD = 8
SCRCPY_POINTER_FINGER = -2          #  POINTER_ID_GENERIC_FINGER: a finger on the touch screen, as `input` makes it
MOTION_DOWN, MOTION_UP, MOTION_MOVE = 0, 1, 2
KEY_DOWN, KEY_UP = 0, 1
SWIPE_STEP_MS = 8                   #  a swipe moves the finger every this many ms (`input swipe` moves it as often as it can)

#  The sound of the phone (GET /v1/audio), for the stream in OBS: scrcpy's server with sound only, as raw PCM
#  (16-bit little-endian, 48000 Hz, two channels, what scrcpy calls "raw"). Android 11 or newer. install-agent.sh
#  downloads the server (whatever --video-source is), so the sound works without a step by hand.
AUDIO_FORMAT = "s16le;rate=48000;channels=2"
AUDIO_FIRST_SOUND_SECONDS = 12

#  The Pokemon GO bot (Mobile/gamebot.py, installed in the home folder as a service called spin-stop). The
#  agent only starts and stops it and sets the switches of its control file, as the bot's web interface
#  does; the options a program of AIPlaysAll may set are listed here, and nothing else is written.
BOT_SERVICE = "spin-stop"
BOT_SWITCHES = (
    "spin", "catch", "gifts_open", "gifts_send", "daily_cycle", "curveball", "fast_catch",
    "spin_only_when_full", "close_when_full", "rocket_fight", "quests", "bag_clean", "buddy",
    "fast_look", "heat_pause", "live_look", "battle", "battle_give_up", "teams_weekly",
)
#  The ones that start unticked (as the bot itself reads a switch that was never set).
BOT_SWITCHES_OFF = ("curveball", "buddy", "fast_catch", "battle", "teams_weekly")
#  GO Battle League: the app (empty: the Play Store one), the league as the game names it, battles per run.
BOT_BATTLE_APP = re.compile(r"^(|com\.nianticlabs\.pokemongo[A-Za-z0-9._]{0,60})\Z")
BOT_BATTLE_LEAGUE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9 '\-]{0,39}\Z")
BOT_BATTLE_COUNT = (1, 50)
#  The apps that /v1/app may close and start: the Pokemon GO of the Play Store and the other stores.
APP_PACKAGE = re.compile(r"^com\.nianticlabs\.pokemongo[A-Za-z0-9._]{0,60}\Z")
APP_ACTIONS = ("stop", "start", "state", "end", "list")
APP_MAIN = "com.nianticlabs.pokemongo"      #  the Play Store version: always first in the list
PI_TEMPERATURE_FILE = "/sys/class/thermal/thermal_zone0/temp"   #  the processor of the Pi, in thousandths of a degree
APP_ERROR_BYTES = 2000      #  how much of what the start command wrote as an error is told
BOT_CHAPTER_KEY = re.compile(r"^[a-z][a-z_]{0,29}\Z")
BOT_TEST_STOP_WAIT = 20          #  seconds the service has to stop before a test begins
BOT_BATTLE_DONE = re.compile(r"battle: battle \d+ done: (win|loss)( \(given up\))?")
BOT_BATTLE_SET = re.compile(r"battle: \d+ battle\(s\) in '([^']*)'")
BOT_TEST_DONE = r"TEST %s: (done|failed) - (.*)$"
BOT_THROW_TARGETS = ("realistic", "off", "nice", "great", "excellent")
BOT_LOG_LINES = (1, 200, 40)
BOT_TODAY = re.compile(r"\(today: ([^)]*)\)")
BOT_TODAY_COUNTERS = ("caught", "fled", "stops", "won", "lost")
BOT_DAILY_TIME = re.compile(r"^([01]\d|2[0-3]):[0-5]\d\Z")
#  The files of the bot that AIPlaysAll may read (/v1/bot/file): the team and what the bot learned in its battles.
BOT_FILES = ("battle_team.json", "battle_seen.json", "battle_minigame.json")
BOT_FILE_BYTES = 4 * 1024 * 1024
#  The models of the Pokemon GO bot for AIPlaysAll (ONNX copies of the networks of RegiBot, made on the Pi by
#  make-models.sh): AIPlaysAll fetches them from here (/v1/models), so nobody copies them by hand.  Only these.
MODEL_FILES = (
    "model_classifier_screen_v5.onnx", "model_detector_map_v2.onnx", "model_detector_clickable_v2.onnx",
    "model_detector_encounter.onnx", "predictor.onnx", "model_detector_map_v2_anchors.f32",
    "model_detector_clickable_v2_anchors.f32", "model_detector_encounter_anchors.f32",
)
MODEL_FOLDERS = ("~/aiplaysall-agent/models", "~/onnx")
MODEL_FILE_BYTES = 64 * 1024 * 1024

#  The keys a program may press (Android's key events). Others by their number, 0 to 300.
KEYS = {
    "BACK": 4, "HOME": 3, "APP_SWITCH": 187, "POWER": 26, "WAKEUP": 224, "MENU": 82,
    "ENTER": 66, "DEL": 67, "TAB": 61, "SPACE": 62, "ESCAPE": 111,
    "DPAD_UP": 19, "DPAD_DOWN": 20, "DPAD_LEFT": 21, "DPAD_RIGHT": 22, "DPAD_CENTER": 23,
    "VOLUME_UP": 24, "VOLUME_DOWN": 25,
}
#  \Z, not $, in every check of what a request sends: $ also matches before a newline at the end, and a newline would end
#  the line of the adb shell that stays open (ShellSession).
TEXT_ALLOWED = re.compile(r"^[A-Za-z0-9 ._@:,/+&-]*\Z")


class AgentError(Exception):
    """Something to tell the caller, with the HTTP status it goes with."""

    def __init__(self, status, message):
        super().__init__(message)
        self.status = status
        self.message = message


class Adb:
    """`adb` with a list of arguments: never a shell line. `command` is the program (and what
    comes before the arguments: a test puts a script there)."""

    def __init__(self, command=("adb",), serial=None, timeout=ADB_TIMEOUT):
        self.command = list(command)
        self.serial = serial
        self.timeout = timeout

    def line(self, *args):
        """The arguments of one adb command (to run, or to give to Popen)."""
        line = list(self.command)
        if self.serial:
            line += ["-s", self.serial]
        return line + [str(a) for a in args]

    def run(self, *args, binary=False):
        line = self.line(*args)
        try:
            done = subprocess.run(line, capture_output=True, timeout=self.timeout)
        except FileNotFoundError:
            raise AgentError(502, "adb is not installed here (sudo apt install adb)")
        except subprocess.TimeoutExpired:
            raise AgentError(504, "adb did not answer in time")
        if done.returncode != 0:
            why = done.stderr.decode(errors="ignore").strip() or done.stdout.decode(errors="ignore").strip()
            if "permissions" in why and self.repair is not None and self.repair():
                #  adb may not open the phone (no udev rule): the rule is put in place, and the command tried once more.
                return self.run(*args, binary=binary)
            raise AgentError(502, "adb: " + (why or "failed"))
        return done.stdout if binary else done.stdout.decode(errors="ignore")

    def quick(self, *args):
        """A short `adb shell` command (a tap, a swipe, a key): through the shell that stays open
        (ShellSession) when there is one, else as `run("shell", ...)`. The same command either way."""
        session = self.session
        if session is not None:
            done = session.run(" ".join(str(a) for a in args))
            if done is not None:
                return done
        return self.run("shell", *args)

    session = None
    #  Called when adb has no permission for the phone; True when it may have helped (then the command is tried once more).
    repair = None


#  Without a udev rule adb on Linux says "insufficient permissions for device: missing udev rules?". The same rule as
#  install-agent.sh: the group plugdev may use any USB device with an adb interface (class ff, subclass 42, protocol 01).
UDEV_RULE_FILE = "/etc/udev/rules.d/51-aiplaysall-adb.rules"
#  The services of root that install-agent.sh (0.5.2 and newer) writes; the user may start only these (and the bot).
UPDATE_SERVICE = "aiplaysall-update.service"
USB_SERVICE = "aiplaysall-usb.service"
SERVICE_FOLDER = "/etc/systemd/system"
UPDATE_LOG = "/var/log/aiplaysall-update.log"
UDEV_RULE = ('SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ENV{ID_USB_INTERFACES}=="*:ff4201:*", '
             'MODE="0660", GROUP="plugdev", TAG+="uaccess"\n')


class UsbRepair:
    """Puts the udev rule in place (with sudo without a password, as the user of an SD card of AIPlaysAll has it) and starts
    the adb server again. At most once every `every` seconds; True when it was done."""

    def __init__(self, adb_command=("adb",), sudo=("sudo", "-n"), rule_file=UDEV_RULE_FILE, every=60, clock=time.monotonic,
                 service_folder=SERVICE_FOLDER):
        self.service_folder = service_folder
        self.adb_command = list(adb_command)
        self.sudo = list(sudo)
        self.rule_file = rule_file
        self.every = every
        self.clock = clock
        self.last = None
        self.lock = threading.Lock()

    def __call__(self):
        with self.lock:
            now = self.clock()
            if self.last is not None and now - self.last < self.every:
                return False
            self.last = now
        try:
            if os.path.exists(os.path.join(self.service_folder, USB_SERVICE)):
                #  0.5.2 and newer: a service of root writes the rule; the user may only start it.
                steps = [(self.sudo + ["/usr/bin/systemctl", "start", USB_SERVICE], None)]
            else:
                steps = [
                    (self.sudo + ["tee", self.rule_file], UDEV_RULE.encode()),
                    (self.sudo + ["udevadm", "control", "--reload-rules"], None),
                    (self.sudo + ["udevadm", "trigger", "--subsystem-match=usb", "--action=add"], None),
                ]
            for line, data in steps:
                done = subprocess.run(line, input=data, capture_output=True, timeout=30)
                if done.returncode != 0:
                    sys.stderr.write("aiplaysall-agent: the udev rule for adb could not be put in place: %s\n"
                                     % done.stderr.decode(errors="ignore").strip())
                    return False
            subprocess.run(self.adb_command + ["kill-server"], capture_output=True, timeout=30)
            time.sleep(1.5)
            subprocess.run(self.adb_command + ["start-server"], capture_output=True, timeout=30)
            sys.stderr.write("aiplaysall-agent: the udev rule for adb is put in place (%s)\n" % self.rule_file)
            return True
        except (OSError, subprocess.TimeoutExpired) as error:
            sys.stderr.write("aiplaysall-agent: the udev rule for adb could not be put in place: %s\n" % error)
            return False


class ShellSession:
    """One `adb shell` that stays open for the short commands (taps, swipes, keys).

    Why: every `adb shell ...` starts the adb program on the Pi, connects to the adb server and has
    the phone start a shell: about 50 to 200 ms (more on an older Pi) before the tap itself begins.
    Through one shell that stays open, a command is a line written to it, and the answer the line
    after it. The command is the same as `adb shell <command>` would run.

    A command that cannot go through it (the shell is busy with another one, or could not be
    started) goes the old way: `run()` gives None for that. A shell that broke off while a command
    was in it is an error of that command, never a second try: a tap must not be done twice."""

    MARK = "__aiplaysall_done__"
    RETRY_SECONDS = 2.0        #  after the shell could not be started, the old way for this long

    def __init__(self, adb, timeout=ADB_TIMEOUT):
        self.adb = adb
        self.timeout = timeout
        self.lock = threading.Lock()
        self.process = None
        self.lines = None              #  what the shell writes, line by line (from a thread of its own)
        self.count = 0
        self.failed_at = None

    def _start(self):
        if self.failed_at is not None and time.monotonic() - self.failed_at < self.RETRY_SECONDS:
            return False
        try:
            process = subprocess.Popen(self.adb.line("shell"), stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                       stderr=subprocess.STDOUT, bufsize=0)
        except OSError:
            self.failed_at = time.monotonic()
            return False
        lines = queue.Queue()

        def read():
            for line in iter(process.stdout.readline, b""):
                lines.put(line.decode(errors="ignore"))
            lines.put(None)
        threading.Thread(target=read, daemon=True).start()
        self.process, self.lines, self.failed_at = process, lines, None
        return True

    def _stop(self):
        process, self.process, self.lines = self.process, None, None
        if process is None:
            return
        try:
            process.kill()
        except OSError:
            pass
        try:
            process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            pass
        for pipe in (process.stdin, process.stdout):
            try:
                pipe.close()
            except OSError:
                pass

    def close(self):
        with self.lock:
            self._stop()

    def run(self, command):
        """What the command wrote, or None when it has to go the old way."""
        if not self.lock.acquire(blocking=False):
            return None
        try:
            if self.process is not None and self.process.poll() is not None:
                self._stop()
            if self.process is None and not self._start():
                return None
            self.count += 1
            mark = "%s%d" % (self.MARK, self.count)
            #  { ...; }: the whole command, also one of several parts, with nothing to read and its errors with
            #  what it writes; then the line that says it is done, with how it ended.
            line = "{ %s ; } </dev/null 2>&1; echo %s $?\n" % (command, mark)
            try:
                self.process.stdin.write(line.encode())
                self.process.stdin.flush()
            except OSError:
                #  Nothing reached the phone: the old way is safe.
                self._stop()
                self.failed_at = time.monotonic()
                return None
            out = []
            until = time.monotonic() + self.timeout
            while True:
                try:
                    got = self.lines.get(timeout=max(0.01, until - time.monotonic()))
                except queue.Empty:
                    self._stop()
                    raise AgentError(504, "adb did not answer in time")
                if got is None:
                    self._stop()
                    why = "".join(out).strip()
                    raise AgentError(502, "adb: " + (why or "the connection to the phone broke off"))
                if got.startswith(mark + " ") or got.rstrip("\r\n") == mark:
                    code = got[len(mark):].strip()
                    text = "".join(out)
                    if code not in ("", "0"):
                        raise AgentError(502, "adb: " + (text.strip() or "failed"))
                    return text
                out.append(got)
        finally:
            self.lock.release()


def png_size(data):
    """(width, height) of a PNG, from its header, or None."""
    start = data.find(b"\x89PNG\r\n\x1a\n")
    if start < 0 or len(data) < start + 24:
        return None
    width, height = struct.unpack(">II", data[start + 16:start + 24])
    return width, height


#  The pixel formats of a raw `screencap` (Android's PixelFormat) that ffmpeg can read: 4 bytes a pixel.
RAW_FORMATS = {1: "rgba", 2: "rgb0", 5: "bgra"}


def raw_screen(data):
    """(width, height, ffmpeg pixel format, pixels) of a raw `screencap` (no -p), or None. The header is
    width, height and format (and since Android 12 also the colour space): 12 or 16 bytes, after any noise."""
    for start in range(0, min(len(data), 64)):
        if len(data) < start + 12:
            break
        width, height, form = struct.unpack("<III", data[start:start + 12])
        if form not in RAW_FORMATS or not (0 < width <= 10000 and 0 < height <= 10000):
            continue
        for header in (16, 12):
            if len(data) - start - header == width * height * 4:
                return width, height, RAW_FORMATS[form], data[start + header:]
    return None


def scrcpy_server_args(version, scid, max_size, fps, display=None, audio=False, framed=False):
    """The command line of scrcpy's server on the phone (after `adb shell`): video only, H.264, no control,
    over a forward tunnel. raw_stream leaves out scrcpy's own headers (the video is plain H.264, as
    screenrecord's); the dummy byte that comes after it says that the server is there.
    `audio`: the sound only, as raw PCM (AUDIO_FORMAT), in place of the video.
    `framed`: the video with scrcpy's own codec header and packet headers (GET /v1/video.h264): the computer
    then knows where each picture ends, without waiting for the next one."""
    if audio:
        return ["CLASSPATH=" + SCRCPY_DEVICE_PATH, "app_process", "/", "com.genymobile.scrcpy.Server", version,
                "scid=%08x" % scid, "log_level=warn", "tunnel_forward=true", "video=false", "audio=true",
                "control=false", "cleanup=false", "raw_stream=true", "send_dummy_byte=true", "audio_codec=raw"]
    if framed:
        args = ["CLASSPATH=" + SCRCPY_DEVICE_PATH, "app_process", "/", "com.genymobile.scrcpy.Server", version,
                "scid=%08x" % scid, "log_level=warn", "tunnel_forward=true", "audio=false", "control=false",
                "cleanup=false", "send_device_meta=false", "send_codec_meta=true", "send_frame_meta=true",
                "send_dummy_byte=true", "video_codec=h264", "video_bit_rate=%d" % H264_BIT_RATE,
                "max_size=%d" % max_size, "max_fps=%d" % fps]
    else:
        args = ["CLASSPATH=" + SCRCPY_DEVICE_PATH, "app_process", "/", "com.genymobile.scrcpy.Server", version,
                "scid=%08x" % scid, "log_level=warn", "tunnel_forward=true", "audio=false", "control=false",
                "cleanup=false", "raw_stream=true", "send_dummy_byte=true", "video_codec=h264",
                "video_bit_rate=%d" % SCRCPY_BIT_RATE, "max_size=%d" % max_size, "max_fps=%d" % fps]
    if display:
        args.append("display_id=%d" % int(display))
    return args


def scrcpy_socket_name(scid):
    """The name scrcpy's server listens on (DesktopConnection.getSocketName)."""
    return "scrcpy_%08x" % scid


def scrcpy_connect(port, deadline, sleep=time.sleep, alive=None):
    """A connection to the server through the forward on `port`, once it has sent its dummy byte. adb takes
    the connection at once even while nothing listens on the phone yet, and then closes it: tried again
    until the deadline. None: the server did not come. `alive` (if given) says whether the server still
    runs: one that has ended is not waited for."""
    while time.monotonic() < deadline:
        if alive is not None and not alive():
            return None
        try:
            connection = socket.create_connection(("127.0.0.1", port), timeout=2)
        except OSError:
            sleep(0.1)
            continue
        try:
            connection.settimeout(2)
            if connection.recv(1) == b"\x00":
                connection.settimeout(None)
                return connection
        except OSError:
            pass
        connection.close()
        sleep(0.1)
    return None


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


def scrcpy_relay(adb, server_file, version, max_size, fps, display=None, out=None, port=None,
                 connect_seconds=SCRCPY_CONNECT_SECONDS, audio=False, framed=False):
    """Pushes scrcpy's server, starts it on the phone and writes its H.264 to `out` (the standard output) until
    the video ends. 0 when there was video, 1 when not (what went wrong is on the standard error).
    `audio`: the sound of the phone (raw PCM) in place of the video."""
    out = out if out is not None else sys.stdout.buffer
    if not SCRCPY_VERSION.match(str(version)):
        print("the version of scrcpy's server must be like 3.3.1, not %r" % version, file=sys.stderr)
        return 1
    if not os.path.isfile(server_file):
        print("scrcpy's server is not at %s (install-agent.sh --scrcpy puts it there)" % server_file, file=sys.stderr)
        return 1
    scid = secrets.randbelow(0x7FFFFFFF - 1) + 1
    port = port or free_port()
    server = None
    connection = None
    sent = 0
    try:
        adb.run("push", server_file, SCRCPY_DEVICE_PATH)
        adb.run("forward", "tcp:%d" % port, "localabstract:" + scrcpy_socket_name(scid))
        server = subprocess.Popen(adb.line("shell", *scrcpy_server_args(version, scid, max_size, fps, display, audio, framed)),
                                  stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        connection = scrcpy_connect(port, time.monotonic() + connect_seconds, alive=lambda: server.poll() is None)
        if connection is None:
            why = ""
            if server.poll() is not None:
                why = server.stderr.read().decode(errors="ignore").strip()[-400:]
            if audio and not why:
                why = "the sound of a phone needs Android 11 or newer"
            print("scrcpy's server did not start on the phone" + (": " + why if why else ""), file=sys.stderr)
            return 1
        while True:
            chunk = connection.recv(65536)
            if not chunk:
                break
            out.write(chunk)
            out.flush()
            sent += len(chunk)
    except AgentError as error:
        print(error.message, file=sys.stderr)
    except (BrokenPipeError, OSError):
        pass        #  ffmpeg or the connection went away: the pipeline starts it again when it is still wanted
    finally:
        if connection is not None:
            connection.close()
        if server is not None:
            server.kill()
            server.wait()
            if server.stderr is not None:
                server.stderr.close()
        try:
            adb.run("forward", "--remove", "tcp:%d" % port)
        except AgentError:
            pass
    return 0 if sent > 0 else 1


#  A real finger (POST /v1/finger, agent 0.5.6).  Pokemon GO takes no touch that Android is asked to make up (`input`,
#  scrcpy's injected events) on some of its screens: the card of the Daily Adventure Incense moves for a finger only.
#  So the finger here is a touchscreen of its own: scrcpy's server (the same file as the live picture) adds a HID
#  device to the phone through /dev/uhid (what `scrcpy --keyboard=uhid` does, no root), and that device says it is a
#  touch screen.  Android reads it as it reads its own screen: the touches come from a device, nothing is injected.
#  The server is started for one gesture and ends with it (its device goes away with it).
#  On a Galaxy Z Fold3 (6 December 2026) the incense card did not take this finger either, so nothing uses it now:
#  see docs/roadmap/03b-phone-as-console.md.
SCRCPY_UHID_CREATE = 12
SCRCPY_UHID_INPUT = 13
FINGER_ID = 7                   #  the number of the device for the server (any; one device at a time)
FINGER_VENDOR, FINGER_PRODUCT = 0x18D1, 0x4EE7
FINGER_NAME = b"AIPlaysAll finger"
FINGER_RANGE = 32767            #  X and Y of a report: 0 .. FINGER_RANGE over the width and the height of the screen
#  The report descriptor: a touch screen (usage page Digitizer, usage Touch Screen) with one finger: Tip Switch and In
#  Range (one bit each, six bits padding), then X and Y (16 bits each, 0 .. 32767).  Linux makes BTN_TOUCH, ABS_X, ABS_Y
#  and INPUT_PROP_DIRECT of it, which Android takes as a touch screen on the display.
FINGER_DESCRIPTOR = bytes([
    0x05, 0x0D, 0x09, 0x04, 0xA1, 0x01,             #  Digitizer, Touch Screen, Collection (Application)
    0x09, 0x22, 0xA1, 0x02,                         #    Finger, Collection (Logical)
    0x09, 0x42, 0x09, 0x32,                         #      Tip Switch, In Range
    0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x02, 0x81, 0x02,     #  2 bits, Input (Data, Var, Abs)
    0x95, 0x06, 0x81, 0x03,                         #      6 bits padding, Input (Const)
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31,             #      Generic Desktop, X, Y
    0x15, 0x00, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x02, 0x81, 0x02,   #  0..32767, 16 bits, 2, Input (Data, Var, Abs)
    0xC0, 0xC0])
FINGER_ACTIONS = ("DOWN", "MOVE", "UP", "WAIT")
FINGER_STEP_MS = 8              #  a MOVE that takes a while is sent as a report every this many ms
FINGER_SETTLE = 0.8             #  s that Android takes to add the new touch screen before it reads its reports
FINGER_MAX_EVENTS = 64
FINGER_MAX_MS = 5000            #  a whole gesture takes at most this long


def finger_server_args(version, scid):
    """scrcpy's server with control only (no video, no sound): the socket it listens on takes its messages."""
    return ["CLASSPATH=" + SCRCPY_DEVICE_PATH, "app_process", "/", "com.genymobile.scrcpy.Server", version,
            "scid=%08x" % scid, "log_level=warn", "tunnel_forward=true", "video=false", "audio=false", "control=true",
            "cleanup=false", "send_device_meta=false", "send_dummy_byte=true"]


def uhid_create_message(device_id=FINGER_ID, name=FINGER_NAME, descriptor=FINGER_DESCRIPTOR):
    """scrcpy's control message UHID_CREATE (ControlMessageReader.parseUhidCreate, big-endian): type, id, vendor,
    product, the name (1 byte length) and the report descriptor (2 bytes length)."""
    return (struct.pack(">BHHHB", SCRCPY_UHID_CREATE, device_id, FINGER_VENDOR, FINGER_PRODUCT, len(name)) + name
            + struct.pack(">H", len(descriptor)) + descriptor)


def uhid_input_message(report, device_id=FINGER_ID):
    """scrcpy's control message UHID_INPUT: type, id, the report (2 bytes length)."""
    return struct.pack(">BHH", SCRCPY_UHID_INPUT, device_id, len(report)) + report


def finger_report(down, x, y, width, height):
    """One report of the touch screen: down (Tip Switch and In Range), X and Y scaled to 0 .. FINGER_RANGE."""
    fx = min(max(int(round(x * FINGER_RANGE / max(width - 1, 1))), 0), FINGER_RANGE)
    fy = min(max(int(round(y * FINGER_RANGE / max(height - 1, 1))), 0), FINGER_RANGE)
    return struct.pack("<BHH", 3 if down else 0, fx, fy)


def finger_plan(events, width, height):
    """The reports of a gesture with the s to wait before each: [(wait, report)].  events: [action, x, y] for DOWN
    and UP, [MOVE, x, y, ms] (the finger glides there in ms, 0: at once), [WAIT, ms].  Checked: AgentError 400."""
    if not isinstance(events, list) or not events or len(events) > FINGER_MAX_EVENTS:
        raise AgentError(400, "events must be a list of 1 to %d finger events" % FINGER_MAX_EVENTS)
    plan, at, down, wait, total = [], None, False, 0.0, 0.0

    def number(value, name, high):
        if isinstance(value, bool) or not isinstance(value, (int, float)) or value != int(value) or not 0 <= value <= high:
            raise AgentError(400, "%s must be a whole number from 0 to %d" % (name, high))
        return int(value)
    for event in events:
        if not isinstance(event, list) or not event or event[0] not in FINGER_ACTIONS:
            raise AgentError(400, "a finger event is [DOWN|UP, x, y], [MOVE, x, y, ms] or [WAIT, ms]")
        action = event[0]
        if action == "WAIT":
            if len(event) != 2:
                raise AgentError(400, "a finger event is [WAIT, ms]")
            ms = number(event[1], "ms", FINGER_MAX_MS)
            wait += ms / 1000.0
            total += ms
            continue
        if len(event) not in (3, 4) or (len(event) == 4 and action != "MOVE"):
            raise AgentError(400, "a finger event is [DOWN|UP, x, y] or [MOVE, x, y, ms]")
        x, y = number(event[1], "x", width - 1), number(event[2], "y", height - 1)
        ms = number(event[3], "ms", FINGER_MAX_MS) if len(event) == 4 else 0
        if action == "DOWN":
            if down:
                raise AgentError(400, "the finger is down already")
            down = True
        elif not down:
            raise AgentError(400, "the finger is not down")
        if action == "MOVE" and ms > 0 and at is not None:
            steps = max(1, ms // FINGER_STEP_MS)
            for k in range(1, steps + 1):
                px = at[0] + (x - at[0]) * k / steps
                py = at[1] + (y - at[1]) * k / steps
                plan.append((wait + ms / 1000.0 / steps, finger_report(True, px, py, width, height)))
                wait = 0.0
        else:
            plan.append((wait, finger_report(action != "UP", x, y, width, height)))
            wait = 0.0
        total += ms
        at = (x, y)
        if action == "UP":
            down = False
    if down:
        raise AgentError(400, "the finger must be up at the end (UP)")
    if total > FINGER_MAX_MS:
        raise AgentError(400, "a gesture takes at most %d ms" % FINGER_MAX_MS)
    return plan


class Finger:
    """The touch screen of its own (see FINGER_DESCRIPTOR).  `scrcpy` is (the server file, its version), None: no finger.
    One gesture at a time."""

    def __init__(self, adb, scrcpy=None, connect=None, sleep=time.sleep, settle=FINGER_SETTLE):
        self.adb = adb
        self.scrcpy = scrcpy
        self.connect = connect or scrcpy_connect
        self.sleep = sleep
        self.settle = settle
        self.lock = threading.Lock()

    def available(self):
        return self.scrcpy is not None

    def gesture(self, events, width, height):
        """Plays the events (finger_plan) on the phone: {reports}.  501 without scrcpy's server, 502 when it did not start."""
        if not self.available():
            raise AgentError(501, "the finger needs scrcpy's server on the Pi: run install-agent.sh again (it downloads it)")
        if width <= 0 or height <= 0:
            raise AgentError(502, "the size of the phone's screen is not known (wm size)")
        plan = finger_plan(events, width, height)
        server_file, version = self.scrcpy
        with self.lock:
            scid = secrets.randbelow(0x7FFFFFFF - 1) + 1
            port = free_port()
            server = connection = None
            try:
                self.adb.run("push", server_file, SCRCPY_DEVICE_PATH)
                self.adb.run("forward", "tcp:%d" % port, "localabstract:" + scrcpy_socket_name(scid))
                server = subprocess.Popen(self.adb.line("shell", *finger_server_args(version, scid)), stdin=subprocess.DEVNULL,
                                          stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
                connection = self.connect(port, time.monotonic() + SCRCPY_CONNECT_SECONDS, alive=lambda: server.poll() is None)
                if connection is None:
                    why = server.stderr.read().decode(errors="ignore").strip()[-400:] if server.poll() is not None else ""
                    raise AgentError(502, "scrcpy's server did not start on the phone" + (": " + why if why else ""))
                connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                connection.sendall(uhid_create_message())
                self.sleep(self.settle)
                for wait, report in plan:
                    if wait > 0:
                        self.sleep(wait)
                    connection.sendall(uhid_input_message(report))
                self.sleep(0.2)             #  the last report is read before the device goes away
            except OSError as error:
                raise AgentError(502, "the finger lost scrcpy's server: %s" % error)
            finally:
                if connection is not None:
                    connection.close()
                if server is not None:
                    server.kill()
                    server.wait()
                    if server.stderr is not None:
                        server.stderr.close()
                try:
                    self.adb.run("forward", "--remove", "tcp:%d" % port)
                except AgentError:
                    pass
        return {"reports": len(plan)}


def control_server_args(version, scid, display=None):
    """scrcpy's server with control only, for the touches (ScrcpyControl): no video, no sound, no clipboard that
    goes to and fro, and the screen left as it is when it starts."""
    args = ["CLASSPATH=" + SCRCPY_DEVICE_PATH, "app_process", "/", "com.genymobile.scrcpy.Server", version,
            "scid=%08x" % scid, "log_level=warn", "tunnel_forward=true", "video=false", "audio=false", "control=true",
            "cleanup=false", "send_device_meta=false", "send_dummy_byte=true", "clipboard_autosync=false", "power_on=false"]
    if display:
        args.append("display_id=%d" % int(display))
    return args


def touch_message(action, x, y, pressure):
    """scrcpy's INJECT_TOUCH_EVENT (ControlMessageReader.parseInjectTouchEvent, big-endian): type, action, the
    pointer, x, y, the size of the screen it was made for (0 x 0: without video the server takes x and y as the
    pixels of the screen, as `input` does), the pressure (16-bit fixed point), the action button and the buttons."""
    return struct.pack(">BBqiiHHHii", SCRCPY_INJECT_TOUCH, action, SCRCPY_POINTER_FINGER, int(round(x)), int(round(y)),
                       0, 0, 0xFFFF if pressure else 0, 0, 0)


def key_message(action, keycode):
    """scrcpy's INJECT_KEYCODE: type, action, the Android key code, repeat, meta state."""
    return struct.pack(">BBiii", SCRCPY_INJECT_KEYCODE, action, keycode, 0, 0)


def text_message(text):
    """scrcpy's INJECT_TEXT: type, the length (32 bits) and the text in UTF-8."""
    data = text.encode("utf-8")
    return struct.pack(">BI", SCRCPY_INJECT_TEXT, len(data)) + data


def swipe_plan(x1, y1, x2, y2, ms):
    """A swipe as `input swipe` makes it: the finger down at the start, moved to the end in ms (a move every
    SWIPE_STEP_MS, where it should be at that moment), up at the end.  A press is a swipe that stays in place
    (`input swipe x y x y ms`).  [(s to wait first, message)]."""
    plan = [(0.0, touch_message(MOTION_DOWN, x1, y1, True))]
    steps = max(1, ms // SWIPE_STEP_MS)
    for k in range(1, steps + 1):
        plan.append((ms / 1000.0 / steps, touch_message(MOTION_MOVE, x1 + (x2 - x1) * k / steps, y1 + (y2 - y1) * k / steps, True)))
    plan.append((0.0, touch_message(MOTION_UP, x2, y2, False)))
    return plan


class ControlLost(Exception):
    """scrcpy's server broke off.  `started`: part of the gesture had reached the phone (it must not be done again)."""

    def __init__(self, started, why):
        super().__init__(why)
        self.started = started


class ScrcpyControl:
    """The touches through scrcpy's server (see SCRCPY_CONTROL_IDLE).  `scrcpy` is (the server file, its version);
    None: no server, every touch goes through `input`.  `play()` gives False when the server is not ready: the caller
    then uses `input` (the first touch starts the server, in the background, so it never waits for it)."""

    def __init__(self, adb, scrcpy=None, display=None, connect=None, sleep=time.sleep, idle=SCRCPY_CONTROL_IDLE,
                 background=True):
        self.adb = adb
        self.scrcpy = scrcpy
        self.display = display
        self.connect = connect or scrcpy_connect
        self.sleep = sleep
        self.idle = idle
        self.background = background
        self.lock = threading.Lock()            #  one gesture at a time
        self.state = threading.Lock()           #  the fields below
        self.connection = None
        self.server = None
        self.port = None
        self.starting = False
        self.failed_at = None
        self.why = None                         #  why the server is not there (for /v1/info)
        self.used_at = time.monotonic()
        self.sent = 0                           #  gestures that went through it
        self.listening = False                  #  what the server sends goes to `replies` (the measure)
        self.replies = queue.Queue()

    def available(self):
        return self.scrcpy is not None

    @property
    def source(self):
        """What the touches go through now: "scrcpy" or "input"."""
        with self.state:
            return "scrcpy" if self.connection is not None else "input"

    def _start(self):
        server_file, version = self.scrcpy
        scid = secrets.randbelow(0x7FFFFFFF - 1) + 1
        port = free_port()
        server = connection = None
        try:
            self.adb.run("push", server_file, SCRCPY_DEVICE_PATH)
            self.adb.run("forward", "tcp:%d" % port, "localabstract:" + scrcpy_socket_name(scid))
            server = subprocess.Popen(self.adb.line("shell", *control_server_args(version, scid, self.display)),
                                      stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
            connection = self.connect(port, time.monotonic() + SCRCPY_CONNECT_SECONDS, alive=lambda: server.poll() is None)
            if connection is None:
                why = server.stderr.read().decode(errors="ignore").strip()[-300:] if server.poll() is not None else ""
                raise AgentError(502, "scrcpy's server did not start on the phone" + (": " + why if why else ""))
            try:
                connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            except OSError:
                pass
        except (AgentError, OSError) as error:
            self._end(server, connection, port)
            with self.state:
                self.starting = False
                self.failed_at = time.monotonic()
                self.why = getattr(error, "message", None) or str(error)
            print("The touches go through `input`: %s" % self.why, file=sys.stderr, flush=True)
            return
        with self.state:
            self.server, self.connection, self.port = server, connection, port
            self.starting, self.failed_at, self.why = False, None, None
            self.used_at = time.monotonic()
        threading.Thread(target=self._read, args=(connection,), daemon=True).start()
        threading.Thread(target=self._watch, args=(connection,), daemon=True).start()

    def _read(self, connection):
        """What the server sends (nothing is asked of it but the measure's clipboard): read away, and the end seen."""
        try:
            while True:
                data = connection.recv(4096)
                if not data:
                    break
                if self.listening:
                    self.replies.put(data)
        except OSError:
            pass
        self._lost(connection, "scrcpy's server ended")

    def _watch(self, connection):
        """Ends the server after SCRCPY_CONTROL_IDLE s without a touch."""
        while True:
            self.sleep(min(10.0, self.idle))
            with self.state:
                if self.connection is not connection:
                    return
                if time.monotonic() - self.used_at < self.idle:
                    continue
            with self.lock:
                self._lost(connection, None)
            return

    def _lost(self, connection, why):
        with self.state:
            if self.connection is not connection:
                return
            server, port = self.server, self.port
            self.connection = self.server = self.port = None
            if why:
                self.failed_at = time.monotonic()
                self.why = why
        self._end(server, connection, port)

    def _end(self, server, connection, port):
        if connection is not None:
            try:
                connection.close()
            except OSError:
                pass
        if server is not None:
            server.kill()
            server.wait()
            if server.stderr is not None:
                server.stderr.close()
        if port is not None:
            try:
                self.adb.run("forward", "--remove", "tcp:%d" % port)
            except AgentError:
                pass

    def ready(self):
        """The connection when the server is there; else None, and the server is started (in the background) when
        it may be."""
        if not self.available():
            return None
        with self.state:
            self.used_at = time.monotonic()
            if self.connection is not None:
                return self.connection
            if self.starting or (self.failed_at is not None and time.monotonic() - self.failed_at < SCRCPY_CONTROL_RETRY):
                return None
            self.starting = True
        if self.background:
            threading.Thread(target=self._start, daemon=True).start()
            return None
        self._start()
        with self.state:
            return self.connection

    def play(self, plan):
        """Sends the messages of a gesture, each after its wait.  False: the server is not ready (use `input`).
        ControlLost when it broke off on the way."""
        with self.lock:
            connection = self.ready()
            if connection is None:
                return False
            started = False
            try:
                for wait, message in plan:
                    if wait > 0:
                        self.sleep(wait)
                    connection.sendall(message)
                    started = True
            except OSError as error:
                self._lost(connection, "scrcpy's server broke off: %s" % error)
                raise ControlLost(started, str(error))
            with self.state:
                self.used_at = time.monotonic()
                self.sent += 1
            return True

    def close(self):
        with self.state:
            connection = self.connection
        if connection is not None:
            self._lost(connection, None)


class H264Relay:
    """The live picture as H.264 (GET /v1/video.h264): this agent itself as the relay of scrcpy's server with its own
    framing (scrcpy_relay framed).  Every viewer has its own (AIPlaysAll has one connection for all its parts).
    `command` (a test) writes the stream to its standard output in place of the relay."""

    def __init__(self, adb, scrcpy=None, display=None, command=None):
        self.adb = adb
        self.scrcpy = scrcpy
        self.display = display
        self.command = list(command) if command else None

    def available(self):
        return self.scrcpy is not None or self.command is not None

    def command_line(self, fps, size):
        if self.command:
            return list(self.command)
        server_file, version = self.scrcpy
        line = [sys.executable, os.path.abspath(__file__), "--scrcpy-relay", "--relay-framed",
                "--scrcpy-server", server_file, "--scrcpy-version", version,
                "--relay-size", str(size), "--relay-fps", str(fps), "--adb", self.adb.command[0]]
        line += ["--adb-arg=" + arg for arg in self.adb.command[1:]]
        if self.adb.serial:
            line += ["--serial", self.adb.serial]
        if self.display:
            line += ["--display", str(self.display)]
        return line

    def open(self, fps, size):
        if not self.available():
            raise AgentError(501, "the H.264 picture needs scrcpy's server on the Pi: run install-agent.sh again (it downloads it)")
        try:
            return subprocess.Popen(self.command_line(fps, size), stdin=subprocess.DEVNULL,
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        except OSError as error:
            raise AgentError(500, "the H.264 picture could not be started: %s" % error)

    @staticmethod
    def close(process):
        if process.poll() is None:
            process.kill()
        process.wait()
        for pipe in (process.stdout, process.stderr):
            if pipe is not None:
                pipe.close()


class VideoPipeline:
    """The live picture of the phone: `screenrecord` (H.264) -> ffmpeg -> JPEG pictures, ONE pipeline
    for all who look. It starts with the first viewer and stops a few seconds after the last one.
    `screenrecord` ends by itself after three minutes: the pipeline starts it again (the viewers
    keep their stream). A screen that does not change gives no new pictures.

    With scrcpy's server (`scrcpy`) the phone makes the video small itself and repeats its picture every
    100 ms when the screen stands still: the Pi decodes far less and a still screen still gives ~10 pictures
    a second. When that server gives no picture (VIDEO_SCRCPY_TRIES runs), this run of the pipeline goes back
    to `screenrecord`; the next start tries scrcpy's server again.

    `command` (a test) is a program that writes the JPEG pictures to its standard output, in place
    of `screenrecord` and ffmpeg."""

    def __init__(self, adb, display=None, command=None, ffmpeg="ffmpeg", retry_delay=0.5, idle_seconds=VIDEO_IDLE_SECONDS,
                 scrcpy=None):
        self.adb = adb
        self.display = display
        self.command = list(command) if command else None
        #  (the server file, its version): scrcpy's server in place of screenrecord.
        self.scrcpy = scrcpy
        self.ffmpeg = ffmpeg
        self.retry_delay = retry_delay
        self.idle_seconds = idle_seconds
        self.cond = threading.Condition()
        self.frame = None
        self.serial = 0
        self.viewers = 0
        self.running = False        #  the thread is there
        self.stopping = False
        self.error = None
        self.processes = []
        self.timer = None
        self.published_at = 0.0     #  when the last picture went out (the fps limit)
        self.params = (VIDEO_FPS[2], VIDEO_WIDTH[2])     #  the fps and the width the pipeline runs with
        self.pending = None         #  a picture that came too soon: it goes out when its time comes
        self.pending_timer = None
        self.scrcpy_off = None      #  why scrcpy's server gave no picture: screenrecord is used for this run

    def _commands(self, fps, width):
        if self.command:
            return [self.command]
        if self.scrcpy and self.scrcpy_off is None:
            record = self._scrcpy_command(fps, width)
        else:
            record = self._screenrecord_command()
        #  No fps filter here: it holds each picture until the next one comes in, and screenrecord
        #  sends a new one only when the screen changes, so a still screen gave no picture at all.
        #  The limit is kept in _offer(). A small probe: ffmpeg otherwise reads ~5 MB of video
        #  first, which a still phone screen takes minutes to send.
        #  With the small probe ffmpeg does not know the colour range when the JPEG encoder starts,
        #  and ffmpeg 7 then refuses ("Non full-range YUV is non-standard"): the pictures are made
        #  full range here. "-fflags nobuffer" gave no pictures at all from a pipe (ffmpeg 6 and 7).
        decode = [self.ffmpeg, "-loglevel", "error", "-flags", "low_delay",
                  "-probesize", "32", "-analyzeduration", "0",
                  "-f", "h264", "-i", "-", "-vf", "scale=%d:-2,format=yuvj420p" % width,
                  "-strict", "-1", "-q:v", "5", "-flush_packets", "1", "-f", "mjpeg", "-"]
        return [record, decode]

    def _scrcpy_command(self, fps, width):
        """This agent itself as the relay of scrcpy's server (scrcpy_relay): it writes the H.264 that ffmpeg
        reads. The longest side is asked of the server at 2.5 times the width (a phone that stands is about
        twice as high as wide), so that ffmpeg makes the picture smaller and never larger."""
        server_file, version = self.scrcpy
        line = [sys.executable, os.path.abspath(__file__), "--scrcpy-relay",
                "--scrcpy-server", server_file, "--scrcpy-version", version,
                "--relay-size", str(int(width * 2.5)), "--relay-fps", str(fps),
                "--adb", self.adb.command[0]]
        line += ["--adb-arg=" + arg for arg in self.adb.command[1:]]
        if self.adb.serial:
            line += ["--serial", self.adb.serial]
        if self.display:
            line += ["--display", str(self.display)]
        return line

    @property
    def source(self):
        """Where the picture comes from now: "scrcpy" or "screenrecord"."""
        return "scrcpy" if self.scrcpy and self.scrcpy_off is None else "screenrecord"

    def _screenrecord_command(self):
        record = self.adb.line("exec-out", "screenrecord", "--output-format=h264",
                               "--bit-rate", "6000000", "--time-limit", str(RECORD_SECONDS))
        if self.display:
            record += ["--display-id", str(self.display)]
        record.append("-")
        return record

    def open(self, fps, width):
        """A viewer starts: the pipeline is started when it is not there."""
        with self.cond:
            self.viewers += 1
            if self.timer is not None:
                self.timer.cancel()
                self.timer = None
            #  One that is just being stopped goes on instead.
            self.stopping = False
            if not self.running:
                self.running = True
                self.error = None
                self.frame = None
                self.scrcpy_off = None
                self.params = (fps, width)
                threading.Thread(target=self._run, args=(fps, width), daemon=True).start()
            elif fps > self.params[0] or width > self.params[1]:
                #  A viewer that wants more (the stream in OBS after the small picture of the setup): the
                #  pipeline starts again with the most that is asked; the others see a second without pictures.
                self.params = (max(fps, self.params[0]), max(width, self.params[1]))
                self._kill()

    def close(self):
        """A viewer is gone: with the last one the pipeline stops, after a while."""
        with self.cond:
            self.viewers -= 1
            if self.viewers <= 0:
                self.viewers = 0
                self.timer = threading.Timer(self.idle_seconds, self._idle)
                self.timer.daemon = True
                self.timer.start()

    def _idle(self):
        with self.cond:
            if self.viewers == 0:
                self.stopping = True
                self._kill()
                self.cond.notify_all()

    def _idle_now(self):
        """Stops it without waiting (the end of a test)."""
        with self.cond:
            if self.timer is not None:
                self.timer.cancel()
            self.stopping = True
            self._kill()
            self.cond.notify_all()

    def _kill(self):
        for process in self.processes:
            try:
                process.kill()
            except OSError:
                pass

    def wait(self, serial, timeout):
        """(picture, serial, alive): the newest picture when it is newer than `serial`, the same one
        again after the timeout. Not alive: the pipeline gave up or was stopped (see `error`)."""
        with self.cond:
            self.cond.wait_for(lambda: self.serial != serial or not self.running, timeout)
            return self.frame, self.serial, self.running

    def first(self, timeout):
        """The newest picture, waiting for the first one when there is none yet: (picture, serial,
        alive) like wait()."""
        with self.cond:
            self.cond.wait_for(lambda: self.frame is not None or not self.running, timeout)
            return self.frame, self.serial, self.running

    def _publish(self, frame):
        with self.cond:
            self.frame = frame
            self.serial += 1
            self.cond.notify_all()

    def _offer(self, frame, fps, now=None):
        """At most `fps` pictures a second: one that comes too soon waits, and a newer one takes its
        place. The last one always goes out, so a screen that stops changing is shown as it is."""
        now = time.monotonic() if now is None else now
        with self.cond:
            wait = self.published_at + 1.0 / fps - now
            if wait <= 0:
                self.pending = None
                self.published_at = now
            else:
                self.pending = frame
                if self.pending_timer is None:
                    self.pending_timer = threading.Timer(wait, self._flush)
                    self.pending_timer.daemon = True
                    self.pending_timer.start()
                return False
        self._publish(frame)
        return True

    def _flush(self):
        with self.cond:
            self.pending_timer = None
            frame, self.pending = self.pending, None
            if frame is None:
                return
            self.published_at = time.monotonic()
        self._publish(frame)

    def _run(self, fps, width):
        failures = 0
        scrcpy_failures = 0
        try:
            while True:
                with self.cond:
                    if self.stopping:
                        return
                    fps, width = self.params
                pictures, note = self._once(fps, width)
                with self.cond:
                    if self.stopping:
                        return
                    asked_more = self.params != (fps, width)
                if pictures:
                    failures = 0
                    scrcpy_failures = 0
                elif asked_more:
                    continue        #  (stopped before its first picture because more was asked: not a failure)
                elif self.source == "scrcpy":
                    #  (an older phone, a server that does not start: screenrecord still works)
                    scrcpy_failures += 1
                    if scrcpy_failures >= VIDEO_SCRCPY_TRIES:
                        self.scrcpy_off = note or "scrcpy's server gave no picture"
                        print("The live picture goes back to screenrecord: %s" % self.scrcpy_off, file=sys.stderr, flush=True)
                        continue
                else:
                    failures += 1
                    self.error = note or "the picture stopped at once"
                    if failures >= 3:
                        return
                time.sleep(self.retry_delay)
        finally:
            with self.cond:
                self.running = False
                self.processes = []
                self.cond.notify_all()

    def _once(self, fps, width):
        """One run of the pipeline: how many pictures it gave, and what it said when it ended."""
        commands = self._commands(fps, width)
        #  (scrcpy's relay says on its standard error why the server did not start: that is told, not ffmpeg's
        #  complaint about the empty video. It says little, so its pipe does not fill up.)
        relay_says = self.source == "scrcpy" and not self.command
        processes = []
        try:
            previous = None
            for index, command in enumerate(commands):
                last = index == len(commands) - 1
                told = last or (index == 0 and relay_says)
                process = subprocess.Popen(command, stdin=previous.stdout if previous else subprocess.DEVNULL,
                                           stdout=subprocess.PIPE, stderr=subprocess.PIPE if told else subprocess.DEVNULL)
                if previous:
                    previous.stdout.close()
                processes.append(process)
                previous = process
        except FileNotFoundError as error:
            for process in processes:
                process.kill()
                process.wait()
                for pipe in (process.stdout, process.stderr):
                    if pipe is not None:
                        pipe.close()
            what = "ffmpeg is not installed here (sudo apt install ffmpeg)" if commands[-1][0] == self.ffmpeg else str(error)
            return 0, what
        with self.cond:
            self.processes = processes
            if self.params != (fps, width):
                self._kill()        #  (more was asked while it started: again at once with that)
        pictures = 0
        buffer = b""
        try:
            stream = processes[-1].stdout
            while True:
                chunk = stream.read1(65536)
                if not chunk:
                    break
                buffer += chunk
                while True:
                    start = buffer.find(b"\xff\xd8")
                    if start < 0:
                        buffer = buffer[-1:]
                        break
                    end = buffer.find(b"\xff\xd9", start + 2)
                    if end < 0:
                        buffer = buffer[start:]
                        break
                    if self.command:
                        self._publish(buffer[start:end + 2])
                    else:
                        self._offer(buffer[start:end + 2], fps)
                    pictures += 1
                    buffer = buffer[end + 2:]
        finally:
            for process in processes:
                process.kill()
            note = processes[-1].stderr.read().decode(errors="ignore").strip() if processes[-1].stderr else ""
            if relay_says and not pictures and len(processes) > 1 and processes[0].stderr:
                note = processes[0].stderr.read().decode(errors="ignore").strip() or note
            for process in processes:
                process.wait()
                for pipe in (process.stdout, process.stderr):
                    if pipe is not None:
                        pipe.close()
        return pictures, note[-300:]


class AudioRelay:
    """The sound of the phone (GET /v1/audio): this agent itself as the relay of scrcpy's server with sound only
    (scrcpy_relay with audio). One listener at a time: a new one ends the one before (AIPlaysAll listens, and passes
    the sound on to all who want it).

    `scrcpy` is (the server file, its version); None: there is no sound. `command` (a test) is a program that writes
    the sound to its standard output in place of the relay."""

    def __init__(self, adb, scrcpy=None, command=None):
        self.adb = adb
        self.scrcpy = scrcpy
        self.command = list(command) if command else None
        self.lock = threading.Lock()
        self.process = None

    def available(self):
        return self.scrcpy is not None or self.command is not None

    def command_line(self):
        if self.command:
            return list(self.command)
        server_file, version = self.scrcpy
        line = [sys.executable, os.path.abspath(__file__), "--scrcpy-relay", "--relay-audio",
                "--scrcpy-server", server_file, "--scrcpy-version", version, "--adb", self.adb.command[0]]
        line += ["--adb-arg=" + arg for arg in self.adb.command[1:]]
        if self.adb.serial:
            line += ["--serial", self.adb.serial]
        return line

    def open(self):
        """Starts the sound (and ends the one that was playing). The process: its output is the sound."""
        if not self.available():
            raise AgentError(501, "the sound needs scrcpy's server on the Pi: run install-agent.sh again (it downloads it)")
        with self.lock:
            if self.process is not None and self.process.poll() is None:
                self.process.kill()
            try:
                self.process = subprocess.Popen(self.command_line(), stdin=subprocess.DEVNULL,
                                                stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            except OSError as error:
                raise AgentError(500, "the sound could not be started: %s" % error)
            return self.process

    def close(self, process):
        if process.poll() is None:
            process.kill()
        process.wait()
        for pipe in (process.stdout, process.stderr):
            if pipe is not None:
                pipe.close()
        with self.lock:
            if self.process is process:
                self.process = None

    @staticmethod
    def first(process, seconds):
        """The first bytes of the sound, waited for up to `seconds`. (b"", why) when the relay ended without
        sound; (None, queue) when it is still there but has said nothing yet: the first bytes come in that queue."""
        #  A thread reads: select() takes no pipes on Windows (the tests run there too).
        got = queue.Queue()
        threading.Thread(target=lambda: got.put(process.stdout.read1(65536)), daemon=True).start()
        try:
            data = got.get(timeout=seconds)
        except queue.Empty:
            return None, got
        if data:
            return data, ""
        process.wait()
        why = process.stderr.read().decode(errors="ignore").strip()[-400:]
        return b"", why or "the phone gave no sound"


class Updater:
    """POST /v1/update: the agent updates itself from the clone of AIPlaysAll that it was installed from (install-agent.sh
    writes its folder to ~/aiplaysall-agent/source). It runs in a unit of its own (`sudo -n systemd-run`), because
    install-agent.sh restarts the agent, which would end anything the agent started itself.

    `command` (a test) is run in place of systemd-run, with the folder of the clone as its last argument."""

    UNIT = "aiplaysall-agent-update"

    def __init__(self, folder=None, command=None, systemctl=("systemctl",), service_folder=SERVICE_FOLDER,
                 start=("sudo", "-n", "/usr/bin/systemctl"), root_log=UPDATE_LOG):
        self.folder = folder or os.path.dirname(os.path.abspath(__file__))
        self.command = list(command) if command else None
        self.systemctl = list(systemctl)
        self.service_folder = service_folder
        self.start_command = list(start)
        self.root_log = root_log

    def by_root(self):
        """True when install-agent.sh 0.5.2 or newer wrote the service of root that updates the agent."""
        return os.path.exists(os.path.join(self.service_folder, UPDATE_SERVICE))

    def source(self):
        try:
            with open(os.path.join(self.folder, "source"), encoding="utf-8") as handle:
                source = handle.read().strip()
        except OSError:
            return None
        return source if source and os.path.isdir(os.path.join(source, ".git")) else None

    def log_file(self):
        return self.root_log if self.by_root() else os.path.join(self.folder, "update.log")

    def running(self):
        for unit in (UPDATE_SERVICE, self.UNIT):
            try:
                done = subprocess.run(self.systemctl + ["is-active", unit], capture_output=True, timeout=10)
            except (OSError, subprocess.TimeoutExpired):
                continue
            if done.stdout.decode(errors="ignore").strip() in ("active", "activating"):
                return True
        return False

    def state(self):
        try:
            with open(self.log_file(), encoding="utf-8", errors="replace") as handle:
                log = handle.read()[-4000:]
        except OSError:
            log = ""
        return {"running": self.running(), "log": log}

    COMMIT = re.compile(r"[0-9a-f]{40}\Z")

    def start(self, commit=None):
        """`commit`: the commit to update to (40 hex digits), or None for the newest main."""
        if commit is not None and (not isinstance(commit, str) or not self.COMMIT.match(commit)):
            raise AgentError(400, "commit must be the 40 hex digits of a commit")
        if self.by_root():
            return self._start_by_root(commit)
        source = self.source()
        if source is None:
            raise AgentError(409, "this agent was not installed from a clone of AIPlaysAll, so it cannot update itself "
                                  "(install it once with install-agent.sh from a clone)")
        if self.running():
            return {"started": False, "running": True}
        #  "$0" is the folder of the clone, "$1" the commit (checked above, or empty): no text of a request is ever part
        #  of the command itself. With a commit, git fetches exactly that one, and the check after the checkout makes
        #  sure that HEAD is it: what runs as the installer is the code of the build of AIPlaysAll that asked.
        script = ('exec >"%s" 2>&1; echo "== $(date) update of the agent to ${1:-the newest main} =="; '
                  'git -C "$0" fetch --depth 1 origin "${1:-main}" && git -C "$0" checkout --detach FETCH_HEAD '
                  '&& { [ -z "$1" ] || [ "$(git -C "$0" rev-parse HEAD)" = "$1" ]; } '
                  '&& bash "$0/Mobile/agent/install-agent.sh"; '
                  'echo "== $(date) done ($?) =="') % self.log_file()
        extra = [commit] if commit else []
        if self.command:
            line = self.command + [source] + extra
        else:
            import pwd
            user = pwd.getpwuid(os.getuid())
            line = ["sudo", "-n", "systemd-run", "--unit", self.UNIT, "--collect", "--uid", user.pw_name,
                    "--setenv", "HOME=" + user.pw_dir, "--setenv", "AIPLAYSALL_HIDE_TOKEN=1",
                    "--working-directory", user.pw_dir, "/bin/bash", "-c", script, source] + extra
        try:
            done = subprocess.run(line, capture_output=True, timeout=30)
        except (OSError, subprocess.TimeoutExpired) as error:
            raise AgentError(409, "the update could not be started: %s" % error)
        if done.returncode != 0:
            why = done.stderr.decode(errors="ignore").strip()[-300:]
            if "password" in why:
                why = "sudo asks for a password on this Pi (the SD card of AIPlaysAll sets up sudo without one): " + why
            raise AgentError(409, "the update could not be started: " + (why or "exit %d" % done.returncode))
        return {"started": True, "running": True}

    def _start_by_root(self, commit):
        if self.running():
            return {"started": False, "running": True}
        request = os.path.join(self.folder, "update-commit")
        try:
            if commit:
                with open(request + ".new", "w", encoding="ascii") as handle:
                    handle.write(commit)
                os.replace(request + ".new", request)
            elif os.path.exists(request):
                os.remove(request)
        except OSError as error:
            raise AgentError(409, "the update could not be started: %s" % error)
        line = self.start_command + ["start", "--no-block", UPDATE_SERVICE]
        try:
            done = subprocess.run(line, capture_output=True, timeout=30)
        except (OSError, subprocess.TimeoutExpired) as error:
            raise AgentError(409, "the update could not be started: %s" % error)
        if done.returncode != 0:
            why = done.stderr.decode(errors="ignore").strip()[-300:]
            if "password" in why:
                why = "sudo asks for a password: run install-agent.sh on the Pi once more (it writes the rule): " + why
            raise AgentError(409, "the update could not be started: " + (why or "exit %d" % done.returncode))
        return {"started": True, "running": True}


class Phone:
    """What can be done with the phone: the endpoints, with their arguments checked."""

    def __init__(self, adb, display=None, video=None, bot=None, heat_file=PI_TEMPERATURE_FILE, audio=None, finger=None,
                 control=None, h264=None):
        self.adb = adb
        self.finger = finger if finger is not None else Finger(adb)
        self.control = control if control is not None else ScrcpyControl(adb)
        self.h264 = h264 if h264 is not None else H264Relay(adb)
        self.heat_file = heat_file
        #  The files of the bot of the Pi for the change of the display (spin_stop.py: WM_FILE, ALLOW_FILE, NO_ADAPT_FILE).
        home = os.path.expanduser("~")
        self.wm_file = os.path.join(home, "gamebot_wm_override.json")
        self.allow_file = os.path.join(home, "gamebot_allow_unsupported")
        self.no_adapt_file = os.path.join(home, "gamebot_no_display_change")
        self.display = display
        self.video = video if video is not None else VideoPipeline(adb, display)
        self.audio = audio if audio is not None else AudioRelay(adb)
        self.bot = bot if bot is not None else Bot()
        self._launch = None             #  the command that starts the game (it runs while the game starts)
        self._launch_lock = threading.Lock()

    @staticmethod
    def _int(value, name, low=0, high=MAX_COORDINATE):
        if isinstance(value, bool) or not isinstance(value, (int, float)) or value != int(value):
            raise AgentError(400, "%s must be a whole number" % name)
        value = int(value)
        if value < low or value > high:
            raise AgentError(400, "%s must be from %d to %d" % (name, low, high))
        return value

    def info(self):
        model = self.adb.run("shell", "getprop", "ro.product.model").strip()
        android = self.adb.run("shell", "getprop", "ro.build.version.release").strip()
        size = self.adb.run("shell", "wm", "size")
        #  "Physical size: 1080x2340", and a line "Override size: ..." when it was changed: that one counts.
        found = re.findall(r"(Physical|Override) size:\s*(\d+)x(\d+)", size)
        width = height = 0
        for kind, w, h in found:
            width, height = int(w), int(h)
            if kind == "Override":
                break
        return {"model": model, "android": android, "width": width, "height": height,
                "display": self.display, "video_source": self.video.source,
                "audio": self.audio.available(), "finger": self.finger.available(),
                "video_h264": self.h264.available(), "touch_source": self.control.source}

    def heat(self):
        """The temperatures that the bot of the Pi watches (read_heat() of gamebot.py): `phone`, the battery of the phone
        (`dumpsys battery` says it in tenths of a degree), and `pi`, the processor of this machine; null for what cannot be read."""
        phone = pi = None
        try:
            found = re.search(r"^\s*temperature:\s*(-?\d+)", self.adb.run("shell", "dumpsys", "battery"), re.M)
            phone = int(found.group(1)) / 10.0 if found else None
        except Exception:  # noqa: BLE001  (a phone that does not answer is no temperature)
            phone = None
        try:
            with open(self.heat_file) as handle:
                pi = int(handle.read().strip()) / 1000.0
        except (OSError, ValueError):
            pi = None
        return {"phone": phone, "pi": pi}

    #  What `dumpsys window` says when the phone shows its lock screen (keyguard_showing() of spin_stop.py: any of these).
    KEYGUARD_WORDS = ("mKeyguardShowing=true", "isKeyguardShowing=true", "mShowingLockscreen=true", "KeyguardShowing=true")

    def power(self, only=None):
        """What the bot of the Pi asks of the phone now and then: `awake`, is the screen on (`dumpsys power` has mWakefulness=Awake), and `locked`,
        does it show the lock screen (`dumpsys window`, keyguard_showing() of spin_stop.py). `only` ("awake" or "locked") asks for one of them; the
        other is then left out. A phone that does not answer is an error: neither a yes nor a no."""
        if only not in (None, "awake", "locked"):
            raise AgentError(400, "only must be awake or locked")
        answer = {}
        if only in (None, "awake"):
            answer["awake"] = "mWakefulness=Awake" in self.adb.run("shell", "dumpsys", "power")
        if only in (None, "locked"):
            window = self.adb.run("shell", "dumpsys", "window")
            answer["locked"] = any(word in window for word in self.KEYGUARD_WORDS)
        return answer

    def _record_text(self):
        try:
            with open(self.wm_file, encoding="utf-8", errors="replace") as handle:
                return handle.read(DISPLAY_RECORD_BYTES)
        except OSError:
            return None

    def display_state(self, only=None):
        """The shape of the screen as Android draws it (what the bot of the Pi asks in wm_info(), load_wm_record() and for the two switch files):
        `wm` is what `wm size` says; `record` the text of the record of what was changed (null: there is none), `allow` and `no_adapt` whether the
        two switch files exist, `paths` where they are. `only` ("wm" or "files") asks for one of the two parts; "files" does not ask the phone."""
        if only not in (None, "wm", "files"):
            raise AgentError(400, "only must be wm or files")
        answer = {}
        if only in (None, "wm"):
            answer["wm"] = self.adb.run("shell", "wm", "size").replace("\r\n", "\n")     #  (an adb through a terminal ends its lines with \r\n)
        if only in (None, "files"):
            answer["record"] = self._record_text()
            answer["allow"] = os.path.exists(self.allow_file)
            answer["no_adapt"] = os.path.exists(self.no_adapt_file)
            answer["paths"] = {"record": self.wm_file, "allow": self.allow_file, "no_adapt": self.no_adapt_file}
        return answer

    def display_change(self, body):
        """Change the display and put it back, in the steps of adapt_display() and restore_display() of spin_stop.py: `record` first (what is going to be
        changed is written down), then `size`, and `reset` (and `forget` for the record) when it is over. `size` only goes with a record that names it,
        so that there is always a way back, and not while the switch file ~/gamebot_no_display_change exists."""
        action = body.get("action")
        if action == "record":
            size, was, model, moment = body.get("set"), body.get("was"), body.get("model"), body.get("time")
            if not isinstance(size, str) or not DISPLAY_SIZE.match(size):
                raise AgentError(400, "set must be a size like 1080x1348")
            if not isinstance(was, str) or not DISPLAY_WAS.match(was):
                raise AgentError(400, "was must be a size like 1080x2400")
            if not isinstance(model, str) or len(model) > 100:
                raise AgentError(400, "model must be a text of at most 100 letters")
            if isinstance(moment, bool) or not isinstance(moment, (int, float)):
                raise AgentError(400, "time must be a number")
            try:
                with open(self.wm_file, "w", encoding="utf-8") as handle:
                    json.dump({"set": size, "time": moment, "model": model, "was": was}, handle)
            except OSError as error:
                raise AgentError(500, str(error))
        elif action == "forget":
            try:
                os.remove(self.wm_file)
            except OSError:
                pass
        elif action == "size":
            size = body.get("size")
            if not isinstance(size, str) or not DISPLAY_SIZE.match(size):
                raise AgentError(400, "size must be like 1080x1348")
            if os.path.exists(self.no_adapt_file):
                raise AgentError(409, "the display size is not changed: %s exists" % self.no_adapt_file)
            try:
                record = json.loads(self._record_text() or "")
            except ValueError:
                record = None
            if not isinstance(record, dict) or record.get("set") != size:
                raise AgentError(409, "write down what is going to be changed first (action record with set %s)" % size)
            self.adb.run("shell", "wm", "size", size)
        elif action == "reset":
            self.adb.run("shell", "wm", "size", "reset")
        else:
            raise AgentError(400, "action must be record, size, reset or forget")

    def unlock(self):
        """`wm dismiss-keyguard`: the swipe lock screen goes away (a PIN or a pattern does not)."""
        self.adb.run("shell", "wm", "dismiss-keyguard")

    def screen_jpeg(self):
        """(JPEG, width, height) of the screen, or None when it cannot be made (then the PNG of screen() is used).
        Much faster than the PNG: the phone does not compress (a PNG of a big screen takes it about a second),
        the Pi makes a JPEG of it with ffmpeg, and that is about a quarter of the PNG over the network.
        Full colour (4:4:4) and a high quality, so that the text and the colours stay as they are."""
        if getattr(self, "_jpeg_failed", False):
            return None
        args = ["exec-out", "screencap"]
        if self.display:
            args += ["-d", str(self.display)]
        raw = self.adb.run(*args, binary=True)
        found = raw_screen(raw)
        if found is None:
            if raw.find(b"\x89PNG") >= 0:
                self._jpeg_failed = True            #  (an adb that gives a PNG anyway: no use trying again)
            return None
        width, height, pixels, data = found
        ffmpeg = getattr(self.video, "ffmpeg", None) or "ffmpeg"
        try:
            done = subprocess.run([ffmpeg, "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", pixels,
                                   "-s", "%dx%d" % (width, height), "-i", "-", "-frames:v", "1",
                                   "-pix_fmt", "yuvj444p", "-q:v", "2", "-f", "mjpeg", "-"],
                                  input=data, capture_output=True, timeout=20)
        except FileNotFoundError:
            self._jpeg_failed = True
            return None
        except subprocess.TimeoutExpired:
            return None
        if done.returncode != 0 or not done.stdout.startswith(b"\xff\xd8"):
            return None
        return done.stdout, width, height

    def screen(self):
        args = ["exec-out", "screencap"]
        if self.display:
            args += ["-d", str(self.display)]
        args.append("-p")
        raw = self.adb.run(*args, binary=True)
        start = raw.find(b"\x89PNG")
        if start < 0:
            raise AgentError(502, "the phone gave no picture (is the screen on and unlocked?)")
        return raw[start:]

    def _scrcpy(self, plan):
        """The gesture through scrcpy's server (ScrcpyControl): True when it went; False when `input` has to do it."""
        try:
            return self.control.play(plan)
        except ControlLost as lost:
            if lost.started:
                #  Part of it reached the phone: not again through `input` (a tap must never be done twice).
                raise AgentError(502, "the touch broke off halfway (scrcpy's server ended): %s" % lost)
            return False

    def tap(self, body):
        x = self._int(body.get("x"), "x")
        y = self._int(body.get("y"), "y")
        ms = self._int(body.get("ms", 120), "ms", 1, MAX_MS)
        kind = body.get("kind", "press")
        if kind not in ("tap", "motion", "press"):
            raise AgentError(400, 'kind is "press", "tap" or "motion"')
        if kind == "tap":
            plan = [(0.0, touch_message(MOTION_DOWN, x, y, True)), (0.0, touch_message(MOTION_UP, x, y, False))]
        elif kind == "motion":
            plan = [(0.0, touch_message(MOTION_DOWN, x, y, True)), (ms / 1000.0, touch_message(MOTION_UP, x, y, False))]
        else:
            plan = swipe_plan(x, y, x, y, ms)
        if self._scrcpy(plan):
            return
        if kind == "tap":
            #  Some screens of a game take this and not a press.
            self.adb.quick("input", "tap", x, y)
        elif kind == "motion":
            #  Finger down, a moment, finger up: separate touch events.
            self.adb.quick("input motionevent DOWN %d %d; sleep %.2f; input motionevent UP %d %d" % (x, y, ms / 1000.0, x, y))
        elif kind == "press":
            #  A press of a moment: Pokemon GO (Unity) misses a very short tap.
            self.adb.quick("input", "swipe", x, y, x, y, ms)
        else:
            raise AgentError(400, 'kind is "press", "tap" or "motion"')

    def swipe(self, body):
        x1 = self._int(body.get("x1"), "x1")
        y1 = self._int(body.get("y1"), "y1")
        x2 = self._int(body.get("x2"), "x2")
        y2 = self._int(body.get("y2"), "y2")
        ms = self._int(body.get("ms", 300), "ms", 1, MAX_MS)
        if self._scrcpy(swipe_plan(x1, y1, x2, y2, ms)):
            return
        self.adb.quick("input", "swipe", x1, y1, x2, y2, ms)

    def swipes(self, body):
        strokes = body.get("strokes")
        if not isinstance(strokes, list) or not strokes or len(strokes) > MAX_STROKES:
            raise AgentError(400, "strokes must be a list of 1 to %d swipes" % MAX_STROKES)
        parts = []
        plan = []
        for stroke in strokes:
            if not isinstance(stroke, list) or len(stroke) != 5:
                raise AgentError(400, "a stroke is [x1, y1, x2, y2, ms]")
            x1, y1, x2, y2 = (self._int(v, n) for v, n in zip(stroke[:4], ("x1", "y1", "x2", "y2")))
            ms = self._int(stroke[4], "ms", 1, MAX_MS)
            parts.append("input swipe %d %d %d %d %d" % (x1, y1, x2, y2, ms))
            plan += swipe_plan(x1, y1, x2, y2, ms)
        if self._scrcpy(plan):
            return
        #  One command for all of them: the phone starts the next swipe the moment one is
        #  done, with no trip to the computer in between. Only numbers are in the line.
        self.adb.quick("; ".join(parts))

    def touch(self, body):
        """Touch events one after another (a finger down, moved, up): one command, so that nothing comes in between."""
        events = body.get("events")
        if not isinstance(events, list) or not events or len(events) > MAX_TOUCHES:
            raise AgentError(400, "events must be a list of 1 to %d touch events" % MAX_TOUCHES)
        parts = []
        for event in events:
            if not isinstance(event, list) or len(event) != 3 or event[0] not in TOUCH_ACTIONS:
                raise AgentError(400, "a touch event is [action, x, y] with action DOWN, MOVE or UP")
            x = self._int(event[1], "x")
            y = self._int(event[2], "y")
            parts.append("input motionevent %s %d %d" % (event[0], x, y))
        #  (only the three words and numbers are in the line)  What the phone writes is the answer: an Android that does not know
        #  these events says so, and then the caller throws without them.
        try:
            out = self.adb.quick("{ " + "; ".join(parts) + "; } 2>&1")
        except AgentError as e:
            out = str(e)
        return {"out": out if isinstance(out, str) else out.decode(errors="ignore")}

    def finger_gesture(self, body):
        """POST /v1/finger: a gesture of the touch screen of its own (Finger), in the pixels that `input` takes."""
        size = self.info()
        return self.finger.gesture(body.get("events"), size["width"], size["height"])

    def key(self, body):
        if "keycode" in body:
            code = self._int(body["keycode"], "keycode", 0, 300)
        else:
            name = body.get("key")
            if not isinstance(name, str) or name.upper() not in KEYS:
                raise AgentError(400, "key must be one of " + ", ".join(sorted(KEYS)))
            code = KEYS[name.upper()]
        if self._scrcpy([(0.0, key_message(KEY_DOWN, code)), (0.0, key_message(KEY_UP, code))]):
            return
        self.adb.quick("input", "keyevent", code)

    def text(self, body):
        text = body.get("text")
        if not isinstance(text, str) or len(text) > MAX_TEXT or not TEXT_ALLOWED.match(text):
            raise AgentError(400, "text: up to %d letters, digits, spaces and . , _ @ : / + - &" % MAX_TEXT)
        if text and self._scrcpy([(0.0, text_message(text))]):
            return
        if text:
            #  `input text` takes %s for a space; the quotes keep & (the search of the Pokémon storage, 'Lapras&cp1745') from the shell
            #  of the phone (TEXT_ALLOWED has no quote, so nothing gets out of them).
            self.adb.quick("input", "text", "'" + text.replace(" ", "%s") + "'")

    def wake(self):
        #  (`input`: scrcpy's server is started with power_on=false and may not be there while the screen is off)
        self.adb.quick("input", "keyevent", KEYS["WAKEUP"])

    def app(self, body):
        """Close or start the Pokemon GO app; what it says goes in the answer."""
        action = body.get("action")
        package = body.get("package")
        if action not in APP_ACTIONS:
            raise AgentError(400, "action is " + ", ".join('"%s"' % a for a in APP_ACTIONS))
        if action == "list":
            #  The apps of the stores that have "pokemongo" in their name (as `pm list packages` says), the ones /v1/app may close and start.
            out = self.adb.run("shell", "pm", "list", "packages", "pokemongo")
            found = {line.split(":", 1)[1].strip() for line in out.splitlines() if line.startswith("package:")}
            return {"packages": sorted((p for p in found if APP_PACKAGE.match(p)), key=lambda p: (p != APP_MAIN, p))}
        if not isinstance(package, str) or not APP_PACKAGE.match(package):
            raise AgentError(400, "package is the name of a Pokemon GO app (com.nianticlabs.pokemongo...)")
        with self._launch_lock:
            if action == "stop":
                self.adb.run("shell", "am", "force-stop", package)
                return {}
            if action == "start":
                self._end_launch()
                #  `monkey` does not come back while the game is starting (it waits for the app): the caller looks
                #  at the screen meanwhile and asks how it went with "state".
                line = self.adb.line("shell", "monkey", "-p", package, "-c", "android.intent.category.LAUNCHER", "1")
                try:
                    self._launch = subprocess.Popen(line, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
                except FileNotFoundError:
                    raise AgentError(502, "adb is not installed here (sudo apt install adb)")
                return {}
            if action == "state":
                if self._launch is None:
                    raise AgentError(409, "the game was not started")
                code = self._launch.poll()
                if code is None:
                    return {"running": True, "code": 0, "error": ""}
                error = self._launch.stderr.read(APP_ERROR_BYTES).decode(errors="ignore") if self._launch.stderr else ""
                return {"running": False, "code": code, "error": error}
            self._end_launch()
            return {}

    def _end_launch(self):
        """Let go of the start command that still runs (the game itself goes on)."""
        launch, self._launch = self._launch, None
        if launch is None:
            return
        if launch.poll() is None:
            launch.kill()
        launch.wait()
        if launch.stderr:
            launch.stderr.close()


class Bot:
    """The Pokemon GO bot of Mobile/ as the agent shows it and starts it: a service called spin-stop that
    reads its switches from ~/gamebot_control.json. `home` is where its files are (the home folder of the
    user of the agent), `systemctl` the command that starts and stops services."""

    def __init__(self, home=None, systemctl=("sudo", "-n", "/usr/bin/systemctl"), status=("systemctl",), python=None):
        self.home = home or os.path.expanduser("~")
        self.systemctl = list(systemctl)
        self.status = list(status)
        #  The python that runs a test of the bot: the one of its environment (a test puts another here).
        self.python = list(python) if python else None
        self.lock = threading.Lock()
        self.test = {"key": "", "title": "", "proc": None, "t0": 0.0, "end": 0.0, "ok": None, "result": ""}
        self._chapters = (None, [])

    def _path(self, name):
        return os.path.join(self.home, name)

    def installed(self):
        return os.path.exists(self._path("gamebot.py"))

    def running(self):
        try:
            done = subprocess.run(self.status + ["is-active", BOT_SERVICE], capture_output=True, timeout=10)
        except (OSError, subprocess.SubprocessError):
            return False
        return done.stdout.decode(errors="ignore").strip() == "active"

    def control(self):
        try:
            with open(self._path("gamebot_control.json"), "r", encoding="utf-8") as handle:
                value = json.load(handle)
            return value if isinstance(value, dict) else {}
        except (OSError, ValueError):
            return {}

    def file(self, name):
        """One of BOT_FILES of the home folder, as bytes; nothing else can be read."""
        if name not in BOT_FILES:
            raise AgentError(400, "name is one of " + ", ".join(BOT_FILES))
        try:
            with open(self._path(name), "rb") as handle:
                data = handle.read(BOT_FILE_BYTES + 1)
        except FileNotFoundError:
            raise AgentError(404, "the bot has no " + name)
        except OSError as error:
            raise AgentError(502, "%s cannot be read: %s" % (name, error))
        if len(data) > BOT_FILE_BYTES:
            raise AgentError(413, name + " is too big")
        return data

    def log_lines(self, count):
        try:
            with open(self._path("spin.log"), "rb") as handle:
                handle.seek(0, 2)
                handle.seek(max(handle.tell() - 60000, 0))
                lines = handle.read().decode("utf-8", errors="ignore").splitlines()
        except OSError:
            return []
        return lines[-count:]

    def state(self, lines):
        control = self.control()
        #  A switch that was never touched is on (but for a few), as the web interface of the bot shows it.
        options = {key: bool(control.get(key, key not in BOT_SWITCHES_OFF)) for key in BOT_SWITCHES}
        return {
            "installed": self.installed(), "running": self.running(), "options": options,
            "throw_target": control.get("throw_target", "realistic"),
            "daily_time": control.get("daily_time", "08:00"),
            "daily_max_min": control.get("daily_max_min", 480),
            "battle_app": control.get("battle_app", ""),
            "battle_league": control.get("battle_league", "Great League"),
            "battle_count": control.get("battle_count", 5),
            "today": self.today(),
            "battles": self.battles(),
            "test": self.test_state(),
            "log": self.log_lines(lines),
        }

    def today(self):
        """The counters of today as the bot keeps them: the last '(today: 6 caught, 0 fled, 3 stops, 2 won,
        1 lost)' of today's lines in its log (zero for the ones it has not counted yet, all zero on a new day)."""
        day = time.strftime("%Y-%m-%d")
        counters = dict.fromkeys(BOT_TODAY_COUNTERS, 0)
        try:
            with open(self._path("spin.log"), "rb") as handle:
                handle.seek(0, 2)
                handle.seek(max(handle.tell() - 400000, 0))
                lines = handle.read().decode("utf-8", errors="ignore").splitlines()
        except OSError:
            return dict(counters, day=day)
        for line in reversed(lines):
            if not line.startswith(day):
                if line[:4].isdigit():
                    break                       #  an older day: nothing of today yet
                continue
            found = BOT_TODAY.search(line)
            if found:
                for number, name in re.findall(r"(\d+) (\w+)", found.group(1)):
                    if name in counters:
                        counters[name] = int(number)
                break
        return dict(counters, day=day)

    def battles(self):
        """The GO Battle League matches of today, as the bot's log tells them: how many were won and lost, and
        the last twenty (time, league, result, whether it was given up). 'Reset' of the bot's web interface
        counts from that moment on, here too."""
        today = time.strftime("%Y-%m-%d")
        since = ""
        try:
            with open(self._path("battle_count_reset.json"), "r", encoding="utf-8") as handle:
                since = str(json.load(handle).get("at", ""))
        except (OSError, ValueError, AttributeError):
            pass
        won = lost = 0
        done = []
        league = ""
        try:
            with open(self._path("spin.log"), "rb") as handle:
                handle.seek(0, 2)
                handle.seek(max(handle.tell() - 2000000, 0))
                lines = handle.read().decode("utf-8", errors="ignore").splitlines()
        except OSError:
            lines = []
        for line in lines:
            if not line.startswith(today):
                continue
            found = BOT_BATTLE_SET.search(line)
            if found:
                league = found.group(1)
            found = BOT_BATTLE_DONE.search(line)
            if found and (not since or line[:19] > since):
                if found.group(1) == "win":
                    won += 1
                else:
                    lost += 1
                done.append({"time": line[11:16], "league": league, "result": found.group(1), "gave_up": bool(found.group(2))})
        return {"won": won, "lost": lost, "list": done[-20:]}

    def chapters(self):
        """The parts of the bot that can be run on their own, [{key, group, title, start, what}], from the
        bot's own chapters.py (read again when that file changes)."""
        path = self._path("chapters.py")
        try:
            stamp = os.stat(path).st_mtime
        except OSError:
            return []
        if self._chapters[0] != stamp:
            try:
                spec = importlib.util.spec_from_file_location("aiplaysall_bot_chapters", path)
                module = importlib.util.module_from_spec(spec)
                spec.loader.exec_module(module)
                found = [dict(c) for c in module.as_list()]
            except Exception:  # noqa: BLE001 - a file that cannot be read gives no tests
                found = []
            self._chapters = (stamp, found)
        return self._chapters[1]

    def _test_running(self):
        #  Until what the test said of itself is read (end is set last), it has not ended for the caller.
        return self.test["proc"] is not None and self.test["end"] == 0.0

    def test_state(self):
        running = self._test_running()
        began = self.test["t0"]
        seconds = int((time.time() if running else (self.test["end"] or time.time())) - began) if began else 0
        return {"key": self.test["key"], "title": self.test["title"], "running": running,
                "ok": None if running else self.test["ok"], "result": self.test["result"], "seconds": seconds}

    @staticmethod
    def _checked(body):
        """What is asked, checked: the switches that exist with true or false, a throw target of the list,
        a time as HH:MM and a time limit in minutes. Returns what is to be written to the control file."""
        wanted = {}
        options = body.get("options", {})
        if not isinstance(options, dict):
            raise AgentError(400, "options must be an object")
        for key, value in options.items():
            if key not in BOT_SWITCHES:
                raise AgentError(400, "%s is not an option of the bot" % key)
            if not isinstance(value, bool):
                raise AgentError(400, "%s must be true or false" % key)
            wanted[key] = value
        if "throw_target" in body:
            if body["throw_target"] not in BOT_THROW_TARGETS:
                raise AgentError(400, "throw_target must be one of %s" % ", ".join(BOT_THROW_TARGETS))
            wanted["throw_target"] = body["throw_target"]
        if "daily_time" in body:
            if not isinstance(body["daily_time"], str) or not BOT_DAILY_TIME.match(body["daily_time"]):
                raise AgentError(400, "daily_time must be HH:MM")
            wanted["daily_time"] = body["daily_time"]
        if "daily_max_min" in body:
            wanted["daily_max_min"] = Phone._int(body["daily_max_min"], "daily_max_min", 5, 1440)
        if "battle_app" in body:
            if not isinstance(body["battle_app"], str) or not BOT_BATTLE_APP.match(body["battle_app"]):
                raise AgentError(400, "battle_app must be empty (the Play Store app) or a Pokemon GO package")
            wanted["battle_app"] = body["battle_app"]
        if "battle_league" in body:
            if not isinstance(body["battle_league"], str) or not BOT_BATTLE_LEAGUE.match(body["battle_league"].strip()):
                raise AgentError(400, "battle_league must be the name of a league, like Great League")
            wanted["battle_league"] = body["battle_league"].strip()
        if "battle_count" in body:
            wanted["battle_count"] = Phone._int(body["battle_count"], "battle_count", BOT_BATTLE_COUNT[0], BOT_BATTLE_COUNT[1])
        return wanted

    def _write_control(self, wanted):
        control = self.control()
        control.update(wanted)
        path = self._path("gamebot_control.json")
        temporary = path + ".tmp"
        with open(temporary, "w", encoding="utf-8") as handle:
            json.dump(control, handle)
        os.replace(temporary, path)

    def _service(self, action):
        try:
            done = subprocess.run(self.systemctl + [action, BOT_SERVICE], capture_output=True, timeout=30)
        except (OSError, subprocess.SubprocessError) as error:
            done_word = {"start": "started", "restart": "restarted", "stop": "stopped"}[action]
            raise AgentError(502, "the bot could not be %s: %s" % (done_word, error))
        if done.returncode != 0:
            said = done.stderr.decode(errors="ignore").strip() or done.stdout.decode(errors="ignore").strip()
            raise AgentError(502, "systemctl %s %s failed (%d): %s%s" % (
                action, BOT_SERVICE, done.returncode, said[-200:],
                " - the user of the agent needs the sudoers rule of the Installation page" if "password" in said else ""))

    def start(self, body):
        wanted = self._checked(body)
        if not self.installed():
            raise AgentError(409, "the Pokemon GO bot is not installed on this Raspberry Pi (Mobile/install.sh)")
        with self.lock:
            if self._test_running():
                raise AgentError(409, "a test of the bot runs (%s): stop it first" % self.test["title"])
            self._write_control(wanted)
            if body.get("daily_now") is True:
                #  What the Start button of the bot's web interface does: the daily run begins at once.
                with open(self._path("gamebot_force.json"), "w", encoding="utf-8") as handle:
                    handle.write(str(time.time()))
            #  'start' on a service that runs does nothing: a program that is started again begins afresh.
            self._service("restart" if self.running() else "start")

    def stop(self):
        with self.lock:
            self._stop_test()
            self._service("stop")

    def _stop_test(self):
        proc = self.test["proc"]
        if proc is None or proc.poll() is not None:
            return
        proc.terminate()            #  (the test says 'stopped' and goes back to the map: that takes a while)
        try:
            proc.wait(timeout=30)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=10)

    def stop_test(self):
        with self.lock:
            self._stop_test()

    def run_test(self, body):
        """One part of the bot on its own (`gamebot.py chapter <key>`, what the Test of the bot's web interface
        does): the bot's service is stopped, the settings asked for are written, the test runs, and what it
        says of itself ('TEST <key>: done - ...') is its result. The game is left on the screen it is on."""
        key = body.get("key")
        if not isinstance(key, str) or not BOT_CHAPTER_KEY.match(key):
            raise AgentError(400, "key must be the name of a test")
        wanted = self._checked(body)
        if not self.installed():
            raise AgentError(409, "the Pokemon GO bot is not installed on this Raspberry Pi (Mobile/install.sh)")
        titles = {chapter["key"]: chapter["title"] for chapter in self.chapters()}
        if not titles:
            raise AgentError(409, "the bot on this Raspberry Pi has no tests (chapters.py is missing: update it)")
        if key not in titles:
            raise AgentError(400, "%s is not a test of the bot" % key)
        with self.lock:
            if self._test_running():
                raise AgentError(409, "a test is running already (%s)" % self.test["title"])
            if self.running():
                self._service("stop")
                until = time.time() + BOT_TEST_STOP_WAIT
                while self.running() and time.time() < until:
                    time.sleep(0.25)
                if self.running():
                    raise AgentError(502, "the bot did not stop")
            self._write_control(wanted)
            os.makedirs(self._path("debug"), exist_ok=True)
            try:
                offset = os.path.getsize(self._path("spin.log"))
            except OSError:
                offset = 0
            python = self.python
            if python is None:
                venv = self._path(os.path.join("gbvenv", "bin", "python"))
                python = [venv] if os.path.exists(venv) else [sys.executable]
            with open(self._path(os.path.join("debug", "test_stderr.txt")), "wb") as errors:
                try:
                    proc = subprocess.Popen(python + [self._path("gamebot.py"), "chapter", key], cwd=self.home,
                                            stdout=subprocess.DEVNULL, stderr=errors, start_new_session=True)
                except OSError as error:
                    raise AgentError(502, "the test could not be started: %s" % error)
            self.test.update(key=key, title=titles[key], proc=proc, t0=time.time(), end=0.0, ok=None, result="")
            threading.Thread(target=self._watch_test, args=(proc, key, offset), daemon=True, name="bot-test").start()

    def _watch_test(self, proc, key, offset):
        proc.wait()
        found = re.compile(BOT_TEST_DONE % re.escape(key))
        ok, text = None, ""
        try:
            with open(self._path("spin.log"), "rb") as handle:
                size = handle.seek(0, 2)
                handle.seek(offset if offset <= size else 0)
                lines = handle.read().decode("utf-8", errors="ignore").splitlines()
        except OSError:
            lines = []
        for line in reversed(lines):
            match = found.search(line)
            if match:
                ok, text = match.group(1) == "done", match.group(2)
                break
        if ok is None:           #  it never got to its last line: a crash at the start
            said = ""
            try:
                with open(self._path(os.path.join("debug", "test_stderr.txt")), "r", encoding="utf-8", errors="ignore") as handle:
                    said = " | ".join(handle.read().strip().splitlines()[-3:])
            except OSError:
                pass
            ok, text = False, "ended without a result (exit code %s)%s" % (proc.returncode, ": " + said if said else "")
        self.test.update(ok=ok, result=text, end=time.time())


def ensure_certificate(folder, openssl="openssl"):
    """The key and the self-signed certificate of this agent's TLS port, made the first time with openssl
    (on Raspberry Pi OS already): (certificate file, key file), or None when they cannot be made. The key is
    readable by its user only. Ten years: nothing renews it, and AIPlaysAll pins it, it does not trust it."""
    cert = os.path.join(folder, "tls-cert.pem")
    key = os.path.join(folder, "tls-key.pem")
    if os.path.isfile(cert) and os.path.isfile(key):
        return cert, key
    os.makedirs(folder, exist_ok=True)
    old = os.umask(0o077)
    try:
        result = subprocess.run(
            [openssl, "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1", "-nodes",
             "-days", "3650", "-subj", "/CN=aiplaysall-agent", "-keyout", key + ".new", "-out", cert + ".new"],
            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, timeout=60)
    except (OSError, subprocess.TimeoutExpired) as error:
        sys.stderr.write("No TLS: openssl could not make a certificate (%s)\n" % error)
        return None
    finally:
        os.umask(old)
    if result.returncode != 0 or not os.path.isfile(key + ".new") or not os.path.isfile(cert + ".new"):
        sys.stderr.write("No TLS: openssl could not make a certificate (%s)\n" % result.stderr.decode("utf-8", "replace").strip())
        return None
    os.chmod(key + ".new", 0o600)
    os.replace(key + ".new", key)
    os.replace(cert + ".new", cert)
    return cert, key


def certificate_fingerprint(cert_file):
    """The SHA-256 of the certificate (its DER form), as 64 hex digits: what AIPlaysAll pins."""
    with open(cert_file, "r", encoding="ascii") as handle:
        der = ssl.PEM_cert_to_DER_cert(handle.read())
    return hashlib.sha256(der).hexdigest()


def pin_proof(token, nonce, fingerprint):
    """What /v1/pin answers with: proof that the one who knows the token gave this fingerprint for this nonce."""
    message = ("aiplaysall-pin:%s:%s" % (nonce, fingerprint)).encode("ascii")
    return hmac.new(token.encode("utf-8"), message, hashlib.sha256).hexdigest()


def read_or_make_token(path):
    """The token of this agent: made at the first start, readable by its user only."""
    try:
        with open(path, "r", encoding="utf-8") as handle:
            token = handle.read().strip()
        if len(token) >= 16:
            return token
    except OSError:
        pass
    token = secrets.token_hex(16)
    folder = os.path.dirname(path)
    if folder:
        os.makedirs(folder, exist_ok=True)
    descriptor = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(descriptor, "w", encoding="utf-8") as handle:
        handle.write(token + "\n")
    return token


#  The page of GET / and GET /status. It holds nothing secret (the token is typed in the browser, kept in the
#  tab, and sent in a header to the endpoints above), so it is served without one. It is one file, with no
#  address of anywhere else in it; the browser is told (Content-Security-Policy) to run nothing but this
#  script and style and to speak to nobody but this agent, and the page puts what the agent says on the screen
#  as text, never as markup.
STATUS_HTML = r"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="referrer" content="no-referrer">
<title>AIPlaysAll phone</title>
<style>
:root { color-scheme: dark; --bg: #16181e; --panel: #20232b; --line: #313644; --text: #eceef3; --muted: #a3a9ba; --ok: #74d38f; --warn: #ff8f61; --accent: #6ab8ff; }
* { box-sizing: border-box; }
[hidden] { display: none !important; }
body { margin: 0; background: var(--bg); color: var(--text); font: 16px/1.5 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif; }
main { max-width: 1040px; margin: 0 auto; padding: 20px 16px 40px; }
h1 { display: flex; align-items: center; gap: 10px; margin: 0; font-size: 1.5rem; font-weight: 650; letter-spacing: -0.01em; }
h2 { margin: 0 0 12px; font-size: 1rem; font-weight: 600; }
p { margin: 0 0 10px; }
:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
header { display: flex; flex-wrap: wrap; align-items: center; gap: 4px 16px; margin-bottom: 20px; }
.who { margin: 0 0 0 auto; color: var(--muted); }
.dot { flex: none; width: 12px; height: 12px; border-radius: 50%; background: var(--muted); }
.dot.run { background: var(--ok); box-shadow: 0 0 0 4px rgba(116, 211, 143, 0.18); }
.dot.stop { background: var(--warn); }
.grid { display: grid; grid-template-columns: minmax(220px, 320px) 1fr; gap: 24px; align-items: start; }
.phone { position: sticky; top: 12px; margin: 0; padding: 10px; border: 2px solid var(--line); border-radius: 28px; background: #0b0c10; }
.phone img { display: block; width: 100%; height: auto; border-radius: 18px; background: #000; }
.phone figcaption { margin: 8px 4px 0; color: var(--muted); font-size: 0.85rem; text-align: center; }
section { margin-bottom: 16px; padding: 16px 18px; border: 1px solid var(--line); border-radius: 12px; background: var(--panel); }
.counts { display: flex; flex-wrap: wrap; gap: 12px 28px; margin: 0; }
.counts div { display: flex; flex-direction: column-reverse; min-width: 64px; }
.counts dt { color: var(--muted); font-size: 0.85rem; }
.counts dd { margin: 0; font-size: 2rem; font-weight: 650; line-height: 1.1; font-variant-numeric: tabular-nums; }
.muted { color: var(--muted); }
.list, .chips { margin: 0; padding: 0; list-style: none; }
.list li { display: flex; gap: 12px; padding: 3px 0; font-variant-numeric: tabular-nums; }
.list .time { color: var(--muted); }
.list .win { color: var(--ok); }
.list .loss { color: var(--warn); }
.chips { display: flex; flex-wrap: wrap; gap: 6px; }
.chips li { padding: 2px 10px; border: 1px solid var(--line); border-radius: 999px; font-size: 0.85rem; }
pre { margin: 0; max-height: 320px; overflow: auto; color: #cfd3df; font: 12.5px/1.45 ui-monospace, SFMono-Regular, Menlo, Consolas, monospace; white-space: pre-wrap; word-break: break-word; }
#login { max-width: 420px; margin: 8vh auto 0; }
#login label { display: block; margin: 16px 0 4px; color: var(--muted); }
#login input { width: 100%; padding: 10px 12px; border: 1px solid var(--line); border-radius: 8px; background: var(--panel); color: var(--text); font: inherit; }
#login button { margin-top: 12px; padding: 10px 18px; border: 0; border-radius: 8px; background: var(--accent); color: #0b0c10; font: inherit; font-weight: 600; cursor: pointer; }
#login-error { min-height: 1.5em; margin-top: 10px; color: var(--warn); }
@media (max-width: 760px) { .grid { grid-template-columns: 1fr; } .phone { position: static; max-width: 300px; margin: 0 auto; } }
</style>
</head>
<body>
<main>
<form id="login" hidden>
<h1>AIPlaysAll phone</h1>
<p class="muted">Type the token of this agent. It stays in this tab until the tab is closed. On the Raspberry Pi it is printed by <code>aiplaysall_agent.py --print-token</code>.</p>
<label for="token">Token</label>
<input id="token" type="password" autocomplete="off" required>
<button type="submit">Open</button>
<p id="login-error" role="alert"></p>
</form>
<div id="app" hidden>
<header>
<h1><span id="dot" class="dot"></span><span id="state">Connecting</span></h1>
<p id="phone-name" class="who"></p>
</header>
<div class="grid">
<figure class="phone">
<img id="screen" alt="The screen of the phone" hidden>
<figcaption id="screen-note">Waiting for the first picture</figcaption>
</figure>
<div>
<section>
<h2>Today</h2>
<dl class="counts">
<div><dt>caught</dt><dd id="n-caught">0</dd></div>
<div><dt>fled</dt><dd id="n-fled">0</dd></div>
<div><dt>stops</dt><dd id="n-stops">0</dd></div>
<div><dt>won</dt><dd id="n-won">0</dd></div>
<div><dt>lost</dt><dd id="n-lost">0</dd></div>
</dl>
</section>
<section>
<h2>GO Battle League</h2>
<p id="battle-plan" class="muted"></p>
<ul id="battle-list" class="list"></ul>
</section>
<section>
<h2>Switched on</h2>
<ul id="options" class="chips"></ul>
</section>
<section>
<h2>Log</h2>
<pre id="log"></pre>
</section>
</div>
</div>
</div>
</main>
<script>
(function () {
  "use strict";
  const KEY = "aiplaysall-agent-token";
  const BOT_EVERY = 4000, SCREEN_EVERY = 10000, INFO_EVERY = 60000;
  const $ = (id) => document.getElementById(id);
  let token = "";
  let timers = [];
  const shot = { url: "", at: 0, busy: false };
  let bot = { busy: false }, info = { busy: false };

  function put(id, value) { $(id).textContent = String(value); }

  function api(path) {
    return fetch(path, { headers: { "Authorization": "Bearer " + token }, cache: "no-store" }).then((answer) => {
      if (answer.status === 401) {
        const error = new Error("The token is wrong.");
        error.auth = true;
        throw error;
      }
      if (!answer.ok) {
        return answer.json().catch(() => ({})).then((body) => { throw new Error(body.error || ("HTTP " + answer.status)); });
      }
      return answer;
    });
  }

  function needToken(message) {
    timers.forEach(clearInterval);
    timers = [];
    try { sessionStorage.removeItem(KEY); } catch (e) { /* no storage: the token is asked again next time */ }
    token = "";
    $("app").hidden = true;
    $("login").hidden = false;
    put("login-error", message || "");
    $("token").value = "";
    $("token").focus();
  }

  function setState(text, kind) {
    put("state", text);
    $("dot").className = "dot" + (kind ? " " + kind : "");
  }

  function renderBot(state) {
    if (!state.installed) {
      setState("The bot is not installed", "");
    } else if (state.test && state.test.running) {
      setState("Testing: " + state.test.title, "run");
    } else if (state.running) {
      setState("Running", "run");
    } else {
      setState("Stopped", "stop");
    }
    const today = state.today || {};
    ["caught", "fled", "stops", "won", "lost"].forEach((name) => put("n-" + name, today[name] || 0));

    const battles = state.battles || { won: 0, lost: 0, list: [] };
    const on = state.options && state.options.battle;
    put("battle-plan", on
      ? state.battle_league + ", " + state.battle_count + " battles a run. Today: " + battles.won + " won, " + battles.lost + " lost."
      : "Battles are switched off.");
    const list = $("battle-list");
    list.textContent = "";
    battles.list.slice().reverse().forEach((entry) => {
      const item = document.createElement("li");
      const time = document.createElement("span");
      time.className = "time";
      time.textContent = entry.time;
      const result = document.createElement("span");
      result.className = entry.result === "win" ? "win" : "loss";
      result.textContent = (entry.result === "win" ? "Won" : "Lost") + (entry.gave_up ? " (given up)" : "");
      const league = document.createElement("span");
      league.textContent = entry.league;
      item.append(time, result, league);
      list.append(item);
    });

    const options = $("options");
    options.textContent = "";
    Object.keys(state.options || {}).filter((key) => state.options[key]).forEach((key) => {
      const item = document.createElement("li");
      item.textContent = key.replace(/_/g, " ");
      options.append(item);
    });

    const log = $("log");
    const atEnd = log.scrollTop + log.clientHeight >= log.scrollHeight - 8;
    log.textContent = (state.log || []).join("\n");
    if (atEnd) { log.scrollTop = log.scrollHeight; }
  }

  function guarded(slot, work, failed) {
    if (slot.busy || document.hidden) { return; }
    slot.busy = true;
    work().catch((error) => {
      if (error.auth) { needToken(error.message); } else { failed(error); }
    }).then(() => { slot.busy = false; });
  }

  function refreshBot() {
    guarded(bot, () => api("/v1/bot?lines=15").then((a) => a.json()).then(renderBot),
      (error) => setState("The agent does not answer: " + error.message, ""));
  }

  function refreshInfo() {
    guarded(info, () => api("/v1/info").then((a) => a.json()).then((phone) => {
      put("phone-name", [phone.model, phone.android ? "Android " + phone.android : "", phone.width + " x " + phone.height].filter(Boolean).join(", "));
    }), () => put("phone-name", "The phone does not answer"));
  }

  function refreshScreen() {
    guarded(shot, () => api("/v1/screen").then((a) => a.blob()).then((blob) => {
      const image = $("screen");
      const before = shot.url;
      shot.url = URL.createObjectURL(blob);
      shot.at = Date.now();
      image.src = shot.url;
      image.hidden = false;
      if (before) { URL.revokeObjectURL(before); }
      showAge();
    }), (error) => put("screen-note", "No picture: " + error.message));
  }

  function showAge() {
    if (!shot.at) { return; }
    const seconds = Math.max(0, Math.round((Date.now() - shot.at) / 1000));
    put("screen-note", "Picture of " + (seconds < 2 ? "now" : seconds + " s ago"));
  }

  function refreshAll() { refreshBot(); refreshInfo(); refreshScreen(); }

  function start() {
    $("login").hidden = true;
    $("app").hidden = false;
    put("login-error", "");
    refreshAll();
    timers = [setInterval(refreshBot, BOT_EVERY), setInterval(refreshScreen, SCREEN_EVERY),
              setInterval(refreshInfo, INFO_EVERY), setInterval(showAge, 1000)];
  }

  document.addEventListener("visibilitychange", () => { if (!document.hidden && token) { refreshAll(); } });

  $("login").addEventListener("submit", (event) => {
    event.preventDefault();
    token = $("token").value.trim();
    if (!token) { return; }
    try { sessionStorage.setItem(KEY, token); } catch (e) { /* kept in memory only */ }
    start();
  });

  //  A link with #token=... (a bookmark on the phone) opens the page at once; the token is taken out of the
  //  address and never goes to the agent in a request line.
  if (location.hash.indexOf("#token=") === 0) {
    try { token = decodeURIComponent(location.hash.slice(7)); } catch (e) { token = ""; }
    history.replaceState(null, "", location.pathname + location.search);
    try { if (token) { sessionStorage.setItem(KEY, token); } } catch (e) { /* kept in memory only */ }
  }
  if (!token) {
    try { token = sessionStorage.getItem(KEY) || ""; } catch (e) { token = ""; }
  }
  if (token) { start(); } else { needToken(""); }
})();
</script>
</body>
</html>
"""


def _status_page():
    html = STATUS_HTML.encode("utf-8")
    hashes = []
    for tag in ("script", "style"):
        found = re.search(r"<%s>(.*?)</%s>" % (tag, tag), STATUS_HTML, re.S)
        digest = hashlib.sha256(found.group(1).encode("utf-8")).digest()
        hashes.append("'sha256-%s'" % base64.b64encode(digest).decode("ascii"))
    policy = ("default-src 'none'; script-src %s; style-src %s; img-src blob:; connect-src 'self'; "
              "base-uri 'none'; form-action 'none'; frame-ancestors 'none'" % tuple(hashes))
    return html, {"Content-Security-Policy": policy, "Referrer-Policy": "no-referrer", "X-Frame-Options": "DENY"}


STATUS_PAGE, STATUS_PAGE_HEADERS = _status_page()


def model_folder(folders=MODEL_FOLDERS):
    """The first folder that has every one of MODEL_FILES; None when none has."""
    for folder in folders:
        path = os.path.expanduser(folder)
        if all(os.path.isfile(os.path.join(path, name)) and os.path.getsize(os.path.join(path, name)) > 0 for name in MODEL_FILES):
            return path
    return None


def model_list(folders=MODEL_FOLDERS):
    folder = model_folder(folders)
    if folder is None:
        return {"folder": "", "files": []}
    return {"folder": folder, "files": [{"name": name, "size": os.path.getsize(os.path.join(folder, name))} for name in MODEL_FILES]}


def model_file(name, folders=MODEL_FOLDERS):
    if name not in MODEL_FILES:
        raise AgentError(400, "name is one of " + ", ".join(MODEL_FILES))
    folder = model_folder(folders)
    if folder is None:
        raise AgentError(404, "this Pi has no models yet (bash Mobile/agent/make-models.sh makes them)")
    path = os.path.join(folder, name)
    if os.path.getsize(path) > MODEL_FILE_BYTES:
        raise AgentError(413, name + " is too big")
    with open(path, "rb") as handle:
        return handle.read()


def make_handler(phone, token, quiet=True, models=MODEL_FOLDERS, updater=None, tls=None):
    updater = updater if updater is not None else Updater()
    class Handler(BaseHTTPRequestHandler):
        server_version = "AIPlaysAllAgent/" + VERSION
        protocol_version = "HTTP/1.0"      #  one answer per connection: the end of the answer is the close
        #  TCP_NODELAY: an answer is written in pieces (the headers, then the body; a picture of the live stream,
        #  then the line after it). Without it the system holds back a small last piece until the computer has
        #  acknowledged the one before, and Windows acknowledges late on purpose (up to 200 ms): every tap and
        #  every picture could wait that long for its last bytes.
        disable_nagle_algorithm = True

        def log_message(self, fmt, *args):
            if not quiet:
                sys.stderr.write("%s - %s\n" % (self.address_string(), fmt % args))

        def _send(self, status, body, content_type="application/json", headers=None):
            if isinstance(body, (dict, list)):
                body = json.dumps(body).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Content-Type-Options", "nosniff")
            for name, value in (headers or {}).items():
                self.send_header(name, value)
            self.end_headers()
            self.wfile.write(body)

        def _authorized(self):
            given = self.headers.get("Authorization", "")
            return given.startswith("Bearer ") and hmac.compare_digest(given[7:].strip().encode(), token.encode())

        def _body(self):
            try:
                length = int(self.headers.get("Content-Length", "0"))
            except ValueError:
                raise AgentError(400, "Content-Length is not a number")
            if length < 0 or length > MAX_BODY:
                raise AgentError(413, "the request is too large")
            raw = self.rfile.read(length) if length else b""
            if not raw:
                return {}
            try:
                body = json.loads(raw.decode("utf-8"))
            except (ValueError, UnicodeDecodeError):
                raise AgentError(400, "the body is not JSON")
            if not isinstance(body, dict):
                raise AgentError(400, "the body must be a JSON object")
            return body

        def _video(self):
            query = self.path.split("?", 1)[1] if "?" in self.path else ""
            values = dict(part.split("=", 1) for part in query.split("&") if "=" in part)

            def number(name, limits):
                try:
                    value = int(values.get(name, limits[2]))
                except ValueError:
                    raise AgentError(400, "%s must be a whole number" % name)
                if value < limits[0] or value > limits[1]:
                    raise AgentError(400, "%s must be from %d to %d" % (name, limits[0], limits[1]))
                return value

            fps = number("fps", VIDEO_FPS)
            width = number("width", VIDEO_WIDTH)
            video = phone.video
            video.open(fps, width)
            try:
                frame, serial, alive = video.first(VIDEO_FIRST_PICTURE_SECONDS)
                if frame is None:
                    raise AgentError(502, video.error or "the phone gave no picture (is the screen on and unlocked?)")
                self.send_response(200)
                self.send_header("Content-Type", "multipart/x-mixed-replace; boundary=frame")
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                while frame is not None:
                    #  In one piece: the picture arrives whole, at once.
                    self.wfile.write(b"--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %d\r\n\r\n" % len(frame)
                                     + frame + b"\r\n")
                    self.wfile.flush()
                    if not alive:
                        break
                    frame, serial, alive = video.wait(serial, VIDEO_REPEAT_SECONDS)
            except OSError:
                pass        #  the viewer went away
            finally:
                video.close()

        def _video_h264(self):
            query = self.path.split("?", 1)[1] if "?" in self.path else ""
            values = dict(part.split("=", 1) for part in query.split("&") if "=" in part)

            def number(name, limits):
                try:
                    value = int(values.get(name, limits[2]))
                except ValueError:
                    raise AgentError(400, "%s must be a whole number" % name)
                if value < limits[0] or value > limits[1]:
                    raise AgentError(400, "%s must be from %d to %d" % (name, limits[0], limits[1]))
                return value

            fps = number("fps", H264_FPS)
            size = number("size", H264_SIZE)
            process = phone.h264.open(fps, size)
            try:
                data, why = AudioRelay.first(process, H264_FIRST_SECONDS)
                if data == b"":
                    raise AgentError(502, why if why != "the phone gave no sound" else "the phone gave no picture (is the screen on?)")
                later = why if data is None else None
                self.send_response(200)
                self.send_header("Content-Type", "application/octet-stream")
                self.send_header("X-Video-Format", H264_FORMAT)
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                if later is not None:
                    data = later.get()
                    if not data:
                        return
                while True:
                    if data:
                        self.wfile.write(data)
                        self.wfile.flush()
                    data = process.stdout.read1(65536)
                    if not data:
                        break
            except OSError:
                pass        #  the viewer went away
            finally:
                H264Relay.close(process)

        def _audio(self):
            process = phone.audio.open()
            try:
                data, why = AudioRelay.first(process, AUDIO_FIRST_SOUND_SECONDS)
                if data == b"":
                    raise AgentError(502, why)
                later = why if data is None else None
                self.send_response(200)
                self.send_header("Content-Type", "application/octet-stream")
                self.send_header("X-Audio-Format", AUDIO_FORMAT)
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                if later is not None:
                    data = later.get()      #  (the relay is slow to start: its first bytes, whenever they come)
                    if not data:
                        return
                while True:
                    if data:
                        self.wfile.write(data)
                        self.wfile.flush()
                    data = process.stdout.read1(65536)
                    if not data:
                        break
            except OSError:
                pass        #  the listener went away
            finally:
                phone.audio.close(process)

        def _handle(self, method):
            try:
                path = self.path.split("?", 1)[0]
                if method == "GET" and path in ("/", "/status"):
                    return self._send(200, STATUS_PAGE, "text/html; charset=utf-8", STATUS_PAGE_HEADERS)
                if method == "GET" and path == "/v1/ping":
                    return self._send(200, {"ok": True, "agent": "aiplaysall-agent", "version": VERSION,
                                           "features": list(FEATURES)})
                if method == "GET" and path == "/v1/pin":
                    if not tls or not tls.get("port"):
                        return self._send(404, {"error": "this agent has no TLS port"})
                    query = self.path.split("?", 1)[1] if "?" in self.path else ""
                    values = dict(part.split("=", 1) for part in query.split("&") if "=" in part)
                    nonce = values.get("nonce", "").lower()
                    if not PIN_NONCE.match(nonce):
                        return self._send(400, {"error": "nonce: 32 to 128 hex digits"})
                    return self._send(200, {"ok": True, "port": tls["port"], "fingerprint": tls["fingerprint"],
                                            "proof": pin_proof(token, nonce, tls["fingerprint"])})
                if not self._authorized():
                    return self._send(401, {"error": "the token is missing or wrong"})
                #  No lock: a tap does not wait for a picture that is being taken.
                if method == "GET" and path == "/v1/info":
                    return self._send(200, dict(phone.info(), agent="aiplaysall-agent", version=VERSION,
                                                    features=list(FEATURES)))
                if method == "GET" and path == "/v1/heat":
                    return self._send(200, dict(phone.heat(), ok=True))
                if method == "GET" and path == "/v1/display":
                    query = self.path.split("?", 1)[1] if "?" in self.path else ""
                    values = dict(part.split("=", 1) for part in query.split("&") if "=" in part)
                    return self._send(200, dict(phone.display_state(values.get("only")), ok=True))
                if method == "POST" and path == "/v1/display":
                    phone.display_change(self._body())
                    return self._send(200, {"ok": True})
                if method == "GET" and path == "/v1/power":
                    query = self.path.split("?", 1)[1] if "?" in self.path else ""
                    values = dict(part.split("=", 1) for part in query.split("&") if "=" in part)
                    return self._send(200, dict(phone.power(values.get("only")), ok=True))
                if method == "POST" and path == "/v1/unlock":
                    self._body()
                    phone.unlock()
                    return self._send(200, {"ok": True})
                if method == "POST" and path == "/v1/update":
                    return self._send(200, updater.start(self._body().get("commit")))
                if method == "GET" and path == "/v1/update":
                    return self._send(200, updater.state())
                if method == "GET" and path == "/v1/audio":
                    return self._audio()
                if method == "GET" and path == "/v1/video.h264":
                    return self._video_h264()
                if method == "GET" and path == "/v1/video":
                    return self._video()
                if method == "GET" and path == "/v1/screen":
                    query = self.path.split("?", 1)[1] if "?" in self.path else ""
                    if "format=jpeg" in query.split("&"):
                        jpeg = phone.screen_jpeg()
                        if jpeg is not None:
                            return self._send(200, jpeg[0], "image/jpeg",
                                              {"X-Screen-Width": str(jpeg[1]), "X-Screen-Height": str(jpeg[2])})
                    png = phone.screen()
                    size = png_size(png) or (0, 0)
                    return self._send(200, png, "image/png",
                                      {"X-Screen-Width": str(size[0]), "X-Screen-Height": str(size[1])})
                actions = {"/v1/tap": phone.tap, "/v1/swipe": phone.swipe, "/v1/swipes": phone.swipes,
                           "/v1/key": phone.key, "/v1/text": phone.text}
                if method == "POST" and path in actions:
                    actions[path](self._body())
                    return self._send(200, {"ok": True})
                if method == "POST" and path == "/v1/touch":
                    return self._send(200, dict(phone.touch(self._body()), ok=True))
                if method == "POST" and path == "/v1/finger":
                    return self._send(200, dict(phone.finger_gesture(self._body()), ok=True))
                if method == "POST" and path == "/v1/app":
                    return self._send(200, dict(phone.app(self._body()), ok=True))
                if method == "GET" and path == "/v1/bot":
                    query = self.path.split("?", 1)[1] if "?" in self.path else ""
                    values = dict(part.split("=", 1) for part in query.split("&") if "=" in part)
                    try:
                        lines = int(values.get("lines", BOT_LOG_LINES[2]))
                    except ValueError:
                        raise AgentError(400, "lines must be a whole number")
                    if lines < BOT_LOG_LINES[0] or lines > BOT_LOG_LINES[1]:
                        raise AgentError(400, "lines must be from %d to %d" % (BOT_LOG_LINES[0], BOT_LOG_LINES[1]))
                    return self._send(200, phone.bot.state(lines))
                if method == "GET" and path == "/v1/models":
                    return self._send(200, model_list(models))
                if method == "GET" and path == "/v1/models/file":
                    query = self.path.split("?", 1)[1] if "?" in self.path else ""
                    values = dict(part.split("=", 1) for part in query.split("&") if "=" in part)
                    return self._send(200, model_file(values.get("name", ""), models), "application/octet-stream")
                if method == "GET" and path == "/v1/bot/file":
                    query = self.path.split("?", 1)[1] if "?" in self.path else ""
                    values = dict(part.split("=", 1) for part in query.split("&") if "=" in part)
                    return self._send(200, phone.bot.file(values.get("name", "")), "application/json")
                if method == "POST" and path == "/v1/bot/start":
                    phone.bot.start(self._body())
                    return self._send(200, {"ok": True})
                if method == "POST" and path == "/v1/bot/stop":
                    self._body()
                    phone.bot.stop()
                    return self._send(200, {"ok": True})
                if method == "GET" and path == "/v1/bot/tests":
                    return self._send(200, {"tests": phone.bot.chapters()})
                if method == "POST" and path == "/v1/bot/test":
                    phone.bot.run_test(self._body())
                    return self._send(200, {"ok": True})
                if method == "POST" and path == "/v1/bot/test/stop":
                    self._body()
                    phone.bot.stop_test()
                    return self._send(200, {"ok": True})
                if method == "POST" and path == "/v1/wake":
                    self._body()
                    phone.wake()
                    return self._send(200, {"ok": True})
                self._send(404 if method in ("GET", "POST") else 405, {"error": "no such endpoint"})
            except AgentError as error:
                self._send(error.status, {"error": error.message})
            except Exception as error:  # noqa: BLE001 - the caller is told, the agent goes on
                self._send(500, {"error": "%s: %s" % (type(error).__name__, error)})

        def do_GET(self):
            self._handle("GET")

        def do_POST(self):
            self._handle("POST")

        def do_PUT(self):
            self._handle("PUT")

        def do_DELETE(self):
            self._handle("DELETE")

    return Handler


class AgentHttpServer(ThreadingHTTPServer):
    """ThreadingHTTPServer without the name lookup of its address: HTTPServer.server_bind asks
    socket.getfqdn(), a reverse lookup that can take long when no DNS answers (it hung for more than
    20 s on macOS in CI, in mDNS). The name is only used for the CGI variable SERVER_NAME."""

    def server_bind(self):
        socketserver.TCPServer.server_bind(self)
        host, port = self.server_address[:2]
        self.server_name = str(host)
        self.server_port = port


def make_server(phone, token, host, port, quiet=True, models=MODEL_FOLDERS, updater=None, tls=None):
    server = AgentHttpServer((host, port), make_handler(phone, token, quiet, models, updater, tls))
    server.daemon_threads = True
    return server


class TlsHttpServer(AgentHttpServer):
    """The same endpoints over TLS. The handshake runs in the thread of the connection, not in the one that
    accepts: a client that hangs in it does not stop the others."""
    daemon_threads = True

    def __init__(self, address, handler, context):
        self.context = context
        super().__init__(address, handler)

    def finish_request(self, request, client_address):
        request.settimeout(TLS_HANDSHAKE_SECONDS)
        try:
            secured = self.context.wrap_socket(request, server_side=True)
        except (ssl.SSLError, OSError):
            return
        secured.settimeout(None)
        try:
            self.RequestHandlerClass(secured, client_address, self)
        finally:
            secured.close()


def make_tls_server(phone, token, host, port, cert_file, key_file, quiet=True, models=MODEL_FOLDERS, updater=None):
    """The TLS port: (server, tls) where tls = {port, fingerprint} is what /v1/pin of both ports tells. The
    plain server's handler is given the same dict, so that its /v1/pin answers too."""
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.load_cert_chain(cert_file, key_file)
    tls = {"port": 0, "fingerprint": certificate_fingerprint(cert_file)}
    server = TlsHttpServer((host, port), make_handler(phone, token, quiet, models, updater, tls), context)
    tls["port"] = server.server_address[1]
    return server, tls


def measure(adb, count=20, out=None, control=None):
    """How long a command that does nothing (`input keyevent 0`, a key with no meaning) takes, the old way
    (a new `adb shell` each time) and through the shell that stays open. Prints the middle and slowest
    time of each, in milliseconds; gives them as a dict too.  With `control` (ScrcpyControl) also the same
    key through scrcpy's server: the key and then a question of the clipboard, whose answer comes when the
    server has put the key in (it does one message after the other)."""
    out = out or sys.stdout

    def times(do):
        taken = []
        for _ in range(count):
            start = time.perf_counter()
            do()
            taken.append((time.perf_counter() - start) * 1000.0)
        taken.sort()
        return {"middle": taken[len(taken) // 2], "slowest": taken[-1]}

    session = ShellSession(adb)
    kept = Adb(adb.command, adb.serial, adb.timeout)
    kept.session = session
    try:
        kept.quick("input", "keyevent", 0)            # the shell is started before the clock runs
        result = {"new_shell": times(lambda: adb.run("shell", "input", "keyevent", 0)),
                  "kept_shell": times(lambda: kept.quick("input", "keyevent", 0))}
    except AgentError as error:
        print("The phone did not answer: %s" % error.message, file=out)
        return 1
    finally:
        session.close()
    if control is not None:
        try:
            if control.ready() is None:
                raise AgentError(502, control.why or "scrcpy's server did not start")
            control.listening = True

            def through_scrcpy():
                while not control.replies.empty():
                    control.replies.get_nowait()
                if not control.play([(0.0, key_message(KEY_DOWN, 0)), (0.0, key_message(KEY_UP, 0)),
                                     (0.0, struct.pack(">BB", SCRCPY_GET_CLIPBOARD, 0))]):
                    raise AgentError(502, "scrcpy's server is not there")
                control.replies.get(timeout=5)
            through_scrcpy()
            result["scrcpy"] = times(through_scrcpy)
        except (AgentError, ControlLost, queue.Empty) as error:
            print("Through scrcpy's server: not measured (%s)" % (getattr(error, "message", None) or str(error) or "no answer"), file=out)
        finally:
            control.close()
    labels = (("new_shell", "a new adb shell each time"), ("kept_shell", "the shell that stays open"),
              ("scrcpy", "scrcpy's server"))
    for name, label in labels:
        if name in result:
            print("%-28s middle %6.1f ms, slowest %6.1f ms" % (label + ":", result[name]["middle"], result[name]["slowest"]), file=out)
    print("A tap waits %.0f ms less before it starts." % (result["new_shell"]["middle"] - result["kept_shell"]["middle"]), file=out)
    if "scrcpy" in result:
        print("Through scrcpy's server it waits %.0f ms less than through the shell that stays open."
              % (result["kept_shell"]["middle"] - result["scrcpy"]["middle"]), file=out)
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description="AIPlaysAll agent: the hands and eyes of an Android phone.")
    parser.add_argument("--host", default="0.0.0.0", help="the address to listen on (0.0.0.0: the whole network)")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT, help="the port (0: any free one; it is printed)")
    parser.add_argument("--adb", default="adb", help="the adb program")
    parser.add_argument("--adb-arg", action="append", default=[], help="an argument before the ones of adb (for tests)")
    parser.add_argument("--serial", default=None, help="the phone, when more than one is connected")
    parser.add_argument("--display", default=None, help="the display to take the picture of (a foldable has two)")
    parser.add_argument("--ffmpeg", default="ffmpeg", help="the ffmpeg program (for the live picture)")
    parser.add_argument("--video-cmd", default=None, help="a program that writes JPEG pictures to its output, in place of screenrecord and ffmpeg (for tests)")
    parser.add_argument("--video-arg", action="append", default=[], help="an argument of --video-cmd")
    parser.add_argument("--video-source", choices=("auto", "screenrecord", "scrcpy"), default="auto",
                        help="where the live picture comes from: Android's screenrecord, or scrcpy's server (2.0 or newer: quicker, "
                             "no 3-minute limit, the phone makes it small). auto (the default): scrcpy's server when it is there "
                             "(--scrcpy-server and --scrcpy-version, as install-agent.sh sets them), with screenrecord when it fails")
    parser.add_argument("--scrcpy-server", default=SCRCPY_SERVER_FILE, help="the file scrcpy-server of the scrcpy release")
    parser.add_argument("--scrcpy-version", default=None, help="the version of that file, like 3.3.1 (it must be exact)")
    parser.add_argument("--scrcpy-relay", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--relay-audio", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--relay-framed", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--h264-cmd", default=None, help="a program that writes the H.264 stream of /v1/video.h264 to its output (for tests)")
    parser.add_argument("--h264-arg", action="append", default=[], help="an argument of --h264-cmd")
    parser.add_argument("--touch-source", choices=("auto", "input"), default="auto",
                        help="what the taps, swipes and keys go through: scrcpy's server when it is there (auto, the default), "
                             "or always Android's `input` (slower: it starts on the phone for each one)")
    parser.add_argument("--relay-size", type=int, default=1600, help=argparse.SUPPRESS)
    parser.add_argument("--relay-fps", type=int, default=VIDEO_FPS[2], help=argparse.SUPPRESS)
    parser.add_argument("--bot-home", default=None, help="where the Pokemon GO bot's files are (default: the home folder; for tests)")
    parser.add_argument("--systemctl", action="append", default=None, help="the command that starts and stops the bot's service, one argument at a time (for tests)")
    parser.add_argument("--bot-python", action="append", default=None, help="the python that runs a test of the bot, one argument at a time (for tests)")
    parser.add_argument("--token-file", default=os.path.expanduser("~/.aiplaysall-agent/token"))
    parser.add_argument("--tls-port", type=int, default=DEFAULT_TLS_PORT,
                        help="the port of the same endpoints over TLS (-1: none). Its certificate is made once, next to the token")
    parser.add_argument("--openssl", default="openssl", help="the openssl program that makes the certificate")
    parser.add_argument("--print-token", action="store_true", help="print the token and end")
    parser.add_argument("--version", action="version", version=VERSION, help="print the version of the agent and end")
    parser.add_argument("--verbose", action="store_true", help="log every request")
    parser.add_argument("--no-shell-session", action="store_true",
                        help="start a new `adb shell` for every tap (slower; the way of agent 0.2.0)")
    parser.add_argument("--measure", action="store_true",
                        help="measure how long a command takes on the phone, with and without the shell that stays open, and end")
    args = parser.parse_args(argv)

    if args.scrcpy_relay:
        #  Started by the live picture (VideoPipeline._scrcpy_command): the video on the standard output, nothing else.
        relay_adb = Adb([args.adb] + args.adb_arg, args.serial)
        return scrcpy_relay(relay_adb, args.scrcpy_server, args.scrcpy_version, args.relay_size, args.relay_fps, args.display,
                            audio=args.relay_audio, framed=args.relay_framed)
    #  The sound comes from scrcpy's server whenever it is there (install-agent.sh downloads it), whatever gives the picture.
    sound = None
    if args.scrcpy_version and SCRCPY_VERSION.match(args.scrcpy_version) and os.path.isfile(args.scrcpy_server):
        sound = (args.scrcpy_server, args.scrcpy_version)
    scrcpy = sound if args.video_source == "auto" else None
    if args.video_source == "scrcpy":
        if not args.scrcpy_version or not SCRCPY_VERSION.match(args.scrcpy_version):
            parser.error("--video-source scrcpy needs --scrcpy-version, the exact version of the server file (like 3.3.1)")
        if not os.path.isfile(args.scrcpy_server):
            parser.error("scrcpy's server is not at %s (--scrcpy-server)" % args.scrcpy_server)
        scrcpy = (args.scrcpy_server, args.scrcpy_version)
    token = read_or_make_token(args.token_file)
    if args.print_token:
        print(token)
        return 0
    adb = Adb([args.adb] + args.adb_arg, args.serial)
    adb.repair = UsbRepair([args.adb] + args.adb_arg)
    if args.measure:
        control = ScrcpyControl(adb, sound, args.display, background=False) if sound else None
        return 0 if isinstance(measure(adb, control=control), dict) else 1
    if not args.no_shell_session:
        adb.session = ShellSession(adb)
    video = VideoPipeline(adb, args.display, [args.video_cmd] + args.video_arg if args.video_cmd else None, args.ffmpeg,
                          scrcpy=scrcpy)
    python = tuple(args.bot_python) if args.bot_python else None
    bot = Bot(args.bot_home, tuple(args.systemctl), tuple(args.systemctl), python) if args.systemctl else Bot(args.bot_home, python=python)
    control = ScrcpyControl(adb, sound if args.touch_source == "auto" else None, args.display)
    h264 = H264Relay(adb, sound, args.display, [args.h264_cmd] + args.h264_arg if args.h264_cmd else None)
    phone = Phone(adb, args.display, video, bot, audio=AudioRelay(adb, sound), finger=Finger(adb, sound),
                  control=control, h264=h264)
    tls_server, tls = None, None
    if args.tls_port >= 0:
        files = ensure_certificate(os.path.dirname(os.path.abspath(args.token_file)), args.openssl)
        if files:
            try:
                tls_server, tls = make_tls_server(phone, token, args.host, args.tls_port, files[0], files[1],
                                                  quiet=not args.verbose)
            except (OSError, ssl.SSLError) as error:
                print("No TLS: port %d: %s" % (args.tls_port, error), flush=True)
    server = make_server(phone, token, args.host, args.port, quiet=not args.verbose, tls=tls)
    print("AIPlaysAll agent %s listening on port %d" % (VERSION, server.server_address[1]), flush=True)
    if tls_server:
        threading.Thread(target=tls_server.serve_forever, name="tls", daemon=True).start()
        print("TLS on port %d, certificate SHA-256 %s" % (tls["port"], tls["fingerprint"]), flush=True)
    print(("The live picture comes from scrcpy's server %s (screenrecord when it fails)" % scrcpy[1]) if scrcpy else
          "The live picture comes from screenrecord", flush=True)
    print(("The sound comes from scrcpy's server %s" % sound[1]) if sound else
          "No sound: scrcpy's server is not there (install-agent.sh downloads it)", flush=True)
    print("The taps, swipes and keys go through scrcpy's server (`input` while it starts)" if control.available() else
          "The taps, swipes and keys go through `input`", flush=True)
    print("The token is in %s" % args.token_file, flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        if tls_server:
            tls_server.shutdown()
            tls_server.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
