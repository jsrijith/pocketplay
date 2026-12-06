// PocketBGG's PLAYS WAITING list: each play's line, the people offered when one is edited, and
// replacing or removing a play.
#include <cstdio>
#include <string>
#include <vector>

#include "pocketbgg_queue.h"

using namespace pocketbgg;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

PlayLog play(uint32_t game, int year, int month, int day, std::vector<LoggedPlayer> players) {
  PlayLog p;
  p.gameId = game;
  p.year = year;
  p.month = month;
  p.day = day;
  p.players = std::move(players);
  return p;
}

void testSummary() {
  check(playSummary(play(1, 2026, 12, 3, {{"Alex", "", true}, {"Sam", "", false}, {"Me", "me", false}})) ==
            "3 DEC 2026  -  Alex*, Sam, Me",
        "the date, then who played, a * for the winner");
  check(playSummary(play(1, 2025, 1, 31, {{"Jo", "", false}})) == "31 JAN 2025  -  Jo", "one player");
  check(playSummary(play(1, 2025, 1, 31, {})) == "31 JAN 2025", "nobody, which a saved play never has");
}

void testCandidates() {
  const std::vector<Regular> regulars = {{"Me", "me", 40}, {"Alex", "", 30}, {"Sam", "sammy", 20}, {"Kim", "", 5}};
  const PlayLog p = play(1, 2026, 12, 3, {{"alex", "", true}, {"Me", "ME", false}, {"Zed", "", false}, {"Sam", "", false}});
  const std::vector<EditCandidate> c = editCandidates(regulars, p);
  check(c.size() == 6, "four regulars, then Zed and the Sam with no account");
  if (c.size() != 6) return;
  check(c[0].name == "Me" && c[0].username == "ME" && c[0].playing && !c[0].won, "a regular by username, as the play logged them");
  check(c[1].name == "alex" && c[1].playing && c[1].won, "a regular by name, ignoring case, keeping the play's spelling and the win");
  check(c[2].name == "Sam" && c[2].username == "sammy" && !c[2].playing, "a username tells two Sams apart");
  check(c[3].name == "Kim" && !c[3].playing && !c[3].won, "a regular not in the play is offered unticked");
  check(c[4].name == "Zed" && c[4].playing, "someone added by name comes after the regulars");
  check(c[5].name == "Sam" && c[5].username.empty() && c[5].playing, "and so does the other Sam");

  const std::vector<EditCandidate> none = editCandidates({}, p);
  check(none.size() == 4 && none[0].name == "alex" && none[0].won, "no regulars: just the play's players, in order");
  // Someone in a play twice is offered twice rather than lost.
  const std::vector<EditCandidate> twice = editCandidates({{"Alex", "", 1}}, play(1, 2026, 1, 1, {{"Alex", "", false}, {"ALEX", "", true}}));
  check(twice.size() == 2 && twice[1].won, "a repeat is kept");
}

void testChanges() {
  std::vector<PlayLog> queue = {play(1, 2026, 1, 1, {{"A", "", false}}), play(2, 2026, 1, 2, {{"B", "", false}}),
                                play(3, 2026, 1, 3, {{"C", "", false}})};
  check(replaceQueued(queue, 1, play(2, 2025, 6, 7, {{"D", "", true}})) && queue[1].year == 2025 && queue[1].players[0].name == "D",
        "a play replaced in place");
  check(!replaceQueued(queue, 3, play(2, 2025, 6, 7, {{"D", "", true}})) && queue.size() == 3, "no play there");
  check(!replaceQueued(queue, 0, play(2, 2025, 2, 30, {{"D", "", true}})) && queue[0].year == 2026, "an invalid date is refused");
  check(!replaceQueued(queue, 0, play(2, 2025, 2, 3, {})) && queue[0].players.size() == 1, "a play with nobody is refused");
  check(removeQueued(queue, 0) && queue.size() == 2 && queue[0].gameId == 2 && queue[1].gameId == 3, "the first taken out, the rest keep their order");
  check(removeQueued(queue, 1) && queue.size() == 1 && queue[0].gameId == 2, "the last taken out");
  check(!removeQueued(queue, 1) && queue.size() == 1, "past the end");
  check(removeQueued(queue, 0) && queue.empty() && !removeQueued(queue, 0), "down to none");
}

}  // namespace

int main() {
  testSummary();
  testCandidates();
  testChanges();
  if (failures) {
    std::printf("pocketbgg queue: %d failed\n", failures);
    return 1;
  }
  std::printf("pocketbgg queue: all passed\n");
  return 0;
}
