# Games

Each game lives in its own folder and owns everything inside it.

```
games/
  game.h           what every game must provide
  game_list.inc    the list of games: one line each
  games.h/.cpp     looks games up from the list; no game-specific code
  DESIGN.md        how a game's screens look
  <name>/          one folder per game, listed below
```

## The games

Each folder's `README.md` is for players. "From" says where a port came from; its licence sits beside the copied code.

| Folder | Game | From | Worth reading for |
|---|---|---|---|
| [`akari/`](akari/) | Akari | davozola's CrossPlay fork | UNDO without a copy of the board: a tap steps a square round three marks, so two more taps take it back |
| [`authoritytracker/`](authoritytracker/) | Authority Tracker | Original | The smallest original game: two scores and their buttons |
| [`bingocaller/`](bingocaller/) | Bingo Caller | Original | A random draw with no repeats, and a board of what's been called |
| [`checkers/`](checkers/) | Checkers | CrossPlay | A board drawn from either side, for a match between two devices where both sides move |
| [`chesspuzzles/`](chesspuzzles/) | Chess Puzzles | touch-licorice-apps | Built-in puzzle banks and a chess board you play a line out on |
| [`codebreaker/`](codebreaker/) | Code Breaker | davozola's CrossPlay fork | Save, record and tap geometry kept apart from the screen, with a record that loads only if each mode's numbers could have happened |
| [`connectfour/`](connectfour/) | Connect Four | CrossPlay | A computer opponent that searches seven moves ahead between taps |
| [`connections/`](connections/) | Connections | CrossPlay | A download parsed as it arrives, and a layout tested on every board |
| [`crowncrest/`](crowncrest/) | Crown & Crest | Original | Fair dice: rejection sampling, checked over 600,000 rolls in the tests |
| [`diceroller/`](diceroller/) | Dice Roller | Original | One button and one result: a small screen to copy |
| [`dotsandboxes/`](dotsandboxes/) | Dots and Boxes | davozola's CrossPlay fork | Taps found by the nearest free line (`dotsandboxes_layout.h`), and a nearby turn of several lines held until `SUBMIT`, then sent as one move (`dotsandboxes_link.h`) |
| [`dungeon/`](dungeon/) | D&Diagrams | CrossPlay | The worked example of a port, with a layout struct for taps |
| [`farkle/`](farkle/) | Farkle | Original | Two players passing one device, and a whole-game state struct ready to send to a second one |
| [`fourqueens/`](fourqueens/) | Four Queens | Original | A game kept as its list of moves, with a repeated position found by replaying it, and a test that searches every placement to show a player is never left without a move. Nearby, only the newest move travels and each side adds it to its own list (`fourqueens_link.h`) |
| [`game2048/`](game2048/) | 2048 | touch-licorice-apps | Swipes and the Up and Down buttons moving the whole board |
| [`gridgambit/`](gridgambit/) | Grid Gambit | Original | Puzzles made between taps (`Game::update`), graded by a solver |
| [`hashi/`](hashi/) | Hashi | touch-licorice-apps | Taps on the water between two cells, found from the same geometry that draws the board (`hashi_layout.h`) |
| [`hearts/`](hearts/) | Hearts | CrossPlay | Three computer players on a beat (`Game::update`), and the deck and card art shared with Solitaire (`core/cards.h`, `ui/cards/`) |
| [`islandmaps/`](islandmaps/) | Island Maps | Original | Up and Down stepping through a built-in list |
| [`karubatiles/`](karubatiles/) | Karuba Tiles | Original | A tile drawn pixel by pixel from a table of its paths |
| [`kakuro/`](kakuro/) | Kakuro | touch-licorice-apps | Digit keys for the selected cell, and the ways to make each run |
| [`knucklebones/`](knucklebones/) | Knucklebones | CrossPlay | A computer opponent that plays between taps, and a nearby match whose dice come from the state each side sends |
| [`knightstour/`](knightstour/) | Knight's Tour | touch-licorice-apps | A path of squares that is the whole save, checked jump by jump as it loads, and Warnsdorff's rule as a hint |
| [`lastpiece/`](lastpiece/) | Last Piece | Original | Levels the player copies onto the card, checked as they're read |
| [`lightsout/`](lightsout/) | Lights Out | touch-licorice-apps | A small board game with hint and undo |
| [`minesudoku/`](minesudoku/) | Mine Sudoku | Original | Puzzles read from files the player copies onto the SD card, numbered as the source's books, and a file kept in PSRAM so stepping through it doesn't read the card |
| [`minesweeper/`](minesweeper/) | Minesweeper | CrossPlay | Acting on a held finger (`Game::usesHold`) |
| [`nonogram/`](nonogram/) | Nonograms | touch-licorice-apps | Half-done puzzles kept in a blob; saves as `nonograms` |
| [`oneclue/`](oneclue/) | One Clue | Original | A deck of cards dealt without repeats, for a party game |
| [`patchworkdoodle/`](patchworkdoodle/) | Patchwork Doodle | Original | A table of cards in fixed places, with a marker that counts on past the empty ones, drawn in landscape |
| [`pegsolitaire/`](pegsolitaire/) | Peg Solitaire | touch-licorice-apps | Two boards, undo and a best score per board |
| [`polyominopanic/`](polyominopanic/) | Polyomino Panic | Original | Drawing shapes from a deck for a game played on paper |
| [`reversi/`](reversi/) | Reversi | davozola's CrossPlay fork | A game kept as its list of moves, so the save, UNDO, its checks and a nearby move (`reversi_link.h`) all replay it |
| [`secretkeeper/`](secretkeeper/) | Secret Keeper | CrossPlay (Insider) | A clock that repaints only when its 15 or 5-second step moves (`Game::update`), kept awake by `Game::busy` |
| [`senseiduel/`](senseiduel/) | Sensei Duel | Original | Half the screen drawn upside down for a player across the table (`getPixel()` and a scratch frame) |
| [`seabattle/`](seabattle/) | Sea Battle | CrossPlay | A setup step over the link, where each side sends its fleet in turn |
| [`shikaku/`](shikaku/) | Shikaku | davozola's CrossPlay fork | A rectangle made from two tapped corners, and UNDO by replaying a log of changes onto a base board |
| [`queens/`](queens/) | Queens | touch-licorice-apps | Puzzle banks in six sizes, and hints |
| [`sokoban/`](sokoban/) | Sokoban | touch-licorice-apps | Swipes (`Game::onSwipe`), level packs and a best per level |
| [`slitherlink/`](slitherlink/) | Slitherlink | davozola's CrossPlay fork | Taps on the edges between dots, found from the nearest side of the square under the finger in the same geometry that draws them (`slitherlink_layout.h`) |
| [`solitaire/`](solitaire/) | Solitaire | CrossPlay | A game drawn in landscape |
| [`sudoku/`](sudoku/) | Sudoku | CrossPlay | Puzzles made between taps (`Game::update`), with pencil marks |
| [`suguru/`](suguru/) | Suguru | touch-licorice-apps | Outlined regions on a grid, in four banks |
| [`symboldice/`](symboldice/) | Symbol Dice | Original | Dice of symbols and a turn counter for a roll-and-write game |
| [`settlerdice/`](settlerdice/) | Settler Dice | Original | Resource dice drawn from shapes at any size, and a table that checks what goes where |
| [`textadv/`](textadv/) | Text Adventures | touch-licorice-apps | Story files from the card, and the Z-machine run between taps |
| [`thinkalike/`](thinkalike/) | Think Alike | Original | A text file the player edits on the card, reshuffled when it changes |
| [`tictactoe/`](tictactoe/) | Tic Tac Toe | CrossPlay | The smallest game: the example to copy |
| [`wordladder/`](wordladder/) | Word Ladder | touch-licorice-apps | Built-in puzzles played in order, with a tick for each one solved |
| [`wordle/`](wordle/) | Wordle | CrossPlay | A larger example: several views, downloads and big saves |
| [`yachtdice/`](yachtdice/) | Yacht Dice | CrossPlay | A turn of several steps, and a computer opponent paced so its rolls can be seen |

Read `DESIGN.md` before drawing anything, and use `tools/preview/run.sh` to see the screens on the PC.

## Adding a game

1. Create `src/games/<name>/`, with the folder name in lowercase and no spaces.
2. Implement `Game` from `games/game.h`, and define a function that returns it, such as `Game& ticTacToe()`.
3. Add one line to `game_list.inc`: `GAME(ticTacToe)`, and a row to the table above.
4. Add a line to `tools/preview/screenshots.sh` with the taps that reach a screen of play, run `tools/preview/screenshots.sh <name>`, and add a `## Screenshot` section to the game's `README.md` like the other games'.
5. In the root `README.md`, add a row to the table under "Games included" that fits the game (word, logic, chess, card and board, or tabletop companion), with its name linked to its `README.md`, and raise the count in the opening ("a home page of N games") to the number of lines in `game_list.inc`. If the game was ported, raise the count of games from its source in the same paragraph.
6. In the root `README.md`'s "What's on the SD card", add a row for the game to the `/.pocketplay/` table with each file it saves, such as `sudoku.sav` and `sudoku-record.sav`, in the same order as "Games included". If the game reads files the player copies onto the SD card, add its folder to the tree and the folders table too.

PlatformIO compiles every file under `src/`, so the build needs no changes. The game then appears on the home page and reopens after waking.

## Making a game multiplayer

Two devices can play a game over the radio (`core/link/`, from CrossPlay). Yacht Dice is the worked example: its `PLAY NEARBY` is in `yachtdice.cpp`, and `tests/yachtdice/test_yachtdice_link.cpp` plays whole games between two devices on the PC.

1. **Choose the shared state:** usually the whole game, as a struct that is trivially copyable and at most 192 bytes. For a CrossPlay port, use CrossPlay's struct unchanged and its `GameId`, and `static_assert` the struct's size, so the game also plays CrossPlay devices. Otherwise take a `GameId` in `0xE0xx`, add it to `kAllGameIds` in `core/link/play.h`, and raise it whenever the struct's layout changes.
2. **Hold a `linkplay::Play<State>` and then a `linkplay::Match`**, in that order, and implement `linkplay::MatchHost`: `onMatchStart(goesFirst)` sets up a fresh game; `takeOpponentState()` takes the state with `play.takeOpponent()` into a scratch copy and keeps it only if the rules could have made it; `matchGameOver()`; `onMatchEnded()` records the result and shows the final board; `onLinkEnded()` goes back to the menu.
3. **Keep the match apart from the solo game**, in its own state, so a match never overwrites a game that's saved to resume. A match isn't saved.
4. **Wire it in:** a `PLAY NEARBY` row calls `match.enter(gameId, linkplay::deviceName())` and says so if it returns false. `update()` returns `match.update(millis())` while `match.active()`. `onTap()` and `draw()` hand over to `ui/link/link_screens.h` while `match.ownsScreen()`, and `draw()` calls `match.notePainted(millis())` after the game's own screen. After your move, `play.play(state)`, and only while `match.yourTurn()`. `BACK` calls `match.leave()`. `busy()` returns `match.keepAwake()`.
5. **Test it** over `tests/link/FakeLink.h`, with a lossy link as well as a clean one, and check both devices end on the same state.

Only one device's random numbers may count: the side that moves first deals, and its state carries the seed.

`goesFirst` is only right for the first game. The link doesn't reset the turn for another one: whoever didn't send the last move goes next, and `onMatchStart()` gets the first game's coin toss again. A game whose matches end after an even number of moves, as Yacht Dice's do, never notices. One that ends on the winner's move, as Tic Tac Toe does, has to work out who moves first itself (`tictactoe_flow.h`'s `nextMark()`).

## What a game's folder holds

| File | Purpose | May use |
|---|---|---|
| `<name>.h`, `<name>.cpp` | The `Game`: screen and taps | `core/`, `ui/`, `games/game.h` |
| `<name>_rules.h` | The rules | Only the C++ standard library |
| `<name>_save.h`, `<name>_save.cpp` | The game state as bytes | Its own rules |
| `README.md` | How it plays, and what it saves | |
| `LICENSE-*.txt` | The licence of any code copied in, kept beside that code | |

Small games don't need every file, but keep rules and save packing free of screen and card code, so they can be tested off the device.

## The boundaries

- **Don't include another game's files.** If two games need the same code, move it to `ui/` or `core/` in a change of its own.
- **Keep everything inside the folder private.** Use a namespace named after the game for the rules and save code, and an unnamed namespace in `<name>.cpp`.
- **Keep game code out of the shared files.** A game shouldn't need changes to `shell/`, `ui/` or `core/`. If it does, make that change on its own first, because that's the part that can conflict with other branches.
- **Name save files after the folder:** `tictactoe`, or `tictactoe-stats` for a second one. All saves share `/.pocketplay/`, so treat every name that starts with an existing folder's name as taken, along with `session`, `settings`, `networks` and `home`, which the shell and Settings use. One game breaks the rule: `nonogram/` saves as `nonograms` and `nonograms-grids`, so those are taken too. Don't rename them, or existing saves stop loading.

The save rules are in `CLAUDE.md`, under Storage.
