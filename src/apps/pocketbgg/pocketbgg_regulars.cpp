#include "pocketbgg_regulars.h"

#include <algorithm>
#include <cctype>

#include "pocketbgg_logplay.h"

namespace pocketbgg {

namespace {

std::string lower(const std::string& text) {
  std::string out = text;
  for (char& c : out) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  return out;
}

// What LOG PLAY could send: a name of printable ASCII up to kMaxPlayerName, and a username, if
// any, the same.
bool loggable(const std::string& name, const std::string& username) {
  PlayLog play;
  play.gameId = 1;
  play.year = 2026;
  play.month = 1;
  play.day = 1;
  play.players.push_back({name, username, false});
  return validPlay(play);
}

}  // namespace

std::string playerKey(const std::string& name, const std::string& username) {
  return username.empty() ? "n:" + lower(name) : "u:" + lower(username);
}

void addPlayers(const PlaysPage& page, PlayerCounts& counts) {
  for (const PlaysPage::Player& player : page.players) {
    if (!loggable(player.name, player.username)) continue;
    const std::string key = playerKey(player.name, player.username);
    auto found = counts.find(key);
    if (found == counts.end()) {
      counts.emplace(key, Regular{player.name, player.username, 1});
    } else if (found->second.plays < UINT32_MAX) {
      found->second.plays++;
    }
  }
}

std::vector<Regular> topRegulars(const PlayerCounts& counts, size_t limit) {
  std::vector<Regular> all;
  all.reserve(counts.size());
  for (const auto& entry : counts) all.push_back(entry.second);
  std::sort(all.begin(), all.end(), [](const Regular& a, const Regular& b) {
    if (a.plays != b.plays) return a.plays > b.plays;
    const std::string la = lower(a.name);
    const std::string lb = lower(b.name);
    if (la != lb) return la < lb;
    return a.username < b.username;
  });
  if (all.size() > limit) all.resize(limit);
  return all;
}

bool packRegulars(const std::vector<Regular>& regulars, std::vector<uint8_t>& out) {
  if (regulars.size() > kMaxRegulars) return false;
  for (const Regular& r : regulars) {
    if (!loggable(r.name, r.username)) return false;
  }
  std::vector<uint8_t> bytes;
  bytes.push_back(kRegularsVersion);
  bytes.push_back(static_cast<uint8_t>(regulars.size()));
  for (const Regular& r : regulars) {
    for (int shift = 0; shift < 32; shift += 8) bytes.push_back(static_cast<uint8_t>(r.plays >> shift));
    bytes.push_back(static_cast<uint8_t>(r.name.size()));
    bytes.insert(bytes.end(), r.name.begin(), r.name.end());
    bytes.push_back(static_cast<uint8_t>(r.username.size()));
    bytes.insert(bytes.end(), r.username.begin(), r.username.end());
  }
  out.swap(bytes);
  return true;
}

bool unpackRegulars(const uint8_t* data, size_t size, std::vector<Regular>& out) {
  if (data == nullptr || size < 2 || data[0] != kRegularsVersion || data[1] > kMaxRegulars) return false;
  size_t at = 2;
  const auto text = [&](std::string& value) {
    if (at >= size || data[at] > size - at - 1) return false;
    const size_t length = data[at++];
    value.assign(reinterpret_cast<const char*>(data + at), length);
    at += length;
    return true;
  };
  std::vector<Regular> regulars(data[1]);
  for (Regular& r : regulars) {
    if (size - at < 4) return false;
    r.plays = static_cast<uint32_t>(data[at]) | static_cast<uint32_t>(data[at + 1]) << 8 |
              static_cast<uint32_t>(data[at + 2]) << 16 | static_cast<uint32_t>(data[at + 3]) << 24;
    at += 4;
    if (!text(r.name) || !text(r.username) || !loggable(r.name, r.username)) return false;
  }
  if (at != size) return false;
  out.swap(regulars);
  return true;
}

}  // namespace pocketbgg
