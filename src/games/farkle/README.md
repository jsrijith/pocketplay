# Farkle

The dice game of pushing your luck, for two players passing one Sticky between turns. Roll six dice, set aside the ones that score, then roll the rest for more or bank what you have, before a roll with nothing in it takes the turn's points away. The first to 10,000 wins.

## Screenshot

<img src="screenshot.png" alt="Farkle being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- On your turn, roll all six dice. Set aside at least one scoring die, then either roll the rest or bank the turn's points.
- A roll with nothing to set aside is a **Farkle**: you lose the points from that turn, and it's the other player's go.
- Set aside all six and you roll all six again: **hot dice**. You must roll them before you can bank.
- Your first bank must be **500 or more** in one turn, to get on the board. After that, bank any amount.
- The first player to bank **10,000** gives the other player one last turn. Then the higher score wins, and equal scores are a draw.

**Scoring:** only the dice set aside together from one roll count together, and every die you set aside must score.

| Dice | Points |
|---|---|
| A 1 | 100 |
| A 5 | 50 |
| Three of a kind | 100 times the face, and three 1s 1,000 |
| Four, five or six of a kind | three of a kind's points × 2, × 4 or × 8 |
| 1, 2, 3, 4, 5, 6 | 1,500 |
| Three pairs | 750 |

## Getting around

- **Menu:** `NEW GAME`, or `RESUME` and `NEW GAME` while a game is unfinished, with both scores and whose turn is next. `NEW GAME` then asks before throwing the unfinished game away. Under it is the record: games played, each player's wins, the best single turn and the best winning score. `HOW TO PLAY` has the rules.
- **Board:** both scores at the top, the player whose turn it is framed, and `NOT ON BOARD` until a first bank. The line under them shows the turn's points, and what the dice you've chosen add.
- Tap a die to choose it, and again to let it go. A chosen die is framed. A die that can't score in this roll is greyed and can't be chosen. The line above the buttons says if the chosen dice don't all score, or if the turn is still under 500 for a first bank.
- `ROLL` sets the chosen dice aside and rolls the rest. The dice set aside this turn are shown small under the board, as `KEPT`. `BANK` adds the turn to your score. Each is greyed when it can't be used.
- When a turn ends, the line under the scores turns black: `PLAYER 1 BANKS 1,450` or `FARKLE! PLAYER 2 LOSES 650`. Pass the Sticky, and the next player taps `PLAYER 2: ROLL`. On the last turn, the line says the score to beat.
- **Result:** who won, both scores, how the last turn went, and the record. `PLAY AGAIN` or `DONE`.
- `BACK` in the header goes from the board, result or how to play to the menu, and from the menu to the home page. The game is kept, so you can finish it later.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `farkle.sav` | The game in progress: both scores, the dice, and the turn so far. Written after every roll, choice and bank, so sleep or a flat battery brings back the same dice. Erased when the game ends. |
| `farkle-record.sav` | Games played, each player's wins and draws, the best single turn, and the best winning score. |

## Credits

An original game for PocketPlay, after the rules of Press-Play-On-Tape's [Farkle](https://github.com/Press-Play-On-Tape/Farkle) for the Arduboy, whose scoring it uses, and gsfellis's [farkle](https://github.com/gsfellis/farkle), whose race to 10,000 it follows. No code is copied from either. The icon is Lucide's dice-6 (ISC licence).
