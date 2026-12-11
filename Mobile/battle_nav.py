#!/usr/bin/env python3
"""Reading the GO Battle League screens: OCR lines in, decisions out.

This module does not touch the phone and does not import OpenCV, so it can be
tested anywhere.  gamebot.py reads the screen (OCR) and calls these functions to
find out *which* screen it is looking at and *where* to tap.

The way from the map to a battle:

    map -> main menu (Poké Ball) -> BATTLE tile -> Battle screen (tabs BATTLE and
    PARTY, card "GO BATTLE LEAGUE" with a BATTLE button) -> [league list] ->
    party screen ("CHOOSE YOUR PARTY", button "USE THIS PARTY")

`lines` is what gamebot.ocr_lines() returns: [(TEXT, x, y, [(word, x, y), ...]), ...]
in upper case, with positions in pixels of the full screen.  `k` is the screen
height divided by 2208 (the Galaxy Z Fold3's inner display, 1768 x 2208), so the
same positions work on a differently sized screenshot.
"""
import difflib
import re
import unicodedata

SCREEN_H = 2208
ICON_DY = 195            # main menu: the round tile sits this far below its label
HOME_BUTTON_Y = 1700     # Battle screen: the BATTLE button is in the lowest part
# Battle screen: where the green BATTLE button is when its label is not read (the
# round close button floats in the middle of its top edge, so tap left or right of it)
HOME_BUTTON_FALLBACK = [(650, 2165), (1120, 2165)]
# 'Exit the Trainer Battle?': YES is white text on a green button (OCR does not read it), NO is plain text.
# YES sits this far above NO, and this far below the question; the buttons are big, so a few dozen px off is fine
YES_ABOVE_NO = 290
YES_BELOW_TITLE = 310
EXIT_YES_FALLBACK = (884, 1110)
MENU_WORDS = ("SETTINGS", "POKEDEX", "BATTLE", "SHOP", "POKEMON", "ITEMS")
# The green USE THIS PARTY button at the bottom of the party screen: where it is when its label is not read
PARTY_BUTTON_FALLBACK = (884, 1930)


def like(word, target, th=0.8):
    return difflib.SequenceMatcher(None, word, target).ratio() >= th


def words_of(lines):
    return [(w, x, y) for _t, _x, _y, ws in lines for w, x, y in ws]


def text_of(lines):
    return " ".join(t for t, _x, _y, _ws in lines)


def reads(lines, n=150):
    """For the log: the words OCR read on a screen."""
    seen = []
    for w, _x, _y in words_of(lines):
        if w not in seen:
            seen.append(w)
    return " ".join(seen)[:n] or "nothing"


HATCH_PAGE_WORDS = 3         # the page of a Pokémon that has just hatched: at least this many words are read on it


def hatching(lines):
    """'Oh?': an egg hatches (6 December: this screen stood in the way of the battles for a minute).  Only that
    word is on the screen."""
    return "".join(c for c in text_of(lines) if c.isalpha()).upper() == "OH"


def bag_full_popup(lines):
    """'Your Item Bag is full!' with MANAGE ITEMS and UPGRADE ITEM BAG (6 December: it came up after COLLECT on the Battle
    screen, the reward of the last set did not fit in the bag).  Its round X at the bottom closes it."""
    words = set(re.findall(r"[A-Z]+", text_of(lines).upper()))
    return {"ITEM", "BAG", "FULL"} <= words


def storage_full_popup(lines):
    """'Your Pokémon storage is full.' with MANAGE POKÉMON and GO TO UPGRADES (7 December: it came up after CLAIM ALL of a GO Pass
    whose rewards hold a Pokémon).  Its round X at the bottom closes it."""
    words = set(re.findall(r"[A-Z]+", text_of(lines).upper()))
    return {"STORAGE", "FULL"} <= words


def hatched_page(lines):
    """After 'Oh?': the screen of the Pokémon that came out of the egg (its name, CP, ...), not the egg itself."""
    return not hatching(lines) and len(words_of(lines)) >= HATCH_PAGE_WORDS


PRIVATE_AFTER = "STARTING"   # 'BATTLE STARTING...': the names of the two trainers follow it on the screen


def reads_private(lines, n=150):
    """reads() for a screen that can show the names of the trainers (the screen before a fight: BATTLE
    STARTING... and both names, above and below it): only BATTLE STARTING... is said, so that no name ends up in a log."""
    text = reads(lines, 100000)
    if PRIVATE_AFTER not in text:
        return text[:n]
    return "BATTLE " + PRIVATE_AFTER + "... (the other words, the names of the trainers, are left out)"


def _phrase(lines, phrase, th=0.8):
    """True when the words of `phrase` follow each other in one OCR line (each
    word may be misread a little)."""
    want = phrase.split()
    for _t, _x, _y, ws in lines:
        have = [w for w, _x2, _y2 in ws]
        for i in range(len(have) - len(want) + 1):
            if all(like(have[i + j], want[j], th) for j in range(len(want))):
                return True
    return False


def _glued(lines, letters):
    """True when one OCR line has these letters one after the other, spaces and signs left out ('CHOOSE
    YOURPARTY' for CHOOSEYOURPARTY): words that OCR glued together or split are still found."""
    return any(letters in re.sub(r"[^A-Z]", "", t.upper()) for t, _x, _y, _ws in lines)


def _has(lines, word, th=0.8):
    return any(like(w, word, th) for w, _x, _y in words_of(lines))


def _norm(text):
    return re.sub(r"[^A-Z0-9 ]+", " ", text.upper()).split()


def league_words(league):
    """The words of the league name the user typed ('Great League' -> GREAT LEAGUE)."""
    return [w for w in _norm(league) if len(w) > 1]


def league_lines(lines, league, th=0.8):
    """OCR lines that show the league name: [(line, tap_x, tap_y)] best first.
    All words of the name must be in the line (misreads allowed)."""
    want = league_words(league)
    out = []
    if not want:
        return out
    for t, _x, y, ws in lines:
        have = [w for w, _x2, _y2 in ws]
        if all(any(like(h, w, th) for h in have) for w in want):
            xs = [x for _w, x, _y2 in ws]
            out.append((t, sum(xs) // len(xs), y))
    return out


def read_leagues(lines, width=1768):
    """The leagues on the league list ('CHOOSE YOUR LEAGUE'): [(title, max CP)], top to bottom.  A title can take
    two lines ('Master League: Mega' / 'Edition'); under it 'Max CP per Pokémon: 2.500' (or 'No limit')."""
    out, title = [], []
    for t, _x, y, ws in sorted(lines, key=lambda l: l[2]):
        if re.search(r"CHOOSE YOUR LEAGUE|SEE WHAT|COMING NEXT", " ".join(t.split())):
            continue
        if ws:                                         # (titles are on the right of the badges; a word of a
            keep = [w for w, x, _y in ws if x >= width * 0.42]   # badge can be on the same line: 'CHAMPIONSHIP')
            if not keep:
                continue
            u = " ".join(" ".join(keep).split())
        elif _x < width * 0.42:
            continue
        else:
            u = " ".join(t.split())
        if re.search(r"MAX\s*C\s*P", u):
            cap = None
            if "NO LIMIT" in u or "UNLIMITED" in u:
                cap = 10000
            else:
                m = re.search(r"(\d)[.,\s]?(\d{3})", u)
                cap = int(m.group(1) + m.group(2)) if m else None
            if title and cap:
                out.append((" ".join(title).title().replace("Go ", "GO ").replace("Laic", "LAIC"), cap))
            title = []
        elif u and not re.search(r"CHOOSE YOUR LEAGUE|SEE WHAT|COMING NEXT", u):
            title.append(u)
    return out


def screen_kind(lines, on_map=False, league="", k=1.0):
    """What is on the screen?

    map        the game map (no text needed, `on_map` comes from the picture)
    party      'CHOOSE YOUR PARTY' / 'USE THIS PARTY'
    welcome    'Welcome to the GO Battle League' (the first battle of a season): a pop-up with LET'S GO!
    home       the Battle screen with the GO BATTLE LEAGUE card
    menu       the main menu (Poké Ball): ITEMS and POKÉMON side by side
    exit       'Do you want to exit Pokémon GO?'
    exit_battle  'Exit the Trainer Battle?' (we are inside a fight: answer NO)
    league     the league list ('CHOOSE YOUR LEAGUE') or any other screen that shows the wanted league's name
    other      anything else (loading, a pop-up, ...)
    """
    if on_map:
        return "map"
    if (_phrase(lines, "USE THIS PARTY") or _phrase(lines, "CHOOSE YOUR PARTY") or _glued(lines, "CHOOSEYOURPARTY")
            or _glued(lines, "USETHISPARTY") or _glued(lines, "RECOMMENDEDBATTLEPARTY")):
        return "party"                        # (OCR glues words now and then: 'CHOOSE YOURPARTY', 23 November)
    if (_has(lines, "WELCOME") and _has(lines, "BATTLE")) or _phrase(lines, "RISE THROUGH THE RANKS", 0.75):
        return "welcome"                      # (before 'home': its title has GO BATTLE LEAGUE in it too)
    if _phrase(lines, "GO BATTLE LEAGUE") or (
            _has(lines, "LONGEST") and _has(lines, "STREAK")) or (
            _has(lines, "STARDUST") and _has(lines, "EARNED")) or (
            _phrase(lines, "REWARD TIER") or _phrase(lines, "BASIC REWARDS") or _phrase(lines, "PREMIUM REWARDS")):
        return "home"                         # (the last ones: the same screen scrolled down, a new set starts)
    ws = words_of(lines)
    for w, x, y in ws:
        if like(w, "ITEMS", 0.8) and 1250 * k < y < 1700 * k and x > 884 * k:
            if any(like(w2, "POKEMON", 0.8) and abs(y2 - y) < 80 * k and x2 < 884 * k
                   for w2, x2, y2 in ws):
                return "menu"
    if sum(1 for m in MENU_WORDS if any(like(w, m, 0.8) for w, _x, _y in ws)) >= 4:
        return "menu"                         # most of the tile names are read
    text = text_of(lines)
    if "EXIT" in text and "TRAINER BATTLE" in text:
        return "exit_battle"
    if "EXIT" in text and ("CANCEL" in text or "POK" in text):
        return "exit"
    if _phrase(lines, "CHOOSE YOUR LEAGUE") or (league and league_lines(lines, league)):
        return "league"
    return "other"


def menu_battle_spots(lines, k=1.0):
    """Where to tap the BATTLE tile of the main menu: the round button below its
    label first, then the label itself, then a bit higher.  [] when the label is
    not found (it sits in the upper right, above the ITEMS tile)."""
    found = sorted([(x, y) for w, x, y in words_of(lines)
                    if like(w, "BATTLE", 0.8) and x > 884 * k and 450 * k < y < 1250 * k],
                   key=lambda p: -p[0])
    if not found:
        return []
    x, y = found[0]
    return [(x, y + int(ICON_DY * k)), (x, y), (x, y + int((ICON_DY - 45) * k))]


def home_battle_spots(lines, k=1.0):
    """Where to tap the big BATTLE button at the bottom of the Battle screen (the
    tab at the top and the card title also contain the word BATTLE, they are
    higher up).  The button sits close to the bottom edge, so after the label (and
    a bit above it) two fixed spots on the green button are tried: they are
    used when the label is not read."""
    found = sorted([(x, y) for w, x, y in words_of(lines)
                    if like(w, "BATTLE", 0.8) and y > HOME_BUTTON_Y * k],
                   key=lambda p: -p[1])
    spots = []
    if found:
        x, y = found[0]
        spots += [(x, y), (x, y - int(45 * k))]
    spots += [(int(x * k), int(y * k)) for x, y in HOME_BUTTON_FALLBACK]
    return spots


CLAIM_WORDS = ("CLAIM", "COLLECT")
# Labels of buttons that take a reward screen one step further (tapped on the screens after CLAIM RANK REWARDS!)
NEXT_WORDS = CLAIM_WORDS + ("CONTINUE", "OK", "OKAY", "NEXT", "DONE", "CLOSE")


def max_battles_today(lines):
    """True when the screen says "You've reached the maximum number of battles for today." (the pink banner
    of the Battle screen after a tap on BATTLE when all the sets of the day are played)."""
    words = {_plain(w) for w, _x, _y in words_of(lines)}
    return (any(like(w, "MAXIMUM", 0.8) for w in words)
            and any(like(w, "BATTLES", 0.8) for w in words)
            and any(like(w, "TODAY", 0.75) for w in words))


def collect_spots(lines, height):
    """[(x, y)] left to right: where to tap the reward tiles of the Battle screen that say COLLECT under them
    (gold tiles: the rewards of the wins of a set).  The tile is tapped a little above its label."""
    out = [(int(x), int(y - 0.035 * height)) for w, x, y in words_of(lines)
           if y > 0.75 * height and like(_plain(w), "COLLECT", 0.8)]
    return sorted(out)


def claim_label(lines, k=1.0):
    """The text of the button at the bottom of the Battle screen when it asks to claim something before the
    next battle ('CLAIM RANK REWARDS!'), '' when no such text is read (white text on a coloured button is
    often not read: the colour of the button is the other sign, see battle_vision.home_button)."""
    for t, _x, y, ws in lines:
        if y > HOME_BUTTON_Y * k and any(like(_plain(w), c, 0.8) for w, _x2, _y2 in ws for c in CLAIM_WORDS):
            return t
    return ""


def next_words(lines, k=1.0):
    """[(word, x, y)] lowest first: words that are the label of a button to go on with (CLAIM, OK, CONTINUE
    ...) in the lower two thirds of the screen."""
    out = [(w, x, y) for w, x, y in words_of(lines)
           if y > SCREEN_H * k / 3.0 and any(_plain(w) == n or (len(n) > 3 and like(_plain(w), n, 0.85)) for n in NEXT_WORDS)]
    return sorted(out, key=lambda t: -t[2])


# Labels of buttons that only take a pop-up further (nothing is chosen with them) ...
GO_ON_LABELS = ("LETSGO", "OK", "OKAY", "CONTINUE", "NEXT", "CLAIM", "COLLECT", "DONE", "CLOSE", "GOTIT")
# ... and words on a screen that mean: do not tap a button here that was not read
DANGER_WORDS = ("SHOP", "BUY", "COIN", "POKECOIN", "PURCHASE", "PREMIUM", "PASS", "EXCHANGE", "TRANSFER", "DELETE",
                "EXIT", "QUIT", "LEAVE", "REMOVE", "SHARE", "DISCARD")


# ... and labels that are never tapped on a screen the bot does not know (they choose or start something)
KEEP_OFF_LABELS = ("PARTY", "USE", "YES", "JOIN", "BUY", "SHOP", "COIN", "SHARE", "EXCHANGE", "PREMIUM", "PASS",
                   "PURCHASE", "TRANSFER", "EXIT", "QUIT", "LEAVE")


def keep_off_label(text):
    """True when the label of a button is read and says something the bot must not tap on a screen it does
    not know: USE THIS PARTY (that starts a battle), YES, JOIN GROUP, BUY ..."""
    words = [_plain(w) for w in text.split()]
    return any(w.startswith(k) for w in words if w for k in KEEP_OFF_LABELS)


def go_on_label(text):
    """True when the label of a button says that it only takes the screen further: LET'S GO!, OK, CONTINUE,
    NEXT, CLAIM REWARD! ... (the text may be misread a little)."""
    plain = _plain(text)
    return bool(plain) and any(plain == g or (len(g) >= 4 and (g in plain or like(plain, g, 0.8))) for g in GO_ON_LABELS)


def danger_words(lines):
    """The words read on a screen that have to do with buying, giving away or leaving ([] = none)."""
    out = []
    for w, _x, _y in words_of(lines):
        plain = _plain(w)
        if any(plain.startswith(d) for d in DANGER_WORDS) and plain not in out:
            out.append(plain)
    return out


def premium_above(lines, y):
    """True when the word PREMIUM is read above height y (pixels): a BATTLE button below it belongs to the
    premium rewards, which cost a Premium Battle Pass - it is not to be tapped."""
    return any(like(_plain(w), "PREMIUM", 0.8) and wy < y for w, _x, wy in words_of(lines))


def battle_words(lines):
    """True when words of the battle screens are read (LEAGUE, RANK, REWARDS ...): this is no catch screen."""
    return any(_plain(w) in ("LEAGUE", "PARTY", "REWARDS", "REWARD", "RANK", "BATTLE") for w, _x, _y in words_of(lines))


def exit_battle_spots(lines, k=1.0):
    """'Exit the Trainer Battle?' -> {"yes": (x, y), "no": (x, y) or None}.  The question comes up when
    BACK is pressed on the league list or on the party screen.  YES is placed from the word NO (or from the
    question when NO is not read, or at a fixed spot)."""
    no = next(((x, y) for w, x, y in words_of(lines) if w == "NO" and y > 900 * k), None)
    title = next((y for t, _x, y, _ws in lines if "EXIT" in t and "TRAINER" in t), None)
    if no:
        yes = (no[0], no[1] - int(YES_ABOVE_NO * k))
    elif title:
        yes = (int(EXIT_YES_FALLBACK[0] * k), title + int(YES_BELOW_TITLE * k))
    else:
        yes = (int(EXIT_YES_FALLBACK[0] * k), int(EXIT_YES_FALLBACK[1] * k))
    return {"yes": yes, "no": no}


def party_title(lines, k=1.0):
    """The league name on the party screen (the big title above 'Max CP per
    Pokémon'), '' when it is not found."""
    for i, (t, _x, y, _ws) in enumerate(lines):
        if "MAX CP" in t and i > 0:
            return lines[i - 1][0]
    return ""


# The party screen with the party the game chose ("Recommended Battle Party"): a row with the CP of the three
# Pokémon ('CP 1476 CP 1468 CP 1423') and, under their pictures, their names.  The names stand right above the
# USE THIS PARTY button, which hides a part of them, and the reading of the whole screen leaves them out (build
# 0.3.0.20): they are read again from a band of their own, PARTY_NAMES below the row of the CP.
PARTY_NAMES = (0.09, 0.185)             # the band of the names: this far under the row of the CP (in screen heights)
PARTY_NAME_X = 0.12                     # a name belongs to the CP above it: no farther from it (in screen widths)


def party_cps(lines, h=2208):
    """The CP of the Pokémon on the party screen: [(cp, x, y), ...] from left to right, at most three.  Only
    a line in the lower half that says CP (or has two numbers or more: 'CE 1423' is a CP too) and only numbers
    of 10 to 9999."""
    for t, _x, y, ws in lines:
        if y < 0.5 * h:
            continue
        found = []
        for w, wx, wy in ws:
            digits = re.sub(r"[^0-9]", "", w)
            if 2 <= len(digits) <= 4 and len(digits) >= len(re.sub(r"[^A-Z0-9]", "", w.upper())) - 2:
                cp = int(digits)
                if 10 <= cp <= 9999:
                    found.append((cp, wx, wy))
        if found and (len(found) >= 2 or "CP" in t.replace(" ", "")):
            return sorted(found, key=lambda c: c[1])[:3]
    return []


def party_names(cps, lines, w=1768):
    """The names under the CP of the party screen (`lines`: the band of the names): [(name, cp), ...] in the
    order of `cps`, only those with a name (a word of three letters or more, no farther than PARTY_NAME_X from
    its CP)."""
    words = [(t, x) for t, x, _y in words_of(lines) if len(re.sub(r"[^A-Z]", "", _plain(t))) >= 3]
    pairs = sorted((abs(x - cx), i, j) for i, (_cp, cx, _cy) in enumerate(cps) for j, (_t, x) in enumerate(words)
                   if abs(x - cx) <= PARTY_NAME_X * w)
    name = {}
    used = set()
    for _d, i, j in pairs:                       # (the nearest first, every name and every CP once)
        if i not in name and j not in used:
            name[i] = words[j][0]
            used.add(j)
    return [(name[i], cp) for i, (cp, _cx, _cy) in enumerate(cps) if i in name]


# A name that the band left out (build 0.3.0.75: TOXTRICITY, the first of three - the party was taken to be the other
# two, the bot fought with Weezing in mind and threw Sludge Bomb while Toxtricity was on the field) is read once more
# from its own tile: the line of the name alone (PARTY_TILE_NAME under the row of the CP, PARTY_NAME_X to each side of
# its CP), its dark letters made black on white (darker than PARTY_TILE_DARK).  That reads all three of that screen.
PARTY_TILE_NAME = (0.125, 0.185)        # the line of one name: this far under the row of the CP (in screen heights)
PARTY_TILE_DARK = 110                   # a letter of a name: darker than this (grey, 0-255)


# A CP that the reading of the whole screen left out (build 0.3.0.78, 11 December: 'CP 1498' of Toxtricity, the first of
# three - the party was taken to be the other two, so the bot fought with two in mind and did not answer the switch
# question) is read again from its own tile.  The CP numbers of the three tiles stand at PARTY_CP_COLUMNS (in screen
# widths: 587, 920 and 1258 of 1768); a column without one is read from the box PARTY_CP_BOX around it (left, right of
# the column in screen widths; above, under the row of the other CP numbers in screen heights).
PARTY_CP_COLUMNS = (0.33, 0.52, 0.71)
PARTY_CP_BOX = (0.10, 0.08, 0.025, 0.025)


def party_missing_columns(cps, w=1768):
    """The columns of the party screen (PARTY_CP_COLUMNS, in pixels) without a CP of `cps` near them; [] when `cps`
    is empty or has all three."""
    if not cps or len(cps) >= 3:
        return []
    taken = {min(range(3), key=lambda k: abs(cx - PARTY_CP_COLUMNS[k] * w)) for _cp, cx, _cy in cps}
    return [int(PARTY_CP_COLUMNS[k] * w) for k in range(3) if k not in taken]


def party_tile_cp(text):
    """The CP in what was read from one tile ('CP 1498' -> 1498): the first number of three or four digits, 100 to
    9999 (a part of a misread number, '1A98', is not taken for a CP); None when there is none."""
    for digits in re.findall(r"[0-9]+", text.replace(" ", "")):
        if 3 <= len(digits) <= 4 and 100 <= int(digits) <= 9999:
            return int(digits)
    return None


def party_tile_name(text):
    """The name in what was read from one tile of the party screen ('i» Toxtricity \'' -> 'TOXTRICITY'): its longest
    word of three letters or more, in capitals; '' when there is none."""
    best = ""
    for w in text.upper().split():
        letters = re.sub(r"[^A-Z]", "", _plain(w))
        if len(letters) >= 3 and len(letters) > len(best):
            best = letters
    return best


# The search 'shiny&age0' of the Pokémon storage (the shinies of the last day, gamebot.shiny_check()): three tiles a
# row, the CP at the top of each tile, the name under it.  STORAGE_TILE_NAMES: the band of the names under the row of
# the CP (in screen heights); STORAGE_TOP: above this (in screen heights) are the tabs and the search, not tiles.
STORAGE_TILE_NAMES = (0.06, 0.17)
STORAGE_TOP = 0.18
SHINY_SEARCH = "shiny&age0"


def storage_tiles(lines, w=1080, h=2340):
    """The Pokémon of a result of the storage: [(name, cp), ...] row after row, left to right.  A tile is a word
    of 'CP' with 2 to 4 digits (or 'CP' and the number after it) below STORAGE_TOP; its name is the word of three
    letters or more in the band STORAGE_TILE_NAMES under it, no farther than PARTY_NAME_X from it ('' when none)."""
    words = [(t, x, y) for t, x, y in words_of(lines) if y >= STORAGE_TOP * h]
    cps = []
    for i, (t, x, y) in enumerate(words):
        p = _plain(t)
        m = re.fullmatch(r"CP([0-9]{2,4})", p)
        if m is None and p == "CP" and i + 1 < len(words):
            n, nx, ny = words[i + 1]
            if re.fullmatch(r"[0-9]{2,4}", _plain(n)) and abs(ny - y) < 0.02 * h and 0 < nx - x < PARTY_NAME_X * w:
                m = re.fullmatch(r"([0-9]{2,4})", _plain(n))
        if m is not None and 10 <= int(m.group(1)) <= 9999:
            cps.append((int(m.group(1)), x, y))
    names = [(_plain(t), x, y) for t, x, y in words
             if len(re.sub(r"[^A-Z]", "", _plain(t))) >= 3 and not _plain(t).startswith("CP")]
    out = []
    used = set()
    for cp, cx, cy in sorted(cps, key=lambda c: (round(c[2] / (0.05 * h)), c[1])):
        best, name = None, ""
        for j, (n, x, y) in enumerate(names):
            if j in used or abs(x - cx) > PARTY_NAME_X * w:
                continue
            if not (STORAGE_TILE_NAMES[0] * h <= y - cy <= STORAGE_TILE_NAMES[1] * h):
                continue
            d = abs(x - cx) + abs(y - cy)
            if best is None or d < best[0]:
                best = (d, j)
        if best is not None:
            used.add(best[1])
            name = names[best[1]][0]
        out.append((name, cp))
    return out


def party_members(lines, names):
    """Which of `names` (species names of the team) are on the party screen."""
    text = " ".join(_norm(text_of(lines)))
    out = []
    for n in names:
        key = " ".join(_norm(n))
        if key and (key in text or any(like(w, key, 0.8) for w in text.split())):
            out.append(n)
    return out


# ------------------------------------------------------------------ the fight ---
# What OCR reads during a fight: the question strip in the middle of the screen, the two name boxes at the top,
# the labels under the two charged attack buttons and the CP numbers of the "Switch in a new Pokémon?" pop-up.

def _plain(word):
    """A word in plain capitals without accents or punctuation ('POKÉMON?' -> 'POKEMON')."""
    word = unicodedata.normalize("NFKD", word)
    return re.sub(r"[^A-Z0-9]+", "", "".join(c for c in word if not unicodedata.combining(c)).upper())


def question_kind(lines):
    """Which question is on the screen (OCR of the strip in the middle, while the countdown ring is up)?

    shield     'Attack incoming! Use a Protect Shield?' - answer it with the shield or NOT NOW
    noshield   'No Protect Shields remaining!' - an attack is coming and there is nothing to decide
    switch     'Switch in a new Pokémon?' - pick the next Pokémon
    ''         not read (try again on the next picture)
    """
    words = [_plain(w) for w, _x, _y in words_of(lines)]
    words = [w for w in words if w]
    if any(like(w, "SWITCH", 0.8) for w in words):
        return "switch"
    if any(like(w, "REMAINING", 0.75) or w == "SHIELDS" for w in words):
        return "noshield"
    if any(like(w, "INCOMING", 0.75) or w in ("SHIELD", "ATTACK", "USE") for w in words):
        return "shield"
    return ""


def name_box(lines):
    """(name, cp) from the OCR of one name box at the top ('NOCTOWL CP 1497' or 'CP 1493 CRAMORANT').
    name is '' when no name is read, cp is None when the number is not read."""
    name, cp = [], None
    for w, _x, _y in words_of(lines):
        plain = _plain(w)
        m = re.fullmatch(r"CP(\d{3,4})", plain)
        if m:
            cp = int(m.group(1))
        elif plain == "CP":
            continue
        elif re.fullmatch(r"\d{3,4}", plain):
            cp = cp or int(plain)
        elif len(plain) >= 3 and plain.isalpha():
            name.append(plain.title())
    return " ".join(name), cp


def popup_tiles(lines):
    """[(cp, x)] left to right: the CP numbers above the choices of 'Switch in a new Pokémon?' (the tiles
    show no names, only the CP).  The small 'CP' in front of the number is often misread ('CPE1494'): a few
    letters and then three or four digits is such a number."""
    out = []
    for w, x, _y in words_of(lines):
        m = re.fullmatch(r"[A-Z]{0,4}(\d{3,4})", _plain(w))
        if m:
            out.append((int(m.group(1)), x))
    out.sort(key=lambda t: t[1])
    return out


def button_texts(lines, width):
    """(left, right): the words under the two charged attack buttons (the move names), split at the middle
    of the screen; '' for a side where nothing is read."""
    left, right = [], []
    for w, x, _y in sorted(words_of(lines), key=lambda t: t[1]):
        (left if x < width / 2 else right).append(w)
    return " ".join(left), " ".join(right)


def result_kind(lines):
    """win / loss / '' from the words on the result screen: 'GOOD EFFORT!' is a loss, 'YOU WIN!' a win.  The
    big white letters stand over the trainer and are not always read in one piece ('YOU W IN', 'YOU. WIN!');
    WIN alone is not enough (a line of the research can say 'Win 30 Trainer Battles ...')."""
    words = [_plain(w) for w, _x, _y in words_of(lines)]
    words = [w for w in words if w]
    if any(like(w, "EFFORT", 0.8) for w in words) or ("GOOD" in words and not any(
            like(w, "VICTORY", 0.8) for w in words)):
        return "loss"
    if any(like(w, "VICTORY", 0.8) or like(w, "WINNER", 0.8) for w in words):
        return "win"
    for line in lines:                                   # YOU WIN, in one line
        ws = [w for w in (_plain(w) for w, _x, _y in line[3]) if w]
        for i, w in enumerate(ws):
            if w in ("YOUWIN", "YOUWINS") or (w == "YOU" and "".join(ws[i + 1:i + 3])[:3] in ("WIN", "W1N", "WLN")):
                return "win"
    return ""


def result_word(text):
    """win / loss / '' from the big white words in the middle of a result screen when they were read on their
    own (gamebot._result_words): 'YOU WIN!' or 'GOOD EFFORT!'.  Nothing else stands there in white, so WIN is
    enough here."""
    words = [w for w in (_plain(w) for w in (text or "").split()) if w]
    joined = "".join(words)
    if "EFFORT" in joined or any(like(w, "EFFORT", 0.75) for w in words) or ("GOOD" in words and "WIN" not in joined):
        return "loss"
    if "YOUWIN" in joined or any(w in ("WIN", "WINS") for w in words):
        return "win"
    return ""


def party_use_spots(lines, k=1.0):
    """Where to tap USE THIS PARTY: the middle of the green button (its label is the same height; the
    label is only used for the height) and a fixed spot when the label is not read."""
    ys = [y for t, _x, y, ws in lines if _phrase([(t, 0, y, ws)], "USE THIS PARTY", 0.7)]
    ys += [y for t, _x, y, _ws in lines if "THIS PARTY" in t and "CHOOSE" not in t]
    spots = []
    if ys:
        spots.append((int(PARTY_BUTTON_FALLBACK[0] * k), max(ys)))
    spots.append((int(PARTY_BUTTON_FALLBACK[0] * k), int(PARTY_BUTTON_FALLBACK[1] * k)))
    return spots


# --------------------------------------------------------------- battle parties ---
# The PARTY tab of the Battle screen (main menu -> BATTLE -> tab PARTY): a section for each league (GREAT LEAGUE,
# ULTRA LEAGUE, MASTER LEAGUE, then GYMS & RAIDS and POWER SPOTS), each with a green + right of its title and
# under it the saved parties of that league.  A party is a card: its name with a pencil and a bin on the right,
# the CP of its three Pokémon, their pictures (an empty slot shows a +) and their names.  A tap on a slot opens
# the list of the Pokémon storage with the three members on top (the pink one is the slot that a tap on a
# Pokémon fills; after a tap the pink moves on to the next slot), a Search bar, CANCEL and DONE.  The pencil
# opens 'Set battle party name' (a field, OK and CANCEL).  The GO Battle League's 'CHOOSE YOUR PARTY' shows the
# saved party of the league.  Seen on 6 December (a phone of 1080 x 2340); all places in screen fractions.
PARTY_NAME = "AIPlaysAll"
PARTY_SECTIONS = (("GREAT LEAGUE", 1500), ("ULTRA LEAGUE", 2500), ("MASTER LEAGUE", 10000),
                  ("GYMS & RAIDS", 0), ("POWER SPOTS", 0))
PARTY_TAB = (0.70, 0.068)               # the tab PARTY at the top (when its word is not read)
PARTY_PLUS_X = 0.866                    # the green + of a section: right of its title, at the same height
PARTY_PENCIL_X = 0.771                  # the pencil of a card: right of its name
PARTY_CP_BELOW = (0.04, 0.11)           # the row of the CP of a card: this far under its name
PARTY_SLOT_BELOW = 0.135                # the pictures of the three slots: this far under the name of the card
PARTY_SLOT_X = (0.22, 0.498, 0.776)
PARTY_CARD_H = 0.25                     # a card from its name down to the names of its Pokémon
PARTY_NAME_FIELD = (0.5, 0.447)         # 'Set battle party name': the field and the OK button
PARTY_NAME_OK = (0.5, 0.538)
PICKER_SEARCH = (0.5, 0.248)            # the list: the Search bar, the first Pokémon, DONE
PICKER_FIRST = (0.18, 0.39)
PICKER_DONE = (0.731, 0.93)


def section_cap(title):
    """The league of a team title as a section of the PARTY tab: 'Great League: Mega Edition' -> 1500,
    'Ultra League' -> 2500, 'Master League ...' -> 10000, 0 for anything else."""
    words = set(_norm(title))
    for name, cap in PARTY_SECTIONS:
        if cap and set(_norm(name)) <= words:
            return cap
    return 0


def _line_is(text, name, th=0.85):
    return like(re.sub(r"[^A-Z&]+", "", text.upper()), re.sub(r"[^A-Z&]+", "", name), th)


def party_sections(lines):
    """The titles of the sections on the PARTY tab: [(name, cap, y)] from top to bottom.  Only a line that is
    the title and nothing else (the Battle tab has 'GREAT LEAGUE: MEGA EDITION' on its card)."""
    out = []
    for t, _x, y, _ws in lines:
        for name, cap in PARTY_SECTIONS:
            if _line_is(t, name):
                out.append((name, cap, y))
                break
    return sorted(out, key=lambda s: s[2])


def party_screen(lines, h=2340):
    """Which screen of making a party is up?

    name     'Set battle party name'
    picker   the list of the Pokémon (Search, CANCEL at the bottom, no section titles)
    tab      the PARTY tab (a section title, not the GO BATTLE LEAGUE card)
    ''       something else
    """
    if _phrase(lines, "SET BATTLE PARTY NAME", 0.75) or _glued(lines, "SETBATTLEPARTYNAME"):
        return "name"
    ws = words_of(lines)
    if (any(like(_plain(w), "SEARCH", 0.8) for w, _x, _y in ws)
            and any(like(_plain(w), "CANCEL", 0.8) and y > 0.85 * h for w, _x, y in ws)):
        return "picker"
    if party_sections(lines) and not _phrase(lines, "GO BATTLE LEAGUE"):
        return "tab"
    return ""


def battle_tabs(lines):
    """The tabs BATTLE and PARTY at the top of the Battle screen are read ('BATTLE PARTY')."""
    return _phrase(lines, "BATTLE PARTY") or _glued(lines, "BATTLEPARTY")


def party_tab_spot(lines, w=1080, h=2340):
    """Where to tap the tab PARTY at the top of the Battle screen."""
    for t, x, y in words_of(lines):
        if y < 0.12 * h and x > 0.5 * w and like(_plain(t), "PARTY", 0.8):
            return (x, y)
    return (int(PARTY_TAB[0] * w), int(PARTY_TAB[1] * h))


def _cps_of(ws):
    out = []
    for w, x, _y in ws:
        m = re.fullmatch(r"[A-Z]{0,3}(\d{2,4})", _plain(w))
        if m and 10 <= int(m.group(1)) <= 9999:
            out.append((int(m.group(1)), x))
    return [cp for cp, _x in sorted(out, key=lambda c: c[1])]


def party_cards(lines, top, bottom, h=2340):
    """The cards of a section (between the y of its title and of the next one): [{"name", "y", "cps"}] from
    top to bottom.  A card is a line with the CP of its Pokémon and its name just above it; a card without
    Pokémon has no CP: then a line that reads like a party name ('NEW PARTY', the bot's own name) counts."""
    rows = [(t, y, _cps_of(ws)) for t, _x, y, ws in lines if top < y < bottom]
    cards = []
    used = set()
    for t, y, cps in rows:
        if not cps or "CP" not in t.replace(" ", "") and len(cps) < 2:
            continue
        above = [(y - y2, t2, y2) for t2, y2, c2 in rows
                 if PARTY_CP_BELOW[0] * h <= y - y2 <= PARTY_CP_BELOW[1] * h and not c2]
        if not above:
            continue
        _d, name, ny = min(above)
        used.add(ny)
        cards.append({"name": _party_name(name), "y": ny, "cps": cps[:3]})
    for t, y, cps in rows:
        if y not in used and not cps and (_line_is(_party_name(t), "NEW PARTY")
                                          or _line_is(_party_name(t), PARTY_NAME.upper())):
            cards.append({"name": _party_name(t), "y": y, "cps": []})
    return sorted(cards, key=lambda c: c["y"])


def _party_name(text):
    """The name of a card without what OCR makes of the pencil and the bin ('NEW PARTY 7' -> 'NEW PARTY')."""
    words = text.split()
    while len(words) > 1 and len(re.sub(r"[^A-Z]", "", _plain(words[-1]))) <= 1:
        words.pop()
    return " ".join(words)


def is_own_party(name):
    return _line_is(name, PARTY_NAME.upper(), 0.8)


def slot_spots(card_y, w=1080, h=2340):
    """Where to tap the three slots of a card."""
    return [(int(x * w), int(card_y + PARTY_SLOT_BELOW * h)) for x in PARTY_SLOT_X]


def picker_first(lines, w=1080, h=2340):
    """The first Pokémon of the list after a search: (x, y) a bit under its CP, None when the list shows no CP
    (nothing found).  The three members on top have no CP; the grid starts under the Search bar."""
    search = next((y for t, _x, y in words_of(lines) if like(_plain(t), "SEARCH", 0.8)), PICKER_SEARCH[1] * h)
    found = []
    for t, _x, y, ws in lines:
        if y <= search + 0.02 * h or y > 0.88 * h:
            continue
        for w2, x, _y in ws:
            m = re.fullmatch(r"[A-Z]{0,3}(\d{2,4})", _plain(w2))
            if m and 10 <= int(m.group(1)) <= 9999:
                found.append((y, x))
    if not found:
        return None
    y, x = min(found, key=lambda p: (round(p[0] / (0.03 * h)), p[1]))
    return (int(min(x, 0.85 * w)), int(y + 0.05 * h))
