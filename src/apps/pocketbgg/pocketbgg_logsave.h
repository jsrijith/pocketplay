#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "pocketbgg_logplay.h"

// What logging plays keeps on the card: the plays waiting to go to BGG, and the login. No screen
// or card here, so it's tested off the device. Packed field by field, numbers low byte first.
//
// The queue, pocketbgg-queue, version 1:
//   1 byte   version
//   1 byte   how many plays, up to kMaxQueued
//   then each play, oldest first:
//     4 gameId, 2 year, 1 month, 1 day, 1 how many players,
//     then each player: 1 flags (bit 0 won), then name and username, each as 1 length byte
//     and its bytes
//
// The login, pocketbgg-session, version 1:
//   1 byte   version
//   2 bytes  length
//   then the Cookie header value, each byte XORed with the chip's MAC address in turn
//
// The XOR only keeps the login from being read as text off a card in a PC, as saved Wi-Fi
// passwords are. It isn't encryption: the MAC isn't secret, and this chip can't keep a key
// without eFuses, which PocketPlay never writes.
namespace pocketbgg {

constexpr const char* kQueueSave = "pocketbgg-queue";
constexpr const char* kSessionSave = "pocketbgg-session";
constexpr uint8_t kQueueVersion = 1;
constexpr uint8_t kSessionVersion = 1;
constexpr size_t kMaxQueued = 50;
constexpr size_t kScrambleKeyBytes = 6;

// False, leaving `out` alone, if any play isn't validPlay() or there are more than kMaxQueued.
bool packQueue(const std::vector<PlayLog>& queue, std::vector<uint8_t>& out);

// False, leaving `out` alone, unless the bytes are exactly a version 1 queue of valid plays,
// with nothing left over.
bool unpackQueue(const uint8_t* data, size_t size, std::vector<PlayLog>& out);

// False, leaving `out` alone, if the cookie isn't one sessionCookie() could have made.
bool packSession(const std::string& cookie, const uint8_t key[kScrambleKeyBytes], std::vector<uint8_t>& out);

// False, leaving `cookie` alone, unless the bytes unscramble with this key to such a cookie: a
// card moved to another Sticky, or bytes changed on the card, give false and a new login.
bool unpackSession(const uint8_t* data, size_t size, const uint8_t key[kScrambleKeyBytes], std::string& cookie);

// The BGG username a session cookie belongs to, from bggusername=. Compared with the config's
// username, it tells whether the login is for another account.
bool sessionUsername(const std::string& cookie, std::string& username);

}  // namespace pocketbgg
