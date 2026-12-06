// Four Queens' saves: a game in play and the record round trip, and bytes no real game
// could leave are refused.

#include <cstdio>
#include <cstring>

#include "fourqueens_save.h"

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

Game sample() {
  Game game;
  start(game, kBlack);
  play(game, Move{21, 16});
  play(game, Move{20, 15});
  play(game, Move{14, 19});
  return game;
}

bool sameGame(const Game& a, const Game& b) {
  if (a.first != b.first || a.plies != b.plies) return false;
  for (int i = 0; i < a.plies; ++i) {
    if (a.moves[i].from != b.moves[i].from || a.moves[i].to != b.moves[i].to) return false;
  }
  return true;
}

void testGameRoundTrip() {
  const Game game = sample();
  CHECK(game.plies == 3);
  uint8_t data[GAME_MAX_BYTES];
  const size_t size = packGame(game, data);
  CHECK(size == GAME_HEADER + 6);
  Game loaded;
  start(loaded, kWhite);
  CHECK(unpackGame(GAME_VERSION, data, size, loaded));
  CHECK(sameGame(game, loaded));

  // A fresh game, before anyone has moved, keeps who starts.
  Game fresh;
  start(fresh, kBlack);
  CHECK(packGame(fresh, data) == GAME_HEADER);
  CHECK(unpackGame(GAME_VERSION, data, GAME_HEADER, loaded));
  CHECK(loaded.first == kBlack && loaded.plies == 0);
}

void testGameRefused() {
  const Game game = sample();
  uint8_t data[GAME_MAX_BYTES];
  const size_t size = packGame(game, data);
  Game loaded = sample();
  const Game before = loaded;

  CHECK(!unpackGame(GAME_VERSION + 1, data, size, loaded));
  CHECK(!unpackGame(GAME_VERSION, data, size - 1, loaded));
  CHECK(!unpackGame(GAME_VERSION, data, 1, loaded));

  uint8_t bad[GAME_MAX_BYTES];
  std::memcpy(bad, data, size);
  bad[0] = 3;  // nobody
  CHECK(!unpackGame(GAME_VERSION, bad, size, loaded));

  std::memcpy(bad, data, size);
  bad[GAME_HEADER] = 30;  // off the board
  CHECK(!unpackGame(GAME_VERSION, bad, size, loaded));

  std::memcpy(bad, data, size);
  bad[GAME_HEADER + 1] = 12;  // 21 to 12 isn't on any of its lines
  CHECK(!unpackGame(GAME_VERSION, bad, size, loaded));

  std::memcpy(bad, data, size);
  bad[1] = kMaxPlies + 1;
  CHECK(!unpackGame(GAME_VERSION, bad, size, loaded));

  CHECK(sameGame(loaded, before));
}

void testFinishedGameRefused() {
  // White's line of four on row 4, as the rules test plays it.
  Game game;
  start(game, kWhite);
  const Move moves[] = {{20, 15}, {0, 5}, {22, 17}, {5, 0}, {10, 16}, {0, 5}, {24, 18}};
  for (const Move& move : moves) play(game, move);
  CHECK(outcome(game) == Outcome::WhiteWins);
  uint8_t data[GAME_MAX_BYTES];
  const size_t size = packGame(game, data);
  Game loaded;
  start(loaded, kWhite);
  CHECK(!unpackGame(GAME_VERSION, data, size, loaded));

  // It goes into the record instead.
  Record record;
  addResult(record, game);
  CHECK(record.whiteWins == 1 && record.blackWins == 0 && record.draws == 0);
  CHECK(record.hasLast && record.lastOutcome == Outcome::WhiteWins && record.lastPlies == 7);
  CHECK(record.lastCells[15] == kWhite && record.lastCells[18] == kWhite);

  // A running game isn't counted.
  addResult(record, sample());
  CHECK(record.whiteWins == 1 && record.blackWins == 0 && record.draws == 0);
}

void testRecord() {
  Game game;
  start(game, kWhite);
  const Move moves[] = {{20, 15}, {0, 5}, {22, 17}, {5, 0}, {10, 16}, {0, 5}, {24, 18}};
  for (const Move& move : moves) play(game, move);
  Record record;
  record.blackWins = 300;
  record.draws = 2;
  addResult(record, game);

  uint8_t data[RECORD_BYTES];
  CHECK(packRecord(record, data) == RECORD_BYTES);
  Record loaded;
  CHECK(unpackRecord(RECORD_VERSION, data, RECORD_BYTES, loaded));
  CHECK(loaded.whiteWins == 1 && loaded.blackWins == 300 && loaded.draws == 2);
  CHECK(loaded.hasLast && loaded.lastOutcome == Outcome::WhiteWins && loaded.lastPlies == 7);
  CHECK(std::memcmp(loaded.lastCells, record.lastCells, kCells) == 0);

  // An empty record loads too.
  Record empty;
  packRecord(empty, data);
  CHECK(unpackRecord(RECORD_VERSION, data, RECORD_BYTES, loaded));
  CHECK(!loaded.hasLast && loaded.whiteWins == 0);

  packRecord(record, data);
  uint8_t bad[RECORD_BYTES];
  std::memcpy(bad, data, RECORD_BYTES);
  CHECK(!unpackRecord(RECORD_VERSION + 1, bad, RECORD_BYTES, loaded));
  CHECK(!unpackRecord(RECORD_VERSION, bad, RECORD_BYTES - 1, loaded));
  bad[6] = 2;
  CHECK(!unpackRecord(RECORD_VERSION, bad, RECORD_BYTES, loaded));
  std::memcpy(bad, data, RECORD_BYTES);
  bad[7] = 0;  // Running isn't an ending
  CHECK(!unpackRecord(RECORD_VERSION, bad, RECORD_BYTES, loaded));
  std::memcpy(bad, data, RECORD_BYTES);
  bad[7] = 6;
  CHECK(!unpackRecord(RECORD_VERSION, bad, RECORD_BYTES, loaded));
  std::memcpy(bad, data, RECORD_BYTES);
  bad[9 + 7] = kWhite;  // a seventh white queen
  CHECK(!unpackRecord(RECORD_VERSION, bad, RECORD_BYTES, loaded));
  std::memcpy(bad, data, RECORD_BYTES);
  bad[9 + 15] = 3;
  CHECK(!unpackRecord(RECORD_VERSION, bad, RECORD_BYTES, loaded));
}

}  // namespace

int main() {
  testGameRoundTrip();
  testGameRefused();
  testFinishedGameRefused();
  testRecord();
  std::printf("fourqueens save: %d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
