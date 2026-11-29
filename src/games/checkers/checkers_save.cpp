#include "checkers_save.h"

#include "checkers_link.h"

namespace checkers {

namespace {

void put16(uint8_t* out, int value) {
  out[0] = static_cast<uint8_t>(value & 0xFF);
  out[1] = static_cast<uint8_t>((value >> 8) & 0xFF);
}

int get16(const uint8_t* in) { return in[0] | (in[1] << 8); }

// A square of the record's board. Turned for a player who was dark, a man can stand
// on either end row, so only the piece's bits and its square are checked.
bool validShownCell(uint8_t cell, int index) {
  if (cell == kEmpty) return true;
  if ((cell & ~(kPiece | kDark | kKing)) != 0 || (cell & kPiece) == 0) return false;
  return playable(index % kSize, index / kSize);
}

}  // namespace

void packGame(const Game& game, uint8_t* out) {
  for (int i = 0; i < kCells; ++i) out[i] = game.cell[i];
  out[kCells] = game.turn;
  out[kCells + 1] = game.idlePlies;
}

bool unpackGame(const uint8_t* data, size_t size, Game& game) {
  if (size != GAME_BYTES) return false;
  Game loaded{};
  for (int i = 0; i < kCells; ++i) loaded.cell[i] = data[i];
  loaded.turn = data[kCells];
  loaded.idlePlies = data[kCells + 1];
  loaded.pad0 = 0;
  if (!validBoard(loaded) || over(loaded)) return false;
  game = loaded;
  return true;
}

void packRecord(const Record& record, uint8_t* out) {
  put16(out, record.wins);
  put16(out + 2, record.losses);
  put16(out + 4, record.draws);
  out[6] = record.hasLast ? 1 : 0;
  out[7] = record.lastOutcome;
  out[8] = static_cast<uint8_t>(record.lastYourPieces);
  out[9] = static_cast<uint8_t>(record.lastTheirPieces);
  for (int i = 0; i < kCells; ++i) out[10 + i] = record.lastCells[i];
}

bool unpackRecord(const uint8_t* data, size_t size, Record& record) {
  if (size != RECORD_BYTES || data[6] > 1 || data[7] > LAST_DRAW || data[8] > kMen || data[9] > kMen) return false;
  Record loaded;
  loaded.wins = get16(data);
  loaded.losses = get16(data + 2);
  loaded.draws = get16(data + 4);
  loaded.hasLast = data[6] == 1;
  loaded.lastOutcome = data[7];
  loaded.lastYourPieces = data[8];
  loaded.lastTheirPieces = data[9];
  for (int i = 0; i < kCells; ++i) {
    loaded.lastCells[i] = data[10 + i];
    if (!validShownCell(loaded.lastCells[i], i)) return false;
    if (!loaded.hasLast && loaded.lastCells[i] != kEmpty) return false;
  }
  record = loaded;
  return true;
}

}  // namespace checkers
