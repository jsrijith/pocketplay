#include "pocketbgg_logsave.h"

#include <cstring>

namespace pocketbgg {

namespace {

constexpr const char* kUserPrefix = "bggusername=";
constexpr const char* kPasswordPart = "; bggpassword=";

void put16(std::vector<uint8_t>& out, uint32_t value) {
  out.push_back(static_cast<uint8_t>(value));
  out.push_back(static_cast<uint8_t>(value >> 8));
}

void put32(std::vector<uint8_t>& out, uint32_t value) {
  put16(out, value);
  put16(out, value >> 16);
}

void putText(std::vector<uint8_t>& out, const std::string& text) {
  out.push_back(static_cast<uint8_t>(text.size()));
  out.insert(out.end(), text.begin(), text.end());
}

// Reads forward through the bytes, and fails once anything would go past the end.
struct Reader {
  const uint8_t* at;
  const uint8_t* end;

  bool has(size_t bytes) const { return static_cast<size_t>(end - at) >= bytes; }
  bool byte(uint8_t& value) {
    if (!has(1)) return false;
    value = *at++;
    return true;
  }
  bool u16(uint32_t& value) {
    if (!has(2)) return false;
    value = static_cast<uint32_t>(at[0]) | static_cast<uint32_t>(at[1]) << 8;
    at += 2;
    return true;
  }
  bool u32(uint32_t& value) {
    uint32_t low = 0;
    uint32_t high = 0;
    if (!u16(low) || !u16(high)) return false;
    value = low | high << 16;
    return true;
  }
  bool text(std::string& value) {
    uint8_t length = 0;
    if (!byte(length) || !has(length)) return false;
    value.assign(reinterpret_cast<const char*>(at), length);
    at += length;
    return true;
  }
};

bool safeCookieValue(const std::string& value) {
  if (value.empty()) return false;
  for (char c : value) {
    if (c <= 0x20 || c > 0x7E || c == ';' || c == ',' || c == '"' || c == '\\') return false;
  }
  return true;
}

// "bggusername=U; bggpassword=P", as sessionCookie() makes it, split into U and P.
bool splitSession(const std::string& cookie, std::string& username, std::string& password) {
  if (cookie.size() > kMaxSessionCookie || cookie.compare(0, strlen(kUserPrefix), kUserPrefix) != 0) return false;
  const size_t part = cookie.find(kPasswordPart);
  if (part == std::string::npos) return false;
  username = cookie.substr(strlen(kUserPrefix), part - strlen(kUserPrefix));
  password = cookie.substr(part + strlen(kPasswordPart));
  return safeCookieValue(username) && safeCookieValue(password);
}

}  // namespace

bool packQueue(const std::vector<PlayLog>& queue, std::vector<uint8_t>& out) {
  if (queue.size() > kMaxQueued) return false;
  for (const PlayLog& play : queue) {
    if (!validPlay(play)) return false;
  }

  std::vector<uint8_t> bytes;
  bytes.push_back(kQueueVersion);
  bytes.push_back(static_cast<uint8_t>(queue.size()));
  for (const PlayLog& play : queue) {
    put32(bytes, play.gameId);
    put16(bytes, static_cast<uint32_t>(play.year));
    bytes.push_back(static_cast<uint8_t>(play.month));
    bytes.push_back(static_cast<uint8_t>(play.day));
    bytes.push_back(static_cast<uint8_t>(play.players.size()));
    for (const LoggedPlayer& player : play.players) {
      bytes.push_back(player.win ? 1 : 0);
      putText(bytes, player.name);
      putText(bytes, player.username);
    }
  }
  out.swap(bytes);
  return true;
}

bool unpackQueue(const uint8_t* data, size_t size, std::vector<PlayLog>& out) {
  if (data == nullptr) return false;
  Reader in{data, data + size};
  uint8_t version = 0;
  uint8_t count = 0;
  if (!in.byte(version) || version != kQueueVersion || !in.byte(count) || count > kMaxQueued) return false;

  std::vector<PlayLog> queue(count);
  for (PlayLog& play : queue) {
    uint32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    uint8_t players = 0;
    if (!in.u32(play.gameId) || !in.u16(year) || !in.byte(month) || !in.byte(day) || !in.byte(players)) return false;
    if (players > kMaxPlayers) return false;
    play.year = static_cast<int>(year);
    play.month = month;
    play.day = day;
    play.players.resize(players);
    for (LoggedPlayer& player : play.players) {
      uint8_t flags = 0;
      if (!in.byte(flags) || flags > 1 || !in.text(player.name) || !in.text(player.username)) return false;
      player.win = flags == 1;
    }
    if (!validPlay(play)) return false;
  }
  if (in.at != in.end) return false;
  out.swap(queue);
  return true;
}

bool packSession(const std::string& cookie, const uint8_t key[kScrambleKeyBytes], std::vector<uint8_t>& out) {
  std::string username;
  std::string password;
  if (!splitSession(cookie, username, password)) return false;

  std::vector<uint8_t> bytes;
  bytes.push_back(kSessionVersion);
  put16(bytes, static_cast<uint32_t>(cookie.size()));
  for (size_t i = 0; i < cookie.size(); ++i) {
    bytes.push_back(static_cast<uint8_t>(cookie[i]) ^ key[i % kScrambleKeyBytes]);
  }
  out.swap(bytes);
  return true;
}

bool unpackSession(const uint8_t* data, size_t size, const uint8_t key[kScrambleKeyBytes], std::string& cookie) {
  if (data == nullptr) return false;
  Reader in{data, data + size};
  uint8_t version = 0;
  uint32_t length = 0;
  if (!in.byte(version) || version != kSessionVersion || !in.u16(length) || length > kMaxSessionCookie) return false;
  if (static_cast<size_t>(in.end - in.at) != length) return false;

  std::string text(length, '\0');
  for (size_t i = 0; i < length; ++i) {
    text[i] = static_cast<char>(in.at[i] ^ key[i % kScrambleKeyBytes]);
  }
  std::string username;
  std::string password;
  if (!splitSession(text, username, password)) return false;
  cookie.swap(text);
  return true;
}

bool sessionUsername(const std::string& cookie, std::string& username) {
  std::string user;
  std::string password;
  if (!splitSession(cookie, user, password)) return false;
  username = user;
  return true;
}

}  // namespace pocketbgg
