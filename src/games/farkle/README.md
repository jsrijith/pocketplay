# Farkle

The dice game of pushing your luck, for two players passing one Sticky between turns, or on two Stickies nearby. Roll six dice, set aside the ones that score, then roll the rest for more or bank what you have, before a roll with nothing in it takes the turn's points away. The first to 10,000 wins.

## Screenshot

<img src="screenshot.png" alt="Farkle being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- On your turn, roll all six dice. Set aside at least one scoring die, then either roll the rest or bank the turn's points.
- A roll with nothing to set aside is a **Farkle**: you lose the points from that turn, and it's the other player's go.
- Set aside all six and you roll all six again: **hot dice**. You must roll them before you can bank.
- Your first bank must be **500 or more** in one turn, to get on the board. After that, bank any amount.
- The first player to bank **10,000** gives the other player one last turn. Then the higher score wins, and equal scores are a draw.

**Scoring:** only the dice set aside together from one roll count together, and every die you set aside must score. Six dice that can be read two ways score the better: four 1s and two 5s are a four of a kind and a pair, 1,500, not 1,000 and 100.

| Dice | Points |
|---|---|
| A 1 | 100 |
| A 5 | 50 |
| Three of a kind | 100 times the face, so three 4s are 400, and three 1s 300 |
| Four of a kind | 1,000 |
| Five of a kind | 2,000 |
| Six of a kind | 3,000 |
| 1, 2, 3, 4, 5, 6 | 1,500 |
| Three pairs | 1,500 |
| Four of a kind and a pair | 1,500 |
| Two triplets | 2,500 |

## Getting around

- **Menu:** `PLAY NEARBY`, then `NEW GAME`, or `RESUME` and `NEW GAME` while a game is unfinished, with both scores and whose turn is next. `NEW GAME` then asks before throwing the unfinished game away. Under it is the record: games played, each player's wins, the best single turn and the best winning score. `HOW TO PLAY` has the rules on one page and the scoring, drawn as dice, on the next: `SCORING`, or the Down button, turns to it, and Up turns back.
- **Board:** both scores at the top, the player whose turn it is framed, and `NOT ON BOARD` until a first bank. The line under them shows the turn's points, and what the dice you've chosen add.
- Tap a die to choose it, and again to let it go. A chosen die is framed. A die that can't score in this roll is greyed and can't be chosen. The line above the buttons says if the chosen dice don't all score, or if the turn is still under 500 for a first bank.
- `ROLL`, or the Down button, sets the chosen dice aside and rolls the rest. Down also starts the next player's turn, as `PLAYER 2: ROLL` does, and does nothing while `ROLL` is greyed. The dice set aside this turn are shown small under the board, as `KEPT`. `BANK` adds the turn to your score. Each is greyed when it can't be used.
- When a turn ends, the line under the scores turns black: `PLAYER 1 BANKS 1,450` or `FARKLE! PLAYER 2 LOSES 650`. Pass the Sticky, and the next player taps `PLAYER 2: ROLL`. On the last turn, the line says the score to beat.
- **Result:** who won, both scores, how the last turn went, and the record. `PLAY AGAIN` or `DONE`.
- `BACK` in the header goes from the board, result or how to play to the menu, and from the menu to the home page. The game is kept, so you can finish it later.

## Playing nearby

Tap `PLAY NEARBY` on two Stickies near each other. They find each other over the radio, with no Wi-Fi network or setup, and a coin toss picks who rolls first. The scores say `YOU` and `THEM`. Your rolls and choices stay on your Sticky until your turn ends. Then the whole turn arrives on the other Sticky at once, with the dice you finished on, the dice you set aside, and `THEY BANK 750` or `FARKLE!`. While they play, the button reads `THEIR TURN`. When the game ends, both are asked to play again, and whoever didn't take the last turn rolls first. `BACK` leaves the match and tells the other device. A match isn't saved and doesn't go on the record, and your game on this Sticky is kept for later.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `farkle.sav` | The game in progress: both scores, the dice, and the turn so far. Written after every roll, choice and bank, so sleep or a flat battery brings back the same dice. Erased when the game ends. |
| `farkle-record.sav` | Games played, each player's wins and draws, the best single turn, and the best winning score. |

## Credits

An original game for PocketPlay, with the boxed game's scoring, after Press-Play-On-Tape's [Farkle](https://github.com/Press-Play-On-Tape/Farkle) for the Arduboy and gsfellis's [farkle](https://github.com/gsfellis/farkle), whose race to 10,000 it follows. No code is copied from either. The icon is Lucide's dice-6 (ISC licence).
