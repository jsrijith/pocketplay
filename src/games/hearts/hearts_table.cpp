#include "hearts_table.h"

#include <cstdio>

namespace hearts {

namespace {

const char* seatName(Seat seat) {
  switch (seat) {
    case Seat::South:
      return "YOU";
    case Seat::West:
      return "WEST";
    case Seat::North:
      return "NORTH";
    case Seat::East:
      return "EAST";
  }
  return "?";
}

// The seat that is you is the only one that says TAKE rather than TAKES.
const char* takesVerb(Seat seat) { return seat == Seat::South ? "TAKE" : "TAKES"; }

const char* passName(Pass pass) {
  switch (pass) {
    case Pass::Left:
      return "LEFT";
    case Pass::Right:
      return "RIGHT";
    case Pass::Across:
      return "ACROSS";
    case Pass::Hold:
      return "NOBODY";
  }
  return "?";
}

}  // namespace

const char* refusalText(Outcome why) {
  switch (why) {
    case Outcome::NotYourTurn:
      return "NOT YOUR TURN YET";
    case Outcome::TwoOfClubsOpens:
      return "THE TWO OF CLUBS OPENS";
    case Outcome::MustFollowSuit:
      return "YOU STILL HOLD THAT SUIT";
    case Outcome::NoPointsFirstTrick:
      return "NO POINTS ON TRICK ONE";
    case Outcome::HeartsNotBroken:
      return "HEARTS ARE NOT BROKEN";
    case Outcome::JustNo:
      return "THE RULES REFUSE THAT";
    case Outcome::Played:
    case Outcome::Ignored:
      break;
  }
  return "";
}

Outcome whyRefused(const Game& game, uint8_t card) {
  const Hand& hand = game.hands[seatIndex(Seat::South)];
  if (game.firstTrick() && game.trick.empty()) return Outcome::TwoOfClubsOpens;
  if (!game.trick.empty() && hand.hasSuit(game.trick.ledSuit()) && cards::suitOf(card) != game.trick.ledSuit()) {
    return Outcome::MustFollowSuit;
  }
  if (game.firstTrick() && penaltyOf(card) > 0) return Outcome::NoPointsFirstTrick;
  if (game.trick.empty() && isHeart(card) && !game.heartsBroken) return Outcome::HeartsNotBroken;
  return Outcome::JustNo;
}

int placeOf(const Game& game, Seat seat) {
  int place = 1;
  for (int s = 0; s < kSeats; ++s) {
    if (s != seatIndex(seat) && game.total[s] < game.total[seatIndex(seat)]) ++place;
  }
  return place;
}

void Table::newGame(uint32_t seed, unsigned long now) {
  rng = seed == 0 ? 1 : seed;
  hearts::newGame(game, rng);
  startHand(now);
}

void Table::resume(const Game& saved, uint32_t seed, unsigned long now) {
  game = saved;
  rng = seed == 0 ? 1 : seed;
  startHand(now);
}

// A hand with no pass goes straight to play, so the pass is never shown for it.
void Table::startHand(unsigned long now) {
  if (game.phase == Phase::Passing && game.passDirection() == Pass::Hold && passReady(game)) commitPass(game);
  for (bool& p : picked) p = false;
  pickedCount = 0;
  refusal_ = Outcome::Played;
  lastStep_ = now;
  trickShownAt_ = now;
}

bool Table::pick(int index) {
  const Hand& hand = game.hands[seatIndex(Seat::South)];
  if (game.phase != Phase::Passing || index < 0 || index >= hand.count) return false;
  if (picked[index]) {
    picked[index] = false;
    --pickedCount;
  } else {
    if (pickedCount >= kPassCount) {
      // A fourth pick replaces the first, as a hand of cards does.
      for (int i = 0; i < hand.count; ++i) {
        if (picked[i]) {
          picked[i] = false;
          --pickedCount;
          break;
        }
      }
    }
    picked[index] = true;
    ++pickedCount;
  }
  return true;
}

bool Table::pass(unsigned long now) {
  if (!canPass()) return false;
  const Hand& hand = game.hands[seatIndex(Seat::South)];
  uint8_t three[kPassCount];
  int n = 0;
  for (int i = 0; i < hand.count && n < kPassCount; ++i) {
    if (picked[i]) three[n++] = hand.at(i);
  }
  if (!setPass(game, Seat::South, three, kPassCount)) return false;

  for (int s = 0; s < kSeats; ++s) {
    if (s == seatIndex(Seat::South)) continue;
    Observation obs;
    observe(game, static_cast<Seat>(s), obs);
    uint8_t theirs[kPassCount];
    decidePass(obs, skill, rng, theirs);
    setPass(game, static_cast<Seat>(s), theirs, kPassCount);
  }
  if (passReady(game)) commitPass(game);
  for (bool& p : picked) p = false;
  pickedCount = 0;
  refusal_ = Outcome::Played;
  lastStep_ = now;
  return true;
}

Outcome Table::play(int index, unsigned long now) {
  const Hand& hand = game.hands[seatIndex(Seat::South)];
  if (game.phase != Phase::Playing || index < 0 || index >= hand.count) return Outcome::Ignored;
  if (game.turn != Seat::South) {
    refusal_ = Outcome::NotYourTurn;
    return refusal_;
  }
  const uint8_t card = hand.at(index);
  if (!isLegalPlay(game, Seat::South, card)) {
    refusal_ = whyRefused(game, card);
    return refusal_;
  }
  playCard(game, card);
  refusal_ = Outcome::Played;
  lastStep_ = now;
  if (game.phase == Phase::TrickTaken) trickShownAt_ = now;
  return Outcome::Played;
}

bool Table::step(unsigned long now) {
  switch (game.phase) {
    case Phase::Playing: {
      if (game.turn == Seat::South || now - lastStep_ < BOT_THINK_MS) return false;
      Observation obs;
      observe(game, game.turn, obs);
      uint8_t card = decidePlay(obs, skill, rng);
      if (card == kNoCard || !isLegalPlay(game, game.turn, card)) {
        // The brain asks the rules, so this needs the two to disagree. Take the
        // rules' first legal card rather than leave the seat stuck thinking.
        uint8_t legal[kHandSize];
        if (legalPlays(game, game.turn, legal) == 0) return false;
        card = legal[0];
      }
      if (!playCard(game, card)) return false;
      refusal_ = Outcome::Played;
      lastStep_ = now;
      if (game.phase == Phase::TrickTaken) trickShownAt_ = now;
      return true;
    }
    case Phase::TrickTaken:
      if (now - trickShownAt_ < TRICK_HOLD_MS) return false;
      sweepTrick(game);
      refusal_ = Outcome::Played;
      lastStep_ = now;
      return true;
    case Phase::Passing:
    case Phase::HandOver:
    case Phase::GameOver:
      break;
  }
  return false;
}

bool Table::nextHand(unsigned long now) {
  if (game.phase != Phase::HandOver) return false;
  hearts::nextHand(game, rng);
  startHand(now);
  return true;
}

void Table::status(char* out, size_t size) const {
  if (refusal_ != Outcome::Played && refusal_ != Outcome::Ignored) {
    snprintf(out, size, "%s", refusalText(refusal_));
    return;
  }
  switch (game.phase) {
    case Phase::Passing:
      snprintf(out, size, "PICK THREE TO PASS %s", passName(game.passDirection()));
      return;
    case Phase::Playing:
      if (game.turn != Seat::South) {
        snprintf(out, size, "%s IS THINKING", seatName(game.turn));
      } else if (game.trick.empty()) {
        snprintf(out, size, "%s", game.firstTrick() ? "LEAD THE TWO OF CLUBS" : "YOUR LEAD");
      } else {
        snprintf(out, size, "FOLLOW %s", cards::suitName(game.trick.ledSuit()));
      }
      return;
    case Phase::TrickTaken: {
      const Seat winner = game.trick.winner();
      const int points = game.trick.points();
      if (points > 0) {
        snprintf(out, size, "%s %s IT, %d POINT%s", seatName(winner), takesVerb(winner), points, points == 1 ? "" : "S");
      } else {
        snprintf(out, size, "%s %s IT", seatName(winner), takesVerb(winner));
      }
      return;
    }
    case Phase::HandOver:
      snprintf(out, size, "HAND OVER");
      return;
    case Phase::GameOver:
      snprintf(out, size, "GAME OVER");
      return;
  }
  if (size > 0) out[0] = '\0';
}

void Table::note(char* out, size_t size) const {
  if (game.phase == Phase::Passing) {
    snprintf(out, size, "%d OF 3", pickedCount);
    return;
  }
  // A refusal takes the status line, which says whose turn it is, so the turn
  // moves here for as long as the refusal shows.
  if (refusal_ == Outcome::NotYourTurn) {
    snprintf(out, size, "%s IS THINKING", seatName(game.turn));
    return;
  }
  const bool queenGone = game.played[static_cast<int>(cards::Suit::Spades) * cards::kRanks + cards::kQueen];
  snprintf(out, size, "%s   %s", game.heartsBroken ? "HEARTS BROKEN" : "HEARTS UNBROKEN",
           queenGone ? "QUEEN SEEN" : "QUEEN UNSEEN");
}

}  // namespace hearts
