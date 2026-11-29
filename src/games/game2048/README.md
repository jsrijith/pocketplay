# 2048

Slide the tiles on a 4x4 board, merging equal ones, until one reads 2048.

## Screenshot

<img src="screenshot.png" alt="2048 being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- Swipe left, right, up or down, and every tile slides as far as it can that way.
- Two equal tiles that meet merge into one of twice the value, which is added to your score. A tile merges only once a move, and the pair nearest the edge you swiped towards merges first.
- After every move that changes the board, a 2 (nine times in ten) or a 4 appears in an empty square.
- Reach a 2048 tile to win. A message says so once, and you can keep going for a bigger tile.
- The game is over when the board is full and no two neighbours are equal.

Bigger tiles have heavier outlines, and from 128 up a small square in the corner (a second from 1024).

## Getting around

- Swipe anywhere on the screen to move. The Up and Down buttons slide the tiles up and down too.
- `NEW` asks before throwing a game away: `YES` starts a new one, `NO` goes back to the board. Once a game is over, `NEW` starts the next straight away.
- `BACK` in the header returns to the home page. The game is kept, so you can finish it later.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `game2048` | The board and score of the game in play. Written on every move, and erased when the game is over. |
| `game2048-stats` | Your best score. |

## Credits

Translated from Omer Faruk Inel's 2048 in touch-licorice-apps, which follows CPR-vCodex's Game2048, and modified for PocketPlay, under the MIT licence (`LICENSE-licorice.txt`).
