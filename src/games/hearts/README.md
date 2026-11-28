# Hearts

The trick-taking card game, against three computer players. It's played in landscape: from the home page, turn the device a quarter-turn anticlockwise, so the USB edge is at the top.

## Screenshot

<img src="screenshot.png" alt="Hearts being played on PocketPlay" width="400">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

Standard Hearts, for four players. You sit at the bottom: West plays after you, then North, then East.

- **Points:** every heart you take costs one point, and the queen of spades costs 13, so 26 points go out every hand. **The lowest score wins**, and the game ends when anybody reaches 100.
- **Passing:** before each hand you pass three cards: left, then right, then across, then a hand with no pass, and round again. Everyone passes at once.
- **Tricks:** the two of clubs leads the first trick. You must follow the suit that was led if you can, and otherwise you can play anything. The highest card of the suit led takes the trick and leads the next one. Aces are high.
- **Two rules that catch people:**
  - You can't **lead** a heart until one has been played on another suit ("hearts are broken"), unless you hold nothing but hearts.
  - On the first trick you can't play a heart or the queen of spades, unless you hold nothing else.
- **Shooting the moon:** take all 26 points in one hand, and you score nothing while everyone else scores 26.

## Getting around

- **Menu:** says whether a game is in play and which hand it's on, your record (games, games won and your best place), and the scores of the game in play, or of the last game you finished.
  - `PLAY` starts a game, and `RESUME` returns to the one in play.
  - `NEW GAME` asks once (`DISCARD IT?`) before it throws the game in play away.
  - `TABLE: SHARP` / `TABLE: ROOKIE` chooses the computer players. A rookie plays its lowest card, throws away its highest when it can't follow suit, and never plans ahead. A sharp player counts what has gone, watches who has run out of a suit, guards against the queen, and stops anyone shooting the moon, or shoots it itself.
  - `RULES` opens four pages on how to play. `NEXT`, or the Up and Down buttons, turn them.
- **The table:** the players' scores down the left, each with the points they've taken this hand. The player whose turn it is has a heavy frame. The trick sits in the middle, with each card where its player sits, and the card winning it framed. The line under the table says what to do, and its right end says whether hearts are broken and whether the queen has been played.
  - **Passing:** tap three cards in your hand, and they show large on the table. Tap one again, in your hand or on the table, to take it back. A fourth tap replaces the first. Then tap `PASS`.
  - **Playing:** tap a card to play it. A grey card is one the rules won't let you play now, and tapping it says which rule. The computer players play one card at a time, and a finished trick stays on the table for a moment before it's taken in.
- **Between hands:** what each player scored in the hand, their totals with a bar towards 100, and who leads. `NEXT HAND` deals the next one. At the end it shows everyone's place, and `PLAY AGAIN` starts a new game.
- `BACK` in the header goes from the table or the rules to the menu, and from the menu to the home page.
- The game always opens on the menu, so after waking, tap `RESUME` to carry on. Cards picked to pass but not yet passed are put back.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `hearts` | The game in play: every hand, the trick on the table, the scores and the hand number. Written after every card and every pass, and erased when the game ends. |
| `hearts-record` | Games played and won, your best place, which computer players you chose, and the last finished game's scores. |

## Credits

Copied from CrossPlay and modified for PocketPlay, under the MIT licence (`LICENSE-CrossPlay.txt`). The icon is Lucide's heart (ISC licence).
