# Code Breaker

The Sticky hides a code of shapes. Crack it before you run out of rows.

## Screenshot

<img src="screenshot.png" alt="Code Breaker being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- The code is a row of shapes: a disc, a square, a triangle or a diamond, each solid or hollow.
- After each guess, the dots beside it score it: a solid dot for every shape in the right place, and a hollow dot for every right shape in the wrong place. The dots don't say which shapes they mean.
- A shape that's in the code once scores once, however many times you guess it.
- Guess the whole code before the rows run out to crack it.

| Mode | Code | Shapes | Repeats | Rows |
|---|---|---|---|---|
| Easy | 4 | 6 | No | 10 |
| Classic | 4 | 6 | Yes | 10 |
| Hard | 5 | 8 | Yes | 12 |

## Getting around

- The menu has a row for each mode, with games won of games played and the average guesses a win took. Tap one to start a new code. `CONTINUE` goes back to a game you left.
- Tap a shape at the bottom to put it in the next empty slot of the framed row. Tap a shape in the row to take it back. `CLEAR` empties the row.
- `GUESS` scores the row once it's full. In Easy, a shape already in the row is greyed, since the code has no repeats.
- The band shows which row you're on. When the game ends, the code is shown at the top: `CRACKED`, or `THE CODE` if the rows ran out. `NEW GAME` starts another in the same mode, and `MENU` goes back.
- `HOW TO PLAY` has three pages. Tap `NEXT`, or use Up and Down.
- `BACK` returns to the menu, or from the menu to the home page.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `codebreaker` | The game being played: the code, your guesses and the row you're making. Written on every tap, so sleep or a flat battery brings back the same board, and erased when the game ends. |
| `codebreaker-stats` | Each mode's games played, games won and the guesses those wins took. |

## Credits

Ported from the Mastermind game in [davozola's CrossPlay fork](https://github.com/davozola/crossplay) and modified for PocketPlay, under the MIT licence (`LICENSE-davozola-crossplay.txt`). The home-page icon is Lucide's `shapes` (ISC).
