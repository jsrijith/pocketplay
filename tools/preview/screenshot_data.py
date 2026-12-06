"""Writes the made-up data the README screenshots need into a folder, using only the standard library.

usage: python3 -I screenshot_data.py OUT_DIR

Wordle and Connections normally download their puzzles, and Last Piece and Think Alike read files
the player copies onto the card. None of that is in the repo, so screenshots.sh plays them with
this instead:

  wordle-answers     every day's answer, the same word each day, so the screenshot never changes
  wordle-words       the guess list: the answer and the guesses screenshots.sh types
  connections-pack   one puzzle, in the pack format of connections_pack.h
  pocketbgg-list     a made-up BGG collection of classic games, in pocketbgg_save.h's version 2,
                     with no cover URLs, so no box art is drawn
  pocketbgg-plays    made-up plays of those games, 2024 to 2026, with invented players, in
                     pocketbgg_insights.h's version 1, for STATS
  card/lastpiece/    Last Piece's example challenges, as a player would copy them
  card/thinkalike/   Think Alike's starter questions
  card/minesudoku/   Mine Sudoku puzzle files, in the source's format, with a puzzle made up here
"""
import os
import random
import shutil
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

WORDLE_ANSWER = "PLANT"
WORDLE_WORDS = ["CRANE", "SLATE", "PLANT", "PLAIN"]
WORDLE_DAYS = 6000  # from 19 June 2021, well past any date the preview runs on

# A puzzle made up for the screenshot: (level, name, four words).
CONNECTIONS = [
    (0, "FRUIT", ["APPLE", "PEAR", "PLUM", "FIG"]),
    (1, "THINGS WITH KEYS", ["PIANO", "LOCK", "MAP", "KEYBOARD"]),
    (2, "CARD GAMES", ["SNAP", "RUMMY", "BRIDGE", "POKER"]),
    (3, "___BALL", ["FOOT", "BASKET", "SNOW", "EYE"]),
]
CONNECTIONS_DATE = 20260101

# A made-up collection for PocketBGG: (BGG id, name, year, plays, min and max players, minutes,
# last played as YYYYMMDD or 0). All owned, and in the order a sync saves them: by name.
POCKETBGG_GAMES = [
    (2397, "Backgammon", -3000, 41, 2, 2, 30, 20261108),
    (2083, "Checkers", 1150, 27, 2, 2, 30, 20261021),
    (171, "Chess", 1475, 64, 2, 2, 60, 20261117),
    (5432, "Chinese Checkers", 1892, 0, 2, 6, 30, 0),
    (188, "Go", -2200, 12, 2, 2, 90, 20260930),
    (2448, "Mancala", 700, 9, 2, 2, 15, 20260614),
    (3886, "Nine Men's Morris", -1400, 3, 2, 2, 20, 20260302),
    (2136, "Pachisi", 400, 6, 2, 4, 60, 20260805),
]
POCKETBGG_SYNCED = 1794996000  # 18 November 2026, 10:00 UTC

# Who plays them, for STATS: the synced user first, then invented names, the earlier ones more
# often.
POCKETBGG_SELF = "player"
POCKETBGG_PEOPLE = [("Me", "player"), ("Alex", ""), ("Sam", ""), ("Jo", "jo_plays"), ("Kim", ""),
                    ("Lee", ""), ("Robin", "")]


def text16(text):
    data = text.encode("ascii")
    return struct.pack("<H", len(data)) + data


def pocketbgg_list():
    data = struct.pack("<BIH", 2, POCKETBGG_SYNCED, len(POCKETBGG_GAMES))
    for i, (gid, name, year, plays, low, high, minutes, last) in enumerate(POCKETBGG_GAMES):
        # id, collId, sortSkip, year, plays, min and max players, play time, status (owned), last played
        data += struct.pack("<IIBhHBBHHI", gid, 1000 + i, 0, year, plays, low, high, minutes, 1, last)
        data += text16(name) + text16("") + text16("")
    return data


def pocketbgg_plays():
    """Made-up plays of the made-up collection, newest first as a sync keeps them, from the
    same seed each time so the screenshots don't change."""
    rng = random.Random(7)
    games = [g for g in POCKETBGG_GAMES if g[3] > 0]
    weights = [g[3] for g in games]
    plays = []
    for _ in range(260):
        year = rng.choice([2024, 2025, 2025, 2026, 2026, 2026])
        month = rng.choice([1, 1, 3, 4, 6, 7, 7, 7, 8, 10, 11, 11, 12]) if year == 2026 else rng.randint(1, 12)
        if year == 2026 and month > 11:
            month = 11
        day = rng.randint(1, 28)
        game = rng.choices(range(len(games)), weights)[0]
        low, high = games[game][4], games[game][5]
        count = rng.choice([low, low, low, high]) if rng.random() > 0.08 else 0
        seats = [0]
        others = [p for p in range(1, len(POCKETBGG_PEOPLE))]
        weights_people = [len(POCKETBGG_PEOPLE) - p for p in others]
        while len(seats) < count:
            pick = rng.choices(others, weights_people)[0]
            if pick not in seats:
                seats.append(pick)
        plays.append((year * 10000 + month * 100 + day, game, seats[:count]))
    plays.sort(key=lambda p: -p[0])
    data = bytes([1]) + string(POCKETBGG_SELF) + struct.pack("<H", len(games))
    for g in games:
        data += struct.pack("<I", g[0]) + string(g[1])
    data += bytes([len(POCKETBGG_PEOPLE)])
    for name, username in POCKETBGG_PEOPLE:
        data += string(name) + string(username)
    data += struct.pack("<I", len(plays))
    for date, game, seats in plays:
        data += struct.pack("<IHB", date, game, len(seats)) + bytes(seats)
    return data


def string(text):
    data = text.encode("ascii")
    return bytes([len(data)]) + data


def connections_pack():
    record = struct.pack("<HI", 1, CONNECTIONS_DATE)
    for level, name, words in CONNECTIONS:
        record += bytes([level]) + string(name) + b"".join(string(w) for w in words)
    index = struct.pack("<IHH", 0x31505843, 1, 0) + struct.pack("<II", CONNECTIONS_DATE, 0)
    # The blob is the index's length, then the index, then the records.
    return struct.pack("<I", len(index)) + index + record


def mine_sudoku_line(seed):
    """A made-up Mine Sudoku puzzle line: a mine layout with 3 in every row, column and box,
    shuffled within its bands and stacks, with some of its clues shown. Only for screenshots, so
    it isn't checked for a single answer."""
    rng = random.Random(seed)

    def mine(r, c):
        s = 3 * (r % 3) + r // 3
        return (c + s) % 9 < 3

    def order():
        bands = [0, 1, 2]
        rng.shuffle(bands)
        out = []
        for b in bands:
            inside = [0, 1, 2]
            rng.shuffle(inside)
            out += [3 * b + k for k in inside]
        return out

    rows, cols = order(), order()
    grid = [[mine(rows[r], cols[c]) for c in range(9)] for r in range(9)]
    clues = []
    answer = []
    for r in range(9):
        for c in range(9):
            answer.append("O" if grid[r][c] else ".")
            if grid[r][c] or rng.random() > 0.2:
                clues.append(".")
                continue
            n = sum(grid[rr][cc] for rr in range(max(0, r - 1), min(9, r + 2))
                    for cc in range(max(0, c - 1), min(9, c + 2)) if (rr, cc) != (r, c))
            clues.append(str(n))
    return "puzzle-%d\tlime\t%s\t%s\t{}" % (seed, "".join(clues), "".join(answer))


def mine_sudoku_file(level, count):
    lines = ["# Made up for PocketPlay's screenshots", ""]
    lines += [mine_sudoku_line(1000 * level + k) for k in range(1, count + 1)]
    return "\n".join(lines) + "\n"


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "wordle-answers"), "wb") as f:
        f.write(WORDLE_ANSWER.encode("ascii") * WORDLE_DAYS)
    with open(os.path.join(out, "wordle-words"), "wb") as f:
        f.write("".join(sorted(WORDLE_WORDS)).encode("ascii"))
    with open(os.path.join(out, "connections-pack"), "wb") as f:
        f.write(connections_pack())
    with open(os.path.join(out, "pocketbgg-list"), "wb") as f:
        f.write(pocketbgg_list())
    with open(os.path.join(out, "pocketbgg-plays"), "wb") as f:
        f.write(pocketbgg_plays())
    games = os.path.join(ROOT, "src", "games")
    lastpiece = os.path.join(out, "card", "lastpiece")
    thinkalike = os.path.join(out, "card", "thinkalike")
    os.makedirs(lastpiece, exist_ok=True)
    os.makedirs(thinkalike, exist_ok=True)
    shutil.copy(os.path.join(games, "lastpiece", "example.txt"), os.path.join(lastpiece, "beginner.txt"))
    shutil.copy(os.path.join(games, "lastpiece", "example-solutions.txt"), os.path.join(lastpiece, "beginner-solutions.txt"))
    shutil.copy(os.path.join(games, "thinkalike", "questions.txt"), os.path.join(thinkalike, "questions.txt"))
    minesudoku = os.path.join(out, "card", "minesudoku")
    os.makedirs(minesudoku, exist_ok=True)
    for level, key in enumerate(["easy", "med"]):
        with open(os.path.join(minesudoku, "lime-%s-V1.tsv" % key), "w") as f:
            f.write(mine_sudoku_file(level, 24))


main()
