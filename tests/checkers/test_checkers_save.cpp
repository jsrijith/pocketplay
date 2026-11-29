// Checkers' saves: the game in play and the record, packed and unpacked, and every
// kind of damaged save refused.
#include <cstdio>
#include <cstring>

#include "checkers_link.h"
#include "checkers_save.h"

namespace {

namespace ck = checkers;

int checks = 0;
int failed = 0;

void check(bool ok, const char* what, int line) {
  checks++;
  if (ok) return;
  failed++;
  printf("FAIL  line %d: %s\n", line, what);
}
#define CHECK(expr) check((expr), #expr, __LINE__)

void aGameComesBackTheSame() {
  ck::Game game{};
  ck::start(game);
  ck::Move list[ck::kMaxMoves];
  for (int ply = 0; ply < 7; ++ply) {
    CHECK(ck::moves(game, list) > 0);
    CHECK(ck::play(game, list[ply % ck::moves(game, list)]));
  }
  uint8_t bytes[ck::GAME_BYTES];
  ck::packGame(game, bytes);
  ck::Game back{};
  CHECK(ck::unpackGame(bytes, sizeof(bytes), back));
  CHECK(memcmp(&back, &game, sizeof(game)) == 0);
}

void aDamagedGameIsRefused() {
  ck::Game game{};
  ck::start(game);
  uint8_t good[ck::GAME_BYTES];
  ck::packGame(game, good);
  ck::Game untouched{};
  ck::start(untouched);
  untouched.idlePlies = 3;
  uint8_t bad[ck::GAME_BYTES];

  CHECK(!ck::unpackGame(good, sizeof(good) - 1, untouched));
  memcpy(bad, good, sizeof(bad));
  bad[ck::indexOf(0, 0)] = ck::kPiece;  // a light square
  CHECK(!ck::unpackGame(bad, sizeof(bad), untouched));
  memcpy(bad, good, sizeof(bad));
  bad[ck::indexOf(1, 0)] = 8;  // not a piece's bits
  CHECK(!ck::unpackGame(bad, sizeof(bad), untouched));
  memcpy(bad, good, sizeof(bad));
  bad[ck::indexOf(1, 0)] = ck::kKing;  // a king with no piece
  CHECK(!ck::unpackGame(bad, sizeof(bad), untouched));
  memcpy(bad, good, sizeof(bad));
  bad[ck::indexOf(1, 0)] = ck::kPiece;  // a light man on the row that crowns it
  CHECK(!ck::unpackGame(bad, sizeof(bad), untouched));
  memcpy(bad, good, sizeof(bad));
  bad[ck::indexOf(1, 4)] = ck::kPiece;  // a thirteenth light piece
  CHECK(!ck::unpackGame(bad, sizeof(bad), untouched));
  memcpy(bad, good, sizeof(bad));
  bad[ck::kCells] = 2;  // nobody's turn
  CHECK(!ck::unpackGame(bad, sizeof(bad), untouched));
  memcpy(bad, good, sizeof(bad));
  bad[ck::kCells + 1] = ck::kIdleLimit;  // drawn, so over
  CHECK(!ck::unpackGame(bad, sizeof(bad), untouched));
  memset(bad, 0, sizeof(bad));  // no pieces: light has no move, so it's over
  CHECK(!ck::unpackGame(bad, sizeof(bad), untouched));
  CHECK(untouched.idlePlies == 3);

  memcpy(bad, good, sizeof(bad));
  bad[ck::indexOf(1, 0)] = ck::kPiece | ck::kKing;  // a crowned light piece there is fine
  bad[ck::indexOf(1, 6)] = ck::kEmpty;
  CHECK(ck::unpackGame(bad, sizeof(bad), untouched));
}

void aRecordComesBackTheSame() {
  ck::Record record;
  record.wins = 300;
  record.losses = 2;
  record.draws = 65535;
  record.hasLast = true;
  record.lastOutcome = ck::LAST_LOST;
  record.lastYourPieces = 3;
  record.lastTheirPieces = 7;
  ck::Game game{};
  ck::start(game);
  // As a dark player's board is kept, turned round, so dark men sit on the bottom row.
  for (int i = 0; i < ck::kCells; ++i) record.lastCells[i] = game.cell[ck::kCells - 1 - i];
  uint8_t bytes[ck::RECORD_BYTES];
  ck::packRecord(record, bytes);
  ck::Record back;
  CHECK(ck::unpackRecord(bytes, sizeof(bytes), back));
  CHECK(back.wins == 300 && back.losses == 2 && back.draws == 65535 && back.hasLast);
  CHECK(back.lastOutcome == ck::LAST_LOST && back.lastYourPieces == 3 && back.lastTheirPieces == 7);
  CHECK(memcmp(back.lastCells, record.lastCells, sizeof(record.lastCells)) == 0);

  ck::Record fresh;
  ck::packRecord(fresh, bytes);
  CHECK(ck::unpackRecord(bytes, sizeof(bytes), back) && !back.hasLast && back.wins == 0);
}

void aDamagedRecordIsRefused() {
  ck::Record record;
  record.hasLast = true;
  record.lastYourPieces = 1;
  uint8_t good[ck::RECORD_BYTES];
  ck::packRecord(record, good);
  uint8_t bad[ck::RECORD_BYTES];
  ck::Record out;
  out.wins = 9;

  CHECK(!ck::unpackRecord(good, sizeof(good) - 1, out));
  memcpy(bad, good, sizeof(bad));
  bad[6] = 2;
  CHECK(!ck::unpackRecord(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[7] = 3;
  CHECK(!ck::unpackRecord(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[8] = 13;
  CHECK(!ck::unpackRecord(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[10 + ck::indexOf(0, 0)] = ck::kPiece;  // a light square
  CHECK(!ck::unpackRecord(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[6] = 0;
  bad[10 + ck::indexOf(1, 0)] = ck::kPiece;  // a board where none is claimed
  CHECK(!ck::unpackRecord(bad, sizeof(bad), out));
  CHECK(out.wins == 9);
}

void theSeatForAnotherGame() {
  ck::Game running{};
  ck::start(running);
  CHECK(ck::nextSeat(running, ck::kDarkSeat, true) == ck::kLight);
  CHECK(ck::nextSeat(running, ck::kLight, false) == ck::kDarkSeat);
  ck::Game finished{};  // no pieces at all: whoever's turn it is has lost
  finished.turn = ck::kDarkSeat;
  CHECK(ck::over(finished));
  CHECK(ck::nextSeat(finished, ck::kDarkSeat, false) == ck::kLight);  // dark lost, so opens
  CHECK(ck::nextSeat(finished, ck::kLight, true) == ck::kDarkSeat);   // light moved last
}

}  // namespace

int main() {
  aGameComesBackTheSame();
  aDamagedGameIsRefused();
  aRecordComesBackTheSame();
  aDamagedRecordIsRefused();
  theSeatForAnotherGame();
  printf("checkers save: %d checks, %d failed\n", checks, failed);
  return failed == 0 ? 0 : 1;
}
