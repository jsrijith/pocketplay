// What logging plays saves: the queue of plays waiting for BGG, and the scrambled login.
// Names, cookies and keys here are made up.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "pocketbgg_logsave.h"

using namespace pocketbgg;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

const uint8_t kKey[kScrambleKeyBytes] = {0x24, 0x6F, 0x28, 0xA1, 0xB2, 0xC3};
const uint8_t kOtherKey[kScrambleKeyBytes] = {0x24, 0x6F, 0x28, 0xA1, 0xB2, 0xC4};
const std::string kCookie = "bggusername=alice; bggpassword=f00dcafe1234";

PlayLog play(uint32_t game, int day, std::vector<LoggedPlayer> players) {
  PlayLog p;
  p.gameId = game;
  p.year = 2026;
  p.month = 12;
  p.day = day;
  p.players = std::move(players);
  return p;
}

bool samePlay(const PlayLog& a, const PlayLog& b) {
  if (a.gameId != b.gameId || a.year != b.year || a.month != b.month || a.day != b.day || a.players.size() != b.players.size()) {
    return false;
  }
  for (size_t i = 0; i < a.players.size(); ++i) {
    if (a.players[i].name != b.players[i].name || a.players[i].username != b.players[i].username ||
        a.players[i].win != b.players[i].win) {
      return false;
    }
  }
  return true;
}

std::vector<PlayLog> sampleQueue() {
  return {play(526, 3, {{"Alex", "", false}, {"Sam", "samgeek", true}}),
          play(4294967295u, 31, {{"Solo", "", true}}),
          play(63706, 1, {{"A", "", true}, {"B", "", true}, {"C", "", false}})};
}

void testQueue() {
  std::vector<uint8_t> bytes;
  const std::vector<PlayLog> queue = sampleQueue();
  check(packQueue(queue, bytes), "three plays pack");
  check(bytes.size() > 2 && bytes[0] == kQueueVersion && bytes[1] == 3, "version and count come first");

  std::vector<PlayLog> back;
  check(unpackQueue(bytes.data(), bytes.size(), back) && back.size() == 3, "and unpack");
  bool same = back.size() == queue.size();
  for (size_t i = 0; same && i < queue.size(); ++i) same = samePlay(queue[i], back[i]);
  check(same, "every field comes back, the largest game id and a two-winner play included");

  std::vector<uint8_t> empty;
  check(packQueue({}, empty) && empty.size() == 2, "an empty queue is two bytes");
  check(unpackQueue(empty.data(), empty.size(), back) && back.empty(), "and unpacks empty");

  std::vector<PlayLog> full(kMaxQueued, play(1, 1, {{std::string(kMaxPlayerName, 'n'), std::string(kMaxPlayerName, 'u'), true}}));
  full[0].players.resize(kMaxPlayers, {std::string(kMaxPlayerName, 'n'), std::string(kMaxPlayerName, 'u'), false});
  std::vector<uint8_t> fullBytes;
  check(packQueue(full, fullBytes) && unpackQueue(fullBytes.data(), fullBytes.size(), back) && back.size() == kMaxQueued,
        "the largest queue, longest names included");
  std::printf("  the largest queue is %zu bytes\n", fullBytes.size());

  full.push_back(full[1]);
  std::vector<uint8_t> kept = {9};
  check(!packQueue(full, kept) && kept.size() == 1 && kept[0] == 9, "one play too many is refused, leaving out alone");
  std::vector<PlayLog> invalid = {play(0, 1, {{"A", "", true}})};
  check(!packQueue(invalid, kept), "an invalid play is refused");
}

void testQueueDamage() {
  std::vector<uint8_t> bytes;
  packQueue(sampleQueue(), bytes);
  std::vector<PlayLog> back = sampleQueue();
  back.pop_back();

  // Every cut short, and every single byte changed, must either fail or still give valid plays.
  for (size_t size = 0; size < bytes.size(); ++size) {
    std::vector<PlayLog> out = back;
    if (unpackQueue(bytes.data(), size, out)) {
      check(false, "a queue cut short unpacks");
      break;
    }
    if (out.size() != 2) {
      check(false, "a failed unpack changed out");
      break;
    }
  }
  for (size_t i = 0; i < bytes.size(); ++i) {
    for (int bit = 0; bit < 8; ++bit) {
      std::vector<uint8_t> changed = bytes;
      changed[i] ^= static_cast<uint8_t>(1 << bit);
      std::vector<PlayLog> out;
      if (unpackQueue(changed.data(), changed.size(), out)) {
        for (const PlayLog& p : out) {
          if (!validPlay(p)) check(false, "a changed byte gives an invalid play");
        }
      }
    }
  }

  std::vector<uint8_t> longer = bytes;
  longer.push_back(0);
  check(!unpackQueue(longer.data(), longer.size(), back), "a byte left over");
  std::vector<uint8_t> version = bytes;
  version[0] = 2;
  check(!unpackQueue(version.data(), version.size(), back), "an unknown version");
  const uint8_t tooMany[] = {kQueueVersion, kMaxQueued + 1};
  check(!unpackQueue(tooMany, sizeof(tooMany), back), "a count past kMaxQueued");
  check(!unpackQueue(nullptr, 0, back), "no data");

  // A player's flags other than 0 or 1.
  std::vector<uint8_t> flags;
  packQueue({play(5, 1, {{"A", "", false}})}, flags);
  flags[11] = 2;  // 2 header + 4 id + 2 year + 1 month + 1 day + 1 players = 11
  check(!unpackQueue(flags.data(), flags.size(), back), "unknown player flags");
  // A date that isn't real.
  std::vector<uint8_t> date;
  packQueue({play(5, 1, {{"A", "", false}})}, date);
  date[9] = 31;
  date[8] = 2;  // 31 February
  check(!unpackQueue(date.data(), date.size(), back), "31 February");
}

void testSession() {
  std::vector<uint8_t> bytes;
  check(packSession(kCookie, kKey, bytes), "a session packs");
  check(bytes.size() == 3 + kCookie.size() && bytes[0] == kSessionVersion, "version, length and the bytes");
  const std::string stored(bytes.begin() + 3, bytes.end());
  check(stored.find("alice") == std::string::npos && stored.find("bggpassword") == std::string::npos &&
            stored.find("f00dcafe") == std::string::npos,
        "nothing readable on the card");

  std::string cookie;
  check(unpackSession(bytes.data(), bytes.size(), kKey, cookie) && cookie == kCookie, "it comes back with the same key");
  cookie = "kept";
  check(!unpackSession(bytes.data(), bytes.size(), kOtherKey, cookie) && cookie == "kept",
        "another Sticky's key gives no login, and leaves cookie alone");

  std::vector<uint8_t> shorter(bytes.begin(), bytes.end() - 1);
  check(!unpackSession(shorter.data(), shorter.size(), kKey, cookie), "cut short");
  std::vector<uint8_t> longer = bytes;
  longer.push_back(0);
  check(!unpackSession(longer.data(), longer.size(), kKey, cookie), "a byte left over");
  std::vector<uint8_t> version = bytes;
  version[0] = 9;
  check(!unpackSession(version.data(), version.size(), kKey, cookie), "an unknown version");
  std::vector<uint8_t> changed = bytes;
  changed[3 + 11] ^= 0x01;  // '=' after bggusername
  check(!unpackSession(changed.data(), changed.size(), kKey, cookie), "a changed byte");
  check(!unpackSession(nullptr, 0, kKey, cookie), "no data");

  std::vector<uint8_t> kept = {7};
  check(!packSession("", kKey, kept) && kept.size() == 1, "an empty cookie isn't saved");
  check(!packSession("SessionID=abc", kKey, kept), "a cookie that isn't a login");
  check(!packSession("bggusername=alice; bggpassword=", kKey, kept), "an empty password cookie");
  check(!packSession("bggusername=al ice; bggpassword=x", kKey, kept), "a space in a value");
  check(!packSession("bggusername=alice; bggpassword=" + std::string(kMaxSessionCookie, 'x'), kKey, kept), "too long");
}

void testUsername() {
  std::string user;
  check(sessionUsername(kCookie, user) && user == "alice", "the username");
  user = "kept";
  check(!sessionUsername("SessionID=abc", user) && user == "kept", "not a login cookie");
}

}  // namespace

int main() {
  testQueue();
  testQueueDamage();
  testSession();
  testUsername();
  if (failures) {
    std::printf("pocketbgg logsave: %d failed\n", failures);
    return 1;
  }
  std::printf("pocketbgg logsave: all passed\n");
  return 0;
}
