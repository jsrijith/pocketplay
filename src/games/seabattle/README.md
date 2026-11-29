# Sea Battle

Hide five ships on a 10x10 grid, then take turns firing at the other side's, against the computer or another Sticky nearby.

## Screenshot

<img src="screenshot.png" alt="Sea Battle being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- Each side has five ships: a carrier (5 squares), a battleship (4), a cruiser (3), a submarine (3) and a destroyer (2), each lying across or down, none touching another's squares.
- You take turns firing at one square of the other side's water. A hit doesn't earn another shot.
- You're told when a shot hits or misses, and when it sinks a ship, which is named. You're never told how damaged a ship is.
- Sink all five of the other side's ships to win.

## Getting around

- **Menu:** games played and won, your current run of wins, and a picture of your shots in the game you'd go back to or the last one finished: rings for shots, solid for ships sunk. `PLAY` starts a game, or `RESUME` and `NEW GAME` while one is unfinished, and `PLAY NEARBY` plays another Sticky.
- **Your fleet:** your ships start in a random layout. Tap a ship, or its name below the grid, to pick it up, then tap a square to move its front there. Tap the held ship again to turn it: at an edge it slides back to fit. `SHUFFLE` deals a new layout and `READY` sets the fleet down.
- **Playing:** the big grid is their water. Tap a square to aim, then tap it again or `FIRE AT` to fire. A ring is a miss, a black square a hit, and a ship goes solid once sunk. Your own fleet is the small grid, beside the names of their ships, which go black as they sink. The line under the header says what the last shot did. When the game ends, their whole fleet is shown, and `PLAY AGAIN` starts the next.
- `BACK` in the header goes to the menu, and from the menu to the home page. A fleet you're still arranging isn't kept.

## Playing nearby

Tap `PLAY NEARBY` on two Stickies near each other. They find each other over the radio, with no Wi-Fi network or setup. Both arrange their fleets at once, and a coin toss picks who fires first. After a game both are asked to play again, and the loser fires first. `BACK` leaves the match and tells the other device. A match isn't saved, and your own game against the computer is kept for later. It can also play CrossPlay's Battleship.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `seabattle` | The game in play against the computer, once both fleets are set. Written after every shot, so sleep or a flat battery brings you back to it, and erased when the game is won. |
| `seabattle-record` | Games played and won, your run of wins, nearby games included, and your shots in the last game, for the menu. |

## Credits

Copied from CrossPlay's Battleship and modified for PocketPlay, under the MIT licence (`LICENSE-CrossPlay.txt`).
