#!/usr/bin/env python3
"""AIPlaysAll: a Raspberry Pi as the controller of a Nintendo Switch (experimental).

This program runs on the Pi. To the Switch the Pi is a Pro Controller over
Bluetooth, which is the work of NXBT or its successor NUXBT. AIPlaysAll, on
the PC, sends over the network what to press and for how long.

The protocol, the installation and what was tested: README.md next to this.

Part of AIPlaysAll (https://github.com/MajorLOL/AIPlaysAll), which is based
on Pokemon Automation (https://github.com/PokemonAutomation/).
"""

import argparse
import collections
import hashlib
import hmac
import ipaddress
import json
import os
import queue
import re
import secrets
import signal
import socket
import sys
import threading
import time
from pathlib import Path

VERSION = "1.0"

#   Raise this when an older AIPlaysAll or an older Pi would misunderstand.
PROTOCOL = 1
NAME = "aiplaysall-switch-pi"
PORT = 51220

#   A PC that says nothing for this long is gone: let go of everything.
#   (AIPlaysAll sends a PING every second.)
SILENCE = 5.0
#   How long somebody has to log in, and how many may try at once.
LOGIN_TIME = 5.0
MAX_GUESTS = 8
#   Guessing a token takes this long each time.
WRONG_TOKEN_PAUSE = 1.0
#   No message comes close to this.
MAX_LINE = 200
#   AIPlaysAll keeps at most 64 on their way.
MAX_QUEUE = 256
#   More than this late (the Pi was busy), the next one starts now, instead of
#   being cut short to catch up.
TOO_LATE = 0.010
#   No state is longer than this, in milliseconds: AIPlaysAll sends a longer one
#   in parts.
MAX_TIME = 3600 * 1000

#   Only from these addresses: the network at home, and the Pi itself.
LOCAL_NETWORKS = [ipaddress.ip_network(network) for network in (
    "10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16", "169.254.0.0/16", "127.0.0.0/8",
)]


def log(text):
    print(time.strftime("%H:%M:%S ") + text, flush=True)


# ---- What a controller can do

#   The bits of <buttons>, and what NXBT calls them.
BUTTONS = (
    (0x00001, "Y"),
    (0x00002, "B"),
    (0x00004, "A"),
    (0x00008, "X"),
    (0x00010, "L"),
    (0x00020, "R"),
    (0x00040, "ZL"),
    (0x00080, "ZR"),
    (0x00100, "MINUS"),
    (0x00200, "PLUS"),
    (0x00400, "L_STICK"),
    (0x00800, "R_STICK"),
    (0x01000, "HOME"),
    (0x02000, "CAPTURE"),
    (0x10000, "DPAD_UP"),
    (0x20000, "DPAD_RIGHT"),
    (0x40000, "DPAD_DOWN"),
    (0x80000, "DPAD_LEFT"),
)
ALL_BUTTONS = sum(bit for bit, _ in BUTTONS)
STICK_MAX = 32767

#   The whole controller at one moment. Up and right are positive.
State = collections.namedtuple("State", "buttons lx ly rx ry")
NEUTRAL = State(0, 0, 0, 0, 0)


def button_names(buttons):
    return "+".join(name for bit, name in BUTTONS if buttons & bit) or "-"


# ---- The player: every state for exactly as long as asked

Item = collections.namedtuple("Item", "seq seconds state")


class Player:
    """Plays the states one after the other, on the clock of the Pi.

    Each one starts when the one before it was to end, so that neither the
    network nor a slow moment of the Pi adds up. With nothing left to play
    the controller lets go of everything.

    show(state):    puts it on the controller.
    finished(seq):  this one and all before it are over.
    Both are called from the player's own thread.
    """

    def __init__(self, show, finished, clock=time.monotonic):
        self._show = show
        self._finished = finished
        self._clock = clock
        self._changed = threading.Condition()
        self._queue = collections.deque()
        self._accepted = 0      # The last seq that came in.
        self._cut = 0           # Counts the times that what plays has to stop now,
        self._cut_seen = 0      # and how many of those are done.
        self._stopping = False
        self._thread = threading.Thread(target=self._run, name="player", daemon=True)
        self._thread.start()

    def add(self, item, replace=False):
        """False: too many are waiting, or this is not the next one."""
        with self._changed:
            if item.seq != self._accepted + 1:
                return False
            if replace:
                self._queue.clear()
                self._cut += 1
            elif len(self._queue) >= MAX_QUEUE:
                return False
            self._accepted = item.seq
            self._queue.append(item)
            self._changed.notify_all()
            return True

    def cancel(self):
        """Lets go of everything, now, and forgets what was still to come."""
        with self._changed:
            self._queue.clear()
            self._cut += 1
            self._changed.notify_all()

    def reset(self):
        """The same, and waits for it. The next one to come in is number 1."""
        with self._changed:
            self._queue.clear()
            self._cut += 1
            target = self._cut
            self._changed.notify_all()
            self._changed.wait_for(lambda: self._cut_seen >= target or self._stopping, 5)
            self._accepted = 0

    def stop(self):
        with self._changed:
            self._stopping = True
            self._changed.notify_all()
        self._thread.join(5)

    def _run(self):
        playing = None      # The item on the controller now,
        end = 0.0           # and when it is over.
        self._show(NEUTRAL)
        while True:
            with self._changed:
                while not self._stopping and self._cut == self._cut_seen:
                    if playing is None:
                        if self._queue:
                            break
                        self._changed.wait()
                    else:
                        left = end - self._clock()
                        if left <= 0:
                            break
                        self._changed.wait(left)
                if self._stopping:
                    break
                cut = self._cut
                was_cut = cut != self._cut_seen
                item = self._queue.popleft() if self._queue else None
                if was_cut:
                    done = item.seq - 1 if item else self._accepted
                else:
                    done = playing.seq if playing else None

            now = self._clock()
            if was_cut or playing is None or now - end > TOO_LATE:
                start = now
            else:
                start = end
            self._show(item.state if item else NEUTRAL)
            playing = item
            if item:
                end = start + item.seconds
            if done is not None:
                self._finished(done)

            if was_cut:
                with self._changed:
                    self._cut_seen = cut
                    self._changed.notify_all()
        self._show(NEUTRAL)


# ---- The console, for real: NXBT or NUXBT

class Console:
    """The Pro Controller of NXBT/NUXBT, and how its connection goes.

    report(state, text): "looking"      waits for a Switch (Change Grip/Order)
                         "calling"      calls the Switch that it knows
                         "connected"
                         "failed"       with what NXBT said; it tries again
    """
    RETRY = 5.0
    #   Longer than this it does not take to make a controller.
    STARTING_TIME = 60.0
    #   The library's own words for these states.
    STATES = {
        "initializing": "starting",
        "connecting": "looking",
        "reconnecting": "calling",
        "connected": "connected",
    }

    def __init__(self, report):
        self._report = report
        self._library = self._load()
        self.name = self._library.__name__

        #   Without this the Bluetooth service keeps the ports of a controller
        #   for itself. NXBT does it by itself, NUXBT leaves it to us.
        self._plugins_off = hasattr(self._library, "Nuxbt")
        if self._plugins_off:
            if not self._library.is_nuxbt_plugin_enabled():
                log("Restarting the Bluetooth service without its plugins...")
                self._library.toggle_clean_bluez(True)
            self._nx = self._library.Nuxbt()
        else:
            self._nx = self._library.Nxbt()

        self._keys = self._button_keys()
        self._index = None
        self._live = None       # The shared state of the controller.
        self._starting_since = None
        self._looking_since = None
        self._call_again = threading.Event()
        self._stopping = threading.Event()
        self._thread = None

    @staticmethod
    def _load():
        try:
            import nuxbt
            return nuxbt
        except ImportError as error:
            why = error
        try:
            import nxbt
            return nxbt
        except ImportError:
            raise SystemExit(f"Neither NUXBT nor NXBT is installed (README.md): {why}")

    def _button_keys(self):
        """What to call each button, so that the Switch gets the right one.

        In NUXBT 3.3.8 and in the newest source of NXBT (not in NXBT 0.1.4)
        PLUS and MINUS are the wrong way around for direct input. So: ask the
        library which bit of the report its PLUS becomes.
        """
        keys = {bit: name for bit, name in BUTTONS}

        class Report:
            def set_button_inputs(self, right, shared, left):
                self.shared = shared

            def set_left_stick_inputs(self, _):
                pass

            set_right_stick_inputs = set_left_stick_inputs

        report = Report()
        packet = self._nx.create_input_packet()
        packet["PLUS"] = True
        module = sys.modules[self._library.__name__ + ".controller.input"]
        module.InputParser(report).parse_controller_input(packet)
        if report.shared == 0x01:
            log(f"{self.name} has PLUS and MINUS the wrong way around: corrected here.")
            keys[0x100], keys[0x200] = keys[0x200], keys[0x100]
        return keys

    def packet(self, state):
        """A state in the words of NXBT. Its sticks go from -100 to 100."""
        packet = self._nx.create_input_packet()
        for bit, key in self._keys.items():
            if state.buttons & bit:
                if key.endswith("_STICK"):
                    packet[key]["PRESSED"] = True
                else:
                    packet[key] = True
        for stick, x, y in (("L_STICK", state.lx, state.ly), ("R_STICK", state.rx, state.ry)):
            #   (Zero stays the whole number 0: NXBT knows its idle packet by
            #   comparing the text.)
            if x:
                packet[stick]["X_VALUE"] = x * 100 / STICK_MAX
            if y:
                packet[stick]["Y_VALUE"] = y * 100 / STICK_MAX
        return packet

    def show(self, state):
        live = self._live
        if live is None:
            return
        try:
            #   NXBT reads this 132 times a second, and holds it until it changes.
            live["direct_input"] = self.packet(state)
        except Exception as error:      # The controller is being made anew.
            log(f"The controller did not take the buttons: {error!r}")

    def start(self):
        self._thread = threading.Thread(target=self._run, name="console", daemon=True)
        self._thread.start()

    def call_again(self):
        """Somebody wants to play: call the Switch that slept, instead of only waiting."""
        since = self._looking_since
        if since is not None and time.monotonic() - since > 10:
            self._call_again.set()

    def is_alive(self):
        """False: only a new start of this whole program helps.

        NXBT works in processes of its own. If one of those is gone, a call to it
        waits forever, and so would we.
        """
        since = self._starting_since
        if since is not None and time.monotonic() - since > self.STARTING_TIME:
            return False
        try:
            self._nx.state.keys()
        except (OSError, EOFError):
            return False
        return self._nx.controllers.is_alive()

    def _run(self):
        while not self._stopping.is_set():
            why = ""
            try:
                self._report("starting", "")
                self._starting_since = time.monotonic()
                addresses = self._nx.get_switch_addresses()
                self._index = self._nx.create_controller(
                    self._library.PRO_CONTROLLER, reconnect_address=addresses or None
                )
                self._starting_since = None
                self._live = self._nx.state[self._index]
                why = self._watch()
            except Exception as error:
                why = f"{type(error).__name__}: {error}"
            self._live = None
            self._starting_since = None
            self._looking_since = None
            if self._index is not None:
                try:
                    self._remove(self._index)
                except Exception as error:
                    log(f"Could not remove the controller: {error!r}")
                self._index = None
            if why:
                self._report("failed", why)
                self._stopping.wait(self.RETRY)
            else:
                self._stopping.wait(1)

    def _remove(self, index):
        self._nx.remove_controller(index)
        #   Asked once, the process of a controller that waited for a Switch stays:
        #   a thread of it goes on watching, and lets the Bluetooth service forget
        #   a Switch that comes and goes. Asked a second time it does end, but not
        #   when that comes at once: two signals together count as one.
        time.sleep(0.5)
        self._nx.state[index] = {}
        self._nx.remove_controller(index)

    def _watch(self):
        """Until the controller is gone. Returns why, or nothing if we ended it."""
        while not self._stopping.wait(0.1):
            state = self._live["state"]
            if state == "crashed":
                #   (It says so first, and why a moment later.)
                self._stopping.wait(0.1)
                errors = str(self._live["errors"] or "").strip()
                return errors.splitlines()[-1] if errors else "the controller stopped"
            state = self.STATES.get(state, state)
            if state != "looking":
                self._looking_since = None
            elif self._looking_since is None:
                self._looking_since = time.monotonic()
            self._report(state, "")
            if self._call_again.is_set():
                self._call_again.clear()
                if state == "looking" and self._nx.get_switch_addresses():
                    log("Calling the Switch again.")
                    return ""
        return ""

    def stop(self):
        self._stopping.set()
        if self._thread:
            self._thread.join(5)
        if self._plugins_off:
            #   (Also when an earlier start of this program turned them off.)
            try:
                self._library.toggle_clean_bluez(False)
            except Exception as error:
                log(f"Could not give the Bluetooth service its plugins back: {error!r}")


# ---- The console, made up: for the tests, without NXBT and Bluetooth

class PretendConsole:
    """Writes down what it gets and when, one line of JSON for each.

    states: how the made-up connection goes, "looking:0.5,connected:3,calling:2,
    connected". Without a time it stays like that.
    """
    name = "pretend"

    def __init__(self, report, states="looking:0.2,connected", file=None):
        self._report = report
        self._steps = []
        for step in states.split(","):
            state, _, seconds = step.partition(":")
            self._steps.append((state.strip(), float(seconds) if seconds else None))
        self._file = open(file, "a", encoding="utf-8") if file else None
        self._lock = threading.Lock()
        self._stopping = threading.Event()
        self._thread = threading.Thread(target=self._run, name="console", daemon=True)

    def write(self, event, **values):
        #   The clock that the player uses: the same for all programs of this computer.
        line = json.dumps({"t": time.monotonic(), "event": event, **values})
        with self._lock:
            if self._file:
                self._file.write(line + "\n")
                self._file.flush()

    def show(self, state):
        self.write("state", names=button_names(state.buttons), **state._asdict())

    def start(self):
        self._thread.start()

    def call_again(self):
        self.write("call_again")

    def is_alive(self):
        return True

    def _run(self):
        for state, seconds in self._steps:
            self.write("console", state=state)
            self._report(state, "made up" if state == "failed" else "")
            if seconds is None or self._stopping.wait(seconds):
                break

    def stop(self):
        self._stopping.set()


# ---- The token

#   Without 0, o, 1, l and i: it is typed over from a screen.
TOKEN_LETTERS = "abcdefghjkmnpqrstuvwxyz23456789"


def plain_token(text):
    """The token without how it is written: capitals, dashes and spaces."""
    return re.sub(r"[\s-]", "", text).lower()


def token_file():
    #   Root is the service, and who asks for its token with sudo. Anybody else
    #   can only pretend.
    root = os.geteuid() == 0
    return (Path("/var/lib") if root else Path.home() / ".config") / NAME / "token"


def make_token(file):
    groups = ("".join(secrets.choice(TOKEN_LETTERS) for _ in range(4)) for _ in range(5))
    token = "-".join(groups)
    file.parent.mkdir(parents=True, exist_ok=True)
    #   Nobody else on the Pi may read it, not even for a moment.
    new = file.with_name(file.name + ".new")
    new.unlink(missing_ok=True)
    with open(os.open(new, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "w", encoding="ascii") as out:
        out.write(token + "\n")
    new.replace(file)
    return token


def read_token(file):
    """The token, and whether it is a new one."""
    try:
        token = file.read_text(encoding="ascii").strip()
    except FileNotFoundError:
        return make_token(file), True
    if len(plain_token(token)) < 16:
        raise SystemExit(f"The token in {file} is too short. Make a new one with --new-token.")
    return token, False


def proof(token, nonce):
    """What AIPlaysAll sends instead of the token, which never goes over the network."""
    return hmac.new(
        plain_token(token).encode("utf-8"), f"{NAME} {nonce}".encode("ascii"), hashlib.sha256
    ).hexdigest()


# ---- The network

NUMBER = r"(-?[0-9]{1,5})"
STATE_LINE = re.compile(rf"(STATE|NOW) ([0-9]{{1,18}}) ([0-9]{{1,10}}) ([0-9a-f]{{1,8}}) {NUMBER} {NUMBER} {NUMBER} {NUMBER}")
PING_LINE = re.compile(r"PING ([0-9]{1,18})")
AUTH_LINE = re.compile(r"AUTH ([0-9]{1,5}) ([0-9a-f]{64})")


class BadMessage(Exception):
    pass


def read_state(line):
    """(whether it replaces the rest, Item) of a STATE or NOW line."""
    match = STATE_LINE.fullmatch(line)
    if not match:
        raise BadMessage("not a message that I know")
    buttons = int(match[4], 16)
    if buttons & ~ALL_BUTTONS:
        raise BadMessage("a button that a Pro Controller does not have")
    sticks = [int(match[c]) for c in range(5, 9)]
    if any(abs(value) > STICK_MAX for value in sticks):
        raise BadMessage("a stick beyond its edge")
    if not 0 < int(match[3]) <= MAX_TIME:
        raise BadMessage("a state of no time, or of more than an hour")
    return match[1] == "NOW", Item(int(match[2]), int(match[3]) / 1000, State(buttons, *sticks))


class Lines:
    """The lines that come in on a connection."""

    def __init__(self, sock):
        self._sock = sock
        self._data = b""

    def next(self, seconds):
        """The next line, or None if the other side left. TimeoutError: silence."""
        until = time.monotonic() + seconds
        while b"\n" not in self._data:
            if len(self._data) > MAX_LINE:
                raise BadMessage("too long a line")
            self._sock.settimeout(max(until - time.monotonic(), 0.001))
            data = self._sock.recv(4096)
            if not data:
                return None
            self._data += data
        line, _, self._data = self._data.partition(b"\n")
        if len(line) > MAX_LINE:
            raise BadMessage("too long a line")
        return line.decode("ascii", "replace").rstrip("\r")


class Link:
    """What goes out on a connection, from a thread of its own.

    So the player never waits for the network.
    """

    def __init__(self, sock):
        self._sock = sock
        self._out = queue.Queue(1000)
        self._thread = threading.Thread(target=self._run, name="sender", daemon=True)
        self._thread.start()

    def send(self, line):
        try:
            self._out.put_nowait(line)
        except queue.Full:
            #   The PC reads nothing any more: the reading side ends it.
            self._shut()

    def close(self):
        """Sends what is left, for as long as that takes a moment."""
        try:
            self._out.put_nowait(None)
        except queue.Full:
            self._shut()
        self._thread.join(1)
        self._shut()
        self._sock.close()

    def _shut(self):
        try:
            self._sock.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass

    def _run(self):
        while (line := self._out.get()) is not None:
            try:
                self._sock.sendall(line.encode("ascii", "replace") + b"\n")
            except OSError:
                self._shut()
                return


class Server:
    """Listens for AIPlaysAll, and lets one at a time play."""

    def __init__(self, token, make_console, bind="0.0.0.0", port=PORT, silence=SILENCE):
        self._token = token
        self._silence = silence
        self._lock = threading.Lock()
        self._guests = 0
        self._owner = None          # The Link of who plays now.
        self._state = ("starting", "")
        self._stopping = threading.Event()

        #   First the console: NXBT starts its own processes, which must not
        #   take our sockets and threads with them.
        self.console = make_console(self._console_changed)
        self._player = Player(self.console.show, self._finished)

        self._listener = socket.create_server((bind, port), backlog=8)
        self.port = self._listener.getsockname()[1]
        self._thread = threading.Thread(target=self._listen, name="listener", daemon=True)

    def start(self):
        self.console.start()
        self._thread.start()

    def stop(self):
        self._stopping.set()
        try:
            self._listener.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        self._listener.close()
        self._player.stop()
        #   NXBT sends it to the console within 8 milliseconds.
        time.sleep(0.1)
        self.console.stop()

    def _console_changed(self, state, text):
        with self._lock:
            if (state, text) == self._state:
                return
            self._state = (state, text)
            owner = self._owner
            if owner:
                owner.send(self._console_line())
        log("Switch: " + {
            "starting": "starting the controller",
            "looking": "looking for a Switch. On the Switch, open Controllers > Change Grip/Order",
            "calling": "calling the Switch that it knows",
            "connected": "connected",
            "failed": "that did not work, once more in a moment",
        }.get(state, state) + (f" ({text})" if text else ""))

    def _console_line(self):
        state, text = self._state
        return f"CONSOLE {state} {' '.join(text.split())[:150]}".rstrip()

    def _finished(self, seq):
        with self._lock:
            if self._owner:
                self._owner.send(f"DONE {seq}")

    def _listen(self):
        while not self._stopping.is_set():
            try:
                sock, (address, _) = self._listener.accept()
            except OSError:
                if self._stopping.is_set():
                    return
                time.sleep(0.2)
                continue
            with self._lock:
                welcome = self._guests < MAX_GUESTS and is_local(address)
                if welcome:
                    self._guests += 1
            if not welcome:
                log(f"Refused {address}.")
                sock.close()
                continue
            threading.Thread(
                target=self._serve, args=(sock, address), name="guest", daemon=True
            ).start()

    def _serve(self, sock, address):
        link = None
        try:
            try:
                sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                lines = Lines(sock)
                link = Link(sock)
                logged_in = self._login(link, lines, address)
            finally:
                with self._lock:
                    self._guests -= 1
            if logged_in:
                self._play(link, lines, address)
        except (OSError, BadMessage) as error:
            log(f"{address}: {error}")
        finally:
            if link:
                link.close()
            else:
                sock.close()

    def _login(self, link, lines, address):
        nonce = secrets.token_hex(16)
        link.send(f"HELLO {NAME} {PROTOCOL} {nonce} {VERSION}")
        line = lines.next(LOGIN_TIME)
        if line is None:
            return False
        match = AUTH_LINE.fullmatch(line)
        if not match:
            raise BadMessage("somebody else than AIPlaysAll")
        if int(match[1]) != PROTOCOL:
            log(f"{address}: speaks version {match[1]} of the protocol, this program version {PROTOCOL}.")
            link.send("NO version")
            return False
        if not hmac.compare_digest(match[2], proof(self._token, nonce)):
            log(f"{address}: a wrong token.")
            time.sleep(WRONG_TOKEN_PAUSE)
            link.send("NO token")
            return False
        with self._lock:
            if self._owner:
                link.send("NO busy")
            else:
                self._owner = link
                link.send("OK")
                link.send(self._console_line())
                return True
        log(f"{address}: not now, another AIPlaysAll plays.")
        return False

    def _play(self, link, lines, address):
        log(f"{address}: AIPlaysAll is here.")
        self.console.call_again()
        why = "left"
        try:
            while (line := lines.next(self._silence)) is not None:
                if line == "CANCEL":
                    self._player.cancel()
                elif line == "BYE":
                    break
                elif match := PING_LINE.fullmatch(line):
                    link.send(f"PONG {match[1]}")
                else:
                    now, item = read_state(line)
                    if not self._player.add(item, replace=now):
                        raise BadMessage("too many at once, or one was missing")
        except TimeoutError:
            why = f"said nothing for {self._silence:g} seconds"
        except OSError as error:
            why = str(error)
        except BadMessage as error:
            why = f"{error}: {line[:80]!r}" if line else str(error)
            link.send(f"ERR {error}")
        finally:
            #   Whatever happened: nothing stays pressed, and only then
            #   somebody else may play.
            self._player.reset()
            with self._lock:
                self._owner = None
            log(f"{address}: AIPlaysAll {why}. All buttons are released.")


def is_local(address):
    try:
        address = ipaddress.ip_address(address)
    except ValueError:
        return False
    return any(address in network for network in LOCAL_NETWORKS)


def own_address():
    """The address of this Pi on the network at home. Sends nothing."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        try:
            sock.connect(("192.168.255.254", 9))
            return sock.getsockname()[0]
        except OSError:
            return "<the address of this Pi>"


# ---- The command line

def main(arguments=None):
    parser = argparse.ArgumentParser(
        prog=NAME, description="A Raspberry Pi as the controller of a Nintendo Switch (experimental)."
    )
    parser.add_argument("--port", type=int, default=PORT, help=f"the port to listen on (default: {PORT})")
    parser.add_argument("--bind", default="0.0.0.0", help="listen on this address only (default: all of this Pi)")
    parser.add_argument("--token-file", type=Path, default=None, help="where the token is kept")
    parser.add_argument("--show-token", action="store_true", help="show the address and the token, and stop")
    parser.add_argument("--new-token", action="store_true", help="make a new token, show it, and stop")
    parser.add_argument("--pretend", action="store_true", help="without a Switch, NXBT and Bluetooth: for the tests")
    parser.add_argument("--pretend-log", default=None, metavar="FILE", help="write down what the made-up Switch gets")
    parser.add_argument(
        "--pretend-states", default="looking:0.2,connected", metavar="STATES",
        help="how the made-up connection goes, like looking:0.5,connected:3,calling:2,connected",
    )
    parser.add_argument("--version", action="version", version=f"{VERSION} (protocol {PROTOCOL})")
    options = parser.parse_args(arguments)

    root = os.geteuid() == 0
    if not root and not options.pretend and not options.token_file:
        #   (Without this, --show-token would make and show a token that the
        #   service does not have.)
        raise SystemExit("Start this with sudo: the Bluetooth ports of a controller and the token are for root only.")
    file = options.token_file or token_file()
    if options.new_token:
        make_token(file)
    token, new = read_token(file)
    if options.show_token or options.new_token:
        print(f"Address: {own_address()}:{options.port}")
        print(f"Token:   {token}")
        if options.new_token:
            print("Restart the service, so that it uses the new token.")
        return 0

    if options.pretend:
        def console(report):
            return PretendConsole(report, options.pretend_states, options.pretend_log)
    elif root:
        console = Console
    else:
        raise SystemExit("NXBT needs root for its Bluetooth ports: start this with sudo.")

    server = Server(token, console, options.bind, options.port)
    log(f"{NAME} {VERSION} (experimental), with {server.console.name}.")
    log(f"Address for AIPlaysAll: {own_address()}:{server.port}")
    if new and sys.stdout.isatty():
        log(f"Token for AIPlaysAll: {token}")
    else:
        #   (Not in the log of a service.)
        log(f"The token for AIPlaysAll is {'new' if new else 'the one from before'}: --show-token shows it.")

    #   Only now, so that the processes of NXBT do not get this too.
    stop = threading.Event()
    for number in (signal.SIGINT, signal.SIGTERM):
        signal.signal(number, lambda *_: stop.set())
    server.start()
    alive = True
    while alive and not stop.wait(2):
        alive = server.console.is_alive()
    if not alive:
        #   As an error, so that systemd starts this again.
        log(f"{server.console.name} does not answer any more: this program has to start again.")
    log("Stopping: all buttons are released.")
    server.stop()
    return 0 if alive else 1


if __name__ == "__main__":
    sys.exit(main())
