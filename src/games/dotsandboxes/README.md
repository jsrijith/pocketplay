# Dots and Boxes

Take turns drawing lines between dots, and claim every square you close, against the computer at three levels or a second player on the same screen.

## Screenshot

<img src="screenshot.png" alt="Dots and Boxes being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- The board is a grid of dots. On your turn, draw one line joining two dots next to each other, across or down.
- Draw the fourth side of a square and it's yours, and you draw again. A line can close two squares at once.
- The game ends when every line is drawn. Whoever owns more squares wins. The same number is a draw.

## Getting around

- **Menu:** your record against the level chosen, then three rows, each tapped to step through its choices:
  - `OPPONENT`: the computer at `EASY`, `MEDIUM` or `HARD`, or `TWO PLAYERS` taking turns on one Sticky.
  - `BOARD`: `4 BY 4`, `5 BY 5`, `6 BY 6` or `3 BY 3` squares.
  - `FIRST LINE`: `YOU` or `COMPUTER`, or with two players, `PLAYER 1` or `PLAYER 2`.

  `PLAY` starts a game. While one is unfinished, `RESUME` and `NEW GAME` take its place, and `RESUME` sets the rows back to that game's choices.
- **Board:** the dotted lines are the ones still free. Tap one, or near it, to draw it. The last line drawn is heavier, so you can see where the computer went. Your squares, or player 1's, are solid, and the computer's, or player 2's, are grey. Under the board are each side's squares, with the side to draw underlined, and the status says whose line it is.
- **The computer** draws a moment after you, and again after each square it closes, so you can follow every line.
- `UNDO` takes back your last line, and the computer's lines after it. Between two players it takes back the last line. It goes back as far as the first line, and is grey on the computer's turn and once the game has ended.
- `NEW GAME` starts again straight away with the menu's choices. At the end it reads `PLAY AGAIN`, and the status turns solid with the result.
- `BACK` in the header goes from the board to the menu, and from the menu to the home page.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `dotsandboxes` | The game in play: who it's against, the board size, who drew first, and every line in order, which is how `UNDO` reaches the first line. Written after every line, so sleep or a flat battery brings you back to it, and erased when the game ends. |
| `dotsandboxes-record` | The menu's choices, and wins, losses and draws against each level of the computer. Games between two players aren't counted. |

## Credits

Copied from davozola's fork of CrossPlay (Dots and Boxes, its rules, opponent and test) and modified for PocketPlay, under the MIT licence (`LICENSE-davozola-crossplay.txt`). The home-page icon is the fork's too.
