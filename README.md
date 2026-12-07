<p align="center"><img src="docs/images/logo.png" alt="The PocketPlay logo: a die peeking out of a stitched pocket" width="280"></p>

# PocketPlay

A pocket games console for the [Seeed reTerminal Sticky](https://www.seeedstudio.com/), an e-ink device with a touch screen. PocketPlay replaces the device's firmware with a home page of 51 games, from daily word puzzles to logic puzzles, card games and text adventures. Everything is played by tapping the screen, and everything is designed for e-ink: black and white, few refreshes, and nothing that moves unless you touch it.

PocketPlay drew heavy inspiration from [CrossPlay](https://github.com/ma-r-s/crossplay), and while it has since grown to include its own unique design, games, and features, most of its games were ported from open-source projects: fourteen from CrossPlay, including the very first ones, thirteen from [touch-licorice-apps](https://github.com/omer-faruq-xteink/touch-licorice-apps) by Omer Faruk Inel, and six from [davozola's fork of CrossPlay](https://github.com/davozola/crossplay). I would like to extend my sincere thanks to the authors of all of them: CrossPlay laid the foundation that made this possible, and touch-licorice-apps brought many of the puzzle games and their puzzles.

This entire project was also developed using Claude. Having no background in firmware development or C++, I could not have built this independently—Claude was instrumental in turning the idea into reality.

I have also credited all the open-source projects referenced here. If I have missed any attribution, please feel free to reach out and let me know.

## Games included

Everything plays offline. Wordle and Connections download their puzzles over Wi-Fi when you ask, then play offline until you want new ones.

### Word and story games

| Game | What it is |
|---|---|
| [**Wordle**](src/games/wordle/README.md) | **Needs Wi-Fi for new puzzles.** The daily puzzle and every past day, with a calendar archive, your record and a chart of your guesses. |
| [**Connections**](src/games/connections/README.md) | **Needs Wi-Fi for new puzzles.** Sixteen words in four hidden groups, the daily puzzle and every past one, with a calendar archive and your record. |
| [**Word Ladder**](src/games/wordladder/README.md) | 730 ladders to play in order: change one word into another a letter at a time, every step a word, with par, hints and a tick on each one you've solved. |
| [**Text Adventures**](src/games/textadv/README.md) | Classic interactive fiction, with Zork I, II and III built in and any `.z3`, `.z5` or `.z8` story file you copy to the card. Tap directions and the game's own words instead of typing. |

### Logic puzzles

| Game | What it is |
|---|---|
| [**D&Diagrams**](src/games/dungeon/README.md) | 64 dungeon logic puzzles: place walls so the numbers, monsters and treasure all fit. |
| [**Sudoku**](src/games/sudoku/README.md) | Puzzles made on the device at four levels, graded by the hardest technique they need, with pencil marks, undo and hints. |
| [**Mine Sudoku**](src/games/minesudoku/README.md) | Find the 27 mines on a 9x9 grid from the numbers, with exactly three in every row, column and box. Easy, medium and hard puzzles from files you copy onto the SD card, numbered by volume, book and puzzle, with undo and solved ticks. |
| [**Suguru**](src/games/suguru/README.md) | 800 logic puzzles from 5x5 to 8x8 in four banks. Fill each outlined region with 1 up to its size, and never let touching squares match. |
| [**Queens**](src/games/queens/README.md) | 1200 logic puzzles: one queen (or, in Star Battle, two stars) in every row, column and outlined region, none touching. Six sizes from 6x6 to 10x10, with hints. |
| [**Nonograms**](src/games/nonogram/README.md) | Picture logic puzzles, filling cells to match the row and column clues, 600 of them in four sizes, with X marks, undo and half-done puzzles kept. |
| [**Kakuro**](src/games/kakuro/README.md) | Cross sums, filling digits so every run adds up to its clue with none repeated, 600 puzzles in three levels, with the ways to make each run shown and hints. |
| [**Hashi**](src/games/hashi/README.md) | Join the islands with bridges so each carries its number, none cross and all are joined, 600 puzzles in three levels, with undo. |
| [**Akari**](src/games/akari/README.md) | Put bulbs on the white squares until every one is lit, with no bulb shining on another and each numbered black square touching that many. 90 boards in three sizes, with undo. |
| [**Slitherlink**](src/games/slitherlink/README.md) | Draw one closed loop between the dots, so each number counts the sides of its square the loop uses. 90 boards in three sizes, with undo. |
| [**Shikaku**](src/games/shikaku/README.md) | Cut the grid into rectangles, each holding one number that is its area. Tap two corners, 90 boards in three sizes, with undo. |
| [**Knight's Tour**](src/games/knightstour/README.md) | Move a chess knight so it visits every square exactly once, on 6x6 or 8x8, with a hint, undo and your best and complete tours. |
| [**Code Breaker**](src/games/codebreaker/README.md) | Crack a hidden code of shapes from the solid and hollow dots each guess scores. Easy, Classic and Hard, with your games won and average guesses. |
| [**Lights Out**](src/games/lightsout/README.md) | A 5x5 board where each tap switches a square and its neighbours. Switch them all off, in as few presses as the target, with hint and undo. |
| [**Minesweeper**](src/games/minesweeper/README.md) | Eight by ten with ten mines. Tap to dig, hold to flag, and the first dig is always safe. |
| [**Sokoban**](src/games/sokoban/README.md) | Push every box onto a goal, in 385 levels from five classic packs. Swipe or tap beside the player to move, with undo and your best per level. |
| [**Peg Solitaire**](src/games/pegsolitaire/README.md) | Jump pegs until as few as possible are left, on the 33-hole English board or the 15-hole triangle, with undo and your best per board. |
| [**2048**](src/games/game2048/README.md) | Swipe to slide every tile on a 4x4 board, merging equal tiles into bigger ones until one reads 2048, with your best score kept. |

### Chess

| Game | What it is |
|---|---|
| [**Chess Puzzles**](src/games/chesspuzzles/README.md) | 2398 tactics puzzles from the Lichess database in six banks, from mate in 1 to expert: find the best move and play the line out, with hints, show the move and your solved count per bank. |
| [**Grid Gambit**](src/games/gridgambit/README.md) | Chess pieces on a 4x4 board, where every move must take a piece and one piece left wins. Puzzles are made on the device in four levels, with undo and a solved count per level. |
| [**Last Piece**](src/games/lastpiece/README.md) | Numbered capture-only chess challenges on a 4x4 board, in four difficulties, read from text files you copy onto the card, with undo, reset and a solved count per difficulty. |

### Card and board games

| Game | What it is |
|---|---|
| [**Solitaire**](src/games/solitaire/README.md) | Klondike, drawing one or three, with undo and your record. It plays in landscape, with the USB edge at the top. |
| [**Hearts**](src/games/hearts/README.md) | The trick-taking card game, against three computer players at two strengths: pass three cards, dodge the hearts and the queen of spades, or shoot the moon. Lowest score at 100 wins. It plays in landscape. |
| [**Knucklebones**](src/games/knucklebones/README.md) | A dice game against the computer, or against a second Sticky nearby: drop each roll into a column, where matching dice multiply and knock out the opponent's. |
| [**Yacht Dice**](src/games/yachtdice/README.md) | Five dice, three rolls a turn and a scorecard of thirteen boxes, against the computer or a second Sticky nearby. |
| [**Farkle**](src/games/farkle/README.md) | The dice game for two players, passing one Sticky or on two Stickies nearby: roll six dice, set aside the ones that score, and roll on or bank before a Farkle takes the turn. First to 10,000. |
| [**Connect Four**](src/games/connectfour/README.md) | Drop discs against the computer to get four in a line, across, up or on a diagonal. |
| [**Four Queens**](src/games/fourqueens/README.md) | Two players on one device or on a second Sticky nearby, six queens each on a 5x5 board. Slide them like chess queens, with no jumping and no taking, to get four of yours in a line first. With undo, and SWAP to choose who starts. |
| [**Reversi**](src/games/reversi/README.md) | Trap the other colour between two of yours and turn it over, on an 8x8 or 6x6 board, against the computer at four levels, a second player on the same screen, or a second Sticky nearby, with undo. |
| [**Dots and Boxes**](src/games/dotsandboxes/README.md) | Take turns drawing lines between dots and claim every square you close, on boards from 3x3 to 6x6, against the computer at three levels, a second player on the same screen, or a second Sticky nearby, with undo. |
| [**Checkers**](src/games/checkers/README.md) | English draughts against the computer, or against a second Sticky nearby. Taking is compulsory, and the pieces that can move are marked. |
| [**Sea Battle**](src/games/seabattle/README.md) | Hide five ships on a 10x10 grid and take turns firing at the other fleet, against the computer or a second Sticky nearby. |
| [**Tic Tac Toe**](src/games/tictactoe/README.md) | Two players on one device, or against a second Sticky nearby. |

### Companions for tabletop and party games

| Game | What it is |
|---|---|
| [**One Clue**](src/games/oneclue/README.md) | A deck of 110 word cards for the party game where everyone writes a one-word clue and matching clues cancel. It deals the cards; you keep score on paper. |
| [**Secret Keeper**](src/games/secretkeeper/README.md) | A party game for 4 to 8 passed round one Sticky. The Master knows a secret word and answers only yes or no; find it in five minutes, then vote on who else knew it, if anyone. |
| [**Think Alike**](src/games/thinkalike/README.md) | A deck of questions for the party game where everyone writes an answer and matching the most common one scores. The questions are a text file on the card, so you can add your own. |
| [**Symbol Dice**](src/games/symboldice/README.md) | Two dice of six symbols for a 12-turn roll-and-write game played on paper, with a turn counter. |
| [**Settler Dice**](src/games/settlerdice/README.md) | Six resource dice for the CATAN Dice Game, rolled up to three times a turn, with a table of roads, knights, settlements and cities to set them aside in, and a gold row to keep gold until two can be traded for any resource. The board and the score stay on paper. |
| [**Dice Roller**](src/games/diceroller/README.md) | Two dice and their total, with one button to roll again, for any board game. |
| [**Bingo Caller**](src/games/bingocaller/README.md) | Calls 30, 75, 80 or 90-ball bingo for players with paper cards, one random number a tap with no repeats, and a board of every number called. |
| [**Karuba Tiles**](src/games/karubatiles/README.md) | Draws the 36 jungle tiles of the Karuba board game for the leading player, one at random a tap with no repeats, shows the tile's paths and treasure, and keeps a board of every tile drawn. |
| [**Island Maps**](src/games/islandmaps/README.md) | 55 official and fan-made island layouts for laying out the tiles of the Forbidden Island board game, stepped through with Up and Down or picked at random. |
| [**Authority Tracker**](src/games/authoritytracker/README.md) | Two players' scores on one screen, starting at 50, with buttons for ±1, ±5 and ±10. The game ends when a score reaches 0. |
| [**Polyomino Panic**](src/games/polyominopanic/README.md) | Holds the decks for the paper game: deals a different starting shape to each player, then flips two shapes a round from the 40-card deck until it runs out. Plotting and scoring stay on paper. |
| [**Patchwork Doodle**](src/games/patchworkdoodle/README.md) | Holds the cards for the board game: deals a different starter patch to each player, then lays out eight cards a round and rolls a 1-2-3 die to move the marker to the card everyone draws, over three rounds. Drawing and scoring stay on paper. |
| [**Crown & Crest**](src/games/crowncrest/README.md) | The four dice for the two-player Crown & Crest, each with its own six faces of shields and marks: roll, then share the dice out (the roller takes one, the other player two, the roller the last). |
| [**Sensei Duel**](src/games/senseiduel/README.md) | The move cards for the Onitama board game, base and expansion shuffled together: deals two to each player and a common card, then swaps the card each player moved with. Lies flat between two players, with one half upside down. |

A game in progress is saved on every move, so it's still there after the device sleeps or the battery runs out.

## Apps included

Opened from the grid icon beside the Settings cog.

| App | What it is |
|---|---|
| [**Calculator**](src/apps/calculator/README.md) | A pocket calculator with + − × ÷, percent and backspace, working each step out as you go, as a desk calculator does. |
| [**PocketBGG**](src/apps/pocketbgg/README.md) | **Needs Wi-Fi to sync and upload.** Your BoardGameGeek collection: syncs over Wi-Fi with your own BGG token, then browses offline with each game's cover, plays and last-played date, filtered by status, plays and player count, with stats of your plays by year. Can also log plays, with who played and who won, to upload to BGG. |

## Disclaimer

- **Built with AI assistance:** PocketPlay was written with Claude Code. I don't have a background in C++ or firmware engineering, so no expert has reviewed the code.
- **Tested on one device:** it has been tested only on the Seeed reTerminal Sticky, where every feature works as expected. It may not work, or may not be stable, on other hardware or board revisions.
- **No warranty:** flashing third-party firmware can leave a device unusable or make it behave unexpectedly. PocketPlay is provided as-is, without warranty of any kind (see [Licence](#licence)). Read the code, back up your current firmware ([step 3](#3-back-up-your-current-firmware)), and flash at your own risk.

## What you need

- A Seeed reTerminal Sticky
- A USB-C **data** cable (charge-only cables don't show up on the computer)
- A microSD card formatted as FAT32 or exFAT, to keep your saves and downloaded puzzles
- A Windows computer with Python 3, for flashing. That's the only setup that's been tested

## Install

### 1. Download the firmware

Download `pocketplay-full.bin` from the [latest release](https://github.com/jsrijith/pocketplay/releases/latest) into your Downloads folder. The release notes give its SHA-256 checksum. To check the file arrived intact, compare it with:

```powershell
Get-FileHash $HOME\Downloads\pocketplay-full.bin
```

To build the firmware yourself instead, see [Building the firmware](#building-the-firmware).

### 2. Set up flashing (in Windows PowerShell)

Flashing uses esptool, Espressif's flashing tool, from PowerShell. (If you built the firmware in WSL, flash from Windows anyway: WSL can't reach the device over USB.)

```powershell
python -m pip install --upgrade esptool
```

Plug in the device and look in Device Manager under "Ports (COM & LPT)" to find its port. The commands below use `COM8`, so change that to yours. If no port appears, try another cable, then install the WCH CH343 driver.

### 3. Back up your current firmware

Flashing replaces whatever is on the device, so save a copy first. You only need to do this once. It reads the whole 32 MB flash and takes about 20 to 30 minutes, so keep the file somewhere safe.

```powershell
cd $HOME\Downloads
python -m esptool --chip esp32s3 --port COM8 flash-id
python -m esptool --chip esp32s3 --port COM8 --baud 230400 read-flash 0 0x2000000 sticky-backup.bin
```

The first command only checks the connection. If it fails, press OK to wake the device and try again.

### 4. Flash PocketPlay

```powershell
python -m esptool --chip esp32s3 --port COM8 --baud 460800 write-flash 0x0 pocketplay-full.bin
```

The device restarts into the PocketPlay home page. Always flash at `0x0`, because this one file includes everything the device needs to start.

**Optional, if the device ran another firmware before:** clear the area where PocketPlay keeps crash reports. You only need to do this once.

```powershell
python -m esptool --chip esp32s3 --port COM8 --baud 460800 erase-region 0xff0000 0x10000
```

PocketPlay checks that 64 KB area at every boot. Whatever the earlier firmware left there fails the check, so each boot logs `Core dump data check failed`. That's harmless, but erasing the area once stops it. It touches nothing else: not the firmware, your settings or your saves, which are on the SD card.

### 5. First-time setup

1. Put in the SD card and restart the device. A card put in later is only seen after a restart.
2. Open **Settings** with the cog at the bottom right of the home page, and choose your **TIME ZONE**, so Wordle's "today" matches your date.
3. Open **Wordle** and tap **GET PUZZLES**. It joins Wi-Fi if needed, downloads the puzzles, then turns the radio off. After that, playing needs no network until you want new puzzles. **Connections** has its own **GET PUZZLES**, which works the same way.

## Using it

| To do this | Do this |
|---|---|
| Open a game or setting | Tap it |
| Open Settings | Tap the cog at the bottom right of the home page |
| Open apps | Tap the grid of four squares beside the cog. BACK in an app returns to the apps page |
| Change page | Tap a page number at the bottom, or press Up or Down. The home page shows 10 games a page, and Down on the last page goes back to the first |
| See the battery | It's at the bottom left of the home page, with its percent inside and a bolt while charging |
| Sleep | Hold OK for 1 second, or leave it idle for the sleep time |
| Wake | Press OK. A game that was open comes back; otherwise you return to the home page |

The boot screen shows the logo, with the version and build along the bottom, such as `VERSION 0.1.0  BUILD 57 (A1B2C3D)`. Quote that when reporting a problem. Settings' About page shows it too.

**Settings:**

| Row | What it does |
|---|---|
| Wi-Fi | Joins the most recent network, or scans for one |
| Sleep | Idle time before sleeping: 1, 5 or 10 minutes |
| Time zone | Your local time zone |
| Refresh | How many screen updates pass before a half refresh clears ghost images: 5, 10, 15 or 30 (the default), or never |
| About | The version and build, how many games there are, and where the code lives |

**Good to know:**

- **Wi-Fi:** it joins 2.4 GHz networks only, not 5 GHz, enterprise or hidden ones. The radio is only on while it's needed, and sleep always turns it off. Up to 4 networks are remembered.
- **Passwords:** Wi-Fi passwords are saved on the SD card scrambled with the chip's MAC address. **This isn't encryption:** anyone with both the card and this code can undo it, so don't lend out a card you've used on a private network.
- **Downloads:** Wordle's and Connections' downloads don't verify the server's certificate. The device sends no personal data with them, but a network attacker could feed it wrong puzzles.
- **Saves:** they live in `/.pocketplay/` on the card, as [What's on the SD card](#whats-on-the-sd-card) lists. Without a card the screen shows `NO CARD`, and everything else works but nothing survives sleep.

## What's on the SD card

PocketPlay keeps everything it saves in one hidden folder, `/.pocketplay/`. A few games and one app also read files that you copy onto the SD card yourself, each from its own folder at the top of the SD card. Each of those folders is made the first time you open its game or app, so you can see where the files go. PocketPlay never writes to them or deletes anything in them, and it leaves every other file on the SD card alone.

```text
/
├── .pocketplay/        made and kept by PocketPlay: don't edit
├── textadv/            optional: your own story files
├── thinkalike/         needed: questions.txt
├── lastpiece/          needed: the challenge files
├── minesudoku/         needed: the puzzle files
└── pocketbgg/          needed: config.txt with your BGG username and token
```

| Folder | Used by | What goes in it | Do you need to add it? |
|---|---|---|---|
| `/.pocketplay/` | Everything | Settings, remembered Wi-Fi networks, the open game, each game's progress, downloaded puzzles, and PocketBGG's list and covers, as listed below | No, PocketPlay makes it |
| `/textadv/` | [Text Adventures](src/games/textadv/README.md) | More story files (`.z3`, `.z4`, `.z5`, `.z7`, `.z8`). Zork I, II and III are built in | Only for more stories |
| `/thinkalike/` | [Think Alike](src/games/thinkalike/README.md) | `questions.txt`, one question per line. A starter file is in the game's folder | **Yes**, or there are no questions |
| `/lastpiece/` | [Last Piece](src/games/lastpiece/README.md) | `beginner.txt`, `intermediate.txt`, `advanced.txt` and `expert.txt`, each with an optional `-solutions.txt` file, such as `beginner-solutions.txt` | **Yes**, or there are no challenges |
| `/minesudoku/` | [Mine Sudoku](src/games/minesudoku/README.md) | `lime-easy-V1.tsv` and `lime-easy-V2.tsv`, and the same for `med` and `hard`, from [limesudoku](https://github.com/jbum/limesudoku/tree/main/puzzledata) | **Yes**, or there are no puzzles |
| `/pocketbgg/` | [PocketBGG](src/apps/pocketbgg/README.md) | `config.txt`, with a `username=` line and a `token=` line | **Yes**, or `SYNC` can't run |

**The files in `/.pocketplay/`:** a small save is a `.sav` file and larger data is a `.bin` file. While a file is being replaced, a `.tmp` or `.bit` copy of it is there for a moment. A game's file only appears once you've played it, and some games erase their save when a game ends.

| Used by | Files | What they hold |
|---|---|---|
| The home page | `home.sav` | The page you were on |
| Reopening after sleep | `session.sav` | The game or app that was open |
| Settings | `settings.sav` | Sleep time, time zone and refresh |
| Wi-Fi | `networks.sav` | Up to 4 remembered networks, with their passwords scrambled |
| Wordle | `wordle.sav`, `wordle-answers.bin`, `wordle-words.bin`, `wordle-results.bin`, `wordle-games.bin` | The open game, the downloaded word lists, your results and your past games |
| Connections | `connections.sav`, `connections-pack.bin`, `connections-results.bin` | The open board, the downloaded puzzles and your results |
| Word Ladder | `wordladder.bin` | The ladder you're on, with its steps, and which ladders you've solved |
| Text Adventures | `textadv.sav`, and for each story `textadv-<id>.bin`, `textadv-<id>-t.bin` and `textadv-<id>-s.bin` | Text size and last story, then each story's autosave, the end of its transcript and its `SAVE` slot |
| D&Diagrams | `dungeon.sav` | Progress |
| Sudoku | `sudoku.sav`, `sudoku-record.sav` | The open puzzle and your record |
| Mine Sudoku | `minesudoku.sav`, `minesudoku-solved.bin` | The puzzle being played with its marks, and the puzzles you've solved |
| Suguru | `suguru.sav` | Progress |
| Queens | `queens.sav`, `queens-done.sav` | Progress and the puzzles you've solved |
| Nonograms | `nonograms.sav`, `nonograms-grids.bin` | Progress and the puzzles' grids |
| Kakuro | `kakuro.sav` | Progress |
| Hashi | `hashi.sav` | Progress |
| Akari | `akari.sav` | Progress |
| Slitherlink | `slitherlink.sav` | Progress |
| Shikaku | `shikaku.sav` | Progress |
| Knight's Tour | `knightstour.sav` | Progress |
| Code Breaker | `codebreaker.sav`, `codebreaker-stats.sav` | The open game and your record |
| Lights Out | `lightsout.sav`, `lightsout-stats.sav` | The open puzzle and your stats |
| Minesweeper | `minesweeper.sav`, `minesweeper-history.sav` | The open board and your history |
| Sokoban | `sokoban.bin`, `sokoban-best.bin` | Progress and your best results |
| Peg Solitaire | `pegsolitaire.sav` | Progress |
| 2048 | `game2048.sav`, `game2048-stats.sav` | The open game and your best score |
| Chess Puzzles | `chesspuzzles.sav` | Progress |
| Grid Gambit | `gridgambit.sav` | Progress |
| Last Piece | `lastpiece.sav` | Progress |
| Solitaire | `solitaire.sav`, `solitaire-results.bin` | The open deal and your results |
| Hearts | `hearts.sav`, `hearts-record.sav` | The open game and your record |
| Knucklebones | `knucklebones.sav`, `knucklebones-record.sav` | The open match and your record |
| Yacht Dice | `yachtdice.sav`, `yachtdice-record.sav` | The open game and your record |
| Farkle | `farkle.sav`, `farkle-record.sav` | The game in progress, and games played, each player's wins and the best turn |
| Connect Four | `connectfour.sav`, `connectfour-record.sav` | The open game and your record |
| Four Queens | `fourqueens.sav`, `fourqueens-record.sav` | The open game, and each side's wins, the draws and the last final board |
| Reversi | `reversi.sav`, `reversi-record.sav` | The open game and your record |
| Dots and Boxes | `dotsandboxes.sav`, `dotsandboxes-record.sav` | The open game and your record |
| Checkers | `checkers.sav`, `checkers-record.sav` | The open game and your record |
| Sea Battle | `seabattle.sav`, `seabattle-record.sav` | The open game and your record |
| Tic Tac Toe | `tictactoe.sav` | The open game |
| One Clue | `oneclue.sav` | The deck |
| Secret Keeper | `secretkeeper.sav` | The open round |
| Think Alike | `thinkalike.sav` | The shuffled deck |
| Symbol Dice | `symboldice.sav` | The last roll |
| Settler Dice | `settlerdice.sav` | The turn: its rolls and where each die is |
| Dice Roller | `diceroller.sav` | The last roll |
| Bingo Caller | `bingocaller.sav` | The numbers called |
| Karuba Tiles | `karubatiles.sav` | The tiles drawn |
| Island Maps | `islandmaps.sav` | The current map |
| Authority Tracker | `authoritytracker.sav` | The scores |
| Polyomino Panic | `polyominopanic.sav` | The decks |
| Patchwork Doodle | `patchworkdoodle.sav` | The decks, the cards on the table and the marker |
| Crown & Crest | `crowncrest.sav` | The current turn |
| Sensei Duel | `senseiduel.sav` | The cards dealt |
| Calculator | `calculator.sav` | The calculation on screen |
| PocketBGG | `pocketbgg-list.bin`, `pocketbgg-filter.sav`, `pocketbgg-t<game>-<picture>.bin` for each cover, `pocketbgg-regulars.bin`, `pocketbgg-plays.bin`, `pocketbgg-queue.bin` and `pocketbgg-session.bin` | Your synced collection, the filter, the covers, the people you play with most, every play for the stats, the plays logged but not yet uploaded, and your BGG login if you log in to upload plays |

**Good to know:**

- To start over, delete `/.pocketplay/`. Every setting, save and remembered network goes, and your own folders stay. PocketPlay makes the folder again at the next boot.
- The SD card holds private details: your Wi-Fi passwords in `networks.sav`, scrambled but not encrypted, your BGG token in `/pocketbgg/config.txt`, as plain text, and, if you log in to upload plays, your BGG login in `pocketbgg-session.bin`, scrambled but not encrypted. Don't lend out the SD card, and if you lose it, change your Wi-Fi password, make a new BGG token, and change your BGG password, which ends that login.
- PocketPlay only looks for the SD card when it starts or wakes. If you put an SD card in while it's running, sleep the device (hold OK) and wake it again so it sees the SD card.

## Troubleshooting

| Problem | Try |
|---|---|
| No COM port appears | Use a data cable, then install the WCH CH343 driver |
| esptool can't connect | Press OK to wake the device, close anything else using the port, and try again |
| esptool doesn't recognise `write-flash` | Run `python -m pip install --upgrade esptool` |
| The log shows `Core dump data check failed` at every boot | It's left over from an earlier firmware and harmless. Clear it once with the optional `erase-region` step under [Flash PocketPlay](#4-flash-pocketplay) |
| Wordle shows yesterday's date | Today's word didn't download, so tap **GET PUZZLES** again |
| A win didn't change the record | The record only counts a puzzle finished on its own date, so archive days don't add to it |

To see the device's logs, run this and press `Ctrl+]` to exit. Opening the port resets the device, so a redraw at that moment is normal.

```powershell
python -m serial.tools.miniterm COM8 115200
```

## Going back to your old firmware

Flash your backup the same way. Flashing doesn't touch the SD card, so your saves are still there if you come back.

```powershell
python -m esptool --chip esp32s3 --port COM8 --baud 460800 write-flash 0x0 sticky-backup.bin
```

## For developers

### Building the firmware

Building needs Linux, or WSL (Ubuntu) on Windows, which is what's been tested. The first build downloads its tools and takes several minutes.

Install the tools:

```bash
sudo apt install git python3 python3-venv g++
curl -fsSL -o get-platformio.py https://raw.githubusercontent.com/platformio/platformio-core-installer/master/get-platformio.py
python3 get-platformio.py
```

Get the code and build it:

```bash
git clone --recurse-submodules https://github.com/jsrijith/pocketplay.git
cd pocketplay
./scripts/package.sh
```

When it finishes, it prints `Ready to flash` and the image is at `dist/pocketplay-full.bin`. To flash it from Windows, copy it somewhere Windows can reach, replacing `<you>` with your Windows user name:

```bash
cp dist/pocketplay-full.bin /mnt/c/Users/<you>/Downloads/
```

Then flash it as in [Install](#install), from step 2.

### Tests

Every firmware build runs the PC tests first and stops if any fail. You can also run them on their own:

```bash
scripts/check.sh    # every test; only "CHECK-VERDICT: green" is a pass
```

To add a game, follow [src/games/README.md](src/games/README.md). A game is one folder and one line in `game_list.inc`.

### Versions and releases

`VERSION` holds the version number, in [semantic versioning](https://semver.org):

- A release with only fixes raises the last part (0.2.0 to 0.2.1).
- New features raise the middle part (0.2.1 to 0.3.0).
- A breaking change, such as saves that no longer load, raises the first part (from 1.0 on).

To make a release:

1. **Write the changelog.** Under `## Unreleased` in [CHANGELOG.md](CHANGELOG.md), say what changed for players, and commit it. The release notes take their "What's new" from this section.
2. **Run `scripts/release.sh`.** It reads the `fix:` and `feat:` commits since the last release, raises `VERSION` to match, renames `## Unreleased` to the new version, then commits and tags. It never pushes. `--dry-run` only says what it would do.
3. **Push the tag** with `git push --follow-tags`. GitHub builds the image from the tag and creates a draft release with its SHA-256.
4. **Publish the draft** from the Releases page, once its notes look right.

Every push to `main` and every pull request is also built and tested on GitHub. Each build adds the build number (the commit count) and the commit to the version, with a `+` if it had uncommitted changes.

### How it's put together

| Path | Purpose |
|---|---|
| `src/main.cpp` | Boot, input, refreshing the panel, sleep |
| `src/shell/` | Which screen is open, where taps go, the home page and the APPS page |
| `src/games/` | One folder per game, plus what they share |
| `src/apps/` | One folder per app: tools rather than games. [How to add one](src/apps/README.md) |
| `src/settings/` | The Settings, Wi-Fi, time zone and About screens, and their saved values |
| `src/ui/` | The buttons, header, keyboard and logo that screens share |
| `src/core/` | Drawing, text and fonts, save files, the radio, downloads and the clock |
| `tests/` | Tests that run on a PC |
| `freeink-sdk/` | Screen, input and power libraries, as a git submodule |
| `docs/images/` | Pictures for this page. `logo.png` is the boot screen's logo, drawn by `src/ui/logo.cpp` |

**The hardware:**

| Part | Details |
|---|---|
| Chip | ESP32-S3: dual-core, 32MB flash, 8MB PSRAM |
| Screen | 3.97" 800x480 black and white e-ink, SSD1677 controller, SPI |
| USB-C | Goes through a CH343 USB-serial chip to UART0, not the S3's native USB |
| Buttons | OK/Power on GPIO4, Up on GPIO5, Down on GPIO6, all active low |
| Touch | GT911 over I2C: SDA GPIO3, SCL GPIO2, INT GPIO21, RST GPIO41, power enable GPIO42 |
| SD card | SPI, shared with the screen: SCK GPIO13, MISO GPIO12, MOSI GPIO14, CS GPIO8, power enable GPIO10 |

**How it starts:**

1. The ROM bootloader, built into the chip, loads the second-stage bootloader from flash at `0x0`.
2. That reads the partition table at `0x8000`, then `otadata` at `0xe000` to pick an app slot.
3. The app starts from `0x10000`. Arduino starts FreeRTOS, then calls `setup()` once and `loop()` repeatedly.
4. `setup()` holds the power latches, powers the SD rail, starts input, loads the saves from the card, starts the panel, shows the boot screen, and draws.

Deep sleep turns almost everything off, so waking runs all of this from the start.

## Credits

PocketPlay builds on other people's work, each under its own licence, kept beside the code it covers:

- [CrossPlay](https://github.com/ma-r-s/crossplay) by Mario Ruiz: the project that inspired PocketPlay. Several games began as ports of its games, and the font headers come from it (MIT)
- [touch-licorice-apps](https://github.com/omer-faruq-xteink/touch-licorice-apps) by Omer Faruk Inel: the rules and puzzles behind Lights Out, Suguru, Sokoban, Queens, Peg Solitaire, Text Adventures, Word Ladder, Nonograms, Kakuro, Chess Puzzles, 2048, Hashi and Knight's Tour (MIT)
- [davozola's CrossPlay fork](https://github.com/davozola/crossplay): the rules, computer opponents and icons behind Reversi and Dots and Boxes, the rules and boards behind Shikaku, Akari and Slitherlink, and the rules behind Code Breaker (MIT)
- [Lichess puzzle database](https://database.lichess.org/#puzzles): Chess Puzzles' puzzles (CC0)
- [Lucide](https://lucide.dev): home-page icons, the apps icon, Calculator's keys, PocketBGG's icon, and the chess pieces in Grid Gambit and Last Piece (ISC)
- [stb_image](https://github.com/nothings/stb) by Sean Barrett: PocketBGG's cover decoding (public domain or MIT, in `src/apps/pocketbgg/third_party/LICENSE-stb.txt`)
- [BoardGameGeek](https://boardgamegeek.com): PocketBGG's data, through BGG's XML API and under its terms
- [FreeInk SDK](https://github.com/ma-r-s/freeink-sdk): hardware libraries (MIT)
- [wolfSSL](https://www.wolfssl.com/): HTTPS (GPLv2 or later, or commercial)
- [SdFat](https://github.com/greiman/SdFat): SD card access (MIT)
- Jersey 25: the font (SIL Open Font License)
- [epdiy](https://github.com/vroland/epdiy) by Valentin Roland: the glyph and character-range layout the font headers are stored in, in `src/core/fonts/EpdFontData.h` (LGPL-3.0)
- Noto Sans Symbols 2: the suit marks on playing cards, drawn from its card-suit glyphs (SIL Open Font License, in `src/ui/cards/OFL-Noto.txt`)

Zork I, II and III are © Microsoft, released under the MIT licence. Sokoban's level packs are by David W. Skinner and Aymeric du Peloux, published with their permission. Word Ladder's word lists come from Alan Beale's 12dicts and Kevin Atkinson's AGID.

Karuba Tiles draws for Karuba, a game by Rüdiger Dorn published by HABA. This project isn't affiliated with either, and its tile drawings are its own.

Island Maps' layouts are the official islands of Forbidden Island, a game by Matt Leacock published by Gamewright, and fan-made islands by the players named in [its README](src/games/islandmaps/README.md). This project isn't affiliated with either.

Sensei Duel deals the move cards of Onitama, a game by Shimpei Sato published by Arcane Wonders. This project isn't affiliated with either, and its card drawings are its own.

Wordle and Connections are trademarks of The New York Times Company, and this project isn't affiliated with it. The firmware ships no puzzles: the device downloads them when you ask, from [mfilej/wrdl](https://github.com/mfilej/wrdl), the New York Times and [Eyefyre/NYT-Connections-Answers](https://github.com/Eyefyre/NYT-Connections-Answers). These are other people's services: if one changes or stops, the game keeps the puzzles it already has but can't get new ones until PocketPlay is updated. The Connections test fixture in `tests/connections/` holds a copy of that archive and is never built into the firmware.

## Licence

PocketPlay's own code is under the MIT licence (`LICENSE`). Code and data copied from other projects keep their own licences, in the `LICENSE-*.txt` and `OFL-*.txt` files beside them, as listed under Credits.

The firmware links wolfSSL, which is under the GPL (version 2 or later), so a built firmware image as a whole is bound by the GPL: anyone who passes one on must also offer its source, which this repository is.
