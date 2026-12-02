# Knucklebones

A dice game against the computer or another Sticky nearby, on two 3x3 grids facing each other. Fill your grid with the dice that score most, and knock the other player's dice out.

## Screenshot

<img src="screenshot.png" alt="Knucklebones being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- Each turn a die is rolled, and you drop it into one of your three columns that still has room.
- A column scores each value as value × count × count, so three 4s are worth 36, not 12. Dice that multiply are drawn inverted.
- Placing a value knocks every die of that value out of the other player's facing column.
- The match ends the moment either grid fills, and the higher total wins.

## Getting around

- **Menu:** matches played and won, the grids the last match ended on with your win, loss and draw tally, `PLAY`, `PLAY NEARBY` and `HOW TO PLAY`. While a match is unfinished, it shows `RESUME` and `NEW GAME` instead of `PLAY`.
- **Board:** the other player's grid is at the top on a grey ground, and yours is below, with the die and both totals between them. On your roll, brackets mark the columns you can drop into. The computer places its die straight after yours.
- **Result:** who won and the score, then `PLAY AGAIN` or `DONE`.
- `BACK` in the header goes from the board, result or how to play to the menu, and from the menu to the home page.

## Playing nearby

Tap `PLAY NEARBY` on two Stickies near each other. They find each other over the radio, with no Wi-Fi network or setup, and a coin toss picks who goes first. Your own grid is at the bottom on each. When a grid fills, the board stays up for a moment saying who won, then both are asked to play again, and whoever didn't place the last die goes first. `BACK` leaves the match and tells the other device. A match isn't saved, and your own match against the computer is kept for later.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `knucklebones` | The match in play against the computer. Written after every placement, so sleep or a flat battery brings you back to it, and erased when the match ends. |
| `knucklebones-record` | Wins, losses and draws, nearby matches included, and the grids the last match ended on. |

## Credits

Copied from CrossPlay and modified for PocketPlay, under the MIT licence (`LICENSE-CrossPlay.txt`). The icon is from Lucide (ISC licence).
