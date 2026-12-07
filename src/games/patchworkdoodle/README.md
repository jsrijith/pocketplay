# Patchwork Doodle

Holds the cards for Patchwork Doodle. Everyone draws on their own sheet with the game's own pencils and keeps their own score; the device only deals the cards and rolls the die. It's drawn sideways: hold the device with the USB edge at the top.

- **Starter deck:** 10 cards, S01 to S10, each a patch of 7 squares.
- **Play deck:** 30 cards, P01 to P30, patches of 1 to 6 squares.

Each card shows its number, as printed on the paper card, and its patch in solid black.

## Screenshot

<img src="screenshot.png" alt="Patchwork Doodle being played on PocketPlay" width="400">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Getting around

- **Starter patches:** each tap of `DEAL`, or the Down button, turns over one starter card. Pass the device round and deal once per player: no card comes up twice, so everyone starts with a different patch. `SHUFFLE` puts every starter card back in a new order.
- **Starting play:** `START` shuffles the play deck and lays out 8 cards in two rows of four. The marker, a pawn, stands before the first card.
- **Rolling:** `ROLL` throws a die with two 1s, two 2s and two 3s, and moves the marker that many cards on, counting left to right along the top row, then the bottom row, and back to the first card after the eighth. Empty places don't count. The card it lands on gets a thick frame, and everyone draws that patch.
- **Removing:** `REMOVE` takes the framed card off the table. Its place stays empty, and the marker stands in it, so the next roll counts on from there. `ROLL` is greyed until the framed card is removed. The Down button does whichever comes next: roll, remove or start the next round.
- **Rounds:** rounds 1 and 2 end when 2 cards are left, and round 3 when 3 are left. `NEXT ROUND` then moves the 2 cards left to the first two places, lays 6 new cards after them, and puts the marker back before the first card. The band shows the round, and the line under it how many cards are on the table.
- **The end:** after round 3 the line turns black with `GAME OVER`. Twenty of the thirty play cards have been used.
- **Starting over:** `NEW` shuffles both decks and goes back to the starter deck. During a game it asks first by changing to `SURE?`, and a tap anywhere else takes that back.
- **Leaving:** `BACK` returns to the home page. The game is kept.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `patchworkdoodle` | Both decks' order and how far into each you are, the round, the cards on the table, the marker and the last roll, saved on every deal, roll and removal, so sleep or a flat battery brings back the same table. Erased when the game ends, so the next visit starts a new game. |

## Credits

A companion for Patchwork Doodle, by Uwe Rosenberg and Lookout Games. The icon is Lucide's scissors (ISC licence).
