# Changelog

What's new in each release, written for players. Each release's notes on GitHub take their "What's new" from its section here.

Before a release, add what changed under `## Unreleased` at the top, and commit it. `scripts/release.sh` renames that heading to the version it makes. A release without a section here falls back to the list of commits.

## Unreleased

- **Patchwork Doodle:** holds the cards for the board game. Deal a different starter patch to each player, then lay out eight cards a round in two rows of four. `ROLL` throws a die with two 1s, two 2s and two 3s and moves the marker to the card everyone draws, and `REMOVE` takes it off the table. Rounds 1 and 2 end with 2 cards left, which carry on into the next round, and round 3 ends with 3. Drawn sideways, and saved after every roll.
- **Word Ladder: no more dates.** The 730 ladders are now numbered and played in order from ladder 1, so it no longer looks as if a new one is downloaded each day. Once you solve a ladder, `HINT` becomes `NEXT`, and `MENU` has `PREVIOUS` and `NEXT` to go to any ladder, solved or not. Ladders you've solved get a tick. Your progress from the old daily ladders doesn't carry over, so everyone starts again at ladder 1.
- **PocketBGG: `STATS`**, a look at what you've played, a year at a time or all time. `TOTALS` has your plays, games, games new to you, days played, players and H-index, how many of your owned games you played, and plays by month. `GAMES` has your 10 most played, and `PEOPLE` who you play with most, plays by player count and by day of the week. It's worked out on the device from every play a sync reads, so sync once for it to fill in.
- **PocketBGG:** `LOG OUT` on the upload screen asks first. One tap turns it into `LOG OUT?`, and only a second tap there logs out, so a stray tap no longer means typing your BGG password again.
- **PocketBGG: plays waiting to upload can be checked and fixed.** `VIEW` on the upload screen lists them, with the date and who played and won. Tap one, then `EDIT` to change its date or players on the `LOG PLAY` screen, or `DELETE`, which asks first.

## 0.15.0

- **Settler Dice:** six resource dice for the CATAN Dice Game, with the board and the score kept on paper. Roll up to three times a turn: tap a die, then a row of the build table (road, knight, settlement or city) to set it aside, and tap it there to roll it again. A row only takes its own resources, a whole build is underlined, and the caption lists what you can build. Keep a lone gold in the gold row until a second one comes up, then tap any empty slot to trade the two for that resource. The turn is saved after every tap.
- **Four Queens:** a new board game for two players on a 5x5 board, six queens each. Queens slide like chess queens, without jumping or taking, and the first to line up four of their own in a row, column or diagonal wins. The third repeat of a position is a draw. `SWAP` picks who starts, `UNDO` goes back any number of moves, and the menu keeps the score. `PLAY NEARBY` plays a second Sticky, and the game is saved after every move.
- **Slitherlink:** a new logic puzzle, from davozola's CrossPlay fork. Draw one closed loop along the lines between the dots, so each number is how many sides of its square the loop uses. Tap between two dots for a line, again for a cross, and once more to clear it; a number with too many lines turns black. There are 90 boards in 6x6, 8x8 and 10x10, each with one solution, laid out as Shikaku and Akari are: `UNDO`, `RESTART`, `NEXT` and `MORE`, Up and Down for the previous and next board, and a tick on each board you've solved. The board is saved after every tap.
- **Akari:** a new logic puzzle, from davozola's CrossPlay fork. Put bulbs on the white squares until every one is lit: a bulb lights its row and column as far as the next black square, no bulb may shine on another, and a number on a black square is how many bulbs touch it. Tap a square for a bulb, again for a dot, and once more to clear it. Unlit squares are grey, and a bulb another can see is barred. There are 90 boards in 6x6, 8x8 and 10x10, each with one solution, laid out as Shikaku is: `UNDO`, `RESTART`, `NEXT` and `MORE`, Up and Down for the previous and next board, and a tick on each board you've solved. The board is saved after every tap.
- **Code Breaker:** a new puzzle, from davozola's CrossPlay fork. The Sticky hides a code of shapes; after each guess, a solid dot for every shape in the right place and a hollow dot for every right shape elsewhere. Easy (4 of 6, no repeats), Classic (4 of 6, repeats) and Hard (5 of 8 in 12 rows). The game is saved after every tap, and the menu keeps games won and the average guesses for each mode.
- **Knight's Tour:** a new puzzle, from touch-licorice-apps. Move a chess knight so it visits every square of a 6x6 or 8x8 board exactly once. Tap a square to place it, then a ringed square to jump; each visited square shows its move number. `HINT` frames the jump Warnsdorff's rule suggests, `UNDO` steps back even when the knight is stuck, and `MORE` keeps your best and your complete tours for each size. Saved after every move.
- **Shikaku:** a new logic puzzle, from davozola's CrossPlay fork. Cut the grid into rectangles, so each holds exactly one number and that number is its area. Tap two corners of a rectangle, and tap a rectangle to take it away. A rectangle that's right turns grey. There are 90 boards in 6x6, 8x8 and 10x10, each with one solution, laid out as Hashi is: `UNDO`, `RESTART`, `NEXT` and `MORE`, Up and Down for the previous and next board, and a tick on each board you've solved. The board is saved after every change.

## 0.14.0

- **PocketBGG: log plays.** `LOG PLAY` on a game's details records a play: the date, who played from the people you play with most, anyone else by name, and who won, any number or nobody. Plays wait on the SD card, so you can log them at the table with no Wi-Fi. `UPLOAD` sends them to BGG once you've logged in with your BGG password, which is typed once and never kept: only BGG's 30-day login is saved, scrambled. All optional: syncing with your token works as before.

## 0.13.0

- **Farkle: `PLAY NEARBY`**, a game against a second Sticky. A coin toss picks who rolls first. Your rolls stay on your Sticky until you bank or Farkle, then the whole turn arrives on the other one, with the dice you ended on. Whoever didn't take the last turn rolls first in the next game. Nearby games don't count in the record, and your game on one Sticky is waiting when you leave.
- **Knucklebones: `PLAY NEARBY`**, a match against a second Sticky. A coin toss picks who goes first, and whoever didn't place the last die opens the next match. The final board stays up for a moment, saying who won, so both players see the last die land. Nearby matches count in your record, and your own match against the computer is waiting when you leave.
- **Polyomino Panic: `SC`**, a second chance. A player who can't fit either card taps `SC` for one more card from the deck, shown big, then `DONE` puts it away and play goes on with the same pair. Several players can take one in a round, and a second-chance card never comes up again. The capsule now shows just the round, since second chances shorten the game, which ends when fewer than two cards are left.
- **Reversi:** the scores under the board are drawn the size of the names, so a two-digit score no longer runs into `COMPUTER`.
- **Polyomino Panic: `DECK`** shows every shape in the 40-card game deck on one screen, with how many cards have each one. To fit it, the buttons during play are now `NEW`, `SC`, `DECK` and `NEXT`.

## 0.12.0

- **Farkle:** a new dice game for two players passing one Sticky between turns. Roll six dice, tap the ones that score to set them aside, then roll the rest for more or bank the turn, before a roll with nothing in it, a Farkle, takes the turn's points. Ones and fives, three of a kind, four, five and six of a kind, a straight, three pairs, four of a kind with a pair, and two triplets score, as in the boxed game; set aside all six and you roll all six again. `HOW TO PLAY` shows the scoring as dice. Your first bank must be 500 or more, and the first to 10,000 gives the other player one last turn. The game is saved after every roll, and the menu keeps games played, each player's wins and the best turn.
- **Mine Sudoku:** a new logic puzzle. Find the 27 mines on a 9x9 grid: every row, column and box holds exactly three, and each number says how many mines are around it. Hold a square to mark a mine, and tap one for a dot meaning "no mine". The easy, medium and hard puzzles are the [limesudoku](https://github.com/jbum/limesudoku) files you copy onto the SD card (the game's README says which), numbered by volume, book and puzzle as the source numbers them. It's laid out as Queens is: `UNDO`, `NEXT` and `MORE`, Up and Down for the previous and next puzzle, and `MORE` to choose the level and volume, with how many you've solved, and step through the books. A row, column or box with too many mines is named, and a number with too many around it is framed. The board is saved after every mark, and a tick marks each puzzle you've solved.

## 0.11.0

- **Hearts:** a new card game against three computer players, ported from CrossPlay, played in landscape. Pass three cards, then dodge the hearts and the queen of spades: lowest score wins when someone reaches 100, and taking all 26 points shoots the moon. Cards you can't play are grey, and tapping one says which rule stops it. `TABLE: SHARP` or `TABLE: ROOKIE` picks how well the computer plays, and `RULES` explains the game in four pages. The game is saved after every card, and the menu keeps your record and the last game's scores.
- **2048:** a new puzzle, translated from touch-licorice-apps. Swipe to slide every tile on a 4x4 board, merging equal tiles, until one reads 2048, then keep going if you like. The Up and Down buttons slide the tiles too, `NEW` asks before throwing a game away, and the game is saved after every move with your best score kept.
- **Checkers:** a new board game, ported from CrossPlay. English draughts against the computer, where taking is compulsory and a chain of jumps is one move. The pieces that can move are marked, and picking one up shows where it can land and what it would take. `PLAY NEARBY` plays a second Sticky, or a CrossPlay device, over the radio. The game is saved after every move, and the menu keeps your record and the last game's final board.
- **Sea Battle:** a new game, ported from CrossPlay's Battleship. Arrange five ships on a 10x10 grid, then take turns firing at the computer's fleet, which hunts down a ship once it finds one. You're told each hit, miss and ship sunk, and the whole fleet shows at the end. `PLAY NEARBY` plays a second Sticky, or a CrossPlay device. The game is saved after every shot, and the menu keeps your record and a picture of your last game's shots.
- **Hashi:** a new logic puzzle, translated from touch-licorice-apps. Join the islands with bridges so each island carries its number, two islands share at most two bridges, none cross, and every island is reached from every other. Tap the water between two islands to add a bridge, or tap one island and then another. 600 puzzles in three levels from 7x7 to 11x11, each with one solution, with `UNDO`, `RESTART`, and your place and solved puzzles kept in each level. A full island turns black.
- **Sensei Duel:** the move cards for Onitama, played with your own board and pieces. The base game's and expansion's 32 cards are shuffled together and five dealt: two each and a common card. Lay the Sticky flat between you: the far player's half is drawn upside down to face them. Each card is red or blue, shown by a solid or outlined square by its name: after the deal you tap the colour of your pieces, and whoever's colour matches the common card goes first. On your turn tap the card you moved with, then `SWAP` it for the common card. `UNDO` takes back swaps as far as the deal, `END` asks before ending, and the game is saved after every swap.
- **Reversi:** a new board game, ported from davozola's fork of CrossPlay. Put a stone where it traps a line of the other colour, and everything trapped turns over: most stones at the end wins. Play the computer at `EASY`, `MEDIUM`, `HARD` or `EXPERT`, or a second player on the same screen, on an 8x8 or 6x6 board, as black or white. Dots show where you can play, which you can turn off. `UNDO` goes back as far as the first move, the game is saved after every move, and the menu keeps your record against each level.
- **Dots and Boxes:** a new game, ported from davozola's fork of CrossPlay. Take turns drawing a line between two dots: close a square and it's yours, and you draw again. Most squares wins. Play the computer at `EASY`, `MEDIUM` or `HARD`, or a second player on the same screen, on a 3x3 to 6x6 board, and choose who draws first. Tap a dotted line, or near it, to draw it. `UNDO` goes back as far as the first line, the game is saved after every line, and the menu keeps your record against each level.
- **Hashi, Kakuro, Queens, Nonograms, Suguru and Chess Puzzles:** a puzzle you've solved before has a small tick at the right of the capsule above the board when you come back to it. Suguru and Chess Puzzles now remember which puzzles you've solved: those solved before this update aren't ticked, except one still finished on the board.
- **Dots and Boxes: `PLAY NEARBY`**, a game against a second Sticky. Whoever draws first, by coin toss and then the player who didn't draw the last line, chooses the board size. Your lines stay on your Sticky until you tap `SUBMIT`, so `UNDO` can take them back first, squares and all; then the whole turn arrives on the other Sticky at once. Close a square and you draw again before you can submit.
- **Reversi: `PLAY NEARBY`**, a game against a second Sticky, played like Dots and Boxes' nearby game. Whoever moves first plays black on their own board size. Your stone waits on your Sticky until you tap `SUBMIT`, so `UNDO` can take back a mis-tap, and when the other player has to pass you move again before submitting both.
- **Secret Keeper:** a new party game for 4 to 8 players around one Sticky, ported from CrossPlay's Insider. Pass the Sticky round to see your role: the Master knows a secret word and answers only yes or no, one other player may secretly know it too, and everyone else has to find it in five minutes. Then vote on who else knew, or say nobody did, because sometimes the role is never dealt. 560 words, none repeated until all have been dealt, a five-page how to play, and a record of the table's last 16 rounds.
- **Home page:** the battery's percent is now written inside the battery icon, which leaves room on the bottom bar for more pages of games.

## 0.10.0

- **Yacht Dice:** a new game against the computer, ported from CrossPlay. Five dice, three rolls a turn and a scorecard of thirteen boxes: tap the dice to keep, roll the rest, then put the hand in a box. Every free box shows what it would score, the bonus line counts down to 63, and the computer plays its turn a roll at a time so you can follow it. A game in progress is saved on every move, and the menu keeps your record, your personal best and your last five of a kind.
- **Yacht Dice: `PLAY NEARBY`**, the first game for two devices. Tap it on two Stickies near each other and they find each other in a second or two over the radio, with no Wi-Fi network or setup, and a coin toss picks who goes first. When the game ends, both are asked to play again.
- **Tic Tac Toe:** play the computer. The buttons under the grid choose `2P`, `EASY` or `HARD`: `EASY` misses things and can be beaten, and `HARD` never loses. You and the computer take turns to go first. The rules text is gone to make room, and once you've made a move, changing mode or `NEW GAME` asks before ending the game.
- **Tic Tac Toe: `NEARBY`**, a game between two devices, as Yacht Dice has. A coin toss picks who's X, the loser goes first in the next game, and your own game on the device is waiting when the match ends.

## 0.9.0

- **PocketBGG:** a `RANDOM` button beside `FILTER`, which opens one of the games the filter shows, picked at random. Set the filter to owned games for 4 players, say, and let it choose tonight's game. Tapping it again never picks the same game twice in a row.
- **PocketBGG:** Up and Down wrap around. On a game's details, Down on the last game goes to the first and Up on the first to the last, and on the list, Down on the last page goes back to page 1.

## 0.8.0

- **Karuba Tiles:** a new companion for the Karuba board game. `DRAW`, or the Down button, draws one of the 36 jungle tiles at random with no repeats, shows its paths, its number in large type and its crystal or gold, lists the three drawn before it, and keeps a board of every tile that's out.
- **Crown & Crest:** a crown for its home-page icon, so it no longer looks like Authority Tracker's shield.
- **Sleep screen:** no version and build line along the bottom, just the logo and `PRESS OK TO WAKE`. The boot screen and Settings' About page still show the version.

## 0.7.0

- **PocketBGG**, a new app on the APPS page: your BoardGameGeek collection on the device. Put your BGG username and your own API token in `/pocketbgg/config.txt` on the card, and `SYNC` downloads your collection, each game's last-played date from your logged plays, and each game's cover, dithered to black and white. It all stays on the card, so the list works offline. Filter by status, played or not and player count, sort by name or last played, and step through games' details with Up and Down. A first sync takes about 7 minutes, and later ones about 4.
- **All apps and games:** more room on the stack for the main loop, which a PNG cover needed. Nothing changes that you'd see.

## 0.6.0

- **Dice Roller:** a count of your rolls under the total, and a `RESET` button that clears the dice and starts the count again from 0.
- **Crown & Crest:** a count of the rolls under the dice, and a `RESET` button that starts a new game. Tap it twice to confirm: the first tap turns it into `SURE?`.

## 0.5.0

- **D&Diagrams:** the chosen dungeon's name now shows at the top of the map, right above the rooms. Step through the dungeons with the Up and Down buttons: Up goes left, Down goes right, and both wrap around from 64 to 1.

## 0.4.0

- **Last Piece:** a new game of numbered chess challenges on a 4x4 board, where every move takes a piece and one piece left wins. The challenges and their solutions are text files you copy onto the card, in four difficulties. Step through the challenges with Up and Down, and tap RESET to start one again.

## 0.3.0

- **Apps:** a new grid icon beside the Settings cog opens a page of apps: tools rather than games.
- **Calculator:** the first app, a pocket calculator with + − × ÷, percent and backspace. Its number is kept when the device sleeps.

## 0.2.0

- **Island Maps:** a new `FIRST MAP` button, beside `RANDOM`, jumps back to Forbidden Island, so you can step through the islands in order from there with Down.

## 0.1.0

The first release: 29 games, all played by touch and designed for e-ink:

Wordle, Tic Tac Toe, D&Diagrams, Connections, Solitaire, Minesweeper, Sudoku, Knucklebones, Connect Four, Lights Out, One Clue, Suguru, Sokoban, Queens, Symbol Dice, Peg Solitaire, Text Adventures, Word Ladder, Dice Roller, Nonograms, Kakuro, Bingo Caller, Island Maps, Think Alike, Authority Tracker, Grid Gambit, Chess Puzzles, Polyomino Panic and Crown & Crest.

Every game saves as you play, so sleep or a flat battery brings back the same position. Wi-Fi is used only for downloading puzzles, and the clock is set from the network.
