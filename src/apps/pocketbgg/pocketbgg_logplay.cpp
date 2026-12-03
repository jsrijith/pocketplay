#include "pocketbgg_logplay.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace pocketbgg {

namespace {

int daysIn(int year, int month) {
  static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  return kDays[month - 1] + (month == 2 && leap ? 1 : 0);
}

bool printable(const std::string& text, size_t maxBytes) {
  if (text.size() > maxBytes) return false;
  for (char c : text) {
    if (c < 0x20 || c > 0x7E) return false;
  }
  return true;
}

bool lowerEquals(const std::string& a, const char* b) {
  if (a.size() != strlen(b)) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (tolower(static_cast<unsigned char>(a[i])) != b[i]) return false;
  }
  return true;
}

std::string trim(const std::string& text) {
  size_t from = 0;
  size_t to = text.size();
  while (from < to && (text[from] == ' ' || text[from] == '\t')) ++from;
  while (to > from && (text[to - 1] == ' ' || text[to - 1] == '\t')) --to;
  return text.substr(from, to - from);
}

// A cookie value that can go back in a header as it is: visible ASCII with no separators.
bool safeCookieValue(const std::string& value) {
  if (value.empty()) return false;
  for (char c : value) {
    if (c <= 0x20 || c > 0x7E || c == ';' || c == ',' || c == '"' || c == '\\') return false;
  }
  return true;
}

// One Set-Cookie value's name and value. False if it has no name=value, or Max-Age deletes it.
bool readSetCookie(const std::string& line, std::string& name, std::string& value) {
  const size_t firstSemi = line.find(';');
  const std::string pair = line.substr(0, firstSemi);
  const size_t equals = pair.find('=');
  if (equals == std::string::npos) return false;
  name = trim(pair.substr(0, equals));
  value = trim(pair.substr(equals + 1));

  size_t at = firstSemi;
  while (at != std::string::npos) {
    const size_t next = line.find(';', at + 1);
    const std::string attribute = trim(line.substr(at + 1, next == std::string::npos ? std::string::npos : next - at - 1));
    const size_t attrEquals = attribute.find('=');
    if (attrEquals != std::string::npos && lowerEquals(trim(attribute.substr(0, attrEquals)), "max-age")) {
      const std::string age = trim(attribute.substr(attrEquals + 1));
      if (age.empty() || age[0] == '-' || age == "0") return false;
    }
    at = next;
  }
  return true;
}

}  // namespace

bool validDate(int year, int month, int day) {
  if (year < 2000 || year > 2099 || month < 1 || month > 12 || day < 1) return false;
  return day <= daysIn(year, month);
}

void addDays(int& year, int& month, int& day, int days) {
  if (!validDate(year, month, day)) return;
  for (; days > 0; --days) {
    if (year == 2099 && month == 12 && day == 31) return;
    if (++day > daysIn(year, month)) {
      day = 1;
      if (++month > 12) {
        month = 1;
        ++year;
      }
    }
  }
  for (; days < 0; ++days) {
    if (year == 2000 && month == 1 && day == 1) return;
    if (--day < 1) {
      if (--month < 1) {
        month = 12;
        --year;
      }
      day = daysIn(year, month);
    }
  }
}

uint32_t dateNumber(int year, int month, int day) {
  return static_cast<uint32_t>(year) * 10000 + static_cast<uint32_t>(month) * 100 + static_cast<uint32_t>(day);
}

bool validPlay(const PlayLog& play) {
  if (play.gameId == 0 || !validDate(play.year, play.month, play.day)) return false;
  if (play.players.empty() || play.players.size() > kMaxPlayers) return false;
  for (const LoggedPlayer& player : play.players) {
    if (player.name.empty() || !printable(player.name, kMaxPlayerName)) return false;
    if (!printable(player.username, kMaxPlayerName)) return false;
  }
  return true;
}

std::string jsonEscape(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (unsigned char c : text) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += static_cast<char>(c);
    } else if (c < 0x20) {
      char escaped[8];
      snprintf(escaped, sizeof(escaped), "\\u%04x", c);
      out += escaped;
    } else {
      out += static_cast<char>(c);
    }
  }
  return out;
}

std::string loginBody(const std::string& username, const std::string& password) {
  return "{\"credentials\":{\"username\":\"" + jsonEscape(username) + "\",\"password\":\"" + jsonEscape(password) + "\"}}";
}

std::string playBody(const PlayLog& play) {
  if (!validPlay(play)) return {};

  char date[16];
  snprintf(date, sizeof(date), "%04d-%02d-%02d", play.year, play.month, play.day);

  // The fields and their types are the ones a test from the PC saved on 2026-12-03, which
  // BGG showed with every player and the winner ticked.
  std::string body = "{\"ajax\":1,\"action\":\"save\",\"objecttype\":\"thing\",\"objectid\":\"";
  body += std::to_string(play.gameId);
  body += "\",\"playdate\":\"";
  body += date;
  body += "\",\"date\":\"";
  body += date;
  body += "T05:00:00.000Z\",\"quantity\":\"1\",\"length\":\"\",\"location\":\"\",\"comments\":\"\","
          "\"incomplete\":false,\"nowinstats\":false,\"players\":[";
  for (size_t i = 0; i < play.players.size(); ++i) {
    const LoggedPlayer& player = play.players[i];
    if (i > 0) body += ',';
    body += "{\"name\":\"" + jsonEscape(player.name) + "\",\"username\":\"" + jsonEscape(player.username) + "\",\"win\":";
    body += player.win ? "true" : "false";
    body += ",\"score\":\"\",\"color\":\"\",\"position\":\"\",\"new\":false}";
  }
  body += "]}";
  return body;
}

bool parsePlayAnswer(const char* body, size_t size, uint32_t& playId) {
  if (body == nullptr) return false;
  const std::string text(body, size);
  const size_t key = text.find("\"playid\"");
  if (key == std::string::npos) return false;
  size_t at = key + 8;
  while (at < text.size() && (text[at] == ' ' || text[at] == '\t')) ++at;
  if (at >= text.size() || text[at] != ':') return false;
  ++at;
  while (at < text.size() && (text[at] == ' ' || text[at] == '\t')) ++at;
  const bool quoted = at < text.size() && text[at] == '"';
  if (quoted) ++at;

  uint64_t id = 0;
  size_t digits = 0;
  while (at < text.size() && isdigit(static_cast<unsigned char>(text[at]))) {
    id = id * 10 + static_cast<uint64_t>(text[at] - '0');
    if (id > UINT32_MAX) return false;
    ++at;
    ++digits;
  }
  if (digits == 0 || id == 0) return false;
  if (quoted && (at >= text.size() || text[at] != '"')) return false;
  playId = static_cast<uint32_t>(id);
  return true;
}

bool sessionCookie(const char* setCookies, std::string& cookie) {
  if (setCookies == nullptr) return false;
  std::string username;
  std::string password;
  const char* line = setCookies;
  while (*line != '\0') {
    const char* end = strchr(line, '\n');
    const std::string text = end == nullptr ? std::string(line) : std::string(line, end);
    std::string name;
    std::string value;
    if (readSetCookie(text, name, value) && safeCookieValue(value)) {
      if (name == "bggusername") username = value;
      if (name == "bggpassword") password = value;
    }
    if (end == nullptr) break;
    line = end + 1;
  }
  if (username.empty() || password.empty()) return false;
  const std::string result = "bggusername=" + username + "; bggpassword=" + password;
  if (result.size() > kMaxSessionCookie) return false;
  cookie = result;
  return true;
}

}  // namespace pocketbgg
