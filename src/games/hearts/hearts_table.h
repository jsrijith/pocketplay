#pragma once

#include <cstddef>
#include <cstdint>

#include "hearts_brain.h"
#include "hearts_rules.h"

// What happens at the table between the player's taps: the pass, the computer
// players' cards on a beat, a finished trick held up to be read, and the words
// under the table. CrossPlay keeps this in HeartsActivity.cpp; here it has no
// screen or card code, so tests/hearts/ can play whole games through it.
namespace hearts {

// How long a finished trick stays on the table before it's swept, so its fourth
// card is seen, and how long each computer player waits before playing.
// CrossPlay's numbers.
constexpr unsigned long TRICK_HOLD_MS = 900;
constexpr unsigned long BOT_THINK_MS = 420;

// What a tap on a card of your hand did. Played and Ignored aren't refusals: an
// Ignored tap changes nothing at all. The rest say which rule refused the card,
// and refusalText() has the words.
enum class Outcome : uint8_t {
  Played,
  Ignored,
  NotYourTurn,
  TwoOfClubsOpens,
  MustFollowSuit,
  NoPointsFirstTrick,
  HeartsNotBroken,
  JustNo,
};

const char* refusalText(Outcome why);

// The rule that refuses `card` from your hand, in the order the rules bite.
// Only meaningful for a card isLegalPlay() refuses on your turn.
Outcome whyRefused(const Game& game, uint8_t card);

// Your finishing place, 1 to 4: one more than the seats strictly lower than you,
// so a tie for lowest is a shared first.
int placeOf(const Game& game, Seat seat);

class Table {
 public:
  Game game;
  Skill skill = Skill::Sharp;
  // The brains' and the deals' random numbers. Not saved: a game picked up
  // again draws fresh ones.
  uint32_t rng = 1;

  // The cards picked to pass, as indices into your hand.
  bool picked[kHandSize] = {};
  int pickedCount = 0;

  void newGame(uint32_t seed, unsigned long now);
  // A game read back from its save.
  void resume(const Game& saved, uint32_t seed, unsigned long now);

  // During the pass: a tap picks a card or puts it back, and a fourth pick
  // replaces the first. False if it isn't the pass or there's no such card.
  bool pick(int index);
  bool canPass() const { return game.phase == Phase::Passing && pickedCount == kPassCount; }
  // Passes the three picked cards. The computer players choose theirs at the
  // same moment, unseen, so every hand changes together. False if three aren't
  // picked.
  bool pass(unsigned long now);

  // Plays card `index` of your hand.
  Outcome play(int index, unsigned long now);

  // The table moving on by itself: a computer player's card once BOT_THINK_MS
  // has passed since the last thing happened, or a finished trick swept after
  // TRICK_HOLD_MS. One step per call, so each card is drawn before the next.
  // True if anything changed.
  bool step(unsigned long now);

  // The next hand, from the score between hands. False unless a hand is over.
  bool nextHand(unsigned long now);

  // Starts the beat again, for a table coming back into view: nothing moves
  // until it has been seen for a beat.
  void wait(unsigned long now) {
    lastStep_ = now;
    trickShownAt_ = now;
  }

  // Why the last tap on your hand was refused, until the table next changes.
  Outcome refusal() const { return refusal_; }

  // The line under the table, and the note to its right.
  void status(char* out, size_t size) const;
  void note(char* out, size_t size) const;

 private:
  void startHand(unsigned long now);

  Outcome refusal_ = Outcome::Played;
  unsigned long lastStep_ = 0;
  unsigned long trickShownAt_ = 0;
};

}  // namespace hearts
