#pragma once

#include <cstdint>
#include <cstring>

// Four Queens' rules, with no screen or card, so they can be tested off the device.
//
// A 5x5 board with six queens a side. A queen slides any distance along a row, column
// or diagonal, never over another queen and never onto one: nothing is captured. Four
// of your own queens side by side in a line wins. The same position a third time with
// the same player to move, or kMaxPlies moves, is a draw.
//
// A player is never left without a move. A queen with no move has a queen on every
// square around it, and a search of every way six queens can be walled in by six
// others (all 177,100 placements) finds that the wall always holds four in a line, so
// that game has already been won. A player with no move would otherwise pass; here it
// is a draw (Outcome::DrawStuck), which only a damaged save could ever reach.
//
// A game is kept as its list of moves from the start, so UNDO, the repeat count and the
// save all come from replaying it.
namespace fourqueens {

constexpr int kSize = 5;
constexpr int kCells = kSize * kSize;
constexpr int kLine = 4;
constexpr int kQueens = 6;
// Moves before the game is drawn. It keeps a whole game in one save.
constexpr int kMaxPlies = 200;
// The most squares one queen can reach on a 5x5 board: four rays of four from the middle.
constexpr int kMaxTargets = 16;

constexpr uint8_t kEmpty = 0;
constexpr uint8_t kWhite = 1;
constexpr uint8_t kBlack = 2;

struct Move {
  uint8_t from;
  uint8_t to;
};

struct Board {
  uint8_t cell[kCells];
  uint8_t turn;
};

// The order is saved in the record, so only add to the end.
enum class Outcome : uint8_t { Running, WhiteWins, BlackWins, DrawRepeat, DrawStuck, DrawLimit };

struct Game {
  uint8_t first;  // who moved first, kWhite or kBlack
  uint8_t plies;  // how many of moves[] are played
  Move moves[kMaxPlies];
};

inline uint8_t other(uint8_t colour) { return colour == kWhite ? kBlack : kWhite; }
inline bool isDraw(Outcome outcome) {
  return outcome == Outcome::DrawRepeat || outcome == Outcome::DrawStuck || outcome == Outcome::DrawLimit;
}

// Black along the top edge and white along the bottom, alternating, and one more each
// in the middle row's ends: white on the left, black on the right.
inline void startBoard(Board& board, uint8_t first) {
  static constexpr uint8_t B = kBlack;
  static constexpr uint8_t W = kWhite;
  static constexpr uint8_t E = kEmpty;
  static constexpr uint8_t kStart[kCells] = {
      B, W, B, W, B,  //
      E, E, E, E, E,  //
      W, E, E, E, B,  //
      E, E, E, E, E,  //
      W, B, W, B, W,  //
  };
  std::memcpy(board.cell, kStart, kCells);
  board.turn = first;
}

inline void start(Game& game, uint8_t first) {
  game.first = first;
  game.plies = 0;
  std::memset(game.moves, 0, sizeof(game.moves));
}

// Every empty square the queen on `from` can slide to, along the eight directions until
// the edge or the first queen. Returns how many, at most kMaxTargets.
inline int slideTargets(const Board& board, int from, uint8_t* out) {
  static constexpr int kDirs[8][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}};
  if (from < 0 || from >= kCells || board.cell[from] == kEmpty) return 0;
  int count = 0;
  const int row0 = from / kSize;
  const int col0 = from % kSize;
  for (const auto& dir : kDirs) {
    int row = row0 + dir[0];
    int col = col0 + dir[1];
    while (row >= 0 && row < kSize && col >= 0 && col < kSize && board.cell[row * kSize + col] == kEmpty) {
      out[count++] = static_cast<uint8_t>(row * kSize + col);
      row += dir[0];
      col += dir[1];
    }
  }
  return count;
}

inline bool canReach(const Board& board, int from, int to) {
  uint8_t targets[kMaxTargets];
  const int count = slideTargets(board, from, targets);
  for (int i = 0; i < count; ++i) {
    if (targets[i] == to) return true;
  }
  return false;
}

// A move the player to move may make: one of their queens, to a square it can reach.
inline bool isLegal(const Board& board, const Move& move) {
  if (move.from >= kCells || move.to >= kCells) return false;
  if (board.cell[move.from] != board.turn) return false;
  return canReach(board, move.from, move.to);
}

inline bool hasMove(const Board& board, uint8_t colour) {
  uint8_t targets[kMaxTargets];
  for (int i = 0; i < kCells; ++i) {
    if (board.cell[i] == colour && slideTargets(board, i, targets) > 0) return true;
  }
  return false;
}

// Four of `colour` side by side in a row, column or diagonal. `out`, if given, gets
// their squares in order.
inline bool winningLine(const Board& board, uint8_t colour, int* out) {
  static constexpr int kDirs[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
  for (int row = 0; row < kSize; ++row) {
    for (int col = 0; col < kSize; ++col) {
      for (const auto& dir : kDirs) {
        const int endRow = row + dir[0] * (kLine - 1);
        const int endCol = col + dir[1] * (kLine - 1);
        if (endRow < 0 || endRow >= kSize || endCol < 0 || endCol >= kSize) continue;
        bool all = true;
        for (int k = 0; k < kLine && all; ++k) {
          all = board.cell[(row + dir[0] * k) * kSize + (col + dir[1] * k)] == colour;
        }
        if (!all) continue;
        if (out != nullptr) {
          for (int k = 0; k < kLine; ++k) out[k] = (row + dir[0] * k) * kSize + (col + dir[1] * k);
        }
        return true;
      }
    }
  }
  return false;
}

inline void apply(Board& board, const Move& move) {
  board.cell[move.to] = board.cell[move.from];
  board.cell[move.from] = kEmpty;
  board.turn = other(board.turn);
}

// A position as one number, to count repeats in little memory: two bits a square and
// one for whose turn it is, 51 bits in all.
inline uint64_t positionKey(const Board& board) {
  uint64_t key = board.turn == kBlack ? 1 : 0;
  for (int i = 0; i < kCells; ++i) key |= static_cast<uint64_t>(board.cell[i] & 3) << (1 + 2 * i);
  return key;
}

// The outcome of a board reached by play, given how many times it has now been seen and
// how many moves have been made. A line wins first, then a player with no move, a repeat
// and the limit.
inline Outcome judge(const Board& board, int seen, int plies) {
  if (winningLine(board, kWhite, nullptr)) return Outcome::WhiteWins;
  if (winningLine(board, kBlack, nullptr)) return Outcome::BlackWins;
  if (!hasMove(board, board.turn)) return Outcome::DrawStuck;
  if (seen >= 3) return Outcome::DrawRepeat;
  if (plies >= kMaxPlies) return Outcome::DrawLimit;
  return Outcome::Running;
}

// Plays the game's moves from the start, checking each as it goes: a move must be legal,
// and nothing comes after the game has ended.
// Fills in the board, the outcome and how many times the last position has been seen.
// Returns false at the first move that couldn't have been played.
inline bool replay(const Game& game, Board& board, Outcome* outcome = nullptr, int* seenOut = nullptr) {
  if (game.first != kWhite && game.first != kBlack) return false;
  if (game.plies > kMaxPlies) return false;
  // Every position the game has passed through, the start included, as keys: 1.6 KB,
  // where whole boards would take 5 KB of the loop's 16 KB stack.
  uint64_t seen[kMaxPlies + 1];
  startBoard(board, game.first);
  seen[0] = positionKey(board);
  Outcome result = Outcome::Running;
  int count = 1;
  for (int i = 0; i < game.plies; ++i) {
    if (result != Outcome::Running) return false;
    const Move& move = game.moves[i];
    if (!isLegal(board, move)) return false;
    apply(board, move);
    seen[i + 1] = positionKey(board);
    count = 0;
    for (int j = 0; j <= i + 1; ++j) {
      if (seen[j] == seen[i + 1]) ++count;
    }
    result = judge(board, count, i + 1);
  }
  if (outcome != nullptr) *outcome = result;
  if (seenOut != nullptr) *seenOut = count;
  return true;
}

inline Outcome outcome(const Game& game) {
  Board board;
  Outcome result = Outcome::Running;
  if (!replay(game, board, &result)) return Outcome::Running;
  return result;
}

inline bool over(const Game& game) { return outcome(game) != Outcome::Running; }

// The last move, or false before the first.
inline bool lastMove(const Game& game, Move& move) {
  if (game.plies == 0) return false;
  move = game.moves[game.plies - 1];
  return true;
}

// Plays a move for the player to move, if it's legal and the game is running.
inline bool play(Game& game, const Move& move) {
  Board board;
  Outcome result = Outcome::Running;
  if (!replay(game, board, &result) || result != Outcome::Running) return false;
  if (!isLegal(board, move) || game.plies >= kMaxPlies) return false;
  game.moves[game.plies++] = move;
  return true;
}

// Takes back the last move. Returns false if there was nothing to take back.
inline bool undo(Game& game) {
  if (game.plies == 0) return false;
  --game.plies;
  game.moves[game.plies] = Move{0, 0};
  return true;
}

}  // namespace fourqueens
