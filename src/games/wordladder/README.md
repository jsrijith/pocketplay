# Word Ladder

Lewis Carroll's doublets, 730 of them to play in order: change the start word into the target one letter at a time, and every step must be a word. COLD, CORD, CARD, WARD, WARM.

## Screenshot

<img src="screenshot.png" alt="Word Ladder being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- Change one letter at a time. Each new word must be in the word list, and no word can be used twice.
- The ladder is solved when the newest word is the target.
- **Par** is the length of the shortest ladder. Fewer steps than par is impossible; more is fine.

## Puzzles

There are 730 ladders, built in, so nothing is downloaded. They're numbered, and you play them in order, starting with ladder 1. Most have four letters, and every third has five. Each shortest ladder is 4 to 6 steps.

A ladder you've solved gets a tick at the right of the line at the top, and keeps it when you play it again.

## Getting around

- Tap a letter of the newest word to frame it, or move the frame with the Up and Down buttons. Then tap its new letter on the keys.
- If the result is a word, it joins the ladder. If not, the line under the ladder says why, such as `QLEE IS NOT IN THE WORD LIST.`
- Letters already where the target has them are underlined.
- `UNDO` takes back the last step, all the way to the start.
- `HINT` adds the next word of a shortest ladder from where you are, even if you've left the usual one. A step from a hint is labelled `HINT`, and the capsule counts them.
- When there are more steps than fit, the newest are shown and a row counts the rest.
- Once solved, the capsule turns black and shows your steps beside par, and `HINT` becomes `NEXT`, which opens the next ladder.
- `MENU` shows the ladder's number, its start and target, and how many of the 730 you've solved. It also has:
  - `PREVIOUS` and `NEXT`, to go to the ladder before or after, solved or not. You don't have to solve a ladder to move on.
  - `START OVER`
  - `ANSWER`, which shows a shortest ladder
  - `HOW TO PLAY`
- `BACK` returns to the board from a menu page, or to the home page from the board.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `wordladder` | The ladder you're on, with its steps and which came from hints, and which of the 730 you've solved. Written on every step, so sleep or a flat battery brings back the same ladder. Only the ladder on screen keeps its steps: one you leave opens fresh next time, with its tick if you solved it. |

## Credits

Translated from Omer Faruk Inel's Word Ladder in touch-licorice-apps, and modified for PocketPlay, which plays the ladders in order where the source gave one a day, under the MIT licence (`LICENSE-licorice.txt`). The puzzles and word lists are copied unchanged. They were built from Alan Beale's 12dicts (public domain), whose inflected forms come from Kevin Atkinson's AGID (`LICENSE-12dicts.txt`).
