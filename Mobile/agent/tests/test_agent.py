import contextlib
import io
import socket
import hashlib
import http.client
import json
import os
import shutil
import subprocess
import struct
import sys
import tempfile
import threading
import time
import unittest
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import aiplaysall_agent as agent  # noqa: E402

GAME = "com.nianticlabs.pokemongo"
FAKE = os.path.join(os.path.dirname(HERE), "fake_adb.py")
FAKE_VIDEO = os.path.join(os.path.dirname(HERE), "fake_video.py")

class Running:
    """The agent on a free port, with the fake adb; `calls()` is what the fake adb was asked."""

    def __init__(self, fail=False):
        self.folder = tempfile.TemporaryDirectory()
        self.log = os.path.join(self.folder.name, "adb.log")
        os.environ["FAKE_ADB_LOG"] = self.log
        if fail:
            os.environ["FAKE_ADB_FAIL"] = "1"
        else:
            os.environ.pop("FAKE_ADB_FAIL", None)
        self.token = agent.read_or_make_token(os.path.join(self.folder.name, "token"))
        adb = agent.Adb([sys.executable, FAKE])
        adb.session = agent.ShellSession(adb)
        #  The live picture comes from a program that is not a phone either.
        self.video_log = os.path.join(self.folder.name, "video.log")
        os.environ["FAKE_VIDEO_LOG"] = self.video_log
        video = agent.VideoPipeline(adb, None, [sys.executable, FAKE_VIDEO], retry_delay=0.05, idle_seconds=0.3)
        self.phone = agent.Phone(adb, None, video)
        self.server = agent.make_server(self.phone, self.token, "127.0.0.1", 0)
        self.port = self.server.server_address[1]
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()

    def close(self):
        self.server.shutdown()
        self.server.server_close()
        self.phone.video._idle_now()
        self.phone._end_launch()
        self.phone.adb.session.close()
        os.environ.pop("FAKE_ADB_LOG", None)
        os.environ.pop("FAKE_ADB_FAIL", None)
        for name in ("FAKE_VIDEO_LOG", "FAKE_VIDEO_FRAMES", "FAKE_VIDEO_FAIL", "FAKE_VIDEO_DELAY"):
            os.environ.pop(name, None)
        self.folder.cleanup()

    def video_starts(self):
        try:
            with open(self.video_log, encoding="utf-8") as handle:
                return len(handle.readlines())
        except OSError:
            return 0

    def watch(self, query="", token=""):
        """The live picture: a connection that gives the pictures one after the other."""
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=15)
        headers = {} if token is None else {"Authorization": "Bearer " + (self.token if token == "" else token)}
        connection.request("GET", "/v1/video" + query, headers=headers)
        return Watching(connection, connection.getresponse())

    def calls(self):
        try:
            with open(self.log, encoding="utf-8") as handle:
                return [line.rstrip("\n") for line in handle]
        except OSError:
            return []

    def ask(self, method, path, body=None, token="", raw=None):
        data = raw if raw is not None else (json.dumps(body).encode() if body is not None else None)
        request = urllib.request.Request("http://127.0.0.1:%d%s" % (self.port, path), data=data, method=method)
        if token is not None:
            request.add_header("Authorization", "Bearer " + (self.token if token == "" else token))
        request.add_header("Content-Type", "application/json")
        try:
            with urllib.request.urlopen(request, timeout=10) as answer:
                return answer.status, answer.read(), dict(answer.headers)
        except urllib.error.HTTPError as error:
            return error.code, error.read(), dict(error.headers)


class Watching:
    """The multipart stream of /v1/video: `next()` is the next picture."""

    def __init__(self, connection, response):
        self.connection = connection
        self.response = response

    def next(self):
        line = self.response.fp.readline()
        while line and line.strip() != b"--frame":
            line = self.response.fp.readline()
        if not line:
            return None
        length = 0
        while True:
            header = self.response.fp.readline().strip()
            if not header:
                break
            if header.lower().startswith(b"content-length:"):
                length = int(header.split(b":")[1])
        data = self.response.fp.read(length)
        return data if len(data) == length else None

    def close(self):
        #  The response holds the socket of a connection that closes at the end of the answer.
        self.response.close()
        self.connection.close()


class AgentTest(unittest.TestCase):
    def setUp(self):
        self.agent = Running()
        self.addCleanup(self.agent.close)

    def json(self, method, path, body=None, **kwargs):
        status, data, _ = self.agent.ask(method, path, body, **kwargs)
        return status, json.loads(data.decode())

    def test_ping_needs_no_token(self):
        status, body = self.json("GET", "/v1/ping", token=None)
        self.assertEqual(status, 200)
        self.assertTrue(body["ok"])

    def test_ping_and_info_say_what_this_agent_can_do(self):
        for path in ("/v1/ping", "/v1/info"):
            status, body = self.json("GET", path)
            self.assertEqual(status, 200)
            self.assertEqual(body["version"], agent.VERSION)
            for feature in ("tap_kind", "app", "touch", "app_list", "heat", "power", "display", "app_games"):
                self.assertIn(feature, body["features"], "AIPlaysAll asks for %s before it plays itself" % feature)

    def test_the_token_is_needed(self):
        self.assertEqual(self.json("GET", "/v1/info", token=None)[0], 401)
        self.assertEqual(self.json("GET", "/v1/info", token="wrong")[0], 401)
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 1, "y": 1}, token="wrong")[0], 401)
        self.assertEqual(self.agent.calls(), [])

    def test_info_takes_the_override_size(self):
        status, body = self.json("GET", "/v1/info")
        self.assertEqual(status, 200)
        self.assertEqual((body["model"], body["android"], body["width"], body["height"]), ("FakePhone", "14", 1000, 2200))

    def test_screen_is_a_png_without_the_noise(self):
        status, data, headers = self.agent.ask("GET", "/v1/screen")
        self.assertEqual(status, 200)
        self.assertTrue(data.startswith(b"\x89PNG"))
        self.assertEqual(struct.unpack(">II", data[16:24]), (48, 96))
        self.assertEqual((headers["X-Screen-Width"], headers["X-Screen-Height"]), ("48", "96"))
        self.assertEqual(self.agent.calls(), ["exec-out screencap -p"])

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg is not installed")
    def test_screen_as_jpeg_comes_from_the_raw_picture(self):
        status, data, headers = self.agent.ask("GET", "/v1/screen?format=jpeg")
        self.assertEqual(status, 200)
        self.assertTrue(data.startswith(b"\xff\xd8"))
        self.assertEqual(headers["Content-Type"], "image/jpeg")
        self.assertEqual((headers["X-Screen-Width"], headers["X-Screen-Height"]), ("48", "96"))
        self.assertEqual(self.agent.calls(), ["exec-out screencap"])

    def test_raw_screen_is_read_with_both_headers(self):
        pixels = bytes(4 * 2 * 3)
        for header in (struct.pack("<III", 2, 3, 1), struct.pack("<IIII", 2, 3, 5, 0)):
            width, height, form, data = agent.raw_screen(b"noise\n" + header + pixels)
            self.assertEqual((width, height, len(data)), (2, 3, len(pixels)))
        self.assertIsNone(agent.raw_screen(b"\x89PNG not raw"))

    def test_tap_is_a_press(self):
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 300, "y": 400})[0], 200)
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 5, "y": 6, "ms": 80})[0], 200)
        self.assertEqual(self.agent.calls(), ["shell input swipe 300 400 300 400 120", "shell input swipe 5 6 5 6 80"])

    def test_other_kinds_of_tap(self):
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 7, "y": 8, "kind": "tap"})[0], 200)
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 9, "y": 10, "ms": 80, "kind": "motion"})[0], 200)
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 11, "y": 12, "kind": "press"})[0], 200)
        self.assertEqual(self.agent.calls(), ["shell input tap 7 8",
                                              "shell input motionevent DOWN 9 10; sleep 0.08; input motionevent UP 9 10",
                                              "shell input swipe 11 12 11 12 120"])
        before = len(self.agent.calls())
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 1, "y": 2, "kind": "rm -rf"})[0], 400)
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 1, "y": 2, "kind": 5})[0], 400)
        self.assertEqual(len(self.agent.calls()), before)                   # (a wrong kind reaches no phone)

    def test_swipe(self):
        self.assertEqual(self.json("POST", "/v1/swipe", {"x1": 1, "y1": 2, "x2": 3, "y2": 4})[0], 200)
        self.assertEqual(self.agent.calls(), ["shell input swipe 1 2 3 4 300"])

    def test_swipes_are_one_command(self):
        status, _ = self.json("POST", "/v1/swipes", {"strokes": [[1, 2, 3, 4, 100], [5, 6, 7, 8, 200]]})
        self.assertEqual(status, 200)
        self.assertEqual(self.agent.calls(), ["shell input swipe 1 2 3 4 100; input swipe 5 6 7 8 200"])

    def test_touch_events_are_one_command(self):
        status, body = self.json("POST", "/v1/touch", {"events": [["DOWN", 10, 20], ["MOVE", 11, 22], ["UP", 12, 400]]})
        self.assertEqual(status, 200)
        self.assertIn("out", body)
        self.assertEqual(self.agent.calls(),
                         ["shell { input motionevent DOWN 10 20; input motionevent MOVE 11 22; input motionevent UP 12 400; } 2>&1"])

    def test_touch_events_are_checked(self):
        for bad in ([], [["PRESS", 1, 2]], [["DOWN", 1]], [["DOWN", -1, 2]], [["DOWN", 1.5, 2]], [["DOWN", "1; reboot", 2]],
                    [["DOWN", 1, 2]] * (agent.MAX_TOUCHES + 1), "DOWN 1 2", [("DOWN", 1, 2, 3)]):
            self.assertEqual(self.json("POST", "/v1/touch", {"events": bad})[0], 400, bad)
        self.assertEqual(self.agent.calls(), [])

    def test_keys(self):
        self.assertEqual(self.json("POST", "/v1/key", {"key": "back"})[0], 200)
        self.assertEqual(self.json("POST", "/v1/key", {"keycode": 66})[0], 200)
        self.assertEqual(self.json("POST", "/v1/wake", {})[0], 200)
        self.assertEqual(self.agent.calls(), ["shell input keyevent 4", "shell input keyevent 66", "shell input keyevent 224"])

    def test_text_has_no_way_out_to_a_shell(self):
        self.assertEqual(self.json("POST", "/v1/text", {"text": "a b.c"})[0], 200)
        self.assertEqual(self.json("POST", "/v1/text", {"text": "Lapras&cp1745"})[0], 200)
        self.assertEqual(self.agent.calls(), ["shell input text 'a%sb.c'", "shell input text 'Lapras&cp1745'"])
        for bad in ("x; reboot", "$(id)", "a`b`", "a|b", "a'&reboot&'b", "a\nb", "ab\n", "é", "'", '"', "a>b"):
            self.assertEqual(self.json("POST", "/v1/text", {"text": bad})[0], 400, bad)
        self.assertEqual(self.json("POST", "/v1/text", {"text": "x" * 201})[0], 400)
        self.assertEqual(len(self.agent.calls()), 2)

    def wait_for_state(self, running, timeout=10.0):
        """The state of the start of the game (/v1/app) once it is (not) running."""
        end = time.time() + timeout
        while True:
            status, body = self.json("POST", "/v1/app", {"action": "state", "package": GAME})
            self.assertEqual(status, 200)
            if body["running"] == running or time.time() > end:
                return body
            time.sleep(0.05)

    def test_the_game_is_closed_and_started(self):
        self.assertEqual(self.json("POST", "/v1/app", {"action": "stop", "package": GAME})[0], 200)
        status, body = self.json("POST", "/v1/app", {"action": "start", "package": GAME})
        self.assertEqual((status, body), (200, {"ok": True}))
        state = self.wait_for_state(False)
        self.assertEqual(state, {"ok": True, "running": False, "code": 0, "error": ""})
        self.assertEqual(self.agent.calls(), ["shell am force-stop " + GAME,
                                              "shell monkey -p " + GAME + " -c android.intent.category.LAUNCHER 1"])
        #  (the other store's app, too)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "stop", "package": GAME + ".ares"})[0], 200)
        self.assertEqual(self.agent.calls()[-1], "shell am force-stop " + GAME + ".ares")

    def test_a_game_that_does_not_start_says_what_monkey_said(self):
        os.environ["FAKE_MONKEY_FAIL"] = "** No activities found to run, monkey aborted."
        self.addCleanup(os.environ.pop, "FAKE_MONKEY_FAIL", None)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "start", "package": GAME})[0], 200)
        state = self.wait_for_state(False)
        self.assertEqual((state["running"], state["code"]), (False, 1))
        self.assertIn("No activities found", state["error"])
        #  (asked again: the same)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "state", "package": GAME})[1]["code"], 1)

    def test_the_start_is_not_waited_for(self):
        os.environ["FAKE_MONKEY_HANG"] = "30"                  # monkey does not come back while the game starts
        self.addCleanup(os.environ.pop, "FAKE_MONKEY_HANG", None)
        began = time.time()
        self.assertEqual(self.json("POST", "/v1/app", {"action": "start", "package": GAME})[0], 200)
        self.assertLess(time.time() - began, 5)
        state = self.json("POST", "/v1/app", {"action": "state", "package": GAME})[1]
        self.assertEqual((state["running"], state["code"], state["error"]), (True, 0, ""))
        #  the command is let go of (it is killed; the game itself goes on) and there is nothing to ask about any more
        self.assertEqual(self.json("POST", "/v1/app", {"action": "end", "package": GAME})[0], 200)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "state", "package": GAME})[0], 409)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "end", "package": GAME})[0], 200)
        #  a new start lets go of the one that still runs
        self.assertEqual(self.json("POST", "/v1/app", {"action": "start", "package": GAME})[0], 200)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "start", "package": GAME})[0], 200)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "end", "package": GAME})[0], 200)

    def test_the_installed_apps_are_listed_the_play_store_one_first(self):
        status, body = self.json("POST", "/v1/app", {"action": "list"})
        self.assertEqual((status, body), (200, {"ok": True, "packages": [GAME, GAME + ".ares"]}))
        self.assertEqual(self.agent.calls(), ["shell pm list packages pokemongo"])
        #  (the same with a package in the body, and an app that /v1/app could not close is not in the list)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "list", "package": "whatever"})[1]["packages"], [GAME, GAME + ".ares"])

    def test_the_other_games_are_listed_closed_and_started(self):
        os.environ["FAKE_PACKAGES"] = ("package:com.YoStarEN.Arknights|package:com.android.settings|package:com.nianticlabs.pokemongo|"
                                       "package:com.aniplex.fategrandorder.en|package:com.YoStarEN.AzurLane|package:com.example.AzurLane|"
                                       "package:com.gryphline.endfield.gp|package:com.example.endfield")
        self.addCleanup(os.environ.pop, "FAKE_PACKAGES", None)
        status, body = self.json("POST", "/v1/app", {"action": "games"})
        self.assertEqual((status, body), (200, {"ok": True, "packages": [
            GAME, "com.YoStarEN.Arknights", "com.YoStarEN.AzurLane", "com.aniplex.fategrandorder.en",
            "com.gryphline.endfield.gp"]}))
        self.assertEqual(self.agent.calls(), ["shell pm list packages"])
        #  ("list" stays what it was: the Pokemon GO apps)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "list"})[1]["packages"], [GAME])
        self.assertEqual(self.json("POST", "/v1/app", {"action": "start", "package": "com.YoStarEN.Arknights"})[0], 200)
        self.assertEqual(self.wait_for_state(False)["code"], 0)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "stop", "package": "com.YoStarEN.AzurLane"})[0], 200)
        self.assertEqual(self.agent.calls()[-2:], ["shell monkey -p com.YoStarEN.Arknights -c android.intent.category.LAUNCHER 1",
                                                   "shell am force-stop com.YoStarEN.AzurLane"])

    def test_the_list_of_apps_in_other_cases(self):
        for answer, expected in (("package:com.nianticlabs.pokemongo.ares", [GAME + ".ares"]),
                                 ("package:com.nianticlabs.pokemongo.b|package:com.nianticlabs.pokemongo.a|package:com.nianticlabs.pokemongo",
                                  [GAME, GAME + ".a", GAME + ".b"]),
                                 ("package:com.nianticlabs.pokemongo  |junk|package:com.nianticlabs.pokemongo|Error: no", [GAME]),
                                 ("package:com.example.pokemongo.fan", []), ("<empty>", [])):
            os.environ["FAKE_PACKAGES"] = answer
            self.addCleanup(os.environ.pop, "FAKE_PACKAGES", None)
            self.assertEqual(self.json("POST", "/v1/app", {"action": "list"})[1]["packages"], expected, answer)

    def test_the_list_of_apps_says_when_the_phone_does_not_answer(self):
        os.environ["FAKE_ADB_FAIL"] = "1"
        self.addCleanup(os.environ.pop, "FAKE_ADB_FAIL", None)
        status, body = self.json("POST", "/v1/app", {"action": "list"})
        self.assertEqual(status, 502)
        self.assertIn("device offline", body["error"])

    def test_the_temperature_is_that_of_the_battery(self):
        status, body = self.json("GET", "/v1/heat")
        self.assertEqual((status, body), (200, {"ok": True, "phone": 31.2}))
        self.assertEqual(self.agent.calls(), ["shell dumpsys battery"])

    def test_the_temperatures_need_the_token(self):
        self.assertEqual(self.json("GET", "/v1/heat", token=None)[0], 401)
        self.assertEqual(self.json("GET", "/v1/heat", token="wrong")[0], 401)
        self.assertEqual(self.agent.calls(), [])

    def test_the_temperatures_of_other_answers(self):
        for answer, expected in (("  temperature: 430", 43.0), ("temperature: -25", -2.5), ("  temperature:0", 0.0),
                                 ("  voltage: 4000|  temperature: 395|  technology: Li-ion", 39.5),
                                 ("  Temperature: 300", None), ("  temperature: warm", None), ("  mytemperature: 300", None),
                                 ("Error: no battery service", None), ("<empty>", None)):
            os.environ["FAKE_BATTERY"] = answer
            self.addCleanup(os.environ.pop, "FAKE_BATTERY", None)
            self.assertEqual(self.json("GET", "/v1/heat")[1], {"ok": True, "phone": expected}, answer)

    def test_the_temperatures_say_nothing_of_a_phone_that_does_not_answer(self):
        os.environ["FAKE_ADB_FAIL"] = "1"
        self.addCleanup(os.environ.pop, "FAKE_ADB_FAIL", None)
        self.assertEqual(self.json("GET", "/v1/heat"), (200, {"ok": True, "phone": None}))

    def fake(self, name, text):
        os.environ[name] = text
        self.addCleanup(os.environ.pop, name, None)

    def test_the_power_is_the_screen_that_is_on_and_the_lock_screen_that_is_not_there(self):
        status, body = self.json("GET", "/v1/power")
        self.assertEqual((status, body), (200, {"ok": True, "awake": True, "locked": False}))
        self.assertEqual(self.agent.calls(), ["shell dumpsys power", "shell dumpsys window"])

    def test_the_power_needs_the_token(self):
        self.assertEqual(self.json("GET", "/v1/power", token=None)[0], 401)
        self.assertEqual(self.json("GET", "/v1/power", token="wrong")[0], 401)
        self.assertEqual(self.json("POST", "/v1/unlock", {}, token=None)[0], 401)
        self.assertEqual(self.json("POST", "/v1/unlock", {}, token="wrong")[0], 401)
        self.assertEqual(self.agent.calls(), [])

    def test_the_screen_that_is_on_in_other_answers(self):
        for answer, expected in (("  mWakefulness=Asleep", False), ("  mWakefulness=Dozing", False), ("  mWakefulness=Awake", True),
                                 ("Power Manager State:|  mWakefulnessChanging=false|  mWakefulness=Awake|  mBootCompleted=true", True),
                                 ("  mwakefulness=awake", False), ("  mWakefulness= Awake", False), ("Awake", False),
                                 ("Error: no power service", False), ("<empty>", False)):
            self.fake("FAKE_POWER", answer)
            self.assertEqual(self.json("GET", "/v1/power?only=awake")[1], {"ok": True, "awake": expected}, answer)

    def test_the_lock_screen_in_other_answers(self):
        for answer, expected in (("  mKeyguardShowing=true", True), ("  isKeyguardShowing=true", True), ("  mShowingLockscreen=true", True),
                                 ("  KeyguardShowing=true", True), ("  mKeyguardShowing=false", False), ("  mShowingLockscreen=false", False),
                                 ("  mCurrentFocus=null|  mKeyguardShowing=false|  isKeyguardShowing=true|  mOther=1", True),
                                 ("  mkeyguardshowing=true", False), ("  mKeyguardShowing = true", False), ("  KeyguardShowing=True", False),
                                 ("  isStatusBarKeyguard=true", True), ("  isStatusBarKeyguard=false", False),
                                 ("WINDOW MANAGER LAST ANR|  isKeyguardShowing=true|WINDOW MANAGER POLICY STATE|  isKeyguardShowing=false", False),
                                 ("WINDOW MANAGER LAST ANR|  <no ANR has occurred since boot>|WINDOW MANAGER POLICY STATE|  isKeyguardShowing=true", True),
                                 ("  mKeyguardGoingAway=true", False), ("Error: no window service", False), ("<empty>", False)):
            self.fake("FAKE_WINDOW", answer)
            self.assertEqual(self.json("GET", "/v1/power?only=locked")[1], {"ok": True, "locked": expected}, answer)

    def test_what_is_in_front(self):
        game = "com.nianticlabs.pokemongo/com.nianticproject.holoholo.libholoholo.unity.UnityMainActivity"
        for answer, focus, app in (
                ("  mCurrentFocus=Window{1a2b u0 %s}|  mFocusedApp=ActivityRecord{3c u0 %s t12}" % (game, game), [game], [game]),
                ("  mCurrentFocus=null|  mCurrentFocus=Window{1a2b u0 NotificationShade}|  mFocusedApp=null", ["NotificationShade"], []),
                ("  mCurrentFocus=Window{9 u0 Application Not Responding: com.x}|  mFocusedApp=AppWindowToken{1 token=Token{2 ActivityRecord{3 u0 com.x/.A t4}}}",
                 ["Application Not Responding: com.x"], ["com.x/.A"]),
                ("  mCurrentFocus=Window{1 u0 com.x/.A}|  mCurrentFocus=Window{1 u0 com.x/.A}|  mCurrentFocus=Window{2 com.y/.B}",
                 ["com.x/.A", "com.y/.B"], []),
                ("WINDOW MANAGER LAST ANR (dumpsys window lastanr)|  mCurrentFocus=Window{1 u0 %s}|WINDOW MANAGER POLICY STATE|  mCurrentFocus=Window{2 u0 com.x/.A}" % game,
                 ["com.x/.A"], []),
                ("<empty>", [], [])):
            self.fake("FAKE_WINDOW", answer)
            self.assertEqual(self.json("GET", "/v1/power?only=front")[1], {"ok": True, "focus": focus, "app": app}, answer)

    def test_the_power_can_be_asked_in_part(self):
        self.assertEqual(self.json("GET", "/v1/power?only=awake")[1], {"ok": True, "awake": True})
        self.assertEqual(self.agent.calls(), ["shell dumpsys power"])
        self.assertEqual(self.json("GET", "/v1/power?only=locked")[1], {"ok": True, "locked": False})
        self.assertEqual(self.agent.calls(), ["shell dumpsys power", "shell dumpsys window"])
        self.fake("FAKE_POWER", "  mWakefulness=Asleep")
        self.fake("FAKE_WINDOW", "  mShowingLockscreen=true")
        self.assertEqual(self.json("GET", "/v1/power")[1], {"ok": True, "awake": False, "locked": True})

    def test_the_power_is_only_asked_in_the_ways_there_are(self):
        for path in ("/v1/power?only=", "/v1/power?only=asleep", "/v1/power?only=Awake", "/v1/power?only=awake,locked", "/v1/power?only=battery"):
            self.assertEqual(self.json("GET", path)[0], 400, path)
        self.assertEqual(self.agent.calls(), [])

    def test_the_power_says_nothing_of_a_phone_that_does_not_answer(self):
        self.fake("FAKE_ADB_FAIL", "1")
        for path in ("/v1/power", "/v1/power?only=awake", "/v1/power?only=locked"):
            status, body = self.json("GET", path)
            self.assertEqual(status, 502, path)
            self.assertIn("device offline", body["error"])

    def test_the_lock_screen_is_dismissed_with_the_command_of_android(self):
        self.assertEqual(self.json("POST", "/v1/unlock", {}), (200, {"ok": True}))
        self.assertEqual(self.agent.calls(), ["shell wm dismiss-keyguard"])

    def test_the_lock_screen_is_not_dismissed_on_a_phone_that_does_not_answer(self):
        self.fake("FAKE_ADB_FAIL", "1")
        status, body = self.json("POST", "/v1/unlock", {})
        self.assertEqual(status, 502)
        self.assertIn("device offline", body["error"])

    def display_files(self):
        """The three files of the display in the folder of the test (not in the home folder of whoever runs it)."""
        folder = self.agent.folder.name
        phone = self.agent.phone
        phone.wm_file = os.path.join(folder, "wm.json")
        phone.allow_file = os.path.join(folder, "allow")
        phone.no_adapt_file = os.path.join(folder, "no_adapt")
        return phone

    def test_the_display_is_the_size_of_the_screen_and_the_files_of_the_agent(self):
        phone = self.display_files()
        status, body = self.json("GET", "/v1/display")
        self.assertEqual(status, 200)
        self.assertEqual(body, {"ok": True, "wm": "Physical size: 1080x2340\nOverride size: 1000x2200\n", "record": None, "allow": False,
                                "no_adapt": False, "paths": {"record": phone.wm_file, "allow": phone.allow_file, "no_adapt": phone.no_adapt_file}})
        self.assertEqual(self.agent.calls(), ["shell wm size"])

    def test_the_lines_of_wm_size_end_the_same_way_whatever_adb_did(self):
        self.display_files()
        self.fake("FAKE_WM_FILE", os.path.join(self.agent.folder.name, "no-such-file"))
        self.assertEqual(self.json("GET", "/v1/display?only=wm")[1]["wm"], "Physical size: 1080x2340\nOverride size: 1000x2200\n")
        self.fake("FAKE_CRLF", "1")
        self.assertEqual(self.json("GET", "/v1/display?only=wm")[1]["wm"], "Physical size: 1080x2340\nOverride size: 1000x2200\n")
        self.assertEqual(self.json("GET", "/v1/info")[1]["width"], 1000)         #  (and /v1/info reads the same text)

    def test_the_display_needs_the_token(self):
        self.display_files()
        self.assertEqual(self.json("GET", "/v1/display", token=None)[0], 401)
        self.assertEqual(self.json("GET", "/v1/display", token="wrong")[0], 401)
        self.assertEqual(self.json("POST", "/v1/display", {"action": "reset"}, token=None)[0], 401)
        self.assertEqual(self.json("POST", "/v1/display", {"action": "reset"}, token="wrong")[0], 401)
        self.assertEqual(self.agent.calls(), [])

    def test_the_display_can_be_asked_in_part(self):
        phone = self.display_files()
        with open(phone.allow_file, "w", encoding="utf-8"):
            pass
        status, body = self.json("GET", "/v1/display?only=files")
        self.assertEqual(status, 200)
        self.assertEqual(sorted(body), ["allow", "no_adapt", "ok", "paths", "record"])
        self.assertEqual((body["allow"], body["no_adapt"]), (True, False))
        self.assertEqual(self.agent.calls(), [])                #  (the files are the agent's: the phone is not asked)
        status, body = self.json("GET", "/v1/display?only=wm")
        self.assertEqual((status, body), (200, {"ok": True, "wm": "Physical size: 1080x2340\nOverride size: 1000x2200\n"}))
        self.assertEqual(self.agent.calls(), ["shell wm size"])

    def test_the_display_is_only_asked_in_the_ways_there_are(self):
        self.display_files()
        for path in ("/v1/display?only=", "/v1/display?only=Wm", "/v1/display?only=wm,files", "/v1/display?only=size", "/v1/display?only=record"):
            self.assertEqual(self.json("GET", path)[0], 400, path)
        self.assertEqual(self.agent.calls(), [])

    def test_the_display_says_nothing_of_a_phone_that_does_not_answer(self):
        self.display_files()
        self.fake("FAKE_ADB_FAIL", "1")
        for path in ("/v1/display", "/v1/display?only=wm"):
            status, body = self.json("GET", path)
            self.assertEqual(status, 502, path)
            self.assertIn("device offline", body["error"])
        self.assertEqual(self.json("GET", "/v1/display?only=files")[0], 200)     #  (the files are there anyway)

    def test_the_display_is_changed_in_the_steps_of_the_bot(self):
        phone = self.display_files()
        wm = os.path.join(self.agent.folder.name, "fake-wm")
        self.fake("FAKE_WM_FILE", wm)
        record = {"action": "record", "set": "1080x1348", "time": 1234.5, "model": "Pixel 7", "was": "1080x2400"}
        self.assertEqual(self.json("POST", "/v1/display", record), (200, {"ok": True}))
        with open(phone.wm_file, encoding="utf-8") as handle:
            self.assertEqual(json.load(handle), {"set": "1080x1348", "time": 1234.5, "model": "Pixel 7", "was": "1080x2400"})
        with open(phone.wm_file, encoding="utf-8") as handle:
            self.assertEqual(self.json("GET", "/v1/display?only=files")[1]["record"], handle.read())
        self.assertEqual(self.json("POST", "/v1/display", {"action": "size", "size": "1080x1348"}), (200, {"ok": True}))
        self.assertEqual(self.json("GET", "/v1/display?only=wm")[1]["wm"], "Physical size: 1080x2340\nOverride size: 1080x1348\n")
        self.assertEqual(self.json("POST", "/v1/display", {"action": "reset"}), (200, {"ok": True}))
        self.assertEqual(self.json("GET", "/v1/display?only=wm")[1]["wm"], "Physical size: 1080x2340\n")
        self.assertEqual(self.json("POST", "/v1/display", {"action": "forget"}), (200, {"ok": True}))
        self.assertFalse(os.path.exists(phone.wm_file))
        self.assertEqual(self.json("POST", "/v1/display", {"action": "forget"}), (200, {"ok": True}))     #  (nothing to forget is fine)
        self.assertEqual(self.agent.calls(), ["shell wm size 1080x1348", "shell wm size", "shell wm size reset", "shell wm size"])

    def test_the_size_goes_with_a_record_that_names_it(self):
        phone = self.display_files()
        size = {"action": "size", "size": "1080x1348"}
        status, body = self.json("POST", "/v1/display", size)                       #  no record at all
        self.assertEqual(status, 409)
        self.assertIn("write down", body["error"])
        with open(phone.wm_file, "w", encoding="utf-8") as handle:
            handle.write("not json")
        self.assertEqual(self.json("POST", "/v1/display", size)[0], 409)
        for text in ("[]", "null", '"1080x1348"', '{"set": 5}', '{"set": "1080x1349"}', '{}'):
            with open(phone.wm_file, "w", encoding="utf-8") as handle:
                handle.write(text)
            self.assertEqual(self.json("POST", "/v1/display", size)[0], 409, text)
        self.assertEqual(self.agent.calls(), [])
        with open(phone.wm_file, "w", encoding="utf-8") as handle:
            handle.write('{"set": "1080x1348"}')
        self.assertEqual(self.json("POST", "/v1/display", size)[0], 200)
        self.assertEqual(self.agent.calls(), ["shell wm size 1080x1348"])

    def test_the_size_is_not_changed_when_the_agent_is_told_not_to(self):
        phone = self.display_files()
        with open(phone.wm_file, "w", encoding="utf-8") as handle:
            handle.write('{"set": "1080x1348"}')
        with open(phone.no_adapt_file, "w", encoding="utf-8"):
            pass
        status, body = self.json("POST", "/v1/display", {"action": "size", "size": "1080x1348"})
        self.assertEqual(status, 409)
        self.assertIn("is not changed", body["error"])
        self.assertIn(phone.no_adapt_file, body["error"])
        self.assertEqual(self.json("POST", "/v1/display", {"action": "reset"})[0], 200)       #  (putting it back is always allowed)
        self.assertEqual(self.agent.calls(), ["shell wm size reset"])

    def test_the_size_is_only_a_size(self):
        phone = self.display_files()
        for size in ("1080x1348; reboot", "1080x1348 ", " 1080x1348", "1080X1348", "1080*1348", "reset", "-1080x1348", "0x1348", "1080x0",
                     "1080x13", "12x1348", "123456x1348", "1080x123456", "1080x1348x2", "$(id)", "1080x1348\n", "", 1080, None, ["1080x1348"], True):
            with open(phone.wm_file, "w", encoding="utf-8") as handle:
                handle.write(json.dumps({"set": size}))
            self.assertEqual(self.json("POST", "/v1/display", {"action": "size", "size": size})[0], 400, repr(size))
        self.assertEqual(self.json("POST", "/v1/display", {"action": "size"})[0], 400)
        self.assertEqual(self.agent.calls(), [])
        for size in ("100x100", "99999x99999", "1080x1348"):
            with open(phone.wm_file, "w", encoding="utf-8") as handle:
                handle.write(json.dumps({"set": size}))
            self.assertEqual(self.json("POST", "/v1/display", {"action": "size", "size": size})[0], 200, size)
        self.assertEqual(self.agent.calls(), ["shell wm size 100x100", "shell wm size 99999x99999", "shell wm size 1080x1348"])

    def test_the_record_is_only_what_the_bot_writes(self):
        phone = self.display_files()
        good = {"action": "record", "set": "1080x1348", "time": 1.0, "model": "Pixel 7", "was": "1080x2400"}
        for change in ({"set": "1080x1348; reboot"}, {"set": "1080x13"}, {"set": 5}, {"set": None}, {"was": "1080x2400; id"}, {"was": "1080x2400\n"}, {"set": "1080x1348\n"}, {"was": "abc"}, {"was": "123456x1"},
                       {"was": 5}, {"model": 5}, {"model": "x" * 101}, {"model": None}, {"time": "now"}, {"time": None}, {"time": True}, {"time": [1]}):
            self.assertEqual(self.json("POST", "/v1/display", dict(good, **change))[0], 400, repr(change))
        for key in ("set", "was", "model", "time"):
            body = dict(good)
            del body[key]
            self.assertEqual(self.json("POST", "/v1/display", body)[0], 400, key)
        self.assertFalse(os.path.exists(phone.wm_file))
        for change in ({"was": "0x0"}, {"was": "1080x2400"}, {"model": ""}, {"model": "x" * 100}, {"time": 0}, {"time": -2.5}, {"time": 1700000000}):
            self.assertEqual(self.json("POST", "/v1/display", dict(good, **change))[0], 200, repr(change))
        self.assertEqual(self.agent.calls(), [])

    def test_the_display_is_only_changed_in_the_ways_there_are(self):
        self.display_files()
        for body in ({}, {"action": ""}, {"action": "Reset"}, {"action": "wm"}, {"action": "size reset"}, {"action": None}, {"action": 5}, {"action": ["reset"]}):
            self.assertEqual(self.json("POST", "/v1/display", body)[0], 400, repr(body))
        self.assertEqual(self.agent.calls(), [])

    def test_the_display_is_not_put_back_on_a_phone_that_does_not_answer(self):
        phone = self.display_files()
        with open(phone.wm_file, "w", encoding="utf-8") as handle:
            handle.write('{"set": "1080x1348"}')
        self.fake("FAKE_ADB_FAIL", "1")
        for body in ({"action": "reset"}, {"action": "size", "size": "1080x1348"}):
            status, answer = self.json("POST", "/v1/display", body)
            self.assertEqual(status, 502, repr(body))
            self.assertIn("device offline", answer["error"])
        self.assertEqual(self.json("POST", "/v1/display", {"action": "forget"})[0], 200)       #  (the record is the agent's own)

    def test_the_record_that_is_too_long_is_cut_off(self):
        phone = self.display_files()
        with open(phone.wm_file, "w", encoding="utf-8") as handle:
            handle.write("x" * (agent.DISPLAY_RECORD_BYTES + 100))
        self.assertEqual(len(self.json("GET", "/v1/display?only=files")[1]["record"]), agent.DISPLAY_RECORD_BYTES)

    def test_nothing_was_started(self):
        self.assertEqual(self.json("POST", "/v1/app", {"action": "state", "package": GAME})[0], 409)

    def test_only_the_games_with_a_program_can_be_closed_and_started(self):
        for body in ({"action": "stop", "package": "com.android.settings"}, {"action": "stop", "package": "com.nianticlabs.pokemongo; reboot"},
                     {"action": "stop", "package": "com.nianticlabs.pokemongo$(id)"}, {"action": "stop", "package": "com.nianticlabs.pokemon"},
                     {"action": "start", "package": "com.YoStarEN.Arknights; reboot"}, {"action": "stop", "package": "com.YoStarEN.AzurLane2"},
                     {"action": "start", "package": "com.gryphline.endfield.gp.x"},
                     {"action": "stop", "package": "com.aniplex.fategrandorder.en$(id)"}, {"action": "stop", "package": "com.bilibili.other"},
                     {"action": "stop", "package": ""}, {"action": "stop", "package": 5}, {"action": "stop"},
                     {"action": "start", "package": "-p"}, {"action": "start", "package": "x" * 100},
                     {"action": "reboot", "package": GAME}, {"package": GAME}, {"action": 1, "package": GAME}):
            self.assertEqual(self.json("POST", "/v1/app", body)[0], 400, body)
        self.assertEqual(self.agent.calls(), [])
        self.assertEqual(self.json("POST", "/v1/app", {"action": "stop", "package": GAME}, token="wrong")[0], 401)
        self.assertEqual(self.json("GET", "/v1/app")[0], 404)

    def test_arguments_are_checked(self):
        cases = [
            ("/v1/tap", {"x": "1; reboot", "y": 1}), ("/v1/tap", {"x": 1}), ("/v1/tap", {"x": -1, "y": 1}),
            ("/v1/tap", {"x": 1.5, "y": 1}), ("/v1/tap", {"x": True, "y": 1}), ("/v1/tap", {"x": 1, "y": 1, "ms": 0}),
            ("/v1/tap", {"x": 1, "y": 1, "ms": 99999}), ("/v1/swipe", {"x1": 1, "y1": 1, "x2": 1}),
            ("/v1/swipes", {"strokes": []}), ("/v1/swipes", {"strokes": [[1, 2, 3]]}),
            ("/v1/swipes", {"strokes": [[1, 2, 3, 4, "5"]]}), ("/v1/swipes", {"strokes": [[0, 0, 0, 0, 1]] * 51}),
            ("/v1/key", {"key": "REBOOT"}), ("/v1/key", {"keycode": 301}), ("/v1/key", {}),
        ]
        for path, body in cases:
            self.assertEqual(self.json("POST", path, body)[0], 400, (path, body))
        self.assertEqual(self.agent.calls(), [])

    def test_the_body_is_checked(self):
        self.assertEqual(self.json("POST", "/v1/tap", raw=b"not json")[0], 400)
        self.assertEqual(self.json("POST", "/v1/tap", raw=b"[1, 2]")[0], 400)
        self.assertEqual(self.json("POST", "/v1/tap", raw=b"x" * (agent.MAX_BODY + 1))[0], 413)

    def test_an_answer_comes_with_a_clean_end(self):
        """Also when the body was not needed for it. An agent that closes with a part of the request unread breaks the
        connection off, and on Windows the answer is then lost too (it failed about ten builds in December 2026)."""
        for head, status in (("Authorization: Bearer wrong\r\n", b"401"), ("", b"401"),
                             ("Authorization: Bearer %s\r\n" % self.agent.token, b"413")):
            with socket.create_connection(("127.0.0.1", self.agent.port), timeout=10) as link:
                body = b"x" * (agent.MAX_BODY + 1)            # more than the agent reads along with the headers
                link.sendall(("POST /v1/tap HTTP/1.1\r\nHost: agent\r\n%sContent-Length: %d\r\n\r\n"
                              % (head, len(body))).encode() + body)
                answer = b""
                while True:
                    part = link.recv(65536)                   # a connection that is broken off raises here
                    if not part:
                        break
                    answer += part
                time.sleep(0.1)
                broken = link.getsockopt(socket.SOL_SOCKET, socket.SO_ERROR)      # Linux gives the answer and then this
            self.assertEqual((answer.split(b" ", 2)[1], broken), (status, 0))

    def test_a_body_that_never_comes_does_not_hold_the_agent(self):
        with socket.create_connection(("127.0.0.1", self.agent.port), timeout=10) as link:
            link.sendall(b"POST /v1/tap HTTP/1.1\r\nHost: agent\r\nContent-Length: 20\r\n\r\n")
            start = time.monotonic()
            answer = b""
            while True:
                part = link.recv(65536)
                if not part:
                    break
                answer += part
        self.assertEqual(answer.split(b" ", 2)[1], b"401")
        self.assertLess(time.monotonic() - start, 5)

    def test_every_answer_says_what_it_is(self):
        for path in ("/v1/ping", "/v1/info", "/nothing"):
            self.assertEqual(self.agent.ask("GET", path)[2]["X-Content-Type-Options"], "nosniff", path)

    def test_other_things_are_not_there(self):
        self.assertEqual(self.json("GET", "/v1/shell")[0], 404)
        self.assertEqual(self.json("POST", "/v1/info", {})[0], 404)
        self.assertEqual(self.json("DELETE", "/v1/tap")[0], 405)


class VideoTest(unittest.TestCase):
    def setUp(self):
        self.agent = Running()
        self.addCleanup(self.agent.close)

    def test_the_live_picture_is_a_stream_of_jpegs(self):
        watching = self.agent.watch()
        self.addCleanup(watching.close)
        self.assertEqual(watching.response.status, 200)
        self.assertIn("multipart/x-mixed-replace", watching.response.getheader("Content-Type"))
        pictures = [watching.next() for _ in range(4)]
        for picture in pictures:
            self.assertTrue(picture.startswith(b"\xff\xd8") and picture.endswith(b"\xff\xd9"))
        self.assertEqual(len(set(pictures)), 4, "each picture is a new one")
        self.assertEqual(self.agent.video_starts(), 1)

    def test_ffmpeg_does_not_wait_for_more_video(self):
        #  A still phone screen sends little video: a big probe or an fps filter gave no picture.
        pipeline = agent.VideoPipeline(agent.Adb())
        record, decode = pipeline._commands(10, 480)
        self.assertIn("screenrecord", record)
        self.assertNotIn("fps=", " ".join(decode))
        self.assertEqual(decode[decode.index("-probesize") + 1], "32")
        self.assertEqual(decode[decode.index("-analyzeduration") + 1], "0")
        self.assertEqual(decode[decode.index("-vf") + 1], "scale=480:-2,format=yuvj420p")
        self.assertNotIn("nobuffer", decode)

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg is not installed")
    def test_ffmpeg_makes_pictures_while_the_video_goes_on(self):
        #  The real decode command, fed a little H.264 and then nothing (a still screen): the
        #  pictures must come out before the stream ends.
        made = subprocess.run(["ffmpeg", "-loglevel", "error", "-f", "lavfi", "-i", "testsrc=size=320x640:rate=10",
                               "-t", "1", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-color_range", "tv", "-f", "h264", "-"],
                              stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        if made.returncode != 0 or not made.stdout:
            self.skipTest("this ffmpeg cannot make H.264")
        decode = agent.VideoPipeline(agent.Adb())._commands(10, 160)[1]
        process = subprocess.Popen(decode, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.addCleanup(process.kill)
        process.stdin.write(made.stdout)
        process.stdin.flush()
        first = process.stdout.read1(65536)                #  the pipe stays open
        self.assertTrue(first.startswith(b"\xff\xd8"), process.stderr.read1(4096) if not first else first[:8])

    def test_the_fps_limit_keeps_the_last_picture(self):
        pipeline = agent.VideoPipeline(agent.Adb())
        pipeline.running = True         #  so wait() waits for a new picture
        now = time.monotonic()
        self.assertTrue(pipeline._offer(b"one", 10, now))
        self.assertFalse(pipeline._offer(b"two", 10, now + 0.01))     #  too soon: it waits
        self.assertFalse(pipeline._offer(b"three", 10, now + 0.02))   #  and a newer one takes its place
        self.assertEqual(pipeline.frame, b"one")
        picture, serial, _ = pipeline.wait(1, 2)
        self.assertEqual((picture, serial), (b"three", 2), "the last one still goes out")
        picture, serial, _ = pipeline.wait(2, 0.3)
        self.assertEqual(serial, 2, "two was never sent")

    def test_the_token_and_the_arguments_are_checked(self):
        for token in (None, "wrong"):
            watching = self.agent.watch(token=token)
            self.assertEqual(watching.response.status, 401)
            watching.close()
        for query in ("?fps=0", "?fps=31", "?fps=x", "?width=50", "?width=99999", "?fps=10;reboot"):
            watching = self.agent.watch(query)
            self.assertEqual(watching.response.status, 400, query)
            watching.close()
        self.assertEqual(self.agent.video_starts(), 0, "nothing was started for them")

    def test_one_pipeline_serves_all_who_look(self):
        first = self.agent.watch()
        second = self.agent.watch("?fps=5&width=300")
        self.addCleanup(first.close)
        self.addCleanup(second.close)
        self.assertIsNotNone(first.next())
        self.assertIsNotNone(second.next())
        self.assertIsNotNone(first.next())
        self.assertEqual(self.agent.video_starts(), 1)

    def test_a_viewer_that_wants_more_starts_the_pipeline_again_with_it(self):
        #  The small picture of the setup (10 a second, 540 wide), then the stream in OBS (15, 720).
        video = self.agent.phone.video
        first = self.agent.watch("?fps=10&width=540")
        self.addCleanup(first.close)
        self.assertIsNotNone(first.next())
        self.assertEqual(video.params, (10, 540))
        second = self.agent.watch("?fps=15&width=720")
        self.addCleanup(second.close)
        self.assertIsNotNone(second.next())
        self.assertEqual(video.params, (15, 720))
        deadline = time.monotonic() + 5
        while self.agent.video_starts() < 2 and time.monotonic() < deadline:
            time.sleep(0.05)
        self.assertEqual(self.agent.video_starts(), 2, "started again with the most that is asked")
        self.assertIsNotNone(first.next(), "the first viewer goes on")
        #  Less is not a reason to start again.
        third = self.agent.watch("?fps=5&width=300")
        self.addCleanup(third.close)
        self.assertIsNotNone(third.next())
        self.assertEqual(video.params, (15, 720))

    def test_the_pipeline_is_started_again_when_it_ends(self):
        #  screenrecord ends by itself after three minutes: the viewer does not notice.
        os.environ["FAKE_VIDEO_FRAMES"] = "2"
        watching = self.agent.watch()
        self.addCleanup(watching.close)
        pictures = [watching.next() for _ in range(7)]
        self.assertTrue(all(p is not None for p in pictures))
        self.assertGreaterEqual(self.agent.video_starts(), 3)

    def test_a_still_screen_gives_the_last_picture_again(self):
        os.environ["FAKE_VIDEO_FRAMES"] = "1"
        os.environ["FAKE_VIDEO_DELAY"] = "30"       #  after its one picture it says nothing for a long time
        watching = self.agent.watch()
        self.addCleanup(watching.close)
        started = time.time()
        first = watching.next()
        second = watching.next()
        self.assertEqual(first, second)
        self.assertLess(time.time() - started, 5)

    def test_it_stops_when_the_last_viewer_has_gone(self):
        watching = self.agent.watch()
        self.assertIsNotNone(watching.next())
        self.assertTrue(self.agent.phone.video.running)
        watching.close()
        for _ in range(60):
            if not self.agent.phone.video.running:
                break
            time.sleep(0.1)
        self.assertFalse(self.agent.phone.video.running)
        #  and a new viewer starts it again
        again = self.agent.watch()
        self.addCleanup(again.close)
        self.assertIsNotNone(again.next())
        self.assertEqual(self.agent.video_starts(), 2)

    def test_what_went_wrong_is_told(self):
        os.environ["FAKE_VIDEO_FAIL"] = "boom: no encoder"
        watching = self.agent.watch()
        self.addCleanup(watching.close)
        self.assertEqual(watching.response.status, 502)
        self.assertIn("boom: no encoder", json.loads(watching.response.read().decode())["error"])

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg is not installed here")
    def test_the_whole_pipeline_with_ffmpeg(self):
        #  screenrecord (as the fake adb makes it) -> ffmpeg -> JPEG, scaled to the width asked for.
        running = Running()
        running.phone.video.command = None
        self.addCleanup(running.close)
        watching = running.watch("?fps=8&width=135")
        self.addCleanup(watching.close)
        pictures = [watching.next() for _ in range(5)]
        self.assertTrue(all(p is not None and p.startswith(b"\xff\xd8") and p.endswith(b"\xff\xd9") for p in pictures))
        #  A JPEG says its size in the SOF0 marker: 135 wide, 240 high.
        data = pictures[0]
        position = data.find(b"\xff\xc0")
        height, width = struct.unpack(">HH", data[position + 5:position + 9])
        self.assertEqual((width, height), (135, 240))
        self.assertTrue(any("screenrecord" in line and "--output-format=h264" in line for line in running.calls()))

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg is not installed here")
    def test_scrcpy_that_gives_no_picture_falls_back_to_screenrecord(self):
        #  scrcpy's server is the first choice; one that does not start (here: its file is not there) is
        #  tried VIDEO_SCRCPY_TRIES times, then screenrecord gives the picture.
        running = Running()
        running.phone.video.command = None
        running.phone.video.scrcpy = ("/no/such/scrcpy-server", "3.3.3")
        self.addCleanup(running.close)
        self.assertEqual(running.phone.video.source, "scrcpy")
        watching = running.watch("?fps=8&width=135")
        self.addCleanup(watching.close)
        self.assertEqual(watching.response.status, 200)
        self.assertTrue(watching.next().startswith(b"\xff\xd8"))
        self.assertEqual(running.phone.video.source, "screenrecord")
        self.assertIn("scrcpy's server is not at", running.phone.video.scrcpy_off, "the relay's own words are kept")
        self.assertTrue(any("screenrecord" in line for line in running.calls()))
        #  The next start of the pipeline tries scrcpy's server again.
        running.phone.video._idle_now()
        for _ in range(60):
            if not running.phone.video.running:
                break
            time.sleep(0.1)
        running.phone.video.stopping = False
        running.phone.video.viewers = 0
        running.phone.video.open(8, 135)
        self.addCleanup(running.phone.video.close)
        self.assertEqual(running.phone.video.source, "scrcpy")

    def test_ffmpeg_that_is_not_there_is_told(self):
        adb = agent.Adb([sys.executable, FAKE])
        video = agent.VideoPipeline(adb, None, None, ffmpeg="no-such-ffmpeg-here", retry_delay=0.05)
        video.open(10, 540)
        picture, _, alive = video.first(10)
        self.assertIsNone(picture)
        self.assertFalse(alive)
        self.assertIn("ffmpeg is not installed", video.error)


class ScrcpyTest(unittest.TestCase):
    """scrcpy's server as the live picture: the command line on the phone, and the relay that waits for the
    server and passes its video on (with a made-up adb and a made-up server on a local port)."""

    def test_the_server_gets_a_raw_stream_with_the_dummy_byte(self):
        args = agent.scrcpy_server_args("3.3.1", 0x1234abcd, 1760, 10, display="2")
        self.assertEqual(args[:5], ["CLASSPATH=" + agent.SCRCPY_DEVICE_PATH, "app_process", "/",
                                    "com.genymobile.scrcpy.Server", "3.3.1"])
        self.assertIn("scid=1234abcd", args)
        self.assertIn("display_id=2", args)
        for wanted in ("tunnel_forward=true", "audio=false", "control=false", "video_codec=h264",
                       "max_size=1760", "max_fps=10"):
            self.assertIn(wanted, args)
        #  raw_stream turns the dummy byte off: it must come after it, to turn it on again.
        self.assertGreater(args.index("send_dummy_byte=true"), args.index("raw_stream=true"))
        self.assertEqual(agent.scrcpy_socket_name(0x1234abcd), "scrcpy_1234abcd")

    def test_the_pipeline_starts_the_relay_in_place_of_screenrecord(self):
        pipeline = agent.VideoPipeline(agent.Adb(["adb", "-H", "host"], serial="R5"), "3", scrcpy=("/tmp/server", "3.3.1"))
        relay, decode = pipeline._commands(10, 704)
        self.assertNotIn("screenrecord", relay)
        self.assertIn("--scrcpy-relay", relay)
        self.assertEqual(relay[relay.index("--scrcpy-version") + 1], "3.3.1")
        self.assertEqual(relay[relay.index("--relay-size") + 1], "1760")
        self.assertIn("--adb-arg=-H", relay)
        self.assertEqual(relay[relay.index("--serial") + 1], "R5")
        self.assertEqual(relay[relay.index("--display") + 1], "3")
        self.assertEqual(decode[decode.index("-f") + 1], "h264", "ffmpeg reads the same H.264 as from screenrecord")
        #  The arguments of the relay are the agent's own.
        self.assertEqual(relay[1], os.path.abspath(agent.__file__))

    def _server(self, answers):
        """A made-up forward: each connection gets the next answer and is closed (None: closed at once)."""
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        listener.listen(4)
        self.addCleanup(listener.close)

        def serve():
            for answer in answers:
                try:
                    connection, _ = listener.accept()
                except OSError:
                    return
                if answer:
                    connection.sendall(answer)
                connection.close()
        threading.Thread(target=serve, daemon=True).start()
        return listener.getsockname()[1]

    def test_the_relay_waits_for_the_server_and_passes_its_video_on(self):
        #  First adb closes the connection (nothing listens on the phone yet), then the server is there.
        port = self._server([None, b"\x00" + b"H264" * 1000])
        folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, folder)
        server_file = os.path.join(folder, "scrcpy-server")
        with open(server_file, "wb") as f:
            f.write(b"jar")
        calls = os.path.join(folder, "calls")
        fake = ("import sys, time\n"
                "open(%r, 'a').write(' '.join(sys.argv[1:]) + '\\n')\n"
                "time.sleep(3) if 'shell' in sys.argv else None\n") % calls
        adb = agent.Adb([sys.executable, "-c", fake])
        out = io.BytesIO()
        self.assertEqual(agent.scrcpy_relay(adb, server_file, "3.3.1", 1760, 10, out=out, port=port, connect_seconds=5), 0)
        self.assertEqual(out.getvalue(), b"H264" * 1000, "the dummy byte is not part of the video")
        with open(calls) as f:
            lines = f.read().splitlines()
        self.assertTrue(lines[0].startswith("push " + server_file + " " + agent.SCRCPY_DEVICE_PATH))
        self.assertRegex(lines[1], r"^forward tcp:%d localabstract:scrcpy_[0-9a-f]{8}$" % port)
        self.assertIn("com.genymobile.scrcpy.Server 3.3.1", lines[2])
        self.assertEqual(lines[-1], "forward --remove tcp:%d" % port, "the forward is taken away again")

    def test_the_relay_says_what_is_missing(self):
        out = io.BytesIO()
        self.assertEqual(agent.scrcpy_relay(agent.Adb(), "/no/such/server", "3.3.1", 1760, 10, out=out), 1)
        self.assertEqual(agent.scrcpy_relay(agent.Adb(), "/no/such/server", "latest", 1760, 10, out=out), 1)
        self.assertEqual(out.getvalue(), b"")

    def test_the_server_that_ended_is_not_waited_for(self):
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        self.addCleanup(listener.close)
        started = time.monotonic()
        self.assertIsNone(agent.scrcpy_connect(listener.getsockname()[1], started + 5, alive=lambda: False))
        self.assertLess(time.monotonic() - started, 1)

    def test_the_agent_wants_the_exact_version(self):
        with self.assertRaises(SystemExit):
            with contextlib.redirect_stderr(io.StringIO()):
                agent.main(["--video-source", "scrcpy", "--token-file", os.devnull])


class FingerTest(unittest.TestCase):
    """The real finger (POST /v1/finger): scrcpy's control messages, the reports of the touch screen, the plan of a
    gesture, and a gesture played to a made-up server."""

    def test_the_create_message_is_scrcpys(self):
        message = agent.uhid_create_message()
        kind, device, vendor, product, name_len = struct.unpack(">BHHHB", message[:8])
        self.assertEqual((kind, device, name_len), (12, agent.FINGER_ID, len(agent.FINGER_NAME)))
        rest = message[8 + name_len:]
        self.assertEqual(struct.unpack(">H", rest[:2])[0], len(agent.FINGER_DESCRIPTOR))
        self.assertEqual(rest[2:], agent.FINGER_DESCRIPTOR)
        self.assertEqual(agent.uhid_input_message(b"\x03abcd"), b"\x0d\x00\x07\x00\x05\x03abcd")

    def test_the_descriptor_is_a_touch_screen_with_balanced_collections(self):
        d = agent.FINGER_DESCRIPTOR
        self.assertEqual(d[:4], bytes([0x05, 0x0D, 0x09, 0x04]))
        self.assertEqual(d.count(0xA1), 2)
        self.assertEqual(d[-2:], bytes([0xC0, 0xC0]))

    def test_reports_scale_to_the_range(self):
        self.assertEqual(agent.finger_report(True, 0, 0, 1768, 2208), b"\x03\x00\x00\x00\x00")
        self.assertEqual(struct.unpack("<BHH", agent.finger_report(False, 1767, 2207, 1768, 2208)), (0, 32767, 32767))
        self.assertEqual(struct.unpack("<BHH", agent.finger_report(True, 884, 1104, 1768, 2208))[1:], (16393, 16391))

    def test_a_throw_glides_in_steps(self):
        plan = agent.finger_plan([["DOWN", 884, 1500], ["WAIT", 100], ["MOVE", 884, 700, 80], ["UP", 884, 700]], 1768, 2208)
        self.assertEqual(len(plan), 1 + 10 + 1)
        self.assertAlmostEqual(plan[1][0], 0.1 + 0.008)
        self.assertEqual(plan[0][1][0], 3)
        self.assertEqual(plan[-1][1][0], 0)
        self.assertEqual(struct.unpack("<BHH", plan[10][1])[2], struct.unpack("<BHH", plan[-1][1])[2])

    def test_bad_gestures_are_refused(self):
        for events in ([], [["UP", 1, 1]], [["DOWN", 1, 1]], [["DOWN", 1, 1], ["DOWN", 1, 1], ["UP", 1, 1]],
                       [["DOWN", 5000, 1], ["UP", 1, 1]], [["TAP", 1, 1]], [["DOWN", 1, 1, 5], ["UP", 1, 1]],
                       [["DOWN", 1, 1], ["WAIT", 6000], ["UP", 1, 1]], "DOWN"):
            with self.assertRaises(agent.AgentError, msg=str(events)):
                agent.finger_plan(events, 1768, 2208)

    def test_without_scrcpys_server_there_is_no_finger(self):
        finger = agent.Finger(agent.Adb(["adb"]))
        self.assertFalse(finger.available())
        with self.assertRaises(agent.AgentError) as caught:
            finger.gesture([["DOWN", 1, 1], ["UP", 1, 1]], 1768, 2208)
        self.assertEqual(caught.exception.status, 501)

    def test_a_gesture_goes_to_the_server(self):
        here, there = socket.socketpair()
        self.addCleanup(there.close)
        commands = []

        class FakeAdb:
            command = ["adb"]
            serial = None

            def run(self, *args, binary=False):
                commands.append(args)
                return ""

            def line(self, *args):
                commands.append(("shell-line",) + args[1:6])
                return [sys.executable, "-c", "import time; time.sleep(30)"]

        class Wrapped:
            """socketpair has no TCP: the option is left out."""
            def __init__(self, s):
                self.s = s

            def setsockopt(self, *a):
                pass

            def sendall(self, data):
                self.s.sendall(data)

            def close(self):
                self.s.close()
        finger = agent.Finger(FakeAdb(), ("/tmp/server", "3.3.3"), connect=lambda port, deadline, alive=None: Wrapped(here),
                              sleep=lambda s: None)
        answer = finger.gesture([["DOWN", 884, 1500], ["MOVE", 884, 900, 16], ["UP", 884, 900]], 1768, 2208)
        self.assertEqual(answer, {"reports": 4})
        sent = b""
        there.settimeout(1)
        while True:
            chunk = there.recv(4096)
            if not chunk:
                break
            sent += chunk
        create = agent.uhid_create_message()
        self.assertTrue(sent.startswith(create))
        self.assertEqual(len(sent) - len(create), 4 * (5 + 5))
        self.assertEqual(commands[0][0], "push")
        self.assertEqual(commands[1][0], "forward")
        self.assertIn("control=true", agent.finger_server_args("3.3.3", 1))
        self.assertIn("video=false", agent.finger_server_args("3.3.3", 1))
        self.assertEqual(commands[-1][:2], ("forward", "--remove"))


class AudioTest(unittest.TestCase):
    """The sound of the phone (/v1/audio): scrcpy's server with sound only, through this agent as its relay (here a
    made-up relay that writes bytes)."""

    def setUp(self):
        self.agent = Running()
        self.addCleanup(self.agent.close)

    def relay(self, script):
        self.agent.phone.audio = agent.AudioRelay(self.agent.phone.adb, command=[sys.executable, "-c", script])

    def listen(self):
        connection = http.client.HTTPConnection("127.0.0.1", self.agent.port, timeout=15)
        connection.request("GET", "/v1/audio", headers={"Authorization": "Bearer " + self.agent.token})
        response = connection.getresponse()
        self.addCleanup(connection.close)
        self.addCleanup(response.close)
        return response

    def test_the_server_gets_the_sound_only_as_raw_pcm(self):
        args = agent.scrcpy_server_args("3.3.3", 0x1234abcd, 1760, 10, audio=True)
        for wanted in ("video=false", "audio=true", "audio_codec=raw", "control=false", "tunnel_forward=true"):
            self.assertIn(wanted, args)
        self.assertNotIn("video_codec=h264", args)
        self.assertGreater(args.index("send_dummy_byte=true"), args.index("raw_stream=true"))

    def test_the_relay_is_this_agent_with_the_sound(self):
        relay = agent.AudioRelay(agent.Adb(["adb", "-H", "host"], serial="R5"), ("/tmp/server", "3.3.3")).command_line()
        self.assertIn("--scrcpy-relay", relay)
        self.assertIn("--relay-audio", relay)
        self.assertEqual(relay[relay.index("--scrcpy-version") + 1], "3.3.3")
        self.assertEqual(relay[relay.index("--serial") + 1], "R5")

    def test_the_sound_is_passed_on_as_it_comes(self):
        self.relay("import sys, time\nfor i in range(5):\n    sys.stdout.buffer.write(bytes([i]) * 4000); sys.stdout.flush(); time.sleep(0.05)\n")
        response = self.listen()
        self.assertEqual(response.status, 200)
        self.assertEqual(response.getheader("X-Audio-Format"), agent.AUDIO_FORMAT)
        data = response.read()
        self.assertEqual(data, b"".join(bytes([i]) * 4000 for i in range(5)))

    def test_without_the_server_there_is_no_sound(self):
        self.agent.phone.audio = agent.AudioRelay(self.agent.phone.adb)
        status, body, _ = self.agent.ask("GET", "/v1/audio")
        self.assertEqual(status, 501)
        self.assertIn("--scrcpy-server", json.loads(body)["error"])
        self.assertFalse(json.loads(self.agent.ask("GET", "/v1/info")[1])["audio"])

    def test_what_went_wrong_is_told(self):
        self.relay("import sys\nsys.stderr.write('the sound of a phone needs Android 11 or newer')\nsys.exit(1)\n")
        status, body, _ = self.agent.ask("GET", "/v1/audio")
        self.assertEqual(status, 502)
        self.assertIn("Android 11", json.loads(body)["error"])

    def test_the_sound_needs_the_token(self):
        self.relay("import sys\nsys.stdout.buffer.write(b'x')\n")
        self.assertEqual(self.agent.ask("GET", "/v1/audio", token=None)[0], 401)

    def test_a_new_listener_ends_the_one_before(self):
        self.relay("import sys, time\nwhile True:\n    sys.stdout.buffer.write(b'ab' * 100); sys.stdout.flush(); time.sleep(0.05)\n")
        first = self.listen()
        self.assertEqual(first.status, 200)
        self.assertTrue(first.read(200))
        second = self.listen()
        self.assertEqual(second.status, 200)
        self.assertTrue(second.read(200))
        #  The first one ends: what is left of it is read to its end.
        first.read()
        self.assertTrue(json.loads(self.agent.ask("GET", "/v1/info")[1])["audio"])


class H264Test(unittest.TestCase):
    """The live picture as H.264 for the computer (/v1/video.h264): scrcpy's server with its own framing, passed on as
    it comes (here the made-up stream of fake_h264.py)."""

    FIXTURE = os.path.join(HERE, "fixtures", "phone.h264")
    FAKE_H264 = os.path.join(os.path.dirname(HERE), "fake_h264.py")

    def setUp(self):
        self.agent = Running()
        self.addCleanup(self.agent.close)

    def relay(self, *args):
        self.agent.phone.h264 = agent.H264Relay(self.agent.phone.adb, command=[sys.executable, self.FAKE_H264] + list(args))

    def watch(self, query=""):
        connection = http.client.HTTPConnection("127.0.0.1", self.agent.port, timeout=15)
        connection.request("GET", "/v1/video.h264" + query, headers={"Authorization": "Bearer " + self.agent.token})
        response = connection.getresponse()
        self.addCleanup(connection.close)
        self.addCleanup(response.close)
        return response

    def test_the_server_sends_its_own_framing(self):
        args = agent.scrcpy_server_args("3.3.3", 0x1234abcd, 1360, 60, framed=True)
        for wanted in ("send_codec_meta=true", "send_frame_meta=true", "send_device_meta=false", "video_codec=h264",
                       "max_size=1360", "max_fps=60", "control=false", "audio=false",
                       "video_codec_options=priority=0,latency=1"):
            self.assertIn(wanted, args)
        self.assertNotIn("raw_stream=true", args)

    def test_the_relay_is_this_agent_framed(self):
        relay = agent.H264Relay(agent.Adb(["adb", "-H", "host"], serial="R5"), ("/tmp/server", "3.3.3"), "2").command_line(60, 1360)
        self.assertIn("--relay-framed", relay)
        self.assertEqual(relay[relay.index("--relay-size") + 1], "1360")
        self.assertEqual(relay[relay.index("--relay-fps") + 1], "60")
        self.assertEqual(relay[relay.index("--display") + 1], "2")
        self.assertEqual(relay[relay.index("--serial") + 1], "R5")

    def test_the_video_is_passed_on_as_it_comes(self):
        os.environ["FAKE_H264_LOOPS"] = "1"
        os.environ["FAKE_H264_DELAY"] = "0"
        self.addCleanup(os.environ.pop, "FAKE_H264_LOOPS")
        self.addCleanup(os.environ.pop, "FAKE_H264_DELAY")
        self.relay(self.FIXTURE)
        response = self.watch("?fps=30&size=1000")
        self.assertEqual(response.status, 200)
        self.assertEqual(response.getheader("X-Video-Format"), agent.H264_FORMAT)
        data = response.read()
        self.assertEqual(data[:4], b"h264")
        self.assertEqual(struct.unpack(">II", data[4:12]), (432, 540))
        at, frames, keys = 12, 0, 0
        while at < len(data):
            flags, length = struct.unpack(">QI", data[at:at + 12])
            at += 12 + length
            if not flags >> 63:
                frames += 1
                keys += (flags >> 62) & 1
        self.assertEqual(at, len(data), "whole packets only")
        self.assertEqual((frames, keys), (30, 1))

    def test_without_the_server_there_is_no_h264(self):
        self.agent.phone.h264 = agent.H264Relay(self.agent.phone.adb)
        status, body, _ = self.agent.ask("GET", "/v1/video.h264")
        self.assertEqual(status, 501)
        self.assertIn("--scrcpy-server", json.loads(body)["error"])
        self.assertFalse(json.loads(self.agent.ask("GET", "/v1/info")[1])["video_h264"])

    def test_what_went_wrong_is_told(self):
        os.environ["FAKE_H264_FAIL"] = "scrcpy's server did not start on the phone: no encoder"
        self.addCleanup(os.environ.pop, "FAKE_H264_FAIL")
        self.relay(self.FIXTURE)
        status, body, _ = self.agent.ask("GET", "/v1/video.h264")
        self.assertEqual(status, 502)
        self.assertIn("no encoder", json.loads(body)["error"])

    def test_the_token_and_the_arguments_are_checked(self):
        self.relay(self.FIXTURE)
        self.assertEqual(self.agent.ask("GET", "/v1/video.h264", token=None)[0], 401)
        for query in ("?fps=0", "?fps=61", "?size=100", "?size=5000", "?size=x"):
            self.assertEqual(self.agent.ask("GET", "/v1/video.h264" + query)[0], 400, query)


class ScrcpyControlTest(unittest.TestCase):
    """The taps, swipes and keys through scrcpy's server: its messages, the plan of a swipe, and `input` when the server
    is not there."""

    class FakeAdb:
        command = ["adb"]
        serial = None

        def __init__(self):
            self.calls = []

        def run(self, *args, binary=False):
            self.calls.append(args)
            return ""

        def quick(self, *args):
            self.calls.append(("quick",) + args)
            return ""

        def line(self, *args):
            self.calls.append(("shell-line",) + args[1:6])
            return [sys.executable, "-c", "import time; time.sleep(30)"]

    class Wrapped:
        def __init__(self, s, fail_after=None):
            self.s = s
            self.fail_after = fail_after

        def setsockopt(self, *a):
            pass

        def sendall(self, data):
            if self.fail_after is not None:
                if self.fail_after == 0:
                    raise OSError("broken pipe")
                self.fail_after -= 1
            self.s.sendall(data)

        def recv(self, n):
            return self.s.recv(n)

        def close(self):
            try:
                self.s.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            self.s.close()

    def phone(self, fail_after=None, connect_none=False):
        here, there = socket.socketpair()
        self.addCleanup(there.close)
        adb = self.FakeAdb()

        def connect(port, deadline, alive=None):
            return None if connect_none else self.Wrapped(here, fail_after)
        control = agent.ScrcpyControl(adb, ("/tmp/server", "3.3.3"), connect=connect, sleep=lambda s: None, background=False)
        self.addCleanup(control.close)
        return agent.Phone(adb, control=control), adb, there

    @staticmethod
    def read(there, count):
        there.settimeout(2)
        data = b""
        while len(data) < count:
            data += there.recv(65536)
        return data

    def test_the_messages_are_scrcpys(self):
        touch = agent.touch_message(agent.MOTION_DOWN, 884, 1500, True)
        self.assertEqual(len(touch), 32)
        self.assertEqual(struct.unpack(">BBqiiHHHii", touch), (2, 0, -2, 884, 1500, 0, 0, 0xFFFF, 0, 0))
        self.assertEqual(struct.unpack(">BBqiiHHHii", agent.touch_message(agent.MOTION_UP, 1, 2, False))[7], 0)
        self.assertEqual(agent.key_message(agent.KEY_DOWN, 4), struct.pack(">BBiii", 0, 0, 4, 0, 0))
        self.assertEqual(agent.text_message("Lapras&cp1745"), b"\x01\x00\x00\x00\x0dLapras&cp1745")
        args = agent.control_server_args("3.3.3", 0x1234abcd, "2")
        for wanted in ("control=true", "video=false", "audio=false", "clipboard_autosync=false", "power_on=false",
                       "send_device_meta=false", "display_id=2"):
            self.assertIn(wanted, args)

    def test_a_press_is_a_swipe_in_place_as_input_makes_it(self):
        plan = agent.swipe_plan(100, 200, 100, 200, 120)
        actions = [struct.unpack(">BBqii", message[:18])[1] for _, message in plan]
        self.assertEqual(actions[0], agent.MOTION_DOWN)
        self.assertEqual(actions[-1], agent.MOTION_UP)
        self.assertEqual(set(actions[1:-1]), {agent.MOTION_MOVE})
        self.assertAlmostEqual(sum(wait for wait, _ in plan), 0.12)
        swipe = agent.swipe_plan(0, 0, 160, 800, 80)
        last_move = struct.unpack(">BBqii", swipe[-2][1][:18])
        self.assertEqual(last_move[3:5], (160, 800), "the finger is at the end before it goes up")

    def test_presses_in_a_row_are_presses_of_their_own(self):
        def gaps(plan):
            clock, up, out = 0.0, None, []
            for wait, message in plan:
                clock += wait
                action = struct.unpack(">BBqii", message[:18])[1]
                if action == agent.MOTION_DOWN and up is not None:
                    out.append(round((clock - up) * 1000))
                elif action == agent.MOTION_UP:
                    up = clock
            return out
        press = (500, 900, 500, 900, 70)
        self.assertEqual(gaps(agent.strokes_plan([press] * 40)), [agent.PRESS_GAP_MS] * 39)
        self.assertEqual(gaps(agent.strokes_plan([(1, 2, 3, 4, 100), (5, 6, 7, 8, 100), press])), [0, agent.PRESS_GAP_MS])
        self.assertEqual(agent.strokes_plan([press]), agent.swipe_plan(*press))

    def test_a_tap_goes_through_the_server_not_input(self):
        phone, adb, there = self.phone()
        phone.tap({"x": 500, "y": 900, "kind": "tap"})
        data = self.read(there, 64)
        self.assertEqual(struct.unpack(">BBqii", data[:18])[1:], (0, -2, 500, 900))
        self.assertEqual(struct.unpack(">BBqii", data[32:50])[1:], (1, -2, 500, 900))
        self.assertFalse([c for c in adb.calls if c[0] == "quick"], "no `input`")
        self.assertEqual([c[0] for c in adb.calls[:3]], ["push", "forward", "shell-line"])
        self.assertEqual(phone.control.source, "scrcpy")
        phone.key({"key": "BACK"})
        self.assertEqual(self.read(there, 28), agent.key_message(0, 4) + agent.key_message(1, 4))
        phone.text({"text": "abc"})
        self.assertEqual(self.read(there, 8), agent.text_message("abc"))
        phone.swipes({"strokes": [[1, 2, 3, 4, 16], [5, 6, 7, 8, 16]]})
        self.assertEqual(len(self.read(there, 32 * 8)), 32 * 8)
        self.assertFalse([c for c in adb.calls if c[0] == "quick"], "still no `input`")

    def test_without_the_server_input_does_it(self):
        phone, adb, _ = self.phone(connect_none=True)
        phone.tap({"x": 500, "y": 900})
        self.assertIn(("quick", "input", "swipe", 500, 900, 500, 900, 120), adb.calls)
        self.assertEqual(phone.control.source, "input")
        self.assertIn("did not start", phone.control.why)
        #  It is not started again for every tap (SCRCPY_CONTROL_RETRY).
        starts = len([c for c in adb.calls if c[0] == "push"])
        phone.tap({"x": 1, "y": 2, "kind": "tap"})
        self.assertEqual(len([c for c in adb.calls if c[0] == "push"]), starts)
        self.assertIn(("quick", "input", "tap", 1, 2), adb.calls)

    def test_no_server_at_all_is_input(self):
        adb = self.FakeAdb()
        phone = agent.Phone(adb, control=agent.ScrcpyControl(adb))
        phone.swipe({"x1": 1, "y1": 2, "x2": 3, "y2": 4, "ms": 50})
        self.assertEqual(adb.calls, [("quick", "input", "swipe", 1, 2, 3, 4, 50)])

    def test_a_server_that_breaks_before_the_touch_lets_input_do_it(self):
        phone, adb, _ = self.phone(fail_after=0)
        phone.tap({"x": 5, "y": 6, "kind": "tap"})
        self.assertIn(("quick", "input", "tap", 5, 6), adb.calls)
        self.assertEqual(phone.control.source, "input")

    def test_a_touch_that_broke_halfway_is_not_done_twice(self):
        phone, adb, _ = self.phone(fail_after=1)
        with self.assertRaises(agent.AgentError) as caught:
            phone.tap({"x": 5, "y": 6, "kind": "tap"})
        self.assertEqual(caught.exception.status, 502)
        self.assertFalse([c for c in adb.calls if c[0] == "quick"], "not again through `input`")

    def test_the_first_touch_does_not_wait_for_the_server(self):
        adb = self.FakeAdb()
        started = threading.Event()

        def connect(port, deadline, alive=None):
            started.wait(5)
            return None
        control = agent.ScrcpyControl(adb, ("/tmp/server", "3.3.3"), connect=connect)
        phone = agent.Phone(adb, control=control)
        began = time.monotonic()
        phone.tap({"x": 1, "y": 2, "kind": "tap"})
        self.assertLess(time.monotonic() - began, 1)
        self.assertIn(("quick", "input", "tap", 1, 2), adb.calls)
        started.set()

    def test_the_info_says_what_the_touches_go_through(self):
        running = Running()
        self.addCleanup(running.close)
        info = json.loads(running.ask("GET", "/v1/info")[1])
        self.assertEqual(info["touch_source"], "input")
        self.assertIn("video_h264", info)
        features = json.loads(running.ask("GET", "/v1/ping")[1]).get("features", [])
        if features:
            self.assertIn("scrcpy_touch", features)
            self.assertIn("video_h264", features)


class FakeScrcpyServerTest(unittest.TestCase):
    """The touches and the H.264 picture through the whole way of a real agent: adb push and forward, scrcpy's server
    started with `adb shell` and its socket, with fake_adb.py playing the phone and its server (FAKE_SCRCPY_DIR)."""

    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.folder, True)
        self.server_file = os.path.join(self.folder, "scrcpy-server")
        with open(self.server_file, "wb") as handle:
            handle.write(b"jar")
        for name, value in (("FAKE_SCRCPY_DIR", self.folder), ("FAKE_SCRCPY_H264", H264Test.FIXTURE)):
            os.environ[name] = value
            self.addCleanup(os.environ.pop, name)
        self.adb = agent.Adb([sys.executable, FAKE])

    def test_a_tap_reaches_the_server(self):
        control = agent.ScrcpyControl(self.adb, (self.server_file, "3.3.3"), background=False)
        self.addCleanup(control.close)
        phone = agent.Phone(self.adb, control=control)
        phone.tap({"x": 500, "y": 900, "kind": "tap"})
        phone.key({"key": "BACK"})
        self.assertEqual(control.source, "scrcpy")
        expected = (agent.touch_message(0, 500, 900, True) + agent.touch_message(1, 500, 900, False)
                    + agent.key_message(0, 4) + agent.key_message(1, 4))
        deadline = time.monotonic() + 5
        got = b""
        while time.monotonic() < deadline:
            try:
                with open(os.path.join(self.folder, "touch.bin"), "rb") as handle:
                    got = handle.read()
            except OSError:
                pass
            if len(got) >= len(expected):
                break
            time.sleep(0.05)
        self.assertEqual(got, expected)

    def test_the_relay_gives_the_framed_video(self):
        out = io.BytesIO()

        class Writer:
            def write(self, data):
                out.write(data)
                if out.tell() > 20000:
                    raise BrokenPipeError()

            def flush(self):
                pass
        self.assertEqual(agent.scrcpy_relay(self.adb, self.server_file, "3.3.3", 1360, 60, out=Writer(), framed=True), 0)
        data = out.getvalue()
        self.assertEqual(data[:4], b"h264")
        flags, length = struct.unpack(">QI", data[12:24])
        self.assertTrue(flags >> 63, "the SPS and PPS first")


class ShellSessionTest(unittest.TestCase):
    """The taps go through one `adb shell` that stays open: no new adb for every tap."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.log = os.path.join(self.folder.name, "adb.log")
        self.off = os.path.join(self.folder.name, "off")
        os.environ["FAKE_ADB_LOG"] = self.log
        os.environ["FAKE_ADB_FAIL_FILE"] = self.off
        os.environ.pop("FAKE_ADB_FAIL", None)
        self.adb = agent.Adb([sys.executable, FAKE])
        self.adb.session = agent.ShellSession(self.adb, timeout=10)

    def tearDown(self):
        self.adb.session.close()
        for name in ("FAKE_ADB_LOG", "FAKE_ADB_FAIL_FILE", "FAKE_SHELL_FAIL", "FAKE_INPUT_FAIL_FILE"):
            os.environ.pop(name, None)
        self.folder.cleanup()

    def calls(self):
        with open(self.log, encoding="utf-8") as handle:
            return [line.rstrip("\n") for line in handle]

    def test_a_phone_that_refuses_touches(self):
        os.environ["FAKE_INPUT_FAIL_FILE"] = refuse = os.path.join(self.folder.name, "refuse")
        open(refuse, "w").close()
        phone = agent.Phone(self.adb)
        session = self.adb.session
        for kept in (session, None):                               # through the shell that stays open, and the old way
            self.adb.session = kept
            for touch in (lambda: phone.key({"keycode": 0}), lambda: phone.touch({"events": [["DOWN", 1, 2], ["UP", 1, 2]]})):
                with self.assertRaises(agent.AgentError) as caught:
                    touch()
                self.assertEqual(caught.exception.status, 403)
                self.assertIn("refuses touches from this computer", caught.exception.message)
                self.assertIn("INJECT_EVENTS", caught.exception.message)
        self.adb.session = session
        os.remove(refuse)
        phone.key({"keycode": 0})

    def test_one_shell_for_many_commands(self):
        self.adb.quick("input", "keyevent", 4)
        first = self.adb.session.process
        self.adb.quick("input", "swipe", 1, 2, 3, 4, 100)
        self.adb.quick("input swipe 1 2 3 4 100; input swipe 5 6 7 8 200")
        self.assertIs(self.adb.session.process, first, "the same shell every time")
        self.assertEqual(self.calls(), ["shell input keyevent 4", "shell input swipe 1 2 3 4 100",
                                        "shell input swipe 1 2 3 4 100; input swipe 5 6 7 8 200"])

    def test_a_command_that_fails_is_an_error(self):
        os.environ["FAKE_SHELL_FAIL"] = "input keyevent 66"
        with self.assertRaises(agent.AgentError) as caught:
            self.adb.quick("input", "keyevent", 66)
        self.assertEqual(caught.exception.status, 502)
        self.assertIn("the command failed", caught.exception.message)
        self.adb.quick("input", "keyevent", 4)                     # the shell goes on
        self.assertEqual(self.calls()[-1], "shell input keyevent 4")

    def test_a_phone_that_goes_off_and_comes_back(self):
        self.adb.quick("input", "keyevent", 4)
        open(self.off, "w").close()
        with self.assertRaises(agent.AgentError) as caught:
            self.adb.quick("input", "keyevent", 66)
        self.assertIn("device offline", caught.exception.message)
        self.assertEqual(self.calls(), ["shell input keyevent 4"], "the tap was not done, and not tried twice")
        os.remove(self.off)
        self.adb.quick("input", "keyevent", 66)                    # a new shell
        self.assertEqual(self.calls(), ["shell input keyevent 4", "shell input keyevent 66"])

    def test_a_busy_shell_lets_a_command_go_the_old_way(self):
        self.adb.quick("input", "keyevent", 4)
        with self.adb.session.lock:
            self.adb.quick("input", "keyevent", 3)
        self.assertEqual(self.calls(), ["shell input keyevent 4", "shell input keyevent 3"])

    def test_it_is_faster(self):
        """Not a measure of a real phone: only that the shell that stays open is not slower."""
        self.adb.quick("input", "keyevent", 0)
        start = time.monotonic()
        for _ in range(5):
            self.adb.quick("input", "keyevent", 0)
        kept = time.monotonic() - start
        start = time.monotonic()
        for _ in range(5):
            self.adb.run("shell", "input", "keyevent", 0)
        fresh = time.monotonic() - start
        self.assertLess(kept, fresh)


    def test_measure(self):
        import io
        text = io.StringIO()
        result = agent.measure(self.adb, count=3, out=text)
        self.assertLess(result["kept_shell"]["middle"], result["new_shell"]["middle"])
        self.assertIn("A tap waits", text.getvalue())
        self.assertEqual(set(self.calls()), {"shell input keyevent 0"})


class NoDelayTest(unittest.TestCase):
    def test_answers_are_not_held_back(self):
        """TCP_NODELAY on every connection: the last piece of an answer is not held back for an acknowledgement."""
        running = Running()
        self.addCleanup(running.close)
        handler = running.server.RequestHandlerClass
        self.assertTrue(handler.disable_nagle_algorithm)
        self.assertEqual(running.ask("GET", "/v1/info")[0], 200)


class AgentFailTest(unittest.TestCase):
    def test_a_phone_that_is_off_is_told_as_it_is(self):
        running = Running(fail=True)
        self.addCleanup(running.close)
        status, data, _ = running.ask("GET", "/v1/screen")
        self.assertEqual(status, 502)
        self.assertIn("device offline", json.loads(data.decode())["error"])
        status, data, _ = running.ask("POST", "/v1/tap", {"x": 1, "y": 1})
        self.assertEqual(status, 502)


class ChecksTest(unittest.TestCase):
    """The checks of what a request sends."""

    def test_checks_take_no_newline_at_the_end(self):
        for check in (agent.TEXT_ALLOWED, agent.APP_PACKAGE, agent.OTHER_GAMES, agent.SCRCPY_VERSION):
            good = {agent.TEXT_ALLOWED: "abc", agent.APP_PACKAGE: GAME, agent.OTHER_GAMES: "com.YoStarEN.AzurLane",
                    agent.SCRCPY_VERSION: "3.3.3"}[check]
            self.assertTrue(check.match(good), good)
            self.assertFalse(check.match(good + "\n"), check.pattern)

class TokenTest(unittest.TestCase):
    def test_the_token_is_made_once_and_kept(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "sub", "token")
            first = agent.read_or_make_token(path)
            self.assertGreaterEqual(len(first), 32)
            self.assertEqual(agent.read_or_make_token(path), first)
            if os.name == "posix":
                self.assertEqual(os.stat(path).st_mode & 0o077, 0)


class ArgumentTest(unittest.TestCase):
    def test_a_display_is_asked_for(self):
        calls = []

        class Recording(agent.Adb):
            def run(self, *args, binary=False):
                calls.append(" ".join(str(a) for a in args))
                return b"\x89PNG\r\n\x1a\n" if binary else ""

        agent.Phone(Recording(), display="4").screen()
        self.assertEqual(calls, ["exec-out screencap -d 4 -p"])



@unittest.skipUnless(shutil.which("openssl"), "openssl is needed to make the certificate")
class TlsTest(unittest.TestCase):
    """The TLS port (agent 0.7.0): the certificate is made once, /v1/pin proves it with the token, and the
    endpoints answer over TLS with exactly that certificate."""

    def setUp(self):
        import ssl
        self.ssl = ssl
        self.agent = Running()
        self.addCleanup(self.agent.close)
        folder = os.path.join(self.agent.folder.name, "tls")
        self.files = agent.ensure_certificate(folder)
        self.assertIsNotNone(self.files)
        self.tls_server, self.tls = agent.make_tls_server(self.agent.phone, self.agent.token, "127.0.0.1", 0,
                                                          self.files[0], self.files[1])
        threading.Thread(target=self.tls_server.serve_forever, daemon=True).start()
        self.addCleanup(self.tls_server.server_close)
        self.addCleanup(self.tls_server.shutdown)
        #  The plain port answers /v1/pin with the same dict.
        self.agent.server.RequestHandlerClass = agent.make_handler(self.agent.phone, self.agent.token,
                                                                   tls=self.tls)

    def test_the_certificate_is_made_once_and_its_key_is_private(self):
        again = agent.ensure_certificate(os.path.dirname(self.files[0]))
        self.assertEqual(again, self.files)
        if os.name == "posix":  # (Windows has no such file modes.)
            self.assertEqual(os.stat(self.files[1]).st_mode & 0o077, 0)
        self.assertRegex(agent.certificate_fingerprint(self.files[0]), r"\A[0-9a-f]{64}\Z")

    def test_pin_proves_the_fingerprint_with_the_token(self):
        nonce = "ab" * 16
        status, body, _ = self.agent.ask("GET", "/v1/pin?nonce=" + nonce, token=None)
        self.assertEqual(status, 200)
        answer = json.loads(body)
        self.assertEqual(answer["port"], self.tls["port"])
        self.assertEqual(answer["fingerprint"], agent.certificate_fingerprint(self.files[0]))
        self.assertEqual(answer["proof"], agent.pin_proof(self.agent.token, nonce, answer["fingerprint"]))
        self.assertNotEqual(answer["proof"], agent.pin_proof("another-token-1234", nonce, answer["fingerprint"]))
        self.assertNotIn(self.agent.token, body.decode())
        self.assertEqual(self.agent.ask("GET", "/v1/pin?nonce=short", token=None)[0], 400)

    def test_the_proof_is_the_one_aiplaysall_checks(self):
        #  The same numbers as PiTls::run_self_check in AIPlaysAll_PiTls.cpp.
        self.assertEqual(agent.pin_proof("0123456789abcdef0123456789abcdef", "ab" * 16, "cd" * 32),
                         "0c0fa6e8b912de452019b5248311ce69aaeaca39c9c65e2ea81ecc18be098e46")

    def test_without_tls_pin_is_not_there(self):
        self.agent.server.RequestHandlerClass = agent.make_handler(self.agent.phone, self.agent.token)
        self.assertEqual(self.agent.ask("GET", "/v1/pin?nonce=" + "cd" * 16, token=None)[0], 404)

    def _tls_ask(self, path, token):
        context = self.ssl.SSLContext(self.ssl.PROTOCOL_TLS_CLIENT)
        context.check_hostname = False
        context.verify_mode = self.ssl.CERT_NONE
        connection = http.client.HTTPSConnection("127.0.0.1", self.tls["port"], timeout=10, context=context)
        headers = {"Authorization": "Bearer " + token} if token else {}
        connection.request("GET", path, headers=headers)
        der = connection.sock.getpeercert(binary_form=True)
        response = connection.getresponse()
        body = response.read()
        connection.close()
        return response.status, body, hashlib.sha256(der).hexdigest()

    def test_the_endpoints_answer_over_tls_with_the_pinned_certificate(self):
        status, body, fingerprint = self._tls_ask("/v1/info", self.agent.token)
        self.assertEqual(status, 200)
        self.assertEqual(fingerprint, self.tls["fingerprint"])
        self.assertIn("tls", json.loads(body)["features"])
        self.assertEqual(self._tls_ask("/v1/info", None)[0], 401)

    def test_a_client_that_does_not_speak_tls_does_not_stop_the_port(self):
        idle = socket.create_connection(("127.0.0.1", self.tls["port"]), timeout=5)
        self.addCleanup(idle.close)
        idle.sendall(b"GET /v1/ping HTTP/1.0\r\n\r\n")
        self.assertEqual(self._tls_ask("/v1/ping", None)[0], 200)


if __name__ == "__main__":
    unittest.main()
