// Four Queens' rules: the opening, queen slides, lines of four, that nobody is ever left
// without a move, the repeat and limit draws, UNDO and who starts.

#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "fourqueens_rules.h"

using namespace fourqueens;

namespace {

int checks = 0;
int failures = 0;

#define CHECK(cond)                                               \
  do {                                                            \
    ++checks;                                                     \
    if (!(cond)) {                                                \
      ++failures;                                                 \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
    }                                                             \
  } while (0)

Board emptyBoard(uint8_t turn) {
  Board board;
  std::memset(board.cell, kEmpty, kCells);
  board.turn = turn;
  return board;
}

bool hasTarget(const uint8_t* targets, int count, int square) {
  for (int i = 0; i < count; ++i) {
    if (targets[i] == square) return true;
  }
  return false;
}

Board boardOf(const Game& game) {
  Board board;
  replay(game, board);
  return board;
}

// Plays a list of {from, to} moves, and counts how many play() took.
int playAll(Game& game, const int (*moves)[2], int count) {
  int played = 0;
  for (int i = 0; i < count; ++i) {
    if (!play(game, Move{static_cast<uint8_t>(moves[i][0]), static_cast<uint8_t>(moves[i][1])})) break;
    ++played;
  }
  return played;
}

void testOpening() {
  Board board;
  startBoard(board, kWhite);
  int white = 0;
  int black = 0;
  for (const uint8_t cell : board.cell) {
    if (cell == kWhite) ++white;
    if (cell == kBlack) ++black;
  }
  CHECK(white == kQueens);
  CHECK(black == kQueens);
  CHECK(board.cell[0] == kBlack && board.cell[1] == kWhite && board.cell[4] == kBlack);
  CHECK(board.cell[10] == kWhite && board.cell[14] == kBlack);
  CHECK(board.cell[20] == kWhite && board.cell[21] == kBlack && board.cell[24] == kWhite);
  CHECK(board.turn == kWhite);
  CHECK(!winningLine(board, kWhite, nullptr));
  CHECK(!winningLine(board, kBlack, nullptr));

  // Who starts is the only thing SWAP changes.
  Game game;
  start(game, kBlack);
  CHECK(boardOf(game).turn == kBlack);
  CHECK(!play(game, Move{20, 15}));  // a white queen, on black's turn
  CHECK(play(game, Move{21, 16}));
  CHECK(boardOf(game).turn == kWhite);
}

void testSlides() {
  // A lone queen in the middle reaches every square on its eight lines: 16.
  Board board = emptyBoard(kWhite);
  board.cell[12] = kWhite;
  uint8_t targets[kMaxTargets];
  CHECK(slideTargets(board, 12, targets) == 16);
  CHECK(hasTarget(targets, 16, 0) && hasTarget(targets, 16, 24) && hasTarget(targets, 16, 2) && hasTarget(targets, 16, 10));
  CHECK(!hasTarget(targets, 16, 1));  // a knight's step away

  // A queen in the way stops the slide before it, of either colour: no jumping, no taking.
  board.cell[17] = kBlack;
  board.cell[6] = kWhite;
  const int count = slideTargets(board, 12, targets);
  CHECK(!hasTarget(targets, count, 17));
  CHECK(!hasTarget(targets, count, 22));
  CHECK(!hasTarget(targets, count, 6));
  CHECK(!hasTarget(targets, count, 0));
  CHECK(hasTarget(targets, count, 7) && hasTarget(targets, count, 2));
  CHECK(isLegal(board, Move{12, 2}));
  CHECK(!isLegal(board, Move{12, 22}));  // over a black queen
  CHECK(!isLegal(board, Move{12, 17}));  // onto one
  CHECK(!isLegal(board, Move{12, 12}));  // staying put isn't a move
  CHECK(!isLegal(board, Move{17, 16}));  // black's queen on white's turn
  CHECK(!isLegal(board, Move{12, 25}));  // off the board

  // In the opening, the corner queen at 0 goes down to 5 (10 is white) or along its
  // diagonal to 6, 12 or 18 (24 is white).
  Board opening;
  startBoard(opening, kWhite);
  CHECK(slideTargets(opening, 0, targets) == 4);
  CHECK(slideTargets(opening, 7, targets) == 0);  // an empty square has no queen to move
}

void testLines() {
  int line[kLine] = {};
  Board board = emptyBoard(kWhite);
  // A row, at the right-hand end: four of five.
  for (const int i : {6, 7, 8, 9}) board.cell[i] = kBlack;
  CHECK(winningLine(board, kBlack, line));
  CHECK(line[0] == 6 && line[3] == 9);
  CHECK(!winningLine(board, kWhite, nullptr));

  // Three is not enough, nor four with a gap.
  board = emptyBoard(kWhite);
  for (const int i : {5, 6, 7, 9}) board.cell[i] = kWhite;
  CHECK(!winningLine(board, kWhite, nullptr));

  board = emptyBoard(kWhite);
  for (const int i : {2, 7, 12, 17}) board.cell[i] = kWhite;  // a column
  CHECK(winningLine(board, kWhite, line));
  CHECK(line[0] == 2 && line[3] == 17);

  board = emptyBoard(kWhite);
  for (const int i : {6, 12, 18, 24}) board.cell[i] = kWhite;  // down-right
  CHECK(winningLine(board, kWhite, nullptr));

  board = emptyBoard(kWhite);
  for (const int i : {1, 7, 13, 19}) board.cell[i] = kWhite;  // the short diagonal
  CHECK(winningLine(board, kWhite, nullptr));

  board = emptyBoard(kWhite);
  for (const int i : {4, 8, 12, 16}) board.cell[i] = kWhite;  // down-left
  CHECK(winningLine(board, kWhite, nullptr));

  board = emptyBoard(kWhite);
  for (const int i : {9, 13, 17, 21}) board.cell[i] = kWhite;  // down-left, lower
  CHECK(winningLine(board, kWhite, nullptr));

  // A line mixed with the other colour doesn't count.
  board = emptyBoard(kWhite);
  for (const int i : {10, 11, 12}) board.cell[i] = kWhite;
  board.cell[13] = kBlack;
  CHECK(!winningLine(board, kWhite, nullptr));
}

// White lines up 15, 16, 17 and 18 on row 4 while black steps a corner queen to and fro.
void testWin() {
  Game game;
  start(game, kWhite);
  static constexpr int kMoves[][2] = {{20, 15}, {0, 5}, {22, 17}, {5, 0}, {10, 16}, {0, 5}};
  CHECK(playAll(game, kMoves, 6) == 6);
  CHECK(outcome(game) == Outcome::Running);
  CHECK(play(game, Move{24, 18}));
  CHECK(outcome(game) == Outcome::WhiteWins);
  CHECK(over(game));
  Board board;
  CHECK(replay(game, board));
  int line[kLine] = {};
  CHECK(winningLine(board, kWhite, line));
  CHECK(line[0] == 15 && line[3] == 18);

  // Nothing more is played after a win, and UNDO takes the winning move back.
  CHECK(!play(game, Move{5, 6}));
  CHECK(undo(game));
  CHECK(outcome(game) == Outcome::Running);
  CHECK(game.plies == 6);
}

// A player is never left without a move: every way six queens can be walled in by six
// others leaves four of the wall in a line, so that game has already been won. Checked
// over all 177,100 placements of the walled-in side, for both colours at once, since
// the board doesn't care which is which.
void testNeverStuck() {
  int lines[64][kLine];
  int lineCount = 0;
  {
    static constexpr int kDirs[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
    for (int row = 0; row < kSize; ++row) {
      for (int col = 0; col < kSize; ++col) {
        for (const auto& dir : kDirs) {
          const int endRow = row + dir[0] * (kLine - 1);
          const int endCol = col + dir[1] * (kLine - 1);
          if (endRow < 0 || endRow >= kSize || endCol < 0 || endCol >= kSize) continue;
          for (int k = 0; k < kLine; ++k) lines[lineCount][k] = (row + dir[0] * k) * kSize + col + dir[1] * k;
          ++lineCount;
        }
      }
    }
  }
  const auto hasLine = [&](uint32_t set) {
    for (int i = 0; i < lineCount; ++i) {
      uint32_t mask = 0;
      for (int k = 0; k < kLine; ++k) mask |= 1u << lines[i][k];
      if ((set & mask) == mask) return true;
    }
    return false;
  };
  uint32_t around[kCells] = {};
  for (int i = 0; i < kCells; ++i) {
    for (int dr = -1; dr <= 1; ++dr) {
      for (int dc = -1; dc <= 1; ++dc) {
        const int row = i / kSize + dr;
        const int col = i % kSize + dc;
        if ((dr != 0 || dc != 0) && row >= 0 && row < kSize && col >= 0 && col < kSize) around[i] |= 1u << (row * kSize + col);
      }
    }
  }

  int placements = 0;
  int walledIn = 0;
  int wallsWithoutLine = 0;
  int pick[kQueens] = {0, 1, 2, 3, 4, 5};
  while (true) {
    ++placements;
    uint32_t walled = 0;
    for (const int i : pick) walled |= 1u << i;
    uint32_t wall = 0;
    for (const int i : pick) wall |= around[i];
    wall &= ~walled;
    const int needed = __builtin_popcount(wall);
    if (!hasLine(walled) && needed <= kQueens) {
      // The other side's spare queens, if any, can stand on any free square.
      const int spare = kQueens - needed;
      uint32_t free = ((1u << kCells) - 1) & ~walled & ~wall;
      int freeSquares[kCells];
      int freeCount = 0;
      for (int i = 0; i < kCells; ++i) {
        if (free & (1u << i)) freeSquares[freeCount++] = i;
      }
      // Every choice of spare squares: spare is small (at most 6 - 3).
      const auto tryWalls = [&](auto& self, int from, int left, uint32_t set) -> void {
        if (left == 0) {
          ++walledIn;
          if (!hasLine(set)) ++wallsWithoutLine;
          return;
        }
        for (int i = from; i < freeCount; ++i) self(self, i + 1, left - 1, set | (1u << freeSquares[i]));
      };
      tryWalls(tryWalls, 0, spare, wall);
    }
    // The next six squares, in order.
    int k = kQueens - 1;
    while (k >= 0 && pick[k] == kCells - kQueens + k) --k;
    if (k < 0) break;
    ++pick[k];
    for (int j = k + 1; j < kQueens; ++j) pick[j] = pick[j - 1] + 1;
  }
  CHECK(placements == 177100);
  CHECK(walledIn > 0);  // walls exist, so the search isn't vacuous
  CHECK(wallsWithoutLine == 0);
}

void testRepeat() {
  // White's 10 and black's 14 step down and back: the opening comes round again after
  // four moves, and a third time after eight, which is a draw.
  static constexpr int kCycle[][2] = {{10, 15}, {14, 19}, {15, 10}, {19, 14}};
  Game game;
  start(game, kWhite);
  CHECK(playAll(game, kCycle, 4) == 4);
  Board board;
  Outcome result = Outcome::Running;
  int seen = 0;
  CHECK(replay(game, board, &result, &seen));
  CHECK(seen == 2);
  CHECK(result == Outcome::Running);
  CHECK(playAll(game, kCycle, 3) == 3);
  CHECK(outcome(game) == Outcome::Running);
  CHECK(play(game, Move{19, 14}));
  CHECK(replay(game, board, &result, &seen));
  CHECK(seen == 3);
  CHECK(result == Outcome::DrawRepeat);
  CHECK(isDraw(result));
  CHECK(!play(game, Move{10, 15}));

  // The same squares with the other player to move is another position.
  Board a;
  startBoard(a, kWhite);
  Board b;
  startBoard(b, kBlack);
  CHECK(positionKey(a) != positionKey(b));
}

void testJudge() {
  Board board;
  startBoard(board, kWhite);
  CHECK(judge(board, 1, kMaxPlies - 1) == Outcome::Running);
  CHECK(judge(board, 1, kMaxPlies) == Outcome::DrawLimit);
  CHECK(judge(board, 3, 10) == Outcome::DrawRepeat);

  // The player to move has no move. Never seen in play (testNeverStuck), so judge() is
  // checked on a full board, coloured in pairs of columns so no line of four forms.
  Board full = emptyBoard(kWhite);
  for (int i = 0; i < kCells; ++i) full.cell[i] = ((i / kSize + (i % kSize) / 2) % 2 == 0) ? kWhite : kBlack;
  CHECK(!winningLine(full, kWhite, nullptr));
  CHECK(!winningLine(full, kBlack, nullptr));
  CHECK(judge(full, 1, 10) == Outcome::DrawStuck);
  // A line beats every draw.
  Board won = emptyBoard(kBlack);
  for (const int i : {0, 1, 2, 3}) won.cell[i] = kWhite;
  CHECK(judge(won, 3, kMaxPlies) == Outcome::WhiteWins);
}

void testUndo() {
  Game game;
  start(game, kWhite);
  CHECK(!undo(game));
  CHECK(play(game, Move{20, 15}));
  CHECK(play(game, Move{0, 5}));
  CHECK(undo(game));
  CHECK(game.plies == 1);
  CHECK(boardOf(game).turn == kBlack);
  CHECK(undo(game));
  CHECK(game.plies == 0);
  Board opening;
  startBoard(opening, kWhite);
  CHECK(positionKey(boardOf(game)) == positionKey(opening));
}

void testReplayRefuses() {
  Game game;
  start(game, kWhite);
  game.moves[0] = Move{20, 10};  // onto a queen
  game.plies = 1;
  Board board;
  CHECK(!replay(game, board));
  game.first = 7;
  game.plies = 0;
  CHECK(!replay(game, board));
  game.first = kWhite;
  game.plies = kMaxPlies + 1;
  CHECK(!replay(game, board));
}

}  // namespace

int main() {
  testOpening();
  testSlides();
  testLines();
  testWin();
  testNeverStuck();
  testRepeat();
  testJudge();
  testUndo();
  testReplayRefuses();
  std::printf("fourqueens rules: %d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
