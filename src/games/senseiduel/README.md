# Sensei Duel

The move cards for a game of [Onitama](https://boardgamegeek.com/boardgame/160477/onitama), played with your own board and pieces. Both decks, the base game's 16 cards and the expansion's 16, are shuffled together, and five are dealt: two to each player and one common card. On your turn you move a piece on the board with one of your cards, then swap that card for the common card. Sensei Duel keeps the cards; the board, the pieces and who wins stay on the table.

## Screenshot

<img src="screenshot.png" alt="Sensei Duel being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Getting around

- **Where it sits:** lay the Sticky flat between the two players. PLAYER 1 sits at the bottom and reads their half the right way up. PLAYER 2 sits across the table, and their half is drawn upside down so it faces them.
- **The cards:** each card shows its name and a 5 x 5 grid: the black square is your piece, and the grey squares are where it can move. The top of the grid is the far side of the board from you, as on the printed cards.
- **The cards' colours:** every card is red or blue, shown by a small square beside its name: solid for red, outlined for blue.
- **The deal:** `DEAL` on the first screen deals five cards. Then either player taps `RED PIECES` or `BLUE PIECES` on their own side, for the colour of their pieces, and the other player has the other colour. Whoever's colour matches the common card goes first: their side says `RED: YOU START` or `BLUE: YOU START`.
- **A turn:** each side shows its colour, and the player to move has `YOUR TURN` beside it, such as `RED: YOUR TURN`. Tap the card you moved with: it gets a thick frame, and tapping it again lets it go. Then `SWAP` on your side puts it in the middle and gives you the common card, and the turn passes. The other player's cards and `SWAP` don't answer until it's their turn.
- **The common card** in the middle always faces the player to move, who takes it with their next `SWAP`.
- **UNDO** takes back the last swap, card and turn both, as far back as the deal. One more `UNDO` there asks the colours again, in case someone tapped the wrong one.
- **END** asks `END THIS GAME?`. `YES` goes back to the first screen to deal again, and `NO` carries on.
- **BACK** returns to the home page, or cancels `END THIS GAME?`.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `senseiduel` | The five cards, who has which colour, whose turn it is, and the swaps so far for `UNDO`. Written on every change, so sleep or a flat battery brings back the same game, and erased when you end it. |

## Credits

Sensei Duel deals the move cards of [Onitama](https://boardgamegeek.com/boardgame/160477/onitama), a two-player game by Shimpei Sato published by Arcane Wonders: its rules, its board and pieces, and the moves on its cards are theirs. You need a copy of the game to play. This project isn't affiliated with either, and its card drawings are its own.
