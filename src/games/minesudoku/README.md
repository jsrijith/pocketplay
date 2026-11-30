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

- **Menu:** choose the `LEVEL` and the `VOLUME`. A dimmed one has no file on the SD card. Step through the books with `-` and `+`, or the Up and Down buttons, which wrap around from book 100 to book 1. Tap one of the book's 12 numbers to play it. A tick marks a puzzle you've solved, and the line under them shows how many you've solved in this volume.
- **A puzzle in progress** is framed on the menu, and `RESUME` returns to it. Starting a different puzzle lets it go. Looking through other levels, volumes and books doesn't.
- **Board:** tap a square to mark it a mine (a black disc). Tap it again for a dot, meaning "no mine", and again to blank it. Dots are only your notes: the puzzle is solved once every mine is marked, and nothing else.
- The capsule shows the level, volume, book and puzzle, with a tick if you've solved it before. Under it is how many mines you've marked.
- **Mistakes it shows:** a row, column or box with more than 3 mines is named under the board, and a number with more mines marked around it than it says is framed. It doesn't say whether a mine is in the wrong place until every mine is marked.
- `UNDO` takes back the last mark, and `RESTART` blanks the board, which `UNDO` can take back too. `NEXT` goes to the next puzzle, into the next book after a book's last.
- When it's solved, the capsule turns black and says `SOLVED!`. `NEXT` plays the next puzzle.
- `BACK` on the board returns to the menu, and on the menu to the home page. `RULES` on the menu explains the game.

## Saves

`minesudoku.sav` in `/.pocketplay/` holds the puzzle you're playing and every mark on it, and is written after every tap, so sleep or a flat battery brings back the same board. Undo isn't kept. `minesudoku-solved.bin` holds which puzzles you've solved, one mark for each of the 7,200. Marks go by level, volume and number in the file, so they stay right as long as the files aren't changed.

## Credits

An original game for PocketPlay, playing the puzzle files of [limesudoku](https://github.com/jbum/limesudoku), jbum's generator for KrazyDad's Lime Sudoku, which you copy onto the SD card yourself. The icon is Lucide's grid-3x3 (ISC licence).
