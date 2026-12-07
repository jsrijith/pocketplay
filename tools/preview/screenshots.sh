#!/usr/bin/env bash
# Draws the screenshot in every game's and app's README: a screen of it being played, made by
# tapping through the real game in the preview (README.md here). Run it again after changing a
# screen, and commit the PNGs it writes.
#
#   tools/preview/screenshots.sh              every game and app
#   tools/preview/screenshots.sh sudoku wordle  only these folders
#
# Each line below is a folder, its function, and the commands that reach the screen to show.
# The screenshot is taken after the last command, into <folder>/screenshot.png. Games that read
# downloaded or card data get made-up data from screenshot_data.py. frame.py puts a thin black
# border around each one, so a white screen doesn't fade into a white page.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
HERE="$ROOT/tools/preview"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
python3 -I "$HERE/screenshot_data.py" "$WORK/data"
DATA="$WORK/data"

SHOTS=(
  "akari akariGame tap:129,197 tap:203,271 tap:277,345 tap:55,419 tap:55,419"
  "authoritytracker authorityTrackerGame tap:240,372 tap:240,372 tap:84,692 tap:392,628"
  "bingocaller bingoCallerGame tap:240,204 tap:318,758 tap:318,758 tap:318,758 tap:318,758 tap:318,758 tap:318,758 tap:318,758"
  "checkers checkersGame tap:240,620 tap:156,425 tap:212,369 update tap:268,425 tap:324,369 update tap:100,481"
  "chesspuzzles chessPuzzlesGame"
  "codebreaker codeBreakerGame tap:240,618 tap:50,690 tap:126,690 tap:202,690 tap:278,690 tap:356,758 tap:278,690 tap:278,690 tap:50,690 tap:202,690 tap:356,758 tap:354,690 tap:430,690 tap:354,690 tap:430,690 tap:356,758 tap:278,690 tap:202,690"
  "connectfour connectFourGame tap:240,686 tap:242,340 update tap:306,340 update tap:178,340 update"
  "connections connectionsGame tap:150,160 tap:297,218 tap:182,218 tap:67,333 tap:182,563 tap:395,758 tap:297,448 tap:182,448"
  "crowncrest crownCrestGame tap:400,756"
  "diceroller diceRollerGame tap:355,756 tap:355,756 tap:355,756"
  "dotsandboxes dotsAndBoxesGame tap:240,753 tap:81,128 update tap:28,181 update tap:81,234 update tap:134,181 update tap:399,552 update tap:452,499 update tap:293,446 update update"
  "dungeon dungeonGame tap:240,756"
  "farkle farkleGame tap:240,680 tap:240,758 tap:85,316 tap:240,316 tap:395,316 tap:85,470 tap:240,470 tap:395,470 tap:124,758 tap:85,316 tap:240,316 tap:395,470 tap:240,470"
  "fourqueens fourQueensGame tap:240,620 tap:68,504 tap:68,418 tap:412,160 tap:412,246 tap:240,504 tap:240,418 tap:412,332"
  "game2048 game2048Game swipe:400,400,100,400 swipe:240,600,240,300 swipe:100,400,400,400 swipe:240,300,240,600 swipe:400,400,100,400 swipe:240,600,240,300 swipe:400,400,100,400 swipe:240,600,240,300"
  "gridgambit gridGambitGame update"
  "islandmaps islandMapsGame"
  "karubatiles karubaTilesGame tap:300,758 tap:300,758 tap:300,758 tap:300,758 tap:300,758 tap:300,758 tap:300,758"
  "kakuro kakuroGame tap:182,758 tap:182,758 tap:182,758 tap:276,336"
  "shikaku shikakuGame tap:55,197 tap:55,271 tap:129,197 tap:351,271 tap:425,197 tap:425,345 tap:55,345 tap:55,567 tap:203,345 tap:277,419 tap:351,419 tap:351,567"
  "hashi hashiGame tap:112,272 tap:240,272 tap:432,272 tap:432,272 tap:192,320 tap:192,320 tap:112,400 tap:112,400 tap:320,320 tap:320,320 tap:432,400"
  "hearts heartsGame tap:200,438 tap:38,400 tap:94,400 tap:150,400 tap:734,28 update update update"
  "knucklebones knucklebonesGame tap:240,620 tap:164,570 update tap:240,570 update tap:164,570 update"
  "lastpiece lastPieceGame tap:81,248"
  "knightstour knightsTourGame tap:410,758 tap:240,139 tap:55,197 tap:203,271 tap:351,197 tap:425,345 tap:351,493 tap:203,567 tap:55,493 tap:129,345 tap:203,493 tap:55,567 tap:129,419 tap:277,345 tap:351,567 tap:425,419 tap:277,493 tap:425,567 tap:351,419 tap:203,345 tap:55,419 tap:129,567 tap:150,758"
  "lightsout lightsOutGame tap:158,354 tap:326,522"
  "minesudoku mineSudokuGame tap:240,758 press:98,192 hold:98,192 release press:145,192 hold:145,192 release press:427,192 hold:427,192 release press:239,239 hold:239,239 release press:333,239 hold:333,239 release press:380,239 hold:380,239 release press:51,286 hold:51,286 release press:192,286 hold:192,286 release press:286,286 hold:286,286 release press:239,333 hold:239,333 release press:286,333 hold:286,333 release press:380,333 hold:380,333 release press:98,380 hold:98,380 release press:333,380 hold:333,380 release press:427,380 hold:427,380 release tap:51,192 tap:192,192 tap:239,192 tap:286,192 tap:380,192 tap:98,239 tap:192,239 tap:286,239"
  "minesweeper minesweeperGame tap:240,686 tap:240,400"
  "nonogram nonogramGame tap:113,380 tap:150,380 tap:187,380 tap:224,380 tap:261,380 tap:298,380 tap:335,380 tap:372,380 tap:409,380 tap:446,380 tap:113,417 tap:150,417 tap:187,417 tap:224,417 tap:261,417 tap:298,417 tap:335,417 tap:372,417 tap:409,417 tap:446,417"
  "oneclue oneClueGame"
  "patchworkdoodle patchworkDoodleGame tap:700,438 down down down down down down down"
  "pegsolitaire pegSolitaireGame tap:240,310 tap:240,433 tap:364,372 tap:240,372"
  "polyominopanic polyominoPanicGame tap:240,758"
  "queens queensGame tap:240,758 tap:182,758 tap:182,758 tap:182,758"
  "reversi reversiGame tap:240,753 tap:213,253 update tap:266,412 update"
  "sokoban sokobanGame swipe:240,500,240,300 swipe:240,300,240,500 swipe:200,400,350,400"
  "secretkeeper secretKeeperGame tap:240,753 tap:240,400 tap:240,758 tap:240,400 tap:240,758 tap:240,400 tap:240,758 tap:240,400 tap:240,758 tap:240,400"
  "senseiduel senseiDuelGame tap:240,758 tap:124,768 tap:124,640"
  "seabattle seaBattleGame tap:240,690 tap:400,758 tap:221,325 tap:221,325 update tap:295,251 tap:295,251 update tap:147,399 tap:147,399 update tap:258,362"
  "slitherlink slitherlinkGame tap:203,160 tap:425,160 tap:55,234 tap:129,234 tap:277,234 tap:351,234 tap:203,308 tap:277,308 tap:351,308 tap:55,382 tap:129,382 tap:277,382 tap:351,456 tap:277,530 tap:425,530 tap:351,604 tap:166,197 tap:240,197 tap:388,197 tap:462,197"
  "solitaire solitaireGame tap:166,428"
  "sudoku sudokuGame tap:218,604 update tap:342,752 tap:342,752"
  "suguru suguruGame tap:153,297"
  "symboldice symbolDiceGame tap:60,758"
  "settlerdice settlerDiceGame down tap:278,238 tap:240,419 tap:354,238 tap:240,591 tap:50,238 tap:240,419 tap:126,238 tap:240,677"
  "textadv textAdventuresGame tap:240,140 update"
  "thinkalike thinkAlikeGame"
  "tictactoe ticTacToe tap:240,450 tap:100,320 tap:380,320"
  "wordladder wordLadderGame tap:86,758 tap:86,758"
  "wordle wordleGame tap:150,150 tap:194,746 tap:171,587 tap:59,664 tap:329,746 tap:127,587 tap:47,746 tap:104,664 tap:419,664 tap:59,664 tap:216,587 tap:127,587 tap:47,746 tap:441,587 tap:419,664"
  "yachtdice yachtDiceGame tap:240,620 tap:240,758 tap:92,143 tap:240,143 tap:240,758"
  "apps/calculator calculatorApp tap:67,632 tap:182,632 tap:412,422 tap:297,632"
  "apps/pocketbgg pocketBggApp"
)

export PREVIEW_BLOB_wordle_answers="$DATA/wordle-answers"
export PREVIEW_BLOB_wordle_words="$DATA/wordle-words"
export PREVIEW_BLOB_connections_pack="$DATA/connections-pack"
export PREVIEW_BLOB_pocketbgg_list="$DATA/pocketbgg-list"
export PREVIEW_BLOB_pocketbgg_plays="$DATA/pocketbgg-plays"
export PREVIEW_CARD="$DATA/card"

failed=0
for line in "${SHOTS[@]}"; do
  read -r folder function commands <<<"$line"
  if [ "$#" -gt 0 ] && ! printf '%s\n' "$@" | grep -qx "$folder"; then continue; fi
  case "$folder" in
    apps/*) target="$ROOT/src/$folder" ;;
    *) target="$ROOT/src/games/$folder" ;;
  esac
  out="$WORK/$(basename "$folder")"
  # shellcheck disable=SC2086
  if "$HERE/run.sh" "$folder" "$function" "$out" $commands shot:screenshot >"$out.log" 2>&1; then
    python3 -I "$HERE/frame.py" "$out/screenshot.png"
    cp "$out/screenshot.png" "$target/screenshot.png"
    echo "ok    $folder"
  else
    echo "FAIL  $folder (see the log below)"
    cat "$out.log"
    failed=1
  fi
done
exit "$failed"
