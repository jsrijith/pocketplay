// Hearts' save packing. Whole games are played through hearts::Table and packed
// after every change: what comes back must be the same game, and play must go on
// from the copy exactly as from the original. Damaged saves must be refused, or
// at worst read back as a game the rules say could happen.
#include <cstdio>
#include <cstring>
#include <random>
#include <string>

#include "hearts_rules.h"
#include "hearts_save.h"
#include "hearts_table.h"

using namespace hearts;

namespace {

int checksRun = 0;
int checksFailed = 0;

void check(bool condition, const std::string& what) {
  checksRun++;
  if (condition) return;
  checksFailed++;
  if (checksFailed <= 20) printf("FAIL %s\n", what.c_str());
}

bool samePacked(const Game& a, const Game& b) {
  uint8_t left[GAME_BYTES];
  uint8_t right[GAME_BYTES];
  packGame(a, left);
  packGame(b, right);
  return memcmp(left, right, GAME_BYTES) == 0;
}

int saved = 0;
int damaged = 0;
int damagedRefused = 0;

// Packs the game, reads it back, and plays the same next step from both.
void checkSave(const Table& table, unsigned long now, std::mt19937& random, const std::string& name) {
  uint8_t data[GAME_BYTES];
  packGame(table.game, data);
  Game back;
  const bool ok = unpackGame(data, sizeof(data), back);
  saved++;
  check(ok, name + ": a save reads back");
  if (!ok) return;
  check(samePacked(table.game, back), name + ": the same game");

  // Every hand's cards in the same places, and the table itself.
  for (int s = 0; s < kSeats; ++s) {
    check(back.hands[s].count == table.game.hands[s].count, name + ": hand sizes");
    for (int i = 0; i < back.hands[s].count; ++i) check(back.hands[s].at(i) == table.game.hands[s].at(i), name + ": hands");
  }

  // Play goes on the same from either.
  Table original = table;
  Table copy = table;
  copy.game = back;
  const unsigned long later = now + 100000;
  original.step(later);
  copy.step(later);
  check(samePacked(original.game, copy.game), name + ": play goes on the same");

  // One damaged byte: refused, or a possible game.
  uint8_t bad[GAME_BYTES];
  memcpy(bad, data, sizeof(bad));
  const int at = random() % GAME_BYTES;
  bad[at] ^= static_cast<uint8_t>(1 + random() % 255);
  Game read;
  damaged++;
  if (unpackGame(bad, sizeof(bad), read)) {
    check(isConsistent(read), name + ": a damaged save that loads is a possible game");
  } else {
    damagedRefused++;
  }
}

void playGames() {
  std::mt19937 random(99);
  for (uint32_t seed = 1; seed <= 120; ++seed) {
    Table table;
    unsigned long now = 0;
    table.newGame(seed, now);
    const std::string name = "game " + std::to_string(seed);
    for (int guard = 0; guard < 5000 && table.game.phase != Phase::GameOver; ++guard) {
      checkSave(table, now, random, name);
      now += 1000;
      Game& game = table.game;
      switch (game.phase) {
        case Phase::Passing:
          for (int i = 0; table.pickedCount < kPassCount; ++i) table.pick(i);
          table.pass(now);
          break;
        case Phase::Playing:
          if (game.turn == Seat::South) {
            uint8_t legal[kHandSize];
            const int n = legalPlays(game, Seat::South, legal);
            table.play(game.hands[0].indexOf(legal[random() % n]), now);
          } else {
            table.step(now);
          }
          break;
        case Phase::TrickTaken:
          table.step(now);
          break;
        case Phase::HandOver:
          table.nextHand(now);
          break;
        case Phase::GameOver:
          break;
      }
    }
    check(table.game.phase == Phase::GameOver, name + ": finished");
    uint8_t data[GAME_BYTES];
    packGame(table.game, data);
    Game back;
    check(!unpackGame(data, sizeof(data), back), name + ": a finished game isn't a save");
  }
}

void testRefused() {
  Table table;
  table.newGame(5, 0);
  uint8_t data[GAME_BYTES];
  packGame(table.game, data);
  Game back;
  check(unpackGame(data, sizeof(data), back), "a fresh deal reads back");
  check(!unpackGame(data, sizeof(data) - 1, back), "a short save is refused");

  uint8_t bad[GAME_BYTES];
  const auto refusedWith = [&](int at, uint8_t value, const char* what) {
    memcpy(bad, data, sizeof(bad));
    bad[at] = value;
    check(!unpackGame(bad, sizeof(bad), back), what);
  };
  refusedWith(0, 14, "a hand of fourteen");
  refusedWith(1, 0x0D, "a rank past the king");
  refusedWith(1, 0x80, "a face-up card");
  refusedWith(2, data[1], "the same card twice");
  refusedWith(121, 4, "a fifth seat's turn");
  refusedWith(122, static_cast<uint8_t>(Phase::GameOver), "a finished game");
  refusedWith(123, 2, "hearts half broken");
  refusedWith(78, 0x10, "a fifth suit's void");
  refusedWith(88, 0x10, "a card past the 52nd");
  refusedWith(62, 0x01, "a total past 100");
  refusedWith(127 + 16, 2, "a moon that's neither");
}

void testRecord() {
  Record record;
  uint8_t data[RECORD_BYTES];
  packRecord(record, data);
  Record back;
  check(unpackRecord(data, sizeof(data), back), "an empty record reads back");
  check(back.played == 0 && back.bestPlace == 0 && back.sharp && !back.hasLast, "an empty record");

  record.sharp = false;
  packRecord(record, data);
  check(unpackRecord(data, sizeof(data), back) && !back.sharp, "ROOKIE is kept before any game");

  Game game;
  game.total[0] = 40;
  game.total[1] = 101;
  game.total[2] = 40;
  game.total[3] = 77;
  recordGame(record, game, 1);
  check(record.played == 1 && record.won == 1 && record.bestPlace == 1, "a shared first is a win");
  game.total[0] = 80;
  recordGame(record, game, 4);
  check(record.played == 2 && record.won == 1 && record.bestPlace == 1, "a fourth keeps the best");
  check(record.hasLast && record.lastTotal[0] == 80 && record.lastTotal[1] == 101, "the last game's totals");

  packRecord(record, data);
  check(unpackRecord(data, sizeof(data), back), "a record reads back");
  check(back.played == 2 && back.won == 1 && back.bestPlace == 1 && !back.sharp && back.lastTotal[3] == 77,
        "the same record");

  uint8_t bad[RECORD_BYTES];
  const auto refusedWith = [&](int at, uint8_t value, const char* what) {
    memcpy(bad, data, sizeof(bad));
    bad[at] = value;
    check(!unpackRecord(bad, sizeof(bad), back), what);
  };
  refusedWith(3, 9, "more wins than games");
  refusedWith(4, 5, "a fifth place");
  refusedWith(4, 0, "games without a best place");
  refusedWith(5, 2, "a third opponent level");
  refusedWith(6, 0, "games without their totals");
  refusedWith(7, 0xFF, "a total no game reaches");
  check(!unpackRecord(data, sizeof(data) + 1, back), "a long record is refused");
}

}  // namespace

int main() {
  playGames();
  testRefused();
  testRecord();
  printf("  save: %d positions packed and read back, %d damaged (%d refused, the rest possible games)\n", saved, damaged,
         damagedRefused);
  printf("hearts save: %d checks, %d failed\n", checksRun, checksFailed);
  return checksFailed == 0 ? 0 : 1;
}
