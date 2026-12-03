// The players read from plays pages, counted into the regulars LOG PLAY offers, and saved. The
// pages here are made up, shaped like BGG's answers, with made-up names.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "pocketbgg_logplay.h"
#include "pocketbgg_regulars.h"

using namespace pocketbgg;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

std::string player(const char* username, const char* name, int win) {
  return std::string("<player username=\"") + username + "\" userid=\"0\" name=\"" + name +
         "\" startposition=\"\" color=\"\" score=\"\" new=\"0\" rating=\"0\" win=\"" + std::to_string(win) + "\" />\n";
}

std::string play(int id, const char* date, int game, const std::string& players) {
  return "<play id=\"" + std::to_string(id) + "\" date=\"" + date +
         "\" quantity=\"1\" length=\"0\" incomplete=\"0\" nowinstats=\"0\" location=\"\">\n"
         "<item name=\"G\" objecttype=\"thing\" objectid=\"" +
         std::to_string(game) + "\"><subtypes><subtype value=\"boardgame\" /></subtypes></item>\n" +
         (players.empty() ? "" : "<players>\n" + players + "</players>\n") + "</play>\n";
}

std::string page(const std::string& plays) {
  return "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<plays username=\"me\" userid=\"1\" total=\"40\" page=\"1\" "
         "termsofuse=\"t\">\n" +
         plays + "</plays>\n";
}

PlaysPage parsed(const std::string& xml) {
  PlaysPage out;
  check(parsePlaysPage(xml.data(), xml.size(), out) == PlaysResult::Ok, "a made-up page parses");
  return out;
}

void testParse() {
  const PlaysPage p = parsed(page(play(3, "2026-11-20", 10, player("megeek", "Me", 1) + player("", "Alex", 0)) +
                                  play(2, "2026-11-19", 11, "") +
                                  play(1, "2026-11-18", 12, player("", "Jos&#233; &amp; Co", 0))));
  check(p.plays.size() == 3, "players don't change the plays read");
  check(p.players.size() == 3, "three players, from two of the plays");
  check(p.players.size() == 3 && p.players[0].name == "Me" && p.players[0].username == "megeek", "a BGG user");
  check(p.players.size() == 3 && p.players[1].name == "Alex" && p.players[1].username.empty(), "a guest");
  check(p.players.size() == 3 && p.players[2].name == "Jose & Co", "entities decoded and an accent made ASCII");

  std::ifstream file("sample_plays.xml", std::ios::binary);
  std::stringstream text;
  text << file.rdbuf();
  const std::string real = text.str();
  PlaysPage sample;
  check(parsePlaysPage(real.data(), real.size(), sample) == PlaysResult::Ok && sample.players.empty(),
        "the real sample, its players removed, has none");
}

void testCounts() {
  PlayerCounts counts;
  // Newest page first: Sam was renamed from Samuel, but is one BGG account.
  addPlayers(parsed(page(play(5, "2026-11-20", 1, player("samgeek", "Sam", 1) + player("", "alex", 0)) +
                         play(4, "2026-11-19", 1, player("SAMGEEK", "Sam", 0) + player("", "Alex", 1)))),
             counts);
  addPlayers(parsed(page(play(3, "2026-10-01", 2, player("samgeek", "Samuel", 0) + player("", "ALEX", 0) + player("", "Kim", 1)) +
                         play(2, "2026-09-01", 2, player("", "", 0) + player("", "Kim", 1)) +
                         play(1, "2026-08-01", 3,
                              player("", "A name far too long to log on PocketPlay", 0) + player("", "Bo", 1)))),
             counts);

  const std::vector<Regular> top = topRegulars(counts);
  check(top.size() == 4, "Sam, Alex, Kim and Bo: an empty name and a name too long are skipped");
  check(top.size() == 4 && top[1].name == "Sam" && top[1].username == "samgeek" && top[1].plays == 3,
        "one BGG account under two names, in any case, is one person, with the latest name");
  check(top.size() == 4 && top[0].name == "alex" && top[0].plays == 3, "guests match ignoring case, first name seen kept");
  check(top.size() == 4 && top[2].name == "Kim" && top[2].plays == 2, "then Kim");
  check(top.size() == 4 && top[3].name == "Bo" && top[3].plays == 1, "then Bo");
  check(top.size() == 4 && top[0].name == "alex" && top[1].name == "Sam", "a tie goes by name, ignoring case");

  const std::vector<Regular> two = topRegulars(counts, 2);
  check(two.size() == 2 && two[0].name == "alex" && two[1].name == "Sam", "a limit keeps the most frequent");
  check(topRegulars(PlayerCounts{}).empty(), "no plays, no regulars");

  PlayerCounts many;
  PlaysPage crowd;
  for (int i = 0; i < 20; ++i) crowd.players.push_back({"P" + std::to_string(i), ""});
  addPlayers(crowd, many);
  check(topRegulars(many).size() == kMaxRegulars, "at most kMaxRegulars");
}

void testSave() {
  const std::vector<Regular> regulars = {{"Sam", "samgeek", 300}, {"Alex", "", 77}, {"K", "", 1}};
  std::vector<uint8_t> bytes;
  check(packRegulars(regulars, bytes) && bytes[0] == kRegularsVersion && bytes[1] == 3, "three regulars pack");
  std::vector<Regular> back;
  check(unpackRegulars(bytes.data(), bytes.size(), back) && back.size() == 3 && back[0].name == "Sam" &&
            back[0].username == "samgeek" && back[0].plays == 300 && back[1].name == "Alex" && back[1].username.empty() &&
            back[2].plays == 1,
        "and come back");

  const std::vector<Regular> kept = back;
  for (size_t size = 0; size < bytes.size(); ++size) {
    if (unpackRegulars(bytes.data(), size, back)) check(false, "a list cut short unpacks");
  }
  for (size_t i = 0; i < bytes.size(); ++i) {
    for (int bit = 0; bit < 8; ++bit) {
      std::vector<uint8_t> changed = bytes;
      changed[i] ^= static_cast<uint8_t>(1 << bit);
      std::vector<Regular> out;
      if (unpackRegulars(changed.data(), changed.size(), out)) {
        for (const Regular& r : out) {
          if (r.name.empty() || r.name.size() > kMaxPlayerName) check(false, "a changed byte gives a name that can't be logged");
        }
      }
    }
  }
  check(back.size() == kept.size() && back[0].name == kept[0].name, "failed unpacks leave out alone");

  std::vector<uint8_t> longer = bytes;
  longer.push_back(0);
  check(!unpackRegulars(longer.data(), longer.size(), back), "a byte left over");
  check(!unpackRegulars(nullptr, 0, back), "no data");

  std::vector<uint8_t> untouched = {5};
  check(!packRegulars(std::vector<Regular>(kMaxRegulars + 1, {"A", "", 1}), untouched) && untouched.size() == 1, "too many");
  check(!packRegulars({{"", "", 1}}, untouched), "an empty name");
  check(!packRegulars({{"Tab\there", "", 1}}, untouched), "a control byte");
  std::vector<uint8_t> empty;
  check(packRegulars({}, empty) && unpackRegulars(empty.data(), empty.size(), back) && back.empty(), "none at all");
}

}  // namespace

int main() {
  testParse();
  testCounts();
  testSave();
  if (failures) {
    std::printf("pocketbgg regulars: %d failed\n", failures);
    return 1;
  }
  std::printf("pocketbgg regulars: all passed\n");
  return 0;
}
