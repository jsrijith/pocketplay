# Secret Keeper

A party game for 4 to 8 players around one Sticky. One of you knows a secret word and answers only yes or no. Find the word in five minutes, then work out who else knew it all along.

## Screenshot

<img src="screenshot.png" alt="Secret Keeper's Master card on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- **The roles:** one player is the **Master**, and knows the secret word. One other may be the **Insider**, who knows it too. Everyone else is a **Citizen**, and knows nothing.
- **The twist:** before the deal, one of the other roles is put back face down, unseen. If it was the Insider, there's no Insider this round, so one game in every few (one in four, up to one in eight) has nobody to catch.
- **The questions:** everyone asks the Master yes-or-no questions, and the Master answers only yes or no. You have five minutes to say the word out loud. The Insider wants the table to find it, without looking like the one who knew.
- **The vote:** once the word is said, point at whoever you think was the Insider, or say there was nobody.
- **Winning:** the table wins by naming the Insider, or by saying nobody when there was none. Naming the wrong player, or nobody when there was one, lets the Insider get away. If the clock runs out first, the whole table loses.

## Getting around

- **Menu:** `-` and `+` set the number of players, from 4 to 8; a spent one is grey. Under them is this table's record, the seats about to be dealt to, and the last 16 rounds: solid caught, outlined got away, crossed ran out of time, grey not yet played. `HOW TO PLAY` is five pages; tap anywhere, or press Down, to turn the page, and Up to go back. `DEAL` starts a round with a new word.
- **Passing it round:** hand the Sticky to player 1, who taps to see their role, then taps `PASS TO PLAYER 2` and hands it on. After the last player, `START THE CLOCK`. Each card is hidden with a full refresh, so no trace of the word is left for the next player.
- **Questions:** the screen says who the Master is and shows the time left, which moves every 15 seconds and every 5 in the last minute. The Sticky stays awake while it runs. Tap `WE SAID THE WORD` once someone says it.
- **The vote:** tap a seat, or `NOBODY WAS`, then the pill to confirm. The Master's seat is grey, since the Master can't be the Insider.
- **The reveal** says whether you caught them, who the Insider was, and the word. `DEAL AGAIN` starts the next round with the same players, and `MENU` goes back.
- `BACK` in the header goes back to the menu from anywhere in a round, abandoning it unrecorded, and from the menu to the home page.

No word comes up twice until all 560 have been dealt.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `secretkeeper` | The number of players, the record and the last 16 rounds, and which words have been dealt. Written when the players change, at each deal and at each result. A round in progress isn't saved: after a sleep the game opens on the menu, and the word that was dealt stays used. |

## Credits

Ported from CrossPlay's Insider (its rules, test, word list and role pictures) and modified for PocketPlay, under the MIT licence (`LICENSE-crossplay.txt`). Renamed, because Insider is the name of a published board game. The role pictures and home-page icon are [Lucide](https://lucide.dev) icons (ISC licence): scroll-text, venetian-mask and eye-closed. `tools/secretkeeper/` holds the word list and the script that builds `secretkeeper_words.h` from it.
