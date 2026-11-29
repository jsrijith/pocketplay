# Checkers

English draughts on an eight by eight board, against the computer or another Sticky nearby.

## Screenshot

<img src="screenshot.png" alt="Checkers being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- Each side starts with twelve men on the dark squares of the three rows nearest them. You play the outlined pieces and go first. The computer plays the solid ones.
- A man steps one square diagonally forward, and jumps an enemy piece diagonally forward into the empty square beyond, taking it. Men never move backwards.
- If you can take, you must. When a piece can jump again from where it lands, it carries on, and the whole chain is one move.
- A man that reaches the far row is crowned a king and stops there, even mid-chain. A king, with a ring in the middle, moves and jumps one square in any diagonal direction.
- You win when the other side can't move, because its pieces are all taken or blocked.
- Forty moves each with nothing taken and no man moved is a draw.

## Getting around

- **Menu:** games played and won, the last game's final board, `PLAY`, `PLAY NEARBY` and `HOW TO PLAY`. While a game is unfinished, it shows `RESUME` and `NEW GAME` instead of `PLAY`.
- **Board:** the pieces that can move have corner marks. Tap one to pick it up, framed, and dots show where it can land, with marks on the pieces each landing takes. Tap a dot to move, another piece to pick that one instead, or anywhere else on the board to put it down. When you must take, only the pieces that can take are marked, and the status reads `YOU MUST TAKE`. Under the board are the pieces each side has left.
- **Result:** the pieces each side had left and the final board, then `PLAY AGAIN` or `DONE`.
- **How to play:** three pages. `NEXT` turns them and `GOT IT` returns to the menu. The Down button also steps forward and Up steps back.
- `BACK` in the header goes from the board, result or how to play to the menu, and from the menu to the home page.

## Playing nearby

Tap `PLAY NEARBY` on two Stickies near each other. They find each other over the radio, with no Wi-Fi network or setup, and a coin toss picks who plays the outlined pieces and goes first. Each board is drawn from its own player's end. After a game both are asked to play again, and whoever didn't make the last move goes first. `BACK` leaves the match and tells the other device. A match isn't saved, and your own game against the computer is kept for later. It can also play CrossPlay's Checkers.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `checkers` | The game in play against the computer. Written after every move, so sleep or a flat battery brings you back to it, and erased when the game ends. |
| `checkers-record` | Wins, losses and draws, nearby games included, and the last game's final board. |

## Credits

Copied from CrossPlay and modified for PocketPlay, under the MIT licence (`LICENSE-CrossPlay.txt`).
