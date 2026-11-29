// Sea Battle's saves: the game in play and the record, packed and unpacked, and every
// kind of damaged save refused.
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "seabattle_link.h"
#include "seabattle_save.h"

namespace {

int checks = 0;
int failed = 0;

void check(bool ok, const char* what, int line) {
  checks++;
  if (ok) return;
  failed++;
  printf("FAIL  line %d: %s\n", line, what);
}
#define CHECK(expr) check((expr), #expr, __LINE__)

bship::Game playedGame(uint32_t seed, int shots) {
  bship::Game game;
  bship::Fleet fleet;
  bship::randomFleet(fleet, seed);
  bship::place(game, 0, fleet);
  bship::randomFleet(fleet, seed);
  bship::place(game, 1, fleet);
  for (int i = 0; i < shots && !bship::over(game); ++i) {
    bship::fire(game, bship::chooseShot(game.side[(game.turn & 1) ^ 1], seed));
  }
  return game;
}

void aGameComesBackTheSame() {
  for (int shots : {0, 1, 2, 17, 40}) {
    const bship::Game game = playedGame(11 + shots, shots);
    CHECK(!bship::over(game));
    uint8_t bytes[bship::GAME_BYTES];
    bship::packGame(game, bytes);
    bship::Game back;
    CHECK(bship::unpackGame(bytes, sizeof(bytes), back));
    CHECK(bship::sameGame(back, game));
  }
}

void aDamagedGameIsRefused() {
  const bship::Game game = playedGame(5, 9);
  uint8_t good[bship::GAME_BYTES];
  bship::packGame(game, good);
  uint8_t bad[bship::GAME_BYTES];
  bship::Game out;

  CHECK(!bship::unpackGame(good, sizeof(good) - 1, out));
  memcpy(bad, good, sizeof(bad));
  bad[0] = 100;  // a bow off the board
  CHECK(!bship::unpackGame(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[1] = 2;  // neither across nor down
  CHECK(!bship::unpackGame(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[2] = bad[0];  // two ships on one bow
  bad[3] = bad[1];
  CHECK(!bship::unpackGame(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[2 * bship::kShipCount + bship::kShotBytes - 1] |= 0x80;  // a 104th cell
  CHECK(!bship::unpackGame(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[2 * bship::kShipCount + bship::kShotBytes] = 0;  // side 0 not set
  CHECK(!bship::unpackGame(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[2 * bship::SIDE_BYTES] ^= 1;  // the turn doesn't follow the shots
  CHECK(!bship::unpackGame(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[2 * bship::SIDE_BYTES + 1] = 0;  // shots, but no last one
  CHECK(!bship::unpackGame(bad, sizeof(bad), out));
  memcpy(bad, good, sizeof(bad));
  bad[2 * bship::SIDE_BYTES + 1] = 101;
  CHECK(!bship::unpackGame(bad, sizeof(bad), out));

  // A finished game isn't kept.
  const bship::Game won = playedGame(6, 400);
  CHECK(bship::over(won));
  bship::packGame(won, bad);
  CHECK(!bship::unpackGame(bad, sizeof(bad), out));
  // Nor one still being set up.
  bship::Game setting;
  bship::packGame(setting, bad);
  CHECK(!bship::unpackGame(bad, sizeof(bad), out));
}

void aRecordComesBackTheSame() {
  bship::Record record;
  record.played = 300;
  record.won = 200;
  record.streak = 4;
  record.hasLast = true;
  record.last = playedGame(8, 400).side[1];
  uint8_t bytes[bship::RECORD_BYTES];
  bship::packRecord(record, bytes);
  bship::Record back;
  CHECK(bship::unpackRecord(bytes, sizeof(bytes), back));
  CHECK(back.played == 300 && back.won == 200 && back.streak == 4 && back.hasLast);
  CHECK(memcmp(&back.last, &record.last, sizeof(record.last)) == 0);

  bship::Record fresh;
  bship::packRecord(fresh, bytes);
  CHECK(bship::unpackRecord(bytes, sizeof(bytes), back) && !back.hasLast && back.played == 0);

  uint8_t bad[bship::RECORD_BYTES];
  bship::packRecord(record, bytes);
  bship::Record out;
  out.played = 9;
  CHECK(!bship::unpackRecord(bytes, sizeof(bytes) - 1, out));
  memcpy(bad, bytes, sizeof(bad));
  bad[6] = 2;
  CHECK(!bship::unpackRecord(bad, sizeof(bad), out));
  memcpy(bad, bytes, sizeof(bad));
  bad[2] = 0x2D;  // 301 won of 300
  bad[3] = 0x01;
  CHECK(!bship::unpackRecord(bad, sizeof(bad), out));
  memcpy(bad, bytes, sizeof(bad));
  bad[7] = 100;  // the last fleet off the board
  CHECK(!bship::unpackRecord(bad, sizeof(bad), out));
  CHECK(out.played == 9);
}

void theSideForAnotherGame() {
  const bship::Game running = playedGame(2, 4);
  CHECK(bship::nextSide(running, 1, true) == 0 && bship::nextSide(running, 0, false) == 1);
  const bship::Game won = playedGame(4, 400);
  const int loser = bship::winner(won) ^ 1;
  CHECK((won.turn & 1) == loser);
  CHECK(bship::nextSide(won, loser, false) == 0);
  CHECK(bship::nextSide(won, loser ^ 1, true) == 1);
}

}  // namespace

int main() {
  aGameComesBackTheSame();
  aDamagedGameIsRefused();
  aRecordComesBackTheSame();
  theSideForAnotherGame();
  printf("seabattle save: %d checks, %d failed\n", checks, failed);
  return failed == 0 ? 0 : 1;
}
