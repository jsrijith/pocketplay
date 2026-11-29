#include "game2048_save.h"

namespace game2048 {

namespace {

void put32(uint8_t* out, uint32_t v) {
  for (int i = 0; i < 4; i++) out[i] = static_cast<uint8_t>(v >> (8 * i));
}

uint32_t get32(const uint8_t* in) {
  uint32_t v = 0;
  for (int i = 0; i < 4; i++) v |= static_cast<uint32_t>(in[i]) << (8 * i);
  return v;
}

uint8_t powerOf(uint32_t v) {
  uint8_t p = 0;
  while (v > 1) {
    v >>= 1;
    p++;
  }
  return p;
}

}  // namespace

size_t packGame(const Game& game, uint8_t* out) {
  for (int i = 0; i < kCells; i++) out[i] = game.board[i] == 0 ? 0 : powerOf(game.board[i]);
  put32(out + kCells, game.score);
  out[kCells + 4] = game.won ? 1 : 0;
  return SAVE_BYTES;
}

bool unpackGame(uint8_t version, const uint8_t* in, size_t size, Game& game) {
  if (version != SAVE_VERSION || size != SAVE_BYTES) return false;

  Game loaded;
  int tiles = 0;
  for (int i = 0; i < kCells; i++) {
    const uint8_t p = in[i];
    if (p > kMaxPower) return false;
    loaded.board[i] = p == 0 ? 0 : (1u << p);
    if (p != 0) tiles++;
  }
  if (tiles == 0 || gameOver(loaded.board)) return false;
  loaded.score = get32(in + kCells);
  if (in[kCells + 4] > 1) return false;
  loaded.won = in[kCells + 4] == 1;
  if (hasWon(loaded.board) && !loaded.won) return false;

  loaded.best = game.best > loaded.score ? game.best : loaded.score;
  game = loaded;
  return true;
}

size_t packBest(uint32_t best, uint8_t* out) {
  put32(out, best);
  return STATS_BYTES;
}

bool unpackBest(uint8_t version, const uint8_t* in, size_t size, uint32_t& best) {
  if (version != STATS_VERSION || size != STATS_BYTES) return false;
  best = get32(in);
  return true;
}

}  // namespace game2048
