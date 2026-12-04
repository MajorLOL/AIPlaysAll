"""go_events.py: the calendar of the events of Pokémon GO (ScrapedDuck's file of LeekDuck's events) read into windows, the ones the
daily run plays through (Community Day, Spotlight Hour), the lines for the log, and the cache file. The same cases as
run_event_checks() of the C++ port (AIPlaysAll_PokemonGoEvents.cpp); the daily run itself is held to daily_golden.json.qz."""
import calendar
import json
import os
import sys
import tempfile
import time
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import go_events as E  # noqa: E402

OFFSET = 3600                                                  # one hour east of UTC, no summer time


def localtime(ts):
    return time.gmtime(ts + OFFSET)


def mktime(tt):
    return float(calendar.timegm(tuple(tt)[:6]) - OFFSET)


def at(text):
    return mktime(time.strptime(text, "%Y-%m-%d %H:%M"))


CALENDAR = json.dumps([
    {"eventID": "raidhour20261202", "name": "Regidrago Raid Hour", "eventType": "raid-hour", "start": None, "end": None},
    {"eventID": "spot-wimpod", "name": "Wimpod Spotlight Hour", "eventType": "pokemon-spotlight-hour", "start": "2026-12-03T18:00:00.000",
     "end": "2026-12-03T19:00:00.000", "extraData": {"generic": {"hasSpawns": True}}},
    {"eventID": "raid-hour-1209", "name": "Unannounced Raid Hour", "eventType": "raid-hour", "start": "2026-12-09T18:00:00.000", "end": "2026-12-09T19:00:00.000"},
    {"eventID": "tropical", "name": "Tropical Paradise", "eventType": "event", "start": "2026-12-01T10:00:00.000", "end": "2026-12-07T20:00:00.000",
     "extraData": {"generic": {"hasSpawns": True}}},
    {"eventID": "gbl", "name": "Great League", "eventType": "go-battle-league", "start": "2026-12-01T21:00:00.000Z", "end": "2026-12-08T21:00:00.000Z"},
    {"eventID": "cd-dec", "name": "December Community Day 2026", "eventType": "community-day", "start": "2026-12-12T14:00:00.000", "end": "2026-12-13T17:00:00.000"},
    {"eventID": "hatch", "name": "Chingling Hatch Day", "eventType": "event", "start": "2026-12-26T11:00:00.000", "end": "2026-12-26T17:00:00.000",
     "extraData": {"generic": {"hasSpawns": True}}},
    {"eventID": "max", "name": "Max Battle Day", "eventType": "max-battles", "start": "2026-12-09T14:00:00.000", "end": "2026-12-09T17:00:00.000"},
    {"eventID": "tour", "name": "GO Tour", "eventType": "pokemon-go-tour", "start": "2027-02-19T01:00:00.000Z", "end": "2027-02-21T09:00:00.000Z"},
    {"eventID": "broken", "name": "Backwards", "eventType": "community-day", "start": "2026-12-20T17:00:00.000", "end": "2026-12-20T14:00:00.000"},
    "not an event",
])


class Events(unittest.TestCase):
    def setUp(self):
        self.w = E.parse(CALENDAR, localtime, mktime)

    def test_windows(self):
        self.assertEqual(len(self.w), 9)                       # no time, backwards and the text left out; Community Day is two days
        tour = [w for w in self.w if w["id"] == "tour"][0]
        self.assertEqual(tour["start"], float(calendar.timegm((2027, 2, 19, 1, 0, 0))))     # "Z": UTC

    def test_catching(self):
        spot = E.catching_now(self.w, at("2026-12-03 18:30"))
        self.assertEqual((spot["id"], spot["end"]), ("spot-wimpod", at("2026-12-03 19:00")))
        for moment in ("2026-12-03 19:00", "2026-12-09 18:30", "2026-12-09 15:00", "2026-12-05 12:00", "2026-12-12 20:00", "2026-12-13 10:00"):
            self.assertIsNone(E.catching_now(self.w, at(moment)), moment)
        self.assertEqual(E.catching_now(self.w, at("2026-12-12 15:00"))["id"], "cd-dec@2026-12-12")
        sun = E.catching_now(self.w, at("2026-12-13 16:59"))
        self.assertEqual((sun["id"], sun["start"]), ("cd-dec@2026-12-13", at("2026-12-13 14:00")))
        self.assertEqual(E.catching_now(self.w, at("2026-12-26 12:00"))["id"], "hatch")
        self.assertEqual(E.next_catching(self.w, at("2026-12-04 09:00"))["id"], "cd-dec@2026-12-12")

    def test_notes(self):
        self.assertEqual(E.today_notes(self.w, at("2026-12-09 08:00"), localtime, mktime),
                         ["Max Battle Day 14:00-17:00 (the bot plays no Max Battles)", "Unannounced Raid Hour 18:00-19:00 (the bot plays no raids)"])
        self.assertEqual(E.today_notes(self.w, at("2026-12-01 08:00"), localtime, mktime), ["Tropical Paradise from 10:00 until 2026-12-07 20:00"])
        self.assertEqual(E.today_notes(self.w, at("2026-12-02 08:00"), localtime, mktime), [])
        self.assertEqual(E.today_notes(self.w, at("2026-12-03 08:00"), localtime, mktime),
                         ["Wimpod Spotlight Hour 18:00-19:00 (the daily run plays while it is on)"])

    def test_bad_files(self):
        with self.assertRaises(ValueError):
            E.parse('{"a": 1}')
        with self.assertRaises(ValueError):
            E.parse("not json")

    def test_calendar_keeps_the_file(self):
        folder = tempfile.mkdtemp()
        path = os.path.join(folder, "gamebot_events.json")
        calls = {"n": 0, "fail": False}
        lines = []

        def fetch(url):
            calls["n"] += 1
            self.assertEqual(url, E.SOURCE_URL)
            if calls["fail"]:
                raise OSError("no internet")
            return CALENDAR.encode()
        t0 = at("2026-12-03 08:00")
        c = E.Calendar(fetch, path, lines.append, localtime, mktime)
        self.assertEqual((len(c.windows(t0)), calls["n"]), (9, 1))
        self.assertEqual((len(c.windows(t0 + 3600)), calls["n"]), (9, 1))
        self.assertTrue(os.path.exists(path))
        calls["fail"] = True
        c = E.Calendar(fetch, path, lines.append, localtime, mktime)
        self.assertEqual((len(c.windows(t0 + 600)), calls["n"]), (9, 1))
        self.assertEqual((len(c.windows(t0 + E.REFRESH_EVERY + 60)), calls["n"]), (9, 2))
        self.assertIn("2026-12-03 08:00 is used", lines[-1])
        self.assertEqual((len(c.windows(t0 + E.REFRESH_EVERY + 600)), calls["n"]), (9, 2))
        calls["fail"] = False
        self.assertEqual((len(c.windows(t0 + E.REFRESH_EVERY + E.RETRY_AFTER + 120)), calls["n"]), (9, 3))
        self.assertEqual(E.Calendar(None, "", None).windows(t0), [])


if __name__ == "__main__":
    unittest.main()
