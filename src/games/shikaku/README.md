# Shikaku

Cut the grid into rectangles, so that each one holds exactly one number and that number is its area. There are 90 boards in three sizes, and each has one solution.

## Screenshot

<img src="screenshot.png" alt="Shikaku being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- Every square of the grid belongs to one rectangle, and no two rectangles overlap.
- Each rectangle holds exactly one number.
- That number is how many squares the rectangle covers: a 6 can be 1 by 6, 2 by 3, 3 by 2 or 6 by 1.

**Sizes:**

| Size | Boards |
|---|---|
| `6X6` | 30 |
| `8X8` | 30 |
| `10X10` | 30 |

## Getting around

- Tap one corner of a rectangle, which gets corner brackets, then the opposite corner. Tapping the same square twice makes a 1 by 1.
- Or swipe from one corner to the other.
- A new rectangle takes away any it lands on. Tap a rectangle to take it away.
- A rectangle that holds one number and is that size turns grey, so what's left to cut stands out white.
- `UNDO` lets a waiting corner go first, then takes back the last change. `RESTART` clears the board.
- `NEXT`, or the Down button, goes to the next board, and the Up button to the one before. Both wrap round at the ends. Only the board on screen keeps its rectangles, so moving away from one starts it fresh.
- `MORE` lists the three sizes with how many of each you've solved. Tap one to play it, at the board you were on there. It also has `PREVIOUS` and `HOW TO PLAY`.
- Once it's solved, the capsule turns black and the board stays as it is: `NEXT` for another.
- A board you've solved before has a tick at the right of the capsule when you come back to it.
- `BACK` returns to the board from a page, or to the home page from the board.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `shikaku` | The size you're on, your place in every size, which boards you've solved, and the rectangles on the board. Written on every change, so sleep or a flat battery brings back the same board. `UNDO` starts empty after a sleep, and a corner waiting for its second isn't kept. |

## Credits

Ported from davozola's fork of CrossPlay, with its rules and boards copied unchanged, and modified for PocketPlay, under the MIT licence (`LICENSE-davozola-crossplay.txt`). The home-page icon is Lucide's `layout-dashboard` (ISC).
