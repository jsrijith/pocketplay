// Secret Keeper's save: the player count, the record and the dealt words survive a
// round trip, and a damaged save is refused.
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "secretkeeper_save.h"

namespace {

int checks = 0;
int failures = 0;

void check(bool ok, const char* what) {
  checks++;
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

secretkeeper::Saved sample() {
  secretkeeper::Saved saved;
  saved.players = 7;
  saved.record.push(insider::Outcome::Won);
  saved.record.push(insider::Outcome::Lost);
  saved.record.push(insider::Outcome::OutOfTime);
  saved.record.push(insider::Outcome::Won);
  insider::Rng rng(1234);
  for (int i = 0; i < 40; ++i) saved.deck.draw(rng);
  return saved;
}

void testRoundTrip() {
  const secretkeeper::Saved saved = sample();
  uint8_t data[secretkeeper::SAVE_BYTES];
  secretkeeper::pack(saved, data);
  secretkeeper::Saved read;
  check(secretkeeper::unpack(data, sizeof(data), read), "a packed save unpacks");
  check(read.players == 7, "the player count comes back");
  check(read.record.rounds == 4 && read.record.won == 2 && read.record.lost == 1 && read.record.outOfTime == 1,
        "the tallies come back");
  check(read.record.recent == saved.record.recent, "the last rounds come back");
  for (int i = 0; i < 16; ++i) check(read.record.at(i) == saved.record.at(i), "each recent round comes back");
  check(read.deck.remaining() == insider::kWordCount - 40, "the dealt words stay dealt");
  check(std::memcmp(read.deck.mask(), saved.deck.mask(), insider::Deck::kMaskBytes) == 0, "the same words are marked");
}

void testDefaults() {
  secretkeeper::Saved fresh;
  uint8_t data[secretkeeper::SAVE_BYTES];
  secretkeeper::pack(fresh, data);
  secretkeeper::Saved read;
  read.players = 8;
  check(secretkeeper::unpack(data, sizeof(data), read), "a fresh save unpacks");
  check(read.players == secretkeeper::DEFAULT_PLAYERS && read.record.rounds == 0, "and is fresh");
  check(read.deck.remaining() == insider::kWordCount, "with every word still to deal");
}

void testRefused() {
  uint8_t data[secretkeeper::SAVE_BYTES];
  secretkeeper::pack(sample(), data);
  secretkeeper::Saved read;
  read.players = 6;

  check(!secretkeeper::unpack(data, sizeof(data) - 1, read), "too short is refused");
  uint8_t longer[secretkeeper::SAVE_BYTES + 1] = {};
  std::memcpy(longer, data, sizeof(data));
  check(!secretkeeper::unpack(longer, sizeof(longer), read), "too long is refused");

  for (const int players : {0, 3, 9, 255}) {
    uint8_t bad[secretkeeper::SAVE_BYTES];
    std::memcpy(bad, data, sizeof(data));
    bad[0] = static_cast<uint8_t>(players);
    check(!secretkeeper::unpack(bad, sizeof(bad), read), "a player count out of range is refused");
  }
  for (const int tally : {3, 5, 7}) {
    uint8_t bad[secretkeeper::SAVE_BYTES];
    std::memcpy(bad, data, sizeof(data));
    bad[tally] = 0;
    bad[tally + 1] = 5;  // more than the 4 rounds played
    check(!secretkeeper::unpack(bad, sizeof(bad), read), "a tally above the rounds is refused");
  }
  check(read.players == 6, "a refused save changes nothing");
}

void testSpareBits() {
  uint8_t data[secretkeeper::SAVE_BYTES];
  secretkeeper::pack(secretkeeper::Saved{}, data);
  data[secretkeeper::SAVE_BYTES - 1] = 0xFF;  // the last byte covers 560..567: 8 words, no spare
  secretkeeper::Saved read;
  check(secretkeeper::unpack(data, sizeof(data), read), "a full last byte unpacks");
  check(read.deck.remaining() == insider::kWordCount - (insider::kWordCount - (insider::Deck::kMaskBytes - 1) * 8),
        "and counts only real words as dealt");
}

}  // namespace

int main() {
  testRoundTrip();
  testDefaults();
  testRefused();
  testSpareBits();
  std::printf("secretkeeper save: %d checks, %d failed\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
