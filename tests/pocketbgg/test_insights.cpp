// PocketBGG's insights: the history kept from plays pages, saved and read back, and the figures
// for a year or all time, on made-up plays.
#include <cstdio>
#include <string>
#include <vector>

#include "pocketbgg_insights.h"

using namespace pocketbgg;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

// A page of plays, each "game id, date, names", where a name starting with @ is a BGG user.
struct MadePlay {
  uint32_t game;
  uint32_t date;
  std::vector<std::string> people;
};

PlaysPage makePage(const std::vector<MadePlay>& plays) {
  PlaysPage page;
  for (const MadePlay& m : plays) {
    PlaysPage::Play play{m.game, m.date, "Game " + std::to_string(m.game), page.players.size(), m.people.size()};
    for (const std::string& p : m.people) {
      if (p[0] == '@') {
        page.players.push_back({"Name of " + p.substr(1), p.substr(1)});
      } else {
        page.players.push_back({p, ""});
      }
    }
    page.plays.push_back(play);
  }
  return page;
}

Game owned(uint32_t id) {
  Game g;
  g.id = id;
  g.name = "G";
  g.status = kOwn;
  return g;
}

const Bar* find(const std::vector<Bar>& bars, const std::string& label) {
  for (const Bar& b : bars) {
    if (b.label == label) return &b;
  }
  return nullptr;
}

void testWeekday() {
  check(weekday(19700101) == 3, "1 Jan 1970 was a Thursday");
  check(weekday(20261206) == 6, "6 Dec 2026 is a Sunday");
  check(weekday(20240229) == 3, "29 Feb 2024 was a Thursday");
  check(weekday(20000301) == 2, "1 Mar 2000 was a Wednesday");
  check(weekday(19000101) == 0, "1 Jan 1900 was a Monday");
}

void testBuilder() {
  HistoryBuilder b;
  // Pages come newest first; a person is one by username, or by name ignoring case.
  b.addPage(makePage({{10, 20261201, {"@me", "Alex"}}, {11, 20261115, {"@me", "alex", "Alex"}}}));
  b.addPage(makePage({{10, 20250101, {"@ME", "Sam"}}, {12, 20250101, {}}}));
  const PlayHistory& h = b.history();
  check(h.games.size() == 3 && h.games[0].id == 10 && h.games[0].name == "Game 10", "three games, in order seen");
  check(h.people.size() == 3, "me, Alex and Sam: case and repeats are one person");
  check(h.people.size() == 3 && h.people[1].name == "Alex", "the first name seen is kept");
  check(h.plays.size() == 4, "every play");
  check(h.plays.size() == 4 && h.plays[1].seatCount == 2, "Alex twice in one play counts once");
  check(h.plays.size() == 4 && h.plays[3].seatCount == 0, "a play with nobody");
  check(h.seats.size() == 6, "six seats in all");

  b.setSelf("me");
  const PlayHistory taken = b.take();
  check(taken.plays.size() == 4 && taken.self == "me" && b.history().plays.empty() && b.history().self.empty(),
        "take() hands it over and empties the builder");
}

void testPack() {
  HistoryBuilder b;
  b.setSelf("me");
  b.addPage(makePage({{10, 20261201, {"@me", "Alex"}}, {11, 20261115, {"Kim"}}, {10, 20200229, {}}}));
  const PlayHistory h = b.take();
  std::vector<uint8_t> bytes;
  packHistory(h, bytes);
  // 1 + 3 + 2 + 2*(4+1+7) + 1 + (1+10+1+2) + (1+4+1+0) + (1+3+1+0) + 4 + 3*7 + 3
  check(bytes.size() == 1 + 3 + 2 + 24 + 1 + 14 + 6 + 5 + 4 + 21 + 3, "the size the layout says");
  PlayHistory back;
  check(unpackHistory(bytes.data(), bytes.size(), back), "it reads back");
  check(back.self == "me", "whose plays");
  check(back.games.size() == 2 && back.games[1].id == 11 && back.games[1].name == "Game 11", "the games");
  check(back.people.size() == 3 && back.people[0].username == "me" && back.people[2].name == "Kim", "the people");
  check(back.plays.size() == 3 && back.plays[0].date == 20261201 && back.plays[0].seatCount == 2 && back.plays[2].game == 0,
        "the plays");
  check(back.seats == h.seats, "the seats");

  PlayHistory untouched;
  untouched.games.push_back({1, "x"});
  const auto rejects = [&](std::vector<uint8_t> bad, const char* what) {
    check(!unpackHistory(bad.data(), bad.size(), untouched) && untouched.games.size() == 1, what);
  };
  for (size_t cut = 0; cut < bytes.size(); cut++) {
    if (!unpackHistory(bytes.data(), cut, untouched) && untouched.games.size() == 1) continue;
    check(false, "every shortened copy is refused");
    break;
  }
  std::vector<uint8_t> bad = bytes;
  bad.push_back(0);
  rejects(bad, "a byte left over");
  bad = bytes;
  bad[0] = 2;
  rejects(bad, "another version");
  // The first play starts after the people and the play count.
  const size_t play = 1 + 3 + 2 + 24 + 1 + 14 + 6 + 5 + 4;
  for (const uint32_t date : {20261232u, 20261301u, 18991231u, 0u}) {
    bad = bytes;
    for (int i = 0; i < 4; i++) bad[play + i] = static_cast<uint8_t>(date >> (8 * i));
    rejects(bad, "a date that isn't one");
  }
  bad = bytes;
  bad[play + 4] = 2;  // the third game, of two
  rejects(bad, "a game out of range");
  bad = bytes;
  bad[play + 7] = 3;  // the fourth person, of three
  rejects(bad, "a person out of range");
  rejects({}, "nothing");
  check(!unpackHistory(nullptr, 4, untouched), "no data");

  PlayHistory empty;
  packHistory(empty, bytes);
  check(bytes.size() == 9 && unpackHistory(bytes.data(), bytes.size(), back) && back.plays.empty(), "an empty history");
}

void testInsights() {
  HistoryBuilder b;
  b.setSelf("ME");
  b.addPage(makePage({
      {1, 20261206, {"@me", "Alex"}},          // Sunday
      {1, 20261130, {"@me", "Alex", "Kim"}},   // Monday
      {2, 20261130, {"@me", "Alex"}},          // Monday
      {2, 20260704, {"@me", "Kim", "Lee", "Max", "Ned", "Oz"}},
      {3, 20260101, {}},                       // new to me this year
      {1, 20251225, {"@me", "Alex"}},
      {2, 20250101, {"@me"}},
      {4, 20240301, {"@me", "Zed"}},
  }));
  PlayHistory h = b.take();
  const std::vector<Game> collection = {owned(1), owned(2), owned(5), owned(5)};

  const Insights y = computeInsights(h, 2026, collection);
  check(y.plays == 5 && y.games == 3 && y.days == 4, "2026: 5 plays of 3 games on 4 days");
  check(y.newToMe == 1, "only game 3 was first played in 2026");
  check(y.players == 7, "me, Alex, Kim, Lee, Max, Ned and Oz");
  check(y.hIndex == 2, "two games played at least twice");
  check(y.owned == 3 && y.ownedPlayed == 2, "2 of the 3 owned games, a copy owned twice counting once");
  check(y.timeline.size() == 12 && y.timeline[0].label == "JAN" && y.timeline[0].count == 1 && y.timeline[6].count == 1 &&
            y.timeline[10].count == 2 && y.timeline[11].count == 1,
        "by month");
  check(y.topGames.size() == 3 && y.topGames[0].label == "Game 1" && y.topGames[0].count == 2 &&
            y.topGames[1].label == "Game 2" && y.topGames[2].count == 1,
        "top games, ties by name");
  check(y.playedWith.size() == kTopPeople && y.playedWith[0].label == "Alex" && y.playedWith[0].count == 3 &&
            y.playedWith[1].label == "Kim" && y.playedWith[1].count == 2,
        "played with: most first, me left out, cut to six");
  check(find(y.playedWith, "Name of me") == nullptr, "me isn't in played with");
  check(y.weekdays.size() == 7 && y.weekdays[0].label == "MON" && y.weekdays[0].count == 2 && y.weekdays[6].count == 1 &&
            y.weekdays[3].count == 1 && y.weekdays[5].count == 1,
        "by weekday");
  const Bar* none = find(y.playerCounts, "NONE");
  check(y.playerCounts.size() == 7 && find(y.playerCounts, "2")->count == 2 && find(y.playerCounts, "3")->count == 1 &&
            find(y.playerCounts, "6+")->count == 1 && none != nullptr && none->count == 1,
        "by player count, NONE for the play with nobody");

  const Insights earlier = computeInsights(h, 2025, collection);
  check(earlier.plays == 2 && earlier.newToMe == 2 && earlier.hIndex == 1, "2025: both games new then");
  check(earlier.playerCounts.size() == 6, "no NONE when every play has people");

  const Insights all = computeInsights(h, kAllTime, collection);
  check(all.plays == 8 && all.games == 4 && all.newToMe == 4, "all time: every game is new");
  check(all.timeline.size() == 3 && all.timeline[0].label == "'24" && all.timeline[0].count == 1 &&
            all.timeline[2].label == "'26" && all.timeline[2].count == 5,
        "all time: by year");
  check(historyYears(h) == std::vector<int>({2024, 2025, 2026}), "the years with plays");

  const Insights none2023 = computeInsights(h, 2023, collection);
  check(none2023.plays == 0 && none2023.games == 0 && none2023.hIndex == 0 && none2023.topGames.empty() &&
            none2023.timeline.size() == 12,
        "a year with no plays");
  h.self.clear();
  const Insights anon = computeInsights(h, 2026, collection);
  check(find(anon.playedWith, "Name of me") != nullptr, "with no username, nobody is left out");

  PlayHistory nothing;
  const Insights empty = computeInsights(nothing, kAllTime, {});
  check(empty.plays == 0 && empty.timeline.empty() && empty.owned == 0, "no history at all");
}

void testManyYears() {
  HistoryBuilder b;
  std::vector<MadePlay> plays;
  for (uint32_t y = 2000; y <= 2026; y++) plays.push_back({1, y * 10000 + 101, {}});
  b.addPage(makePage(plays));
  const Insights all = computeInsights(b.history(), kAllTime, {});
  check(all.timeline.size() == kTimelineYears && all.timeline.front().label == "'15" && all.timeline.back().label == "'26",
        "all time shows the last twelve years");
  check(all.hIndex == 1 && all.plays == 27, "one game 27 times");
}

}  // namespace

int main() {
  testWeekday();
  testBuilder();
  testPack();
  testInsights();
  testManyYears();
  if (failures) {
    std::printf("pocketbgg insights: %d failed\n", failures);
    return 1;
  }
  std::printf("pocketbgg insights: all passed\n");
  return 0;
}
