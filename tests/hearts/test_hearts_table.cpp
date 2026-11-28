// Hearts' table: whole games played through hearts::Table as the screen drives
// it, on a made-up clock. You tap cards at random, legal or not, and the
// computer players move on their beat. After every change the game must still
// add up, a refused card must be one the rules refuse (with a reason to show),
// and the line under the table and its note must fit their room in the real
// font.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>

#include "core/text.h"
#include "hearts_rules.h"
#include "hearts_screens.h"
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

int handTotal(const Game& game) {
  int n = 0;
  for (int s = 0; s < kSeats; ++s) n += game.hands[s].count;
  return n;
}

// The status and its note share one row: neither may run into the other.
void checkWords(const Table& table, const std::string& where) {
  char status[64];
  char note[48];
  table.status(status, sizeof(status));
  table.note(note, sizeof(note));
  check(status[0] != '\0', where + ": a status line");
  const int used = textWidth(heartsui::STATUS_FONT, status) + heartsui::STATUS_GAP + textWidth(heartsui::NOTE_FONT, note);
  check(used <= heartsui::STATUS_ROW_WIDTH, where + ": \"" + status + "\" and \"" + note + "\" fit their row");
}

int longestStatus = 0;
int longestNote = 0;

void measure(const Table& table) {
  char status[64];
  char note[48];
  table.status(status, sizeof(status));
  table.note(note, sizeof(note));
  longestStatus = std::max(longestStatus, textWidth(heartsui::STATUS_FONT, status));
  longestNote = std::max(longestNote, textWidth(heartsui::NOTE_FONT, note));
}

struct Tally {
  int games = 0;
  int hands = 0;
  int refusals[8] = {};
  int holds = 0;
};

void playGame(uint32_t seed, std::mt19937& random, Tally& tally) {
  Table table;
  table.skill = (seed % 2) ? Skill::Sharp : Skill::Rookie;
  unsigned long now = 1000;
  table.newGame(seed, now);
  const std::string name = "game " + std::to_string(seed);

  for (int guard = 0; guard < 20000; ++guard) {
    Game& game = table.game;
    check(isConsistent(game), name + ": consistent");
    checkWords(table, name);
    measure(table);
    now += 1 + random() % 50;

    switch (game.phase) {
      case Phase::Passing: {
        check(game.passDirection() != Pass::Hold, name + ": a hand with no pass skips the pass");
        check(!table.canPass(), name + ": PASS waits for three cards");
        // Four to seven picks: a fourth replaces the first, and taps on picked cards put them back.
        const int taps = 4 + random() % 4;
        for (int i = 0; i < taps; ++i) check(table.pick(random() % game.hands[0].count), name + ": a pick lands");
        while (table.pickedCount < kPassCount) {
          const int at = random() % game.hands[0].count;
          if (!table.picked[at]) table.pick(at);
        }
        check(table.pickedCount == kPassCount, name + ": three picked");
        check(!table.pick(kHandSize), name + ": a pick past the hand is ignored");
        uint8_t three[kPassCount];
        int n = 0;
        for (int i = 0; i < game.hands[0].count; ++i) {
          if (table.picked[i]) three[n++] = game.hands[0].at(i);
        }
        check(table.pass(now), name + ": PASS with three");
        check(game.phase == Phase::Playing, name + ": the pass starts play");
        for (int i = 0; i < kPassCount; ++i) check(!game.hands[0].has(three[i]), name + ": the passed cards are gone");
        for (int s = 0; s < kSeats; ++s) check(game.hands[s].count == kHandSize, name + ": thirteen each after the pass");
        check(table.pickedCount == 0, name + ": nothing stays picked");
        break;
      }
      case Phase::Playing:
        if (game.turn == Seat::South) {
          check(!table.step(now + 100000), name + ": the table waits for your card");
          const Hand& hand = game.hands[0];
          const int index = random() % hand.count;
          const uint8_t card = hand.at(index);
          const bool legal = isLegalPlay(game, Seat::South, card);
          const int before = handTotal(game);
          const Outcome outcome = table.play(index, now);
          if (legal) {
            check(outcome == Outcome::Played, name + ": a legal card plays");
            check(handTotal(game) == before - 1, name + ": it leaves the hand");
          } else {
            check(outcome != Outcome::Played && outcome != Outcome::Ignored, name + ": an illegal card is refused");
            check(refusalText(outcome)[0] != '\0', name + ": with a reason");
            check(table.refusal() == outcome, name + ": the reason shows");
            check(handTotal(game) == before, name + ": and nothing moves");
            tally.refusals[static_cast<int>(outcome)]++;
          }
        } else {
          if (game.hands[0].count > 0) {
            check(table.play(0, now) == Outcome::NotYourTurn, name + ": not your turn");
            tally.refusals[static_cast<int>(Outcome::NotYourTurn)]++;
            char note[48];
            table.note(note, sizeof(note));
            check(std::string(note).find("IS THINKING") != std::string::npos, name + ": the turn moves to the note");
            checkWords(table, name + " (refused)");
            measure(table);
          } else {
            check(table.play(0, now) == Outcome::Ignored, name + ": an empty hand has nothing to tap");
          }
          check(!table.step(now), name + ": a computer player waits its beat");
          now += BOT_THINK_MS;
          const int before = handTotal(game);
          check(table.step(now), name + ": then plays");
          check(handTotal(game) == before - 1, name + ": one card");
          check(table.refusal() == Outcome::Played, name + ": a move clears the refusal");
        }
        break;
      case Phase::TrickTaken:
        check(table.play(0, now) == Outcome::Ignored, name + ": a tap on a finished trick does nothing");
        check(!table.step(now), name + ": a finished trick is held");
        now += TRICK_HOLD_MS;
        check(table.step(now), name + ": then swept");
        break;
      case Phase::HandOver: {
        tally.hands++;
        check(!table.step(now + 100000), name + ": the score waits for NEXT HAND");
        check(table.play(0, now) == Outcome::Ignored, name + ": no card plays between hands");
        check(table.nextHand(now), name + ": NEXT HAND");
        if (game.passDirection() == Pass::Hold) {
          tally.holds++;
          check(game.phase == Phase::Playing, name + ": the fourth hand has no pass");
        }
        break;
      }
      case Phase::GameOver: {
        tally.games++;
        bool reached = false;
        for (int s = 0; s < kSeats; ++s) reached = reached || game.total[s] >= kTargetScore;
        check(reached, name + ": somebody reached 100");
        const int place = placeOf(game, Seat::South);
        check(place >= 1 && place <= kSeats, name + ": a place");
        check(!table.nextHand(now), name + ": no next hand after the end");
        return;
      }
    }
  }
  check(false, name + ": finished");
}

void testWhyRefused() {
  // The first trick: only the two of clubs opens.
  Game game;
  uint32_t seed = 7;
  newGame(game, seed);
  Table table;
  table.resume(game, 1, 0);
  // Skip the pass by hand: hold every seat's cards where they are.
  table.game.handNumber = 3;
  table.game.phase = Phase::Passing;
  commitPass(table.game);
  if (table.game.turn == Seat::South) {
    const Hand& hand = table.game.hands[0];
    for (int i = 0; i < hand.count; ++i) {
      if (hand.at(i) == twoOfClubs()) continue;
      check(table.play(i, 0) == Outcome::TwoOfClubsOpens, "only the two of clubs opens");
      break;
    }
  }
}

}  // namespace

int main() {
  std::mt19937 random(2026);
  Tally tally;
  for (uint32_t seed = 1; seed <= 300; ++seed) playGame(seed, random, tally);
  testWhyRefused();

  printf("  table: %d games, %d hands (%d without a pass) played through the screen's calls\n", tally.games, tally.hands,
         tally.holds);
  printf("  refused: %d not your turn, %d two of clubs, %d follow suit, %d no points, %d hearts unbroken, %d other\n",
         tally.refusals[static_cast<int>(Outcome::NotYourTurn)], tally.refusals[static_cast<int>(Outcome::TwoOfClubsOpens)],
         tally.refusals[static_cast<int>(Outcome::MustFollowSuit)],
         tally.refusals[static_cast<int>(Outcome::NoPointsFirstTrick)],
         tally.refusals[static_cast<int>(Outcome::HeartsNotBroken)], tally.refusals[static_cast<int>(Outcome::JustNo)]);
  printf("  widest status %d px, widest note %d px, in a row of %d\n", longestStatus, longestNote, heartsui::STATUS_ROW_WIDTH);
  printf("hearts table: %d checks, %d failed\n", checksRun, checksFailed);
  return checksFailed == 0 ? 0 : 1;
}
