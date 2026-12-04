# Knight's Tour

Move a chess knight so that it visits every square of the board exactly once, on 6x6 or 8x8.

## Screenshot

<img src="screenshot.png" alt="Knight's Tour being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- A knight jumps two squares one way and one square across, an L shape.
- It may never land on a square it has visited before.
- The tour is complete when every square has been visited. It ends early if the knight has nowhere left to go.

There's no 5x5: a full tour there can't start from every square.

## Getting around

- Tap any square to place the knight. After that, the squares it can jump to carry a ring: tap one to jump.
- Visited squares show their move number, and the knight stands on the square it's on.
- `HINT` frames the jump Warnsdorff's rule suggests, the one with the fewest jumps onward. Following it usually completes the tour.
- `UNDO` takes back the last move, even after the knight is stuck. `NEW` clears the board.
- When the knight has nowhere to go, the capsule turns black: `TOUR COMPLETE!` or `STUCK AT` how far it got.
- `MORE` lists 6X6 and 8X8 with your best and your complete tours on each. Tap a size to start an empty board of it. It also has `HOW TO PLAY`.
- `BACK` returns to the board from a page, or to the home page from the board.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `knightstour` | The size you're on, the knight's path on the board, and your best and complete tours on each size. Written on every move, so sleep or a flat battery brings back the same board. |

## Credits

Translated from Omer Faruk Inel's Knight's Tour in touch-licorice-apps and modified for PocketPlay, under the MIT licence (`LICENSE-licorice.txt`). The knight and the home-page icon are Lucide's `chess-knight` (ISC).
