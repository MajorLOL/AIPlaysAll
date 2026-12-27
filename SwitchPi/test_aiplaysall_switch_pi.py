"""Tests of aiplaysall_switch_pi.py: python3 -m unittest, in this folder.

Without a Switch, a Pi, NXBT and Bluetooth: the console is made up.
"""

import json
import signal
import socket
import statistics
import subprocess
import sys
import tempfile
import threading
import time
import types
import unittest
from pathlib import Path
from unittest import mock

import aiplaysall_switch_pi as pi

TOKEN = "abcd-efgh-jkmn-pqrs-tuvw"
A = 0x4
PATIENCE = 5.0
#   Computers that build and test have other things to do too.
LOOSE = 0.100

pi.log = lambda text: None


def state(buttons=0, lx=0, ly=0, rx=0, ry=0):
    return pi.State(buttons, lx, ly, rx, ry)


class Recorder:
    """A console that only remembers what it was shown, and when."""
    name = "recorder"

    def __init__(self, report):
        self.report = report
        self.seen = []
        self.calls = 0
        self._changed = threading.Condition()

    def show(self, new):
        with self._changed:
            self.seen.append((time.monotonic(), new))
            self._changed.notify_all()

    def wait(self, count):
        with self._changed:
            self._changed.wait_for(lambda: len(self.seen) >= count, PATIENCE)
            return [new for _, new in self.seen]

    def durations(self):
        times = [when for when, _ in self.seen]
        return [after - before for before, after in zip(times, times[1:])]

    def start(self):
        self.report("connected", "")

    def call_again(self):
        self.calls += 1

    def is_alive(self):
        return True

    def stop(self):
        pass


class Pc:
    """AIPlaysAll's side of the connection."""

    def __init__(self, port, token=TOKEN, protocol=pi.PROTOCOL, login=True):
        self.sock = socket.create_connection(("127.0.0.1", port), PATIENCE)
        self.lines = pi.Lines(self.sock)
        self.hello = self.next().split()
        if login:
            self.send(f"AUTH {protocol} {pi.proof(token, self.hello[3])}")
            self.answer = self.next()

    def send(self, *lines):
        self.sock.sendall("".join(line + "\n" for line in lines).encode("ascii"))

    def next(self):
        return self.lines.next(PATIENCE)

    def until(self, line):
        """All lines up to this one."""
        seen = []
        while not seen or seen[-1] != line:
            new = self.next()
            if new is None:
                raise AssertionError(f"closed before {line}: {seen}")
            seen.append(new)
        return seen

    def close(self):
        self.sock.close()


class MessageTest(unittest.TestCase):
    def test_state(self):
        #   The same lines as in AIPlaysAll_SwitchPi_Tests.cpp.
        self.assertEqual(
            pi.read_state("STATE 7 120 10044 -32767 0 16384 32767"),
            (False, pi.Item(7, 0.120, state(0x10044, -32767, 0, 16384, 32767))),
        )
        self.assertEqual(pi.button_names(0x10044), "A+ZL+DPAD_UP")
        self.assertEqual(
            pi.read_state("NOW 8 1000 0 0 0 0 0"), (True, pi.Item(8, 1.0, pi.NEUTRAL))
        )

    def test_proof(self):
        #   Also in AIPlaysAll_SwitchPi_Tests.cpp.
        self.assertEqual(
            pi.proof("ABCD efgh-jkmn-pqrs-tuvw ", "00112233445566778899aabbccddeeff"),
            "1ec55a09d23c0e05857bac1c0662a91ffe6a60018738104799e5ea221e56bc5c",
        )

    def test_not_a_state(self):
        for line in (
            "", "STATE", "STATE 1 100 0 0 0 0", "STATE 1 100 0 0 0 0 0 0", "STATE 1  100 0 0 0 0 0",
            "STATE 1 0 0 0 0 0 0", "STATE 1 3600001 0 0 0 0 0", "STATE -1 100 0 0 0 0 0", "STATE 1 100 4000 0 0 0 0",
            "STATE 1 100 xyz 0 0 0 0", "STATE 1 100 0 -32768 0 0 0", "STATE 1 100 0 0 99999 0 0",
            "STATE 1 1_0 0 0 0 0 0", "STATE 1 100 0 0 0 0 0\n", "state 1 100 0 0 0 0 0",
        ):
            with self.subTest(line), self.assertRaises(pi.BadMessage):
                pi.read_state(line)

    def test_local(self):
        for address in ("192.168.1.20", "10.0.0.2", "172.20.1.1", "127.0.0.1", "169.254.3.4"):
            self.assertTrue(pi.is_local(address), address)
        for address in ("8.8.8.8", "172.32.0.1", "100.64.0.1", "nonsense"):
            self.assertFalse(pi.is_local(address), address)


class TokenTest(unittest.TestCase):
    def test_made_once(self):
        with tempfile.TemporaryDirectory() as folder:
            file = Path(folder) / "new" / "token"
            token, new = pi.read_token(file)
            self.assertTrue(new)
            self.assertEqual(pi.read_token(file), (token, False))
            self.assertEqual(file.stat().st_mode & 0o777, 0o600)
            self.assertEqual(len(pi.plain_token(token)), 20)
            self.assertNotEqual(pi.make_token(file), token)

    def test_too_short(self):
        with tempfile.TemporaryDirectory() as folder:
            file = Path(folder) / "token"
            file.write_text("hello\n")
            with self.assertRaises(SystemExit):
                pi.read_token(file)


class PlayerTest(unittest.TestCase):
    def setUp(self):
        self.console = Recorder(None)
        self.done = []
        self.player = pi.Player(self.console.show, self.done.append)
        self.addCleanup(self.player.stop)
        self.console.wait(1)

    def play(self, *items, replace=False):
        for seq, seconds, new in items:
            self.assertTrue(self.player.add(pi.Item(seq, seconds, new), replace))

    @mock.patch.object(pi, "TOO_LATE", 10)
    def test_order_and_durations(self):
        steps = [(c, 0.02 + 0.01 * (c % 3), state(1 << (c % 14), lx=c)) for c in range(1, 41)]
        self.play(*steps)
        self.assertEqual(self.console.wait(42), [pi.NEUTRAL] + [step[2] for step in steps] + [pi.NEUTRAL])
        self.assertEqual(self.done, list(range(1, 41)))
        #   Being a little late does not add up: every start is compared with
        #   the start of the first.
        late = []
        expected = self.console.seen[1][0]
        for (when, _), (_, seconds, _) in zip(self.console.seen[1:], steps):
            late.append(abs(when - expected))
            expected += seconds
        self.assertLess(statistics.median(late), 0.01)
        self.assertLess(max(late), LOOSE)

    def test_jitter_does_not_matter(self):
        """While something is still playing, it does not matter when the next one comes in."""
        self.play((1, 0.3, state(1)))
        time.sleep(0.15)
        self.play((2, 0.3, state(2)))
        time.sleep(0.02)
        self.play((3, 0.3, state(4)))
        self.console.wait(5)
        for duration in self.console.durations()[1:]:
            self.assertAlmostEqual(duration, 0.3, delta=LOOSE)

    def test_replace(self):
        self.play((1, 30, state(1)), (2, 30, state(2)))
        self.console.wait(2)
        self.play((3, 0.02, state(4)), replace=True)
        #   Straight from the one to the other: nothing is let go in between.
        self.assertEqual(self.console.wait(4), [pi.NEUTRAL, state(1), state(4), pi.NEUTRAL])
        self.assertEqual(self.done, [2, 3])

    def test_cancel(self):
        self.play((1, 30, state(1)), (2, 30, state(2)))
        self.console.wait(2)
        self.player.cancel()
        self.assertEqual(self.console.wait(3), [pi.NEUTRAL, state(1), pi.NEUTRAL])
        self.player.reset()
        self.assertEqual(self.done, [2, 2])
        self.play((1, 0.02, state(4)))
        self.console.wait(6)
        self.assertEqual(self.done, [2, 2, 1])

    def test_not_the_next_one(self):
        self.assertFalse(self.player.add(pi.Item(2, 1, state(1))))

    def test_too_many(self):
        self.play((1, 30, state(1)))
        self.console.wait(2)
        for c in range(pi.MAX_QUEUE):
            self.play((c + 2, 1, state()))
        self.assertFalse(self.player.add(pi.Item(pi.MAX_QUEUE + 2, 1, state())))


class ServerTest(unittest.TestCase):
    def setUp(self):
        pause = mock.patch.object(pi, "WRONG_TOKEN_PAUSE", 0.05)
        pause.start()
        self.addCleanup(pause.stop)
        self.server = pi.Server(TOKEN, Recorder, "127.0.0.1", 0, silence=0.5)
        self.console = self.server.console
        self.server.start()
        self.addCleanup(self.server.stop)

    def pc(self, **options):
        pc = Pc(self.server.port, **options)
        self.addCleanup(pc.close)
        return pc

    def wait_until_free(self):
        until = time.monotonic() + PATIENCE
        while self.server._owner and time.monotonic() < until:
            time.sleep(0.01)
        self.assertIsNone(self.server._owner)

    def test_play(self):
        pc = self.pc()
        self.assertEqual(pc.hello[:3], ["HELLO", pi.NAME, str(pi.PROTOCOL)])
        self.assertEqual(pc.answer, "OK")
        self.assertEqual(pc.next(), "CONSOLE connected")
        self.assertEqual(self.console.calls, 1)
        pc.send("STATE 1 50 4 0 0 0 0", "STATE 2 50 0 32767 0 0 0", "PING 5")
        seen = pc.until("DONE 2")
        self.assertEqual(sorted(seen), ["DONE 1", "DONE 2", "PONG 5"])
        self.assertEqual(self.console.wait(4), [pi.NEUTRAL, state(A), state(lx=32767), pi.NEUTRAL])

    def test_wrong_token(self):
        pc = self.pc(token="abcd-efgh-jkmn-pqrs-tuvx")
        self.assertEqual(pc.answer, "NO token")
        self.assertIsNone(pc.next())

    def test_other_version(self):
        self.assertEqual(self.pc(protocol=2).answer, "NO version")

    def test_no_buttons_without_token(self):
        pc = self.pc(login=False)
        pc.send("STATE 1 50 4 0 0 0 0")
        self.assertIsNone(pc.next())
        self.assertEqual(self.console.wait(1), [pi.NEUTRAL])

    def test_somebody_elses_proof(self):
        """What was heard on the network once is worth nothing the next time."""
        old = self.pc(login=False)
        new = self.pc(login=False)
        new.send(f"AUTH {pi.PROTOCOL} {pi.proof(TOKEN, old.hello[3])}")
        self.assertEqual(new.next(), "NO token")

    def test_one_at_a_time(self):
        first = self.pc()
        self.assertEqual(first.answer, "OK")
        self.assertEqual(self.pc().answer, "NO busy")
        first.send("BYE")
        self.wait_until_free()
        self.assertEqual(self.pc().answer, "OK")

    def test_guests_that_fail(self):
        """They do not take the places of others."""
        with mock.patch.object(pi, "Link", side_effect=OSError("gone already")):
            for _ in range(2 * pi.MAX_GUESTS):
                with socket.create_connection(("127.0.0.1", self.server.port), PATIENCE) as sock:
                    self.assertIsNone(pi.Lines(sock).next(PATIENCE))
        self.assertEqual(self.pc().answer, "OK")

    def test_released_when_gone(self):
        def leave(pc):
            pc.close()

        def fall_silent(pc):
            pass

        def talk_nonsense(pc):
            pc.send("STATE 9 9 9")

        def skip_one(pc):
            pc.send("STATE 3 50 0 0 0 0 0")

        for way in (leave, fall_silent, talk_nonsense, skip_one):
            with self.subTest(way.__name__):
                before = len(self.console.seen)
                pc = self.pc()
                self.assertEqual(pc.answer, "OK")
                pc.send("STATE 1 30000 4 0 0 0 0")
                self.assertEqual(self.console.wait(before + 1)[before:], [state(A)])
                way(pc)
                self.assertEqual(self.console.wait(before + 2)[before:], [state(A), pi.NEUTRAL])
                self.wait_until_free()

    def test_ping_keeps_it_alive(self):
        pc = self.pc()
        pc.send("STATE 1 30000 4 0 0 0 0")
        for c in range(8):
            time.sleep(0.1)
            pc.send(f"PING {c}")
            pc.until(f"PONG {c}")
        self.assertEqual(self.console.wait(2), [pi.NEUTRAL, state(A)])
        pc.send("CANCEL")
        pc.until("DONE 1")
        self.assertEqual(self.console.wait(3), [pi.NEUTRAL, state(A), pi.NEUTRAL])

    def test_console_changes(self):
        pc = self.pc()
        pc.until("CONSOLE connected")
        self.console.report("connected", "")    #   Nothing new.
        self.console.report("failed", "OSError:\n no luck")
        self.console.report("looking", "")
        self.assertEqual([pc.next(), pc.next()], ["CONSOLE failed OSError: no luck", "CONSOLE looking"])

    def test_released_at_the_end(self):
        pc = self.pc()
        pc.send("STATE 1 30000 4 0 0 0 0")
        self.console.wait(2)
        self.server.stop()
        self.assertEqual(self.console.wait(3), [pi.NEUTRAL, state(A), pi.NEUTRAL])


#   What NXBT's idle packet looks like, as far as it matters here.
def idle_packet():
    packet = {name: False for _, name in pi.BUTTONS if not name.endswith("_STICK")}
    for stick in ("L_STICK", "R_STICK"):
        packet[stick] = {"PRESSED": False, "X_VALUE": 0, "Y_VALUE": 0}
    return packet


class MadeUpNxbt:
    """As much of NXBT as the program uses."""
    PRO_CONTROLLER = "pro"

    def __init__(self, name="nxbt", swapped=False, hangs=False):
        self.__name__ = name
        self.made = []
        self.removed = []
        self.gone = threading.Event()
        self.known = []

        class InputParser:
            def __init__(self, protocol):
                self.protocol = protocol

            def parse_controller_input(self, packet):
                plus, minus = (1, 2) if swapped else (2, 1)
                self.protocol.set_button_inputs(0, packet["PLUS"] * plus | packet["MINUS"] * minus, 0)
                self.protocol.set_left_stick_inputs([0, 0, 0])
                self.protocol.set_right_stick_inputs([0, 0, 0])

        self.input = types.SimpleNamespace(InputParser=InputParser)
        library = self

        class Processes(list):
            """The controllers, in a process of the library."""
            alive = True

            def keys(self):
                if not self.alive:
                    raise EOFError
                return range(len(self))

            def is_alive(self):
                return self.alive

        library.live = Processes()

        class Nxbt:
            state = library.live
            controllers = library.live

            def create_input_packet(self):
                return idle_packet()

            def get_switch_addresses(self):
                return list(library.known)

            def create_controller(self, kind, reconnect_address=None):
                library.made.append((kind, reconnect_address))
                library.gone.wait(PATIENCE if hangs else 0)
                library.live.append({
                    "state": "reconnecting" if reconnect_address else "connecting", "errors": False,
                })
                return len(library.live) - 1

            def remove_controller(self, index):
                library.removed.append(index)

        self.Nxbt = Nxbt


class ConsoleTest(unittest.TestCase):
    def console(self, library):
        modules = {library.__name__ + ".controller.input": library.input}
        with mock.patch.object(pi.Console, "_load", staticmethod(lambda: library)), \
                mock.patch.dict(sys.modules, modules):
            self.reports = []
            console = pi.Console(lambda state, text: self.reports.append((state, text)))
        self.addCleanup(console.stop)
        return console

    def wait(self, condition):
        until = time.monotonic() + PATIENCE
        while not condition() and time.monotonic() < until:
            time.sleep(0.01)
        self.assertTrue(condition(), self.reports)

    def test_packet(self):
        for swapped in (False, True):
            with self.subTest(swapped=swapped):
                console = self.console(MadeUpNxbt(swapped=swapped))
                self.assertEqual(json.dumps(console.packet(pi.NEUTRAL)), json.dumps(idle_packet()))
                packet = console.packet(state(0x100 | 0x400 | 0x10000, lx=-32767, ry=32767))
                expected = idle_packet()
                expected["PLUS" if swapped else "MINUS"] = True
                expected["DPAD_UP"] = True
                expected["L_STICK"].update(PRESSED=True, X_VALUE=-100.0)
                expected["R_STICK"]["Y_VALUE"] = 100.0
                self.assertEqual(packet, expected)

    def test_connection(self):
        library = MadeUpNxbt()
        with mock.patch.object(pi.Console, "RETRY", 0.05):
            console = self.console(library)
            console.start()
            self.wait(lambda: ("looking", "") in self.reports)
            self.assertEqual(library.made, [("pro", None)])
            library.live[0]["state"] = "connected"
            self.wait(lambda: ("connected", "") in self.reports)
            console.show(state(A))
            self.assertTrue(library.live[0]["direct_input"]["A"])

            #   It stops: a new one, which calls the Switch that it knows now.
            library.known = ["AA:BB"]
            library.live[0]["errors"] = "Traceback:\n  something\nOSError: no luck\n"
            library.live[0]["state"] = "crashed"
            self.wait(lambda: ("calling", "") in self.reports)
            self.assertIn(("failed", "OSError: no luck"), self.reports)
            self.assertEqual(library.removed, [0, 0])   # Its process needs to hear it twice.
            self.assertEqual(library.made[1], ("pro", ["AA:BB"]))

    def test_stopped_without_a_reason(self):
        library = MadeUpNxbt()
        console = self.console(library)
        console.start()
        self.wait(lambda: len(library.live) == 1)
        library.live[0]["state"] = "crashed"
        self.wait(lambda: ("failed", "the controller stopped") in self.reports)

    def test_processes_of_nxbt_die(self):
        library = MadeUpNxbt()
        console = self.console(library)
        console.start()
        self.wait(lambda: ("looking", "") in self.reports)
        self.assertTrue(console.is_alive())
        library.live.alive = False
        self.assertFalse(console.is_alive())

    def test_nxbt_does_not_answer(self):
        library = MadeUpNxbt(hangs=True)
        with mock.patch.object(pi.Console, "STARTING_TIME", 0.2):
            console = self.console(library)
            self.addCleanup(library.gone.set)
            self.assertTrue(console.is_alive())
            console.start()
            self.wait(lambda: library.made)
            self.wait(lambda: not console.is_alive())

    def test_call_again(self):
        """The Switch slept, so NXBT waits for a new one. Somebody comes to play."""
        library = MadeUpNxbt()
        library.known = ["AA:BB"]
        console = self.console(library)
        console.start()
        self.wait(lambda: len(library.live) == 1)
        library.live[0]["state"] = "connecting"
        self.wait(lambda: console._looking_since is not None)
        console.call_again()
        time.sleep(0.3)
        self.assertEqual(len(library.made), 1)      # It has only just begun.
        console._looking_since -= 60
        console.call_again()
        self.wait(lambda: len(library.made) == 2)


class ProgramTest(unittest.TestCase):
    def test_not_without_root(self):
        """A token of somebody else than root is not the one of the service."""
        with tempfile.TemporaryDirectory() as folder, \
                mock.patch.object(pi.os, "geteuid", lambda: 1000), \
                mock.patch.object(pi, "token_file", lambda: Path(folder) / "token"):
            for arguments in ([], ["--show-token"], ["--new-token"]):
                with self.subTest(arguments), self.assertRaises(SystemExit) as caught:
                    pi.main(arguments)
                self.assertIn("sudo", str(caught.exception))
            self.assertEqual(list(Path(folder).iterdir()), [])

    def test_starts_again(self):
        """Without NXBT's processes it ends as an error, so that systemd starts it again."""
        with tempfile.TemporaryDirectory() as folder, mock.patch.object(pi.signal, "signal"), \
                mock.patch.object(pi.PretendConsole, "is_alive", lambda self: False):
            token = Path(folder) / "token"
            token.write_text(TOKEN + "\n")
            arguments = ["--pretend", "--bind", "127.0.0.1", "--port", "0", "--token-file", str(token)]
            self.assertEqual(pi.main(arguments), 1)

    def test_pretend(self):
        """The program itself, from the command line."""
        script = Path(pi.__file__).resolve()
        with tempfile.TemporaryDirectory() as folder:
            token, record = Path(folder) / "token", Path(folder) / "log"
            token.write_text(TOKEN + "\n")
            process = subprocess.Popen(
                [
                    sys.executable, str(script), "--pretend", "--bind", "127.0.0.1", "--port", "0",
                    "--token-file", str(token), "--pretend-log", str(record),
                    "--pretend-states", "looking:0.2,connected",
                ],
                stdout=subprocess.PIPE, text=True,
            )
            try:
                line = ""
                while "Address for AIPlaysAll" not in line:
                    line = process.stdout.readline()
                    self.assertTrue(line, "it stopped")
                pc = Pc(int(line.rsplit(":", 1)[1]))
                self.assertEqual(pc.answer, "OK")
                pc.until("CONSOLE connected")
                pc.send("STATE 1 300 4 0 0 0 0")
                pc.until("DONE 1")
                pc.close()
            finally:
                process.send_signal(signal.SIGTERM)
                process.communicate(timeout=PATIENCE)
            self.assertEqual(process.returncode, 0)
            events = [json.loads(line) for line in record.read_text().splitlines()]
        self.assertEqual([e["state"] for e in events if e["event"] == "console"], ["looking", "connected"])
        shown = [e for e in events if e["event"] == "state"]
        self.assertEqual([e["names"] for e in shown[:3]], ["-", "A", "-"])
        self.assertAlmostEqual(shown[2]["t"] - shown[1]["t"], 0.3, delta=LOOSE)


if __name__ == "__main__":
    unittest.main()
