"""The events of Pokémon GO, so that the daily run also plays while they are on.

Pokémon GO has short events with many Pokémon of one kind on the map: Community Day (three hours on a Saturday or Sunday
afternoon), Spotlight Hour (an hour on a weekday evening), and now and then another event of a few hours with more
spawns. The daily run plays once a day from its start time; with these events it also plays while they are on:
- an event that begins while no run is going starts a run of its own for the time of the event (the apps share it, no
  battles, no teams, the start time of the day is not used up);
- a run that is going when an event is on plays on until the event is over, also past its own time limit.
Raids (Raid Hour, Raid Day) and Max Battles are only told in the log: the bot plays no raids.

Where the events come from: the public calendar of LeekDuck (leekduck.com/events), as the open project ScrapedDuck
(github.com/bigfoott/ScrapedDuck) puts it in a JSON file for other programs. It is read at most every 12 hours and kept
in ~/gamebot_events.json. A plain download of a public file: no Discord, no map scanner, no change of the place of the
phone.

Times in the file: "2026-12-03T18:00:00.000" is a local time (most events are at the same clock time everywhere), with
a "Z" at the end it is UTC.

The C++ port is SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonGoEvents.cpp (the same rules; the daily run of both
is held to tests/fixtures/daily_golden.json.qz).
"""
import calendar
import datetime
import json
import os
import re
import time

SOURCE_URL = "https://raw.githubusercontent.com/bigfoott/ScrapedDuck/data/events.min.json"
SOURCE_NAME = "LeekDuck (through ScrapedDuck)"
CACHE_FILE = os.path.expanduser("~/gamebot_events.json")
REFRESH_EVERY = 12 * 3600          # s between two downloads
RETRY_AFTER = 3600                 # s before another try after a failed download
MAX_CATCH_HOURS = 6                # a longer event with more spawns (a week) is not played through
PLAYS_THROUGH = ("community-day", "pokemon-spotlight-hour")

_TIME = re.compile(r"^(\d{4})-(\d{2})-(\d{2})[T ](\d{2}):(\d{2})(?::(\d{2})(?:\.\d+)?)?(Z|[+-]00:?00)?$")


def is_catching(kind, has_spawns, hours):
    """Community Day, Spotlight Hour, or a short event of its own with more spawns."""
    if hours <= 0 or hours > MAX_CATCH_HOURS:
        return False
    if kind in PLAYS_THROUGH:
        return True
    return bool(has_spawns) and kind == "event"


def _read_time(value, mktime):
    """(timestamp, local (date, h, m, s)) or None."""
    if not isinstance(value, str):
        return None
    m = _TIME.match(value.strip())
    if not m:
        return None
    y, mo, d, h, mi = (int(m.group(i)) for i in range(1, 6))
    s = int(m.group(6) or 0)
    try:
        datetime.datetime(y, mo, d, h, mi, s)
    except ValueError:
        return None
    if m.group(7):
        return float(calendar.timegm((y, mo, d, h, mi, s))), None
    return float(mktime((y, mo, d, h, mi, s, 0, 0, -1))), (datetime.date(y, mo, d), h, mi, s)


def parse(data, localtime=time.localtime, mktime=time.mktime):
    """The windows of the events of the file of ScrapedDuck: dicts with id, name, type, start, end (timestamps) and
    catching. Community Day over two days ('14:00 Saturday to 17:00 Sunday') is one window per day. Raises ValueError
    when the file is no list."""
    items = json.loads(data)
    if not isinstance(items, list):
        raise ValueError("no list of events")
    out = []
    for e in items:
        if not isinstance(e, dict):
            continue
        eid, name, kind = e.get("eventID"), (e.get("name") or "").strip(), e.get("eventType") or ""
        start, end = _read_time(e.get("start"), mktime), _read_time(e.get("end"), mktime)
        if not eid or not name or start is None or end is None or end[0] <= start[0]:
            continue
        extra = e.get("extraData") if isinstance(e.get("extraData"), dict) else {}
        generic = extra.get("generic") if isinstance(extra.get("generic"), dict) else {}
        spawns = generic.get("hasSpawns") is True
        s, t = start[0], end[0]

        def local(ts):
            tt = localtime(ts)
            return datetime.date(tt.tm_year, tt.tm_mon, tt.tm_mday), (tt.tm_hour, tt.tm_min, tt.tm_sec)
        (d0, t0), (d1, t1) = local(s), local(t)
        if kind in PLAYS_THROUGH and (t - s) / 3600 > MAX_CATCH_HOURS and t1 > t0 and (d1 - d0).days <= 7:
            day = d0
            while day <= d1:
                ws = float(mktime((day.year, day.month, day.day) + t0 + (0, 0, -1)))
                we = float(mktime((day.year, day.month, day.day) + t1 + (0, 0, -1)))
                out.append({"id": f"{eid}@{day.isoformat()}", "name": name, "type": kind, "start": ws, "end": we,
                            "catching": is_catching(kind, spawns, (we - ws) / 3600)})
                day += datetime.timedelta(days=1)
            continue
        out.append({"id": eid, "name": name, "type": kind, "start": s, "end": t, "catching": is_catching(kind, spawns, (t - s) / 3600)})
    out.sort(key=lambda w: w["start"])
    return out


def catching_now(windows, now):
    """The catching window that is on at `now` (the one that ends last), or None."""
    best = None
    for w in windows:
        if w["catching"] and w["start"] <= now < w["end"] and (best is None or w["end"] > best["end"]):
            best = w
    return best


def next_catching(windows, now):
    """The next catching window that starts after `now`, or None."""
    best = None
    for w in windows:
        if w["catching"] and w["start"] > now and (best is None or w["start"] < best["start"]):
            best = w
    return best


def when(moment, now, localtime=time.localtime):
    m, n = localtime(moment), localtime(now)
    same = (m.tm_year, m.tm_mon, m.tm_mday) == (n.tm_year, n.tm_mon, n.tm_mday)
    return time.strftime("%H:%M" if same else "%Y-%m-%d %H:%M", m)


def today_notes(windows, now, localtime=time.localtime, mktime=time.mktime):
    """The lines for the log of the local day of `now`."""
    n = localtime(now)
    day_start = float(mktime((n.tm_year, n.tm_mon, n.tm_mday, 0, 0, 0, 0, 0, -1)))
    nxt = datetime.date(n.tm_year, n.tm_mon, n.tm_mday) + datetime.timedelta(days=1)
    day_end = float(mktime((nxt.year, nxt.month, nxt.day, 0, 0, 0, 0, 0, -1)))

    def hhmm(ts):
        return time.strftime("%H:%M", localtime(ts))
    out = []
    for w in windows:
        if w["end"] <= day_start or w["start"] >= day_end:
            continue
        hours = f"{hhmm(w['start'])}-{hhmm(w['end'])}"
        if w["catching"]:
            out.append(f"{w['name']} {hours} (the daily run plays while it is on)")
        elif w["type"] in ("raid-hour", "raid-day"):
            out.append(f"{w['name']} {hours} (the bot plays no raids)")
        elif w["type"] in ("max-battles", "max-mondays"):
            out.append(f"{w['name']} {hours} (the bot plays no Max Battles)")
        elif w["type"] == "event" and w["start"] >= day_start:
            out.append(f"{w['name']} from {hhmm(w['start'])} until {when(w['end'], now, localtime)}")
    return out


def download(url, timeout=20):
    import urllib.request
    req = urllib.request.Request(url, headers={"User-Agent": "AIPlaysAll-gamebot"})
    with urllib.request.urlopen(req, timeout=timeout) as r:     # noqa: S310  (a fixed https address)
        return r.read()


class Calendar:
    """The calendar of a running bot: downloaded when it is older than 12 hours, kept in a file, read back when the
    download fails."""

    def __init__(self, fetch=download, path=CACHE_FILE, log=None, localtime=time.localtime, mktime=time.mktime):
        self.fetch, self.path, self.log = fetch, path, log
        self.localtime, self.mktime = localtime, mktime
        self.windows_ = []
        self.fetched = 0.0
        self.tried = 0.0
        self.loaded = False

    def _use(self, data, fetched):
        self.windows_ = parse(data, self.localtime, self.mktime)
        self.fetched = fetched

    def _load(self):
        self.loaded = True
        if not self.path:
            return
        try:
            with open(self.path) as f:
                o = json.load(f)
            self._use(json.dumps(o.get("events", [])), float(o.get("fetched", 0)))
        except (OSError, ValueError, TypeError, AttributeError):
            self.windows_, self.fetched = [], 0.0

    def windows(self, now):
        if not self.loaded:
            self._load()
        if now - self.fetched < REFRESH_EVERY or now - self.tried < RETRY_AFTER or not self.fetch:
            return self.windows_
        self.tried = now
        try:
            data = self.fetch(SOURCE_URL)
            if isinstance(data, bytes):
                data = data.decode("utf-8")
            self._use(data, now)
            if self.path:
                tmp = self.path + ".tmp"
                with open(tmp, "w") as f:
                    json.dump({"source": SOURCE_URL, "fetched": now, "events": json.loads(data)}, f)
                os.replace(tmp, self.path)
            if self.log:
                playing = sum(1 for w in self.windows_ if w["catching"] and w["end"] > now)
                self.log(f"events: the calendar of {SOURCE_NAME} is read: {len(self.windows_)} events, {playing} to play through")
        except Exception as e:  # noqa: BLE001
            if self.log:
                used = (f"the one of {time.strftime('%Y-%m-%d %H:%M', self.localtime(self.fetched))} is used" if self.fetched > 0
                        else "no events are known")
                self.log(f"events: the calendar of {SOURCE_NAME} cannot be read ({e}) - {used}")
        return self.windows_
