#include "fourqueens_save.h"

namespace fourqueens {

size_t packGame(const Game& game, uint8_t* out) {
  out[0] = game.first;
  out[1] = game.plies;
  for (int i = 0; i < game.plies; ++i) {
    out[GAME_HEADER + 2 * i] = game.moves[i].from;
    out[GAME_HEADER + 2 * i + 1] = game.moves[i].to;
  }
  return GAME_HEADER + 2 * static_cast<size_t>(game.plies);
}

bool unpackGame(uint8_t version, const uint8_t* in, size_t size, Game& game) {
  if (version != GAME_VERSION || size < GAME_HEADER) return false;
  const uint8_t first = in[0];
  const uint8_t plies = in[1];
  if (first != kWhite && first != kBlack) return false;
  if (plies > kMaxPlies || size != GAME_HEADER + 2 * static_cast<size_t>(plies)) return false;

  Game loaded;
  start(loaded, first);
  for (int i = 0; i < plies; ++i) {
    const uint8_t from = in[GAME_HEADER + 2 * i];
    const uint8_t to = in[GAME_HEADER + 2 * i + 1];
    if (from >= kCells || to >= kCells) return false;
    loaded.moves[i] = Move{from, to};
  }
  loaded.plies = plies;

  Board board;
  Outcome result = Outcome::Running;
  if (!replay(loaded, board, &result) || result != Outcome::Running) return false;

  game = loaded;
  return true;
}

void addResult(Record& record, const Game& game) {
  Board board;
  Outcome result = Outcome::Running;
  if (!replay(game, board, &result) || result == Outcome::Running) return;
  uint16_t& tally = result == Outcome::WhiteWins   ? record.whiteWins
                    : result == Outcome::BlackWins ? record.blackWins
                                                   : record.draws;
  if (tally < 0xFFFF) ++tally;
  record.hasLast = true;
  record.lastOutcome = result;
  record.lastPlies = game.plies;
  for (int i = 0; i < kCells; ++i) record.lastCells[i] = board.cell[i];
}

namespace {

void put16(uint8_t* out, uint16_t value) {
  out[0] = static_cast<uint8_t>(value & 0xFF);
  out[1] = static_cast<uint8_t>(value >> 8);
}

uint16_t get16(const uint8_t* in) { return static_cast<uint16_t>(in[0] | (in[1] << 8)); }

}  // namespace

size_t packRecord(const Record& record, uint8_t* out) {
  put16(out, record.whiteWins);
  put16(out + 2, record.blackWins);
  put16(out + 4, record.draws);
  out[6] = record.hasLast ? 1 : 0;
  out[7] = static_cast<uint8_t>(record.lastOutcome);
  out[8] = record.lastPlies;
  for (int i = 0; i < kCells; ++i) out[9 + i] = record.lastCells[i];
  return RECORD_BYTES;
}

bool unpackRecord(uint8_t version, const uint8_t* in, size_t size, Record& record) {
  if (version != RECORD_VERSION || size != RECORD_BYTES) return false;
  Record loaded;
  loaded.whiteWins = get16(in);
  loaded.blackWins = get16(in + 2);
  loaded.draws = get16(in + 4);
  if (in[6] > 1) return false;
  loaded.hasLast = in[6] == 1;
  if (loaded.hasLast) {
    const uint8_t outcome = in[7];
    if (outcome < static_cast<uint8_t>(Outcome::WhiteWins) || outcome > static_cast<uint8_t>(Outcome::DrawLimit)) {
      return false;
    }
    if (in[8] > kMaxPlies) return false;
    loaded.lastOutcome = static_cast<Outcome>(outcome);
    loaded.lastPlies = in[8];
    // Queens are never taken, so a final board still has six of each.
    int white = 0;
    int black = 0;
    for (int i = 0; i < kCells; ++i) {
      const uint8_t cell = in[9 + i];
      if (cell == kWhite) {
        ++white;
      } else if (cell == kBlack) {
        ++black;
      } else if (cell != kEmpty) {
        return false;
      }
      loaded.lastCells[i] = cell;
    }
    if (white != kQueens || black != kQueens) return false;
  }
  record = loaded;
  return true;
}

}  // namespace fourqueens
