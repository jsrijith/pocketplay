# Mine Sudoku

Minesweeper meets Sudoku: find the 27 mines on a 9x9 grid, using the numbers and the rule that every row, column and box holds exactly three. The puzzles are files you copy onto the SD card, in three levels, numbered by volume, book and puzzle, so you can play the same puzzle as someone with the printed book.

## Screenshot

<img src="screenshot.png" alt="Mine Sudoku being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## Rules

- Every row, every column and every 3x3 box holds exactly 3 mines, so the grid has 27.
- A number is never a mine. It says how many of the 8 squares around it (fewer at an edge) are mines.
- Mark every mine. Every puzzle has one answer, which can be found by reasoning, without guessing.

## Putting puzzles on the SD card

The game reads the folder `/minesudoku` on the SD card, and makes it the first time it opens. The puzzles are the files of [limesudoku](https://github.com/jbum/limesudoku), in its [puzzledata](https://github.com/jbum/limesudoku/tree/main/puzzledata) folder. They aren't part of PocketPlay, so copy them yourself:

| Level | Files |
|---|---|
| `EASY` | `lime-easy-V1.tsv`, `lime-easy-V2.tsv` |
| `MEDIUM` | `lime-med-V1.tsv`, `lime-med-V2.tsv` |
| `HARD` | `lime-hard-V1.tsv`, `lime-hard-V2.tsv` |

Copy the ones you want with their names unchanged: the game offers only the levels and volumes whose files it finds. To download one, open it on GitHub and use "Download raw file". Or put the SD card in a Windows PC and run this in PowerShell, with the SD card's drive letter in place of `E:`, to download all six:

```powershell
$dest = "E:\minesudoku"
New-Item -ItemType Directory -Force -Path $dest | Out-Null
foreach ($f in "easy-V1","easy-V2","med-V1","med-V2","hard-V1","hard-V2") {
  Invoke-WebRequest "https://raw.githubusercontent.com/jbum/limesudoku/main/puzzledata/lime-$f.tsv" -OutFile "$dest\lime-$f.tsv"
}
```

Each file holds 1,200 puzzles: 100 books of 12. Book 3, puzzle 7 is the 31st puzzle in the file. The game reads the folder each time it opens, so files added on a computer count straight away. The jigsaw and variety files aren't used.

## Getting around

It's laid out as Queens is: the game opens on the board, at the puzzle you were on.

- **Hold** a square for under half a second (400 ms) to mark a **mine**, a black disc, and hold it again to take it off. The square gets a heavy border while the hold builds.
- **Tap** a square for a small **dot**, meaning "no mine", and tap it again to take it off. A tap on a mine turns it into a dot.
- Dots are only your notes: the puzzle is solved once every mine is marked, and nothing else.
- The capsule shows the level and volume, the book and the puzzle, such as `EASY 1   BOOK 3  #7`, with a tick if you've solved it before. Under the board is how many mines you've marked.
- **Mistakes it shows:** a row, column or box with more than 3 mines is named under the board, and a number with more mines marked around it than it says is framed. Whether a mine is in the wrong place it only says when all 27 are marked, or when you ask for a hint.
- `UNDO` takes back your last mark, up to 200.
- `HINT` takes off a wrong mine, or else a dot where a mine belongs, or else marks a mine. The square it changed is bracketed. `UNDO` can take it back.
- `NEXT`, or the Down button, goes to the next puzzle, and the Up button to the one before. Both wrap round at the ends of the file, and a new puzzle starts blank.
- `MORE` lists the six levels and volumes with how many of each you've solved. Tap one to play it, at the puzzle you were on there. A dimmed one has no file on the SD card. Under them is the book you're in: `-` and `+`, or Up and Down while `MORE` is open, go to the first puzzle of the book before or after. `MORE` also has `PREVIOUS`, `START OVER` (blanks the board, which `UNDO` can take back) and `RULES`.
- Once solved, the capsule turns black and says `SOLVED`, and `NEXT` gives you the next puzzle.
- `BACK` in the header returns to the home page. The board is kept, so you can finish it later.

## Saves

All in `/.pocketplay/`:

| Name | Holds |
|---|---|
| `minesudoku.sav` | The level and volume you're on, your place in every one, and the marks on the board. Written on every mark, so sleep or a flat battery brings back the same board. |
| `minesudoku-solved.bin` | Which puzzles you've solved, one mark for each of the 7,200. |

Places and solved marks go by level, volume and number in the file, so they stay right as long as the files aren't changed.

## Credits

An original game for PocketPlay, playing the puzzle files of [limesudoku](https://github.com/jbum/limesudoku), jbum's generator for KrazyDad's Lime Sudoku, which you copy onto the SD card yourself. The icon is Lucide's grid-3x3 (ISC licence).
