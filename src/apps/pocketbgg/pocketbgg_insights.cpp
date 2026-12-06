#include "pocketbgg_insights.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <functional>
#include <unordered_set>

#include "pocketbgg_regulars.h"

namespace pocketbgg {

namespace {

bool validDate(uint32_t date) {
  const uint32_t year = date / 10000, month = date / 100 % 100, day = date % 100;
  return year >= 1900 && year <= 2200 && month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

void putText(std::vector<uint8_t>& out, const std::string& text) {
  const size_t length = std::min(text.size(), kMaxHistoryText);
  out.push_back(static_cast<uint8_t>(length));
  out.insert(out.end(), text.begin(), text.begin() + static_cast<std::ptrdiff_t>(length));
}

void putNumber(std::vector<uint8_t>& out, uint32_t value, int bytes) {
  for (int i = 0; i < bytes; i++) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

// Most first, then by label, ignoring case, so ties read alphabetically; then cut to `limit`.
void rank(std::vector<Bar>& bars, size_t limit) {
  std::sort(bars.begin(), bars.end(), [](const Bar& a, const Bar& b) {
    if (a.count != b.count) return a.count > b.count;
    return std::lexicographical_compare(a.label.begin(), a.label.end(), b.label.begin(), b.label.end(), [](char x, char y) {
      return tolower(static_cast<unsigned char>(x)) < tolower(static_cast<unsigned char>(y));
    });
  });
  if (bars.size() > limit) bars.resize(limit);
}

const char* const kMonths[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
const char* const kDays[7] = {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};

}  // namespace

void HistoryBuilder::clear() {
  history_ = PlayHistory();  // self too: set it after clear()
  gameAt_.clear();
  personAt_.clear();
}

PlayHistory HistoryBuilder::take() {
  PlayHistory out = std::move(history_);
  clear();
  return out;
}

void HistoryBuilder::addPage(const PlaysPage& page) {
  for (const PlaysPage::Play& play : page.plays) {
    auto game = gameAt_.find(play.gameId);
    if (game == gameAt_.end()) {
      if (history_.games.size() >= kMaxHistoryGames) continue;
      game = gameAt_.emplace(play.gameId, static_cast<uint16_t>(history_.games.size())).first;
      history_.games.push_back({play.gameId, cut(play.name)});
    }
    PlayHistory::Play kept;
    kept.date = play.date;
    kept.game = game->second;
    kept.firstSeat = static_cast<uint32_t>(history_.seats.size());
    for (size_t i = play.firstPlayer; i < play.firstPlayer + play.playerCount && i < page.players.size(); i++) {
      const PlaysPage::Player& player = page.players[i];
      if (player.name.empty() && player.username.empty()) continue;
      const std::string key = playerKey(player.name, player.username);
      auto person = personAt_.find(key);
      if (person == personAt_.end()) {
        if (history_.people.size() >= kMaxHistoryPeople) continue;
        person = personAt_.emplace(key, static_cast<uint8_t>(history_.people.size())).first;
        history_.people.push_back({cut(player.name), cut(player.username)});
      }
      // The same person twice in one play counts once.
      const auto seatsBegin = history_.seats.begin() + kept.firstSeat;
      if (kept.seatCount == 0xFF || std::find(seatsBegin, history_.seats.end(), person->second) != history_.seats.end()) continue;
      history_.seats.push_back(person->second);
      kept.seatCount++;
    }
    history_.plays.push_back(kept);
  }
}

void packHistory(const PlayHistory& history, std::vector<uint8_t>& out) {
  std::vector<uint8_t> bytes;
  bytes.reserve(8 + history.games.size() * 24 + history.people.size() * 12 + history.plays.size() * 7 + history.seats.size());
  bytes.push_back(kHistoryVersion);
  putText(bytes, history.self);
  putNumber(bytes, static_cast<uint32_t>(history.games.size()), 2);
  for (const PlayHistory::GameRef& g : history.games) {
    putNumber(bytes, g.id, 4);
    putText(bytes, g.name);
  }
  bytes.push_back(static_cast<uint8_t>(history.people.size()));
  for (const PlayHistory::Person& p : history.people) {
    putText(bytes, p.name);
    putText(bytes, p.username);
  }
  putNumber(bytes, static_cast<uint32_t>(history.plays.size()), 4);
  for (const PlayHistory::Play& play : history.plays) {
    putNumber(bytes, play.date, 4);
    putNumber(bytes, play.game, 2);
    bytes.push_back(play.seatCount);
    bytes.insert(bytes.end(), history.seats.begin() + play.firstSeat, history.seats.begin() + play.firstSeat + play.seatCount);
  }
  out.swap(bytes);
}

bool unpackHistory(const uint8_t* data, size_t size, PlayHistory& out) {
  if (data == nullptr || size < 1 || data[0] != kHistoryVersion) return false;
  size_t at = 1;
  const auto number = [&](int bytes, uint32_t& value) {
    if (size - at < static_cast<size_t>(bytes)) return false;
    value = 0;
    for (int i = 0; i < bytes; i++) value |= static_cast<uint32_t>(data[at + i]) << (8 * i);
    at += bytes;
    return true;
  };
  const auto text = [&](std::string& value) {
    if (at >= size || data[at] > size - at - 1) return false;
    const size_t length = data[at++];
    value.assign(reinterpret_cast<const char*>(data + at), length);
    at += length;
    return true;
  };
  PlayHistory h;
  uint32_t count = 0;
  if (!text(h.self) || !number(2, count)) return false;
  h.games.resize(count);
  for (PlayHistory::GameRef& g : h.games) {
    if (!number(4, g.id) || !text(g.name)) return false;
  }
  if (!number(1, count)) return false;
  h.people.resize(count);
  for (PlayHistory::Person& p : h.people) {
    if (!text(p.name) || !text(p.username)) return false;
  }
  if (!number(4, count)) return false;
  if (count > (size - at) / 7) return false;  // each play takes 7 bytes at least
  h.plays.resize(count);
  for (PlayHistory::Play& play : h.plays) {
    uint32_t game = 0, seats = 0;
    if (!number(4, play.date) || !validDate(play.date) || !number(2, game) || game >= h.games.size() || !number(1, seats)) return false;
    if (size - at < seats) return false;
    play.game = static_cast<uint16_t>(game);
    play.seatCount = static_cast<uint8_t>(seats);
    play.firstSeat = static_cast<uint32_t>(h.seats.size());
    for (uint32_t i = 0; i < seats; i++) {
      if (data[at] >= h.people.size()) return false;
      h.seats.push_back(data[at++]);
    }
  }
  if (at != size) return false;
  out = std::move(h);
  return true;
}

std::vector<int> historyYears(const PlayHistory& history) {
  std::vector<int> years;
  for (const PlayHistory::Play& play : history.plays) years.push_back(static_cast<int>(play.date / 10000));
  std::sort(years.begin(), years.end());
  years.erase(std::unique(years.begin(), years.end()), years.end());
  return years;
}

int weekday(uint32_t date) {
  // Days since 1970-01-01, by Howard Hinnant's days_from_civil, which was a Thursday.
  int y = static_cast<int>(date / 10000);
  const unsigned m = date / 100 % 100, d = date % 100;
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const long days = static_cast<long>(era) * 146097 + static_cast<long>(doe) - 719468;
  return static_cast<int>(((days % 7) + 7 + 3) % 7);
}

Insights computeInsights(const PlayHistory& history, int year, const std::vector<Game>& collection) {
  Insights in;
  in.year = year;
  const std::string selfKey = history.self.empty() ? std::string() : playerKey("", history.self);
  const auto inPeriod = [&](uint32_t date) { return year == kAllTime || static_cast<int>(date / 10000) == year; };

  std::vector<uint32_t> firstPlayed(history.games.size(), 0);
  std::vector<uint32_t> gamePlays(history.games.size(), 0);
  std::vector<uint32_t> personPlays(history.people.size(), 0);
  std::unordered_set<uint32_t> days;
  std::vector<uint32_t> months(12, 0);
  std::vector<uint32_t> buckets(7, 0);  // 1..5, 6+, none
  in.weekdays.resize(7);
  for (int i = 0; i < 7; i++) in.weekdays[i].label = kDays[i];

  for (const PlayHistory::Play& play : history.plays) {
    uint32_t& first = firstPlayed[play.game];
    if (first == 0 || play.date < first) first = play.date;
    if (!inPeriod(play.date)) continue;
    in.plays++;
    gamePlays[play.game]++;
    days.insert(play.date);
    months[play.date / 100 % 100 - 1]++;
    in.weekdays[weekday(play.date)].count++;
    for (uint32_t s = play.firstSeat; s < play.firstSeat + play.seatCount; s++) personPlays[history.seats[s]]++;
    buckets[play.seatCount == 0 ? 6 : std::min<int>(play.seatCount, 6) - 1]++;
  }
  in.days = static_cast<uint32_t>(days.size());

  std::vector<uint32_t> counts;
  std::unordered_set<uint32_t> playedIds;
  for (size_t g = 0; g < history.games.size(); g++) {
    if (gamePlays[g] == 0) continue;
    in.games++;
    counts.push_back(gamePlays[g]);
    playedIds.insert(history.games[g].id);
    if (inPeriod(firstPlayed[g])) in.newToMe++;
    in.topGames.push_back({history.games[g].name, gamePlays[g]});
  }
  rank(in.topGames, kTopGames);
  std::sort(counts.begin(), counts.end(), std::greater<uint32_t>());
  while (in.hIndex < counts.size() && counts[in.hIndex] >= in.hIndex + 1) in.hIndex++;

  for (size_t p = 0; p < history.people.size(); p++) {
    if (personPlays[p] == 0) continue;
    in.players++;
    const PlayHistory::Person& person = history.people[p];
    if (!selfKey.empty() && playerKey(person.name, person.username) == selfKey) continue;
    in.playedWith.push_back({person.name.empty() ? person.username : person.name, personPlays[p]});
  }
  rank(in.playedWith, kTopPeople);

  std::unordered_set<uint32_t> owned;
  for (const Game& g : collection) {
    if (g.status & kOwn) owned.insert(g.id);
  }
  in.owned = static_cast<uint32_t>(owned.size());
  for (const uint32_t id : owned) in.ownedPlayed += playedIds.count(id) ? 1 : 0;

  static const char* const kBuckets[7] = {"1", "2", "3", "4", "5", "6+", "NONE"};
  for (int b = 0; b < 7; b++) {
    if (b < 6 || buckets[b] > 0) in.playerCounts.push_back({kBuckets[b], buckets[b]});
  }

  if (year != kAllTime) {
    for (int m = 0; m < 12; m++) in.timeline.push_back({kMonths[m], months[m]});
  } else {
    std::vector<int> years = historyYears(history);
    if (years.size() > kTimelineYears) years.erase(years.begin(), years.end() - kTimelineYears);
    for (const int y : years) {
      char label[8];
      std::snprintf(label, sizeof(label), "'%02d", y % 100);
      in.timeline.push_back({label, 0});
    }
    for (const PlayHistory::Play& play : history.plays) {
      const int y = static_cast<int>(play.date / 10000);
      const auto found = std::lower_bound(years.begin(), years.end(), y);
      if (found != years.end() && *found == y) in.timeline[found - years.begin()].count++;
    }
  }
  return in;
}

}  // namespace pocketbgg
