# Polyomino Panic

Holds the two decks for Polyomino Panic, played on paper. Everyone draws their own grid and keeps their own score; the device only deals the cards.

- **Starter deck:** 13 cards, each a shape of 8 squares.
- **Game deck:** 40 cards, shapes of 1 to 7 squares.

Every shape is drawn in solid black. The paper cards' colours aren't shown.

## Screenshot

<img src="screenshot.png" alt="Polyomino Panic being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Getting around

- **Starting shapes:** each tap of `DEAL`, or the Down button, turns over one card from the starter deck. Pass the device round and deal once per player: no shape comes up twice, so everyone starts with a different one. The capsule counts them (`STARTER 2 OF 13`), and once all 13 are out it turns black with `ALL 13 DEALT` and `DEAL` greys out.
- **Shuffling:** `SHUFFLE` puts every starter card back in a new order, for a new set of players.
- **Starting play:** `START` turns over the first two cards of the game deck. You don't have to deal starters first, so a game without them can begin straight away.
- **Rounds:** each round shows two cards, one above the other, and each player plots one of them. `NEXT`, or the Down button, discards both and turns over the next two. The capsule shows the round (`ROUND 3`) and the line under the cards how many are left.
- **Second chance:** a player who can't fit either card taps `SC`. The next card from the deck fills the screen, just for them; they plot it if they can, then tap `DONE`, or press Down, to discard it and go back to the round's pair. Anyone else stuck taps `SC` for a card of their own. A second-chance card is gone for good, so it never comes up in a later round, and it shortens the game.
- **The end:** a round needs two cards, so the game ends once fewer than two are left: the capsule turns black with `GAME OVER`, the last pair stays on show, and `SC` and `NEXT` grey out. With no second chances that's after 20 rounds. You can stop sooner whenever you like.
- **The deck:** `DECK` shows every shape in the 40-card game deck on one screen, each once, with `x3` or `x2` on the shapes that more than one card has. It's the whole deck, not what's left in it. `CLOSE`, or the Down button, goes back to the round.
- **Starting over:** `NEW` shuffles both decks and goes back to the starter deck. It asks first by changing to `SURE?`, and a tap anywhere else takes that back.
- **Leaving:** `BACK` returns to the home page. The game is kept.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `polyominopanic` | Both decks' order and how far into each you are, the round, and any second-chance card on show, saved on every deal, round and second chance, so sleep or a flat battery brings back the same cards. Erased when the game ends, so the next visit starts a new game. |

## Credits

Inspired by Uwe Rosenberg's [Second Chance](https://boardgamegeek.com/boardgame/265683/second-chance). The icon is Lucide's blocks (ISC licence).
