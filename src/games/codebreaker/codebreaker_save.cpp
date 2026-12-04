#include "codebreaker_save.h"

namespace codebreaker {

namespace {

// A row of the mode's pegs, each one of its symbols, with no repeats where it allows none. With
// allowEmpty, a slot may also be empty, as in the row being made.
bool validRow(const Rules& r, const uint8_t* row, bool allowEmpty) {
  for (int i = 0; i < r.pegs; ++i) {
    if (row[i] == kEmpty) {
      if (!allowEmpty) return false;
      continue;
    }
    if (row[i] >= r.symbols) return false;
    if (!r.repeats) {
      for (int j = 0; j < i; ++j)
        if (row[j] == row[i]) return false;
    }
  }
  return true;
}

void put16(uint8_t* out, uint16_t value) {
  out[0] = static_cast<uint8_t>(value >> 8);
  out[1] = static_cast<uint8_t>(value & 0xFF);
}

uint16_t get16(const uint8_t* in) { return static_cast<uint16_t>((in[0] << 8) | in[1]); }

}  // namespace

size_t packGame(const Game& game, uint8_t* out) {
  const Rules r = rulesFor(game.mode);
  size_t at = 0;
  out[at++] = static_cast<uint8_t>(game.mode);
  out[at++] = game.rowsUsed;
  for (int i = 0; i < r.pegs; ++i) out[at++] = game.code[i];
  for (int row = 0; row < game.rowsUsed; ++row)
    for (int i = 0; i < r.pegs; ++i) out[at++] = game.guesses[row][i];
  for (int i = 0; i < r.pegs; ++i) out[at++] = game.current[i];
  return at;
}

bool unpackGame(uint8_t version, const uint8_t* in, size_t size, Game& game) {
  if (version != SAVE_VERSION || size < 2 || in[0] >= kModeCount) return false;
  const Mode mode = static_cast<Mode>(in[0]);
  const Rules r = rulesFor(mode);
  const int rowsUsed = in[1];
  if (rowsUsed >= r.rows) return false;
  if (size != 2 + static_cast<size_t>(r.pegs) * (rowsUsed + 2)) return false;

  Game g;
  g.mode = mode;
  size_t at = 2;
  for (int i = 0; i < r.pegs; ++i) g.code[i] = in[at++];
  if (!validRow(r, g.code, false)) return false;
  for (int row = 0; row < rowsUsed; ++row) {
    for (int i = 0; i < r.pegs; ++i) g.guesses[row][i] = in[at++];
    if (!validRow(r, g.guesses[row], false)) return false;
    g.scores[row] = score(g.code, g.guesses[row], r.pegs);
    if (g.scores[row].black == r.pegs) return false;
  }
  for (int i = 0; i < r.pegs; ++i) g.current[i] = in[at++];
  if (!validRow(r, g.current, true)) return false;
  g.rowsUsed = static_cast<uint8_t>(rowsUsed);
  g.state = State::Playing;
  game = g;
  return true;
}

size_t packStats(const Record* records, uint8_t* out) {
  size_t at = 0;
  for (int m = 0; m < kModeCount; ++m) {
    put16(out + at, records[m].played);
    put16(out + at + 2, records[m].won);
    put16(out + at + 4, records[m].guessesInWins);
    at += 6;
  }
  return at;
}

bool unpackStats(uint8_t version, const uint8_t* in, size_t size, Record* records) {
  if (version != STATS_VERSION || size != STATS_BYTES) return false;
  Record read[kModeCount];
  for (int m = 0; m < kModeCount; ++m) {
    read[m].played = get16(in + m * 6);
    read[m].won = get16(in + m * 6 + 2);
    read[m].guessesInWins = get16(in + m * 6 + 4);
    const uint32_t rows = rulesFor(static_cast<Mode>(m)).rows;
    if (read[m].won > read[m].played) return false;
    if (read[m].guessesInWins < read[m].won || read[m].guessesInWins > read[m].won * rows) return false;
  }
  for (int m = 0; m < kModeCount; ++m) records[m] = read[m];
  return true;
}

void addToRecord(const Game& game, Record* records) {
  Record& r = records[static_cast<int>(game.mode)];
  if (r.played == 0xFFFF) return;
  ++r.played;
  if (game.state == State::Won && r.won < 0xFFFF) {
    const uint32_t guesses = static_cast<uint32_t>(r.guessesInWins) + game.rowsUsed;
    // A record that can't hold one more win stops counting, so it always loads again.
    if (guesses > 0xFFFF) return;
    ++r.won;
    r.guessesInWins = static_cast<uint16_t>(guesses);
  }
}

}  // namespace codebreaker
