#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "pocketbgg_list.h"
#include "pocketbgg_plays.h"

// Every logged play, kept from a sync's plays pages so STATS can show a year at a glance, and
// the figures worked out from them. No screen, card or network, so it's tested off the device.
//
// Saved as pocketbgg-plays, version 1, numbers low byte first:
//   1 byte   version
//   then whose plays these are, their BGG username as 1 length byte and its bytes
//   2 bytes  how many games, then each: 4 BGG id, then its name as 1 length byte and its bytes
//   1 byte   how many people, then each: name, then username, each as 1 length byte and bytes
//   4 bytes  how many plays, then each: 4 date as YYYYMMDD, 2 game (its place in the games),
//            1 how many people, then 1 byte each, their places in the people
// The people are stored once, so a play costs 7 bytes and one more per person: about 35 KB for
// 3,400 plays.
namespace pocketbgg {

constexpr const char* kHistorySave = "pocketbgg-plays";
constexpr uint8_t kHistoryVersion = 1;
constexpr size_t kMaxHistoryGames = 0xFFFF;
constexpr size_t kMaxHistoryPeople = 0xFF;
constexpr size_t kMaxHistoryText = 0xFF;  // a longer name is cut short

struct PlayHistory {
  std::string self;  // whose plays these are: the synced BGG username, left out of playedWith
  struct GameRef {
    uint32_t id = 0;
    std::string name;
  };
  struct Person {
    std::string name;
    std::string username;  // their BGG account, or empty
  };
  // Flat, rather than a vector in each play, so 3,400 plays are three large blocks, which land
  // in PSRAM, and not thousands of small ones in the chip's own RAM.
  struct Play {
    uint32_t date = 0;  // YYYYMMDD
    uint16_t game = 0;  // place in games
    uint8_t seatCount = 0;
    uint32_t firstSeat = 0;  // its people are seats[firstSeat, firstSeat + seatCount)
  };
  std::vector<GameRef> games;
  std::vector<Person> people;
  std::vector<Play> plays;
  std::vector<uint8_t> seats;  // places in people
};

// Builds a history page by page. People are one person by playerKey(), as the regulars are, so
// a renamed BGG user stays one person, and the name kept is the first one seen, the newest.
// A text cut to what one length byte can count.
inline std::string cut(const std::string& text) { return text.size() > kMaxHistoryText ? text.substr(0, kMaxHistoryText) : text; }

class HistoryBuilder {
 public:
  void clear();
  void setSelf(const std::string& username) { history_.self = cut(username); }
  void addPage(const PlaysPage& page);
  const PlayHistory& history() const { return history_; }
  // Hands the history over and starts again empty.
  PlayHistory take();

 private:
  PlayHistory history_;
  std::unordered_map<uint32_t, uint16_t> gameAt_;
  std::unordered_map<std::string, uint8_t> personAt_;
};

void packHistory(const PlayHistory& history, std::vector<uint8_t>& out);

// False, leaving `out` alone, unless the bytes are exactly a version 1 history with every date
// real and every place in range.
bool unpackHistory(const uint8_t* data, size_t size, PlayHistory& out);

// The years with plays, oldest first.
std::vector<int> historyYears(const PlayHistory& history);

// 0 for Monday up to 6 for Sunday, for a YYYYMMDD date.
int weekday(uint32_t date);

struct Bar {
  std::string label;
  uint32_t count = 0;
};

constexpr int kAllTime = 0;  // the year to pass for every play
constexpr size_t kTopGames = 10;
constexpr size_t kTopPeople = 6;
constexpr size_t kTimelineYears = 12;

struct Insights {
  int year = kAllTime;
  uint32_t plays = 0;
  uint32_t games = 0;     // different games played
  uint32_t newToMe = 0;   // games first ever played in the period
  uint32_t days = 0;      // different days with a play
  uint32_t players = 0;   // different people, you included
  uint32_t hIndex = 0;    // the most games each played at least that many times
  uint32_t owned = 0;     // owned games in the collection
  uint32_t ownedPlayed = 0;  // of those, played in the period
  // A year's 12 months, JAN to DEC; for all time, the last kTimelineYears years with plays.
  std::vector<Bar> timeline;
  std::vector<Bar> topGames;     // most played first, up to kTopGames
  std::vector<Bar> playedWith;   // most plays first, you left out, up to kTopPeople
  // Plays by how many people were in them: 1 to 5, then 6+, then NONE for plays with nobody
  // recorded, which is only there when there are some.
  std::vector<Bar> playerCounts;
  std::vector<Bar> weekdays;     // MON to SUN
};

// The figures for `year`, or kAllTime. `collection` gives the owned games.
Insights computeInsights(const PlayHistory& history, int year, const std::vector<Game>& collection);

}  // namespace pocketbgg
