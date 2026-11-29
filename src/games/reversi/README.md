# Reversi

Trap the other colour between two of yours and turn it over, against the computer at four levels, a second player on the same screen, or a second Sticky nearby.

## Screenshot

<img src="screenshot.png" alt="Reversi being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- The board starts with two black and two white stones in the middle. Black moves first.
- Put a stone where it traps at least one line of the other colour, across, up or diagonally, between it and another of your stones. Every stone trapped turns over to your colour.
- With nowhere to go, you pass, and the other side moves again. When neither side can move, the game ends.
- Whoever has more stones at the end wins. The same number is a draw.

## Getting around

- **Menu:** your record against the level chosen, then four rows, each tapped to step through its choices:
  - `OPPONENT`: the computer at `EASY`, `MEDIUM`, `HARD` or `EXPERT`, or `TWO PLAYERS` taking turns on one Sticky.
  - `BOARD`: `8 BY 8` or `6 BY 6`.
  - `YOU PLAY`: `BLACK, FIRST` or `WHITE`. Grey with two players, where it doesn't matter.
  - `SHOW MOVES`: `YES` puts a small dot on every square the side to move can play.

  `PLAY` starts a game. While one is unfinished, `RESUME` and `NEW GAME` take its place, and `RESUME` sets the rows back to that game's choices. `PLAY NEARBY` plays a second Sticky (below).
- **Board:** tap a square to play there. A square that traps nothing does nothing. The last stone played has a dot in the other ink. Under the board are each side's stones, with the side to move underlined, and the status says whose move it is, or who has to pass.
- **The computer** plays a moment after you, so you can see your move land first. `EXPERT` thinks six moves ahead, and plays the last eight squares out exactly, so it can take a few seconds.
- `UNDO` takes back your last move, and the computer's answer with it. Between two players it takes back the last move. It goes back as far as the first move, and is grey on the computer's turn and once the game has ended.
- `NEW GAME` starts again straight away with the menu's choices. At the end it reads `PLAY AGAIN`, and the status turns solid with the result.
- `BACK` in the header goes from the board to the menu, and from the menu to the home page.

## Playing nearby

Tap `PLAY NEARBY` on two Stickies near each other. They find each other over the radio, with no Wi-Fi network or setup, and a coin toss picks who moves first.

- **Black and the board:** whoever moves first plays black, on their own `BOARD` choice. The other Sticky shows `WAITING FOR THE FIRST MOVE` until that move arrives, then the board appears at that size.
- **Your turn:** your stone isn't sent when you place it. It goes down, turns the stones it traps, and sits in a grey frame.
- **SUBMIT:** sends the move, and the other player sees it arrive. If they'd have no move after yours, you move again first (`THEY CAN'T MOVE: GO AGAIN`), and both moves go together.
- **UNDO:** before you submit, `UNDO` takes back your unsent stones, so a mis-tap costs nothing. Moves already sent can't be undone.
- **Move dots:** they show on your turn only, if `SHOW MOVES` is on.
- **Another game:** after a game both are asked to play again, and whoever didn't move last goes first, as black.
- **Leaving:** `BACK` leaves the match and tells the other Sticky.
- **What's kept:** nearby games aren't counted in the record, and a match isn't saved. Your own game against the computer is kept for later.
- **Who you can play:** only another PocketPlay, because CrossPlay has no Reversi.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `reversi` | The game in play: who it's against, the board size, your colour, and every move from the start, which is how `UNDO` reaches the first move. Written after every move, so sleep or a flat battery brings you back to it, and erased when the game ends. |
| `reversi-record` | The menu's choices, and wins, losses and draws against each level of the computer. Games between two players aren't counted. |

## Credits

Copied from davozola's fork of CrossPlay (Reversi, its rules, opponent and test) and modified for PocketPlay, under the MIT licence (`LICENSE-davozola-crossplay.txt`). The home-page icon is the fork's too.
