# Four Queens

Two players on one Sticky, or on two Stickies nearby, six queens each on a five by five board, racing to line up four.

## Screenshot

<img src="screenshot.png" alt="Four Queens being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- White has the outlined queens and black the solid ones. Black starts along the top edge and white along the bottom, alternating, with one more each at the ends of the middle row.
- On your turn, move one of your queens any distance along a row, a column or a diagonal, as a chess queen moves. It can't jump over another queen, land on one or take one: every queen stays on the board all game.
- Four of your own queens side by side in a row, a column or a diagonal wins at once.
- The same position a third time, with the same player to move, is a draw. So is reaching 200 moves without a line.
- You can never be left without a move. Walling in all six of a player's queens always puts four of the other side's in a line first, so that game has already been won.

## Getting around

- **Menu:** each side's wins and the draws, the last game's final board, `PLAY`, `PLAY NEARBY` and `HOW TO PLAY`. While a game is unfinished, it shows `RESUME` and `NEW GAME` instead of `PLAY`.
- **Board:** tap one of your queens to pick it up, framed, then tap the square it should slide to. Nothing marks where it can go: that's for you to see. Tap another of your queens to pick that one instead, the same queen to put it down, or a square it can't reach to let go. The last move is marked with a ring where the queen came from and corner marks where it went, so the player handed the Sticky can see it.
- Under the board, the status says whose move it is, and a line below gives the move number, or warns when the position on the board has already been seen twice.
- **Before the first move,** `SWAP` lets the other colour start, and the next game keeps that choice. After it, the same button is `UNDO`, which takes back moves one at a time, as far as the start. `NEW GAME` asks first, with `KEEP PLAYING` to go back.
- **When a game ends,** the winning four are framed and the status says who won or that it's a draw. `PLAY AGAIN` starts the next game and `DONE` goes to the menu.
- **How to play:** three pages. `NEXT` turns them and `GOT IT` returns to the menu. The Down button also steps forward and Up steps back.
- `BACK` in the header goes from the board or how to play to the menu, and from the menu to the home page.

## Playing nearby

Tap `PLAY NEARBY` on two Stickies near each other. They find each other over the radio, with no Wi-Fi network or setup, and a coin toss picks who plays white and moves first. The status says `YOUR MOVE` or `THEIR MOVE`, and the line under it which colour you play. A queen can only be picked up on your turn. There's no `UNDO`, because a move has already gone to the other Sticky, and `LEAVE` takes the place of `NEW GAME`, asking first once the game has moves in it. After a game both are asked to play again, and whoever didn't make the last move starts the next one, as white. `BACK` leaves the match and tells the other Sticky. A match isn't saved, and your own game on this Sticky is kept for later. Nearby games count in the same record of wins and draws.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `fourqueens` | The game in play, as its list of moves. Written after every move, so sleep or a flat battery brings you back to it, and erased when the game ends. |
| `fourqueens-record` | Games won by white and by black, games drawn, nearby games included, and the last game's final board. |

## Credits

An original PocketPlay game, played to the rules of a queens-only four-in-a-line game on a 5x5 board. The home-page icon is Lucide's `chess-queen` (ISC licence).
