# Slitherlink

Draw one closed loop along the lines between the dots, so that each number is how many of its square's sides the loop uses. There are 90 boards in three sizes, and each has one solution.

## Screenshot

<img src="screenshot.png" alt="Slitherlink being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- The loop runs between neighbouring dots, across or up and down.
- It's one single loop: it never crosses itself, never branches, and has no loose ends.
- A number says how many of the four sides of its square the loop uses. A square with no number may have any.

**Sizes:**

| Size | Boards |
|---|---|
| `6X6` | 30 |
| `8X8` | 30 |
| `10X10` | 30 |

## Getting around

- Tap between two dots for a line, again for a cross (your note that no line goes there), and once more to clear it. A tap goes to the nearest side of the square under your finger. The middle of a square is no side, and a tap just outside the board still finds its edge.
- A number with too many lines round it turns black, and the line under the board says so.
- `UNDO` takes back the last tap. `RESTART` clears the board.
- `NEXT`, or the Down button, goes to the next board, and the Up button to the one before. Both wrap round at the ends. Only the board on screen keeps its lines, so moving away from one starts it fresh.
- `MORE` lists the three sizes with how many of each you've solved. Tap one to play it, at the board you were on there. It also has `PREVIOUS` and `HOW TO PLAY`.
- Once it's solved, the capsule turns black and the board stays as it is: `NEXT` for another.
- A board you've solved before has a tick at the right of the capsule when you come back to it.
- `BACK` returns to the board from a page, or to the home page from the board.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `slitherlink` | The size you're on, your place in every size, which boards you've solved, and the lines and crosses on the board. Written on every tap, so sleep or a flat battery brings back the same board. `UNDO` starts empty after a sleep. |

## Credits

Ported from davozola's fork of CrossPlay, with its rules and boards copied unchanged, and modified for PocketPlay, under the MIT licence (`LICENSE-davozola-crossplay.txt`). The home-page icon is Lucide's `grip` (ISC), with a loop drawn along its dots.
