# Akari

Put bulbs on the white squares until every one is lit, without any bulb shining on another. There are 90 boards in three sizes, and each has one solution.

## Screenshot

<img src="screenshot.png" alt="Akari being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- A bulb lights its own square, and its row and column in every direction as far as the next black square or the edge.
- Every white square must be lit.
- No bulb may shine on another bulb.
- A number on a black square is how many bulbs touch its four sides. Corners don't count. A black square with no number can have any number of bulbs beside it.

**Sizes:**

| Size | Boards |
|---|---|
| `6X6` | 30 |
| `8X8` | 30 |
| `10X10` | 30 |

## Getting around

- Tap a white square for a bulb, again for a dot (your note that no bulb goes there), and once more to clear it. Black squares take nothing.
- Unlit squares are grey, so the board is done when it's white.
- A bulb that another bulb can see loses its black centre and gets a bar through it, and the line under the board says so.
- `UNDO` takes back the last tap. `RESTART` clears the board.
- `NEXT`, or the Down button, goes to the next board, and the Up button to the one before. Both wrap round at the ends. Only the board on screen keeps its marks, so moving away from one starts it fresh.
- `MORE` lists the three sizes with how many of each you've solved. Tap one to play it, at the board you were on there. It also has `PREVIOUS` and `HOW TO PLAY`.
- Once it's solved, the capsule turns black and the board stays as it is: `NEXT` for another.
- A board you've solved before has a tick at the right of the capsule when you come back to it.
- `BACK` returns to the board from a page, or to the home page from the board.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `akari` | The size you're on, your place in every size, which boards you've solved, and the bulbs and dots on the board. Written on every tap, so sleep or a flat battery brings back the same board. `UNDO` starts empty after a sleep. |

## Credits

Ported from davozola's fork of CrossPlay, with its rules and boards copied unchanged, and modified for PocketPlay, under the MIT licence (`LICENSE-davozola-crossplay.txt`). The home-page icon is Lucide's `lightbulb` (ISC).
