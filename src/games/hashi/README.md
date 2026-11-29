# Hashi

Join the islands with bridges. Each island's number is how many bridges end there. There are 600 puzzles in three levels, and each has one solution you can reach by reasoning.

## Screenshot

<img src="screenshot.png" alt="Hashi being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- Bridges run straight, across or up and down, over open water between two islands.
- Two islands share one or two bridges at most.
- Bridges never cross each other.
- In the end, every island must be reached from every other.

**Levels:**

| Level | Board | Puzzles |
|---|---|---|
| `EASY 7X7` | 7 by 7, about 12 islands | 200 |
| `MEDIUM 9X9` | 9 by 9, about 19 islands | 200 |
| `HARD 11X11` | 11 by 11, about 27 islands | 200 |

Easy puzzles need only counting the bridges an island can still take. Medium ones also need the rule that a finished group of islands can't be closed off from the rest. Hard ones need one step of trial.

## Getting around

- Tap the water between two islands for one bridge, again for two, and again for none.
- Or tap an island, then another in line with it. Tap the same island again to let it go.
- A bridge that would cross another is refused, and the line under the board says so.
- A full island turns black. One with too many bridges gets a small cross.
- `UNDO` takes back the last change, and `RESTART` clears the board.
- `NEXT`, or the Down button, goes to the next puzzle, and the Up button to the one before. Both wrap round at the ends. Only the puzzle on screen keeps its bridges, so moving away from one starts it fresh.
- `MORE` lists the three levels with how many of each you've solved; tap one to play it, at the puzzle you were on there. It also has `PREVIOUS` and `HOW TO PLAY`.
- Once solved, the capsule turns black and the board stays as it is: `NEXT` for another.
- A puzzle you've solved before has a tick at the right of the capsule when you come back to it.
- `BACK` returns to the board from a page, or to the home page from the board.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `hashi` | The level you're on, your place in every level, which puzzles you've solved, and the bridges on the board. Written on every change, so sleep or a flat battery brings back the same board. `UNDO` starts empty after a sleep. |

## Credits

Translated from Omer Faruk Inel's Hashi in touch-licorice-apps, with its puzzles copied unchanged, and modified for PocketPlay, under the MIT licence (`LICENSE-licorice.txt`).
