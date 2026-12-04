#pragma once

#include <cstdint>

// Knight's Tour's rules, translated from touch-licorice-apps' apps/knightstour/src/main.lua (MIT,
// LICENSE-licorice.txt), with no screen or card. Move a chess knight so that it visits every square
// of the board exactly once. The first tap places it anywhere; after that it may only jump to a
// square it hasn't visited. Squares are row * n + column, from the top left.
namespace knightstour {

constexpr int kSizes = 2;
constexpr int kMaxSide = 8;
constexpr int kMaxCells = kMaxSide * kMaxSide;

// The source's sizes: 6x6 and 8x8. On 5x5 a full tour doesn't exist from every square.
inline int sideOf(int size) { return size == 0 ? 6 : 8; }

// The source's JUMPS, in its order (rows, then columns), which the hint's ties follow.
constexpr int kJumps[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};

struct Board {
  uint8_t n = 8;
  uint8_t path[kMaxCells] = {};   // the squares in the order visited
  int length = 0;
  uint8_t order[kMaxCells] = {};  // a square's move number, from 1, or 0 for not visited
};

inline void clear(Board& b, int n) {
  b = Board{};
  b.n = static_cast<uint8_t>(n);
}

inline int cells(const Board& b) { return b.n * b.n; }

// The knight's square, or -1 before it's placed.
inline int here(const Board& b) { return b.length > 0 ? b.path[b.length - 1] : -1; }

// moves_from: the squares not visited yet that a knight on cell can jump to, in the jumps' order.
// Returns how many, written to out if it isn't null.
inline int movesFrom(const Board& b, int cell, int* out) {
  const int r = cell / b.n, c = cell % b.n;
  int count = 0;
  for (const auto& d : kJumps) {
    const int rr = r + d[0], cc = c + d[1];
    if (rr < 0 || rr >= b.n || cc < 0 || cc >= b.n || b.order[rr * b.n + cc] != 0) continue;
    if (out) out[count] = rr * b.n + cc;
    count++;
  }
  return count;
}

// go: the knight to cell, its next move.
inline void go(Board& b, int cell) {
  b.path[b.length++] = static_cast<uint8_t>(cell);
  b.order[cell] = static_cast<uint8_t>(b.length);
}

// True if the knight may go to cell now: anywhere to place it, then a jump to a square not visited.
inline bool canGo(const Board& b, int cell) {
  if (cell < 0 || cell >= cells(b) || b.order[cell] != 0) return false;
  if (b.length == 0) return true;
  int moves[8];
  const int count = movesFrom(b, here(b), moves);
  for (int k = 0; k < count; k++) {
    if (moves[k] == cell) return true;
  }
  return false;
}

inline bool undo(Board& b) {
  if (b.length == 0) return false;
  b.order[b.path[--b.length]] = 0;
  return true;
}

inline bool complete(const Board& b) { return b.length == cells(b); }

// The knight has been placed and has nowhere to go: the source's finished(), complete or not.
inline bool ended(const Board& b) { return b.length > 0 && movesFrom(b, here(b), nullptr) == 0; }

// show_hint, by Warnsdorff's rule: of the jumps open to the knight, the one with the fewest onward
// jumps, the first in the jumps' order on a tie. -1 before the knight is placed or with none open.
inline int hint(Board b) {
  const int h = here(b);
  if (h < 0) return -1;
  int moves[8];
  const int count = movesFrom(b, h, moves);
  int best = -1, bestCount = 99;
  for (int k = 0; k < count; k++) {
    b.order[moves[k]] = 0xFF;  // as visited, as the source marks it while it counts
    const int onward = movesFrom(b, moves[k], nullptr);
    b.order[moves[k]] = 0;
    if (onward < bestCount) {
      best = moves[k];
      bestCount = onward;
    }
  }
  return best;
}

}  // namespace knightstour
