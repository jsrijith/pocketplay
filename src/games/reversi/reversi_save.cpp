#include "reversi_save.h"

namespace reversi {

size_t packGame(const Match& match, uint8_t* out) {
  out[0] = match.opponent;
  out[1] = match.side;
  out[2] = match.you;
  out[3] = static_cast<uint8_t>(match.count);
  for (int i = 0; i < match.count; ++i) out[GAME_HEADER + i] = match.moves[i];
  return GAME_HEADER + static_cast<size_t>(match.count);
}

bool unpackGame(const uint8_t* data, size_t size, Match& match) {
  if (size < GAME_HEADER || size > GAME_MAX_BYTES) return false;
  Match read;
  read.opponent = data[0];
  read.side = data[1];
  read.you = data[2];
  read.count = data[3];
  if (read.opponent >= kOpponents || !validSide(read.side)) return false;
  if (read.you != Black && read.you != White) return false;
  if (size != GAME_HEADER + static_cast<size_t>(read.count)) return false;
  for (int i = 0; i < read.count; ++i) read.moves[i] = data[GAME_HEADER + i];
  // replay() checks every move is allowed where it comes, and the count fits the board.
  if (!replay(read) || finished(read)) return false;
  match = read;
  return true;
}

void packRecord(const Record& record, uint8_t* out) {
  out[0] = record.options.opponent;
  out[1] = record.options.board;
  out[2] = record.options.colour;
  out[3] = record.options.dots;
  for (int level = 0; level < kLevels; ++level) {
    const int counts[3] = {record.won[level], record.lost[level], record.drawn[level]};
    for (int k = 0; k < 3; ++k) {
      uint8_t* at = out + 4 + level * 6 + k * 2;
      at[0] = static_cast<uint8_t>(counts[k] >> 8);
      at[1] = static_cast<uint8_t>(counts[k]);
    }
  }
}

bool unpackRecord(const uint8_t* data, size_t size, Record& record) {
  if (size != RECORD_BYTES) return false;
  Record read;
  read.options.opponent = data[0];
  read.options.board = data[1];
  read.options.colour = data[2];
  read.options.dots = data[3];
  if (read.options.opponent >= kOpponents || read.options.board >= kBoardChoices ||
      read.options.colour >= kColourChoices || read.options.dots >= kDotsChoices) {
    return false;
  }
  for (int level = 0; level < kLevels; ++level) {
    const uint8_t* at = data + 4 + level * 6;
    read.won[level] = at[0] << 8 | at[1];
    read.lost[level] = at[2] << 8 | at[3];
    read.drawn[level] = at[4] << 8 | at[5];
  }
  record = read;
  return true;
}

}  // namespace reversi
