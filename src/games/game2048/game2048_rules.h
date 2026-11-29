#pragma once

#include <cstdint>

// 2048's rules, translated from the Lua of touch-licorice-apps' apps/game2048 (index.lua,
// MIT, LICENSE-licorice.txt), which follows CPR-vCodex's Game2048. No screen or card, so
// they can be tested off the device. They take a seed and never reach for the hardware's
// random numbers.
//
// Slide every tile toward the chosen edge, merge each adjacent equal pair once per move
// (nearest the edge first), add merged values to the score, then spawn a 2 (90%) or a 4
// (10%) in a random empty cell. Game over when the board is full and no neighbours are
// equal; reaching 2048 shows a message once and play continues.
namespace game2048 {

constexpr int kSize = 4;
constexpr int kCells = kSize * kSize;
constexpr uint32_t kGoal = 2048;

struct Game {
  uint32_t board[kCells] = {};  // row-major, 0 = empty
  uint32_t score = 0;
  uint32_t best = 0;
  bool won = false;   // 2048 has been reached once; the message isn't shown again
  bool over = false;  // full, and nothing can merge
};

enum class Dir { Up, Down, Left, Right };

inline uint32_t nextRandom(uint32_t& state) {
  if (state == 0) state = 0x9E3779B9u;  // xorshift never leaves 0
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

// Compacts a 4-cell line toward index 0 and merges each adjacent equal pair once.
// Returns whether anything changed, and adds the points gained to gained.
inline bool slideLine(uint32_t line[kSize], uint32_t& gained) {
  uint32_t compact[kSize];
  int n = 0;
  for (int i = 0; i < kSize; i++) {
    if (line[i] != 0) compact[n++] = line[i];
  }
  uint32_t result[kSize] = {};
  int r = 0;
  int i = 0;
  while (i < n) {
    if (i + 1 < n && compact[i + 1] == compact[i]) {
      const uint32_t merged = compact[i] * 2;
      result[r++] = merged;
      gained += merged;
      i += 2;
    } else {
      result[r++] = compact[i];
      i += 1;
    }
  }
  bool changed = false;
  for (int k = 0; k < kSize; k++) {
    if (result[k] != line[k]) changed = true;
    line[k] = result[k];
  }
  return changed;
}

// Slides the whole board toward dir. Returns whether anything changed, and adds the
// points gained to gained.
inline bool slide(uint32_t board[kCells], Dir dir, uint32_t& gained) {
  bool changed = false;
  for (int k = 0; k < kSize; k++) {
    int idx[kSize];
    for (int i = 0; i < kSize; i++) {  // i = 0 is the cell nearest the target edge
      int r = 0;
      int c = 0;
      switch (dir) {
        case Dir::Left: r = k; c = i; break;
        case Dir::Right: r = k; c = kSize - 1 - i; break;
        case Dir::Up: c = k; r = i; break;
        case Dir::Down: c = k; r = kSize - 1 - i; break;
      }
      idx[i] = r * kSize + c;
    }
    uint32_t line[kSize];
    for (int i = 0; i < kSize; i++) line[i] = board[idx[i]];
    if (slideLine(line, gained)) {
      changed = true;
      for (int i = 0; i < kSize; i++) board[idx[i]] = line[i];
    }
  }
  return changed;
}

// Puts a 2 (90%) or a 4 (10%) into a random empty cell; false when the board is full.
inline bool spawn(uint32_t board[kCells], uint32_t& rng) {
  int empty[kCells];
  int n = 0;
  for (int i = 0; i < kCells; i++) {
    if (board[i] == 0) empty[n++] = i;
  }
  if (n == 0) return false;
  const int at = empty[nextRandom(rng) % static_cast<uint32_t>(n)];
  board[at] = (nextRandom(rng) % 10 == 0) ? 4 : 2;
  return true;
}

inline bool gameOver(const uint32_t board[kCells]) {
  for (int i = 0; i < kCells; i++) {
    if (board[i] == 0) return false;
  }
  for (int r = 0; r < kSize; r++) {
    for (int c = 0; c < kSize; c++) {
      const uint32_t v = board[r * kSize + c];
      if (c + 1 < kSize && board[r * kSize + c + 1] == v) return false;
      if (r + 1 < kSize && board[(r + 1) * kSize + c] == v) return false;
    }
  }
  return true;
}

inline bool hasWon(const uint32_t board[kCells]) {
  for (int i = 0; i < kCells; i++) {
    if (board[i] >= kGoal) return true;
  }
  return false;
}

// A fresh board with two tiles. The best score carries over.
inline void newGame(Game& game, uint32_t& rng) {
  const uint32_t best = game.best;
  game = Game{};
  game.best = best;
  spawn(game.board, rng);
  spawn(game.board, rng);
}

enum class MoveResult { Nothing, Moved, Won, Over };

// One move. Nothing when the game is over or the slide changes nothing, as the source
// ignores those. Won the first time a 2048 appears, and Over once nothing can move.
inline MoveResult move(Game& game, Dir dir, uint32_t& rng) {
  if (game.over) return MoveResult::Nothing;
  uint32_t gained = 0;
  if (!slide(game.board, dir, gained)) return MoveResult::Nothing;
  game.score += gained;
  if (game.score > game.best) game.best = game.score;
  spawn(game.board, rng);
  MoveResult result = MoveResult::Moved;
  if (!game.won && hasWon(game.board)) {
    game.won = true;
    result = MoveResult::Won;
  }
  if (gameOver(game.board)) {
    game.over = true;
    result = MoveResult::Over;
  }
  return result;
}

// The direction of a swipe from its start to its end: whichever axis it moved more on.
inline Dir dirOf(int dx, int dy) {
  if (dx * dx >= dy * dy) return dx < 0 ? Dir::Left : Dir::Right;
  return dy < 0 ? Dir::Up : Dir::Down;
}

}  // namespace game2048
