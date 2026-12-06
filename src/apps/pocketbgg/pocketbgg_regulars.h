#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "pocketbgg_plays.h"

// The people who play most often, counted from the plays a sync reads anyway, so LOG PLAY can
// offer them as buttons instead of typing. No screen, card or network, so it's tested off the
// device.
//
// Saved as pocketbgg-regulars, version 1, numbers low byte first:
//   1 byte   version
//   1 byte   how many, up to kMaxRegulars
//   then each, most plays first: 4 plays, then name and username, each as 1 length byte and
//   its bytes
namespace pocketbgg {

constexpr const char* kRegularsSave = "pocketbgg-regulars";
constexpr uint8_t kRegularsVersion = 1;
constexpr size_t kMaxRegulars = 12;

struct Regular {
  std::string name;
  std::string username;  // their BGG account, or empty
  uint32_t plays = 0;
};

// Everyone seen so far. One person is one key: their BGG username if they have one, so a
// renamed player stays one person, and otherwise their name, ignoring case.
using PlayerCounts = std::map<std::string, Regular>;

// That key: "u:" and the username, or "n:" and the name, in lower case.
std::string playerKey(const std::string& name, const std::string& username);

// Counts each player on the page once per play. Pages come newest first, so the name kept is
// the first one seen, the latest. A name that's empty, or too long to log (kMaxPlayerName), is
// skipped.
void addPlayers(const PlaysPage& page, PlayerCounts& counts);

// Up to `limit` regulars, most plays first, then by name.
std::vector<Regular> topRegulars(const PlayerCounts& counts, size_t limit = kMaxRegulars);

// False, leaving `out` alone, if there are more than kMaxRegulars or a name or username can't
// be logged as it is.
bool packRegulars(const std::vector<Regular>& regulars, std::vector<uint8_t>& out);

// False, leaving `out` alone, unless the bytes are exactly a version 1 list of such regulars.
bool unpackRegulars(const uint8_t* data, size_t size, std::vector<Regular>& out);

}  // namespace pocketbgg
