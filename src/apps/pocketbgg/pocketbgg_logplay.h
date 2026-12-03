#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Logging a play to BGG: the bodies sent to its website and the answers read back. BGG's XML API
// can't write, so this uses the requests the website itself makes: a login, which sets two
// cookies that last 30 days, then one request per play carrying them. No screen, card or network
// here, so it can be tested off the device.
namespace pocketbgg {

constexpr const char* kLoginUrl = "https://boardgamegeek.com/login/api/v1";
constexpr const char* kPlayUrl = "https://boardgamegeek.com/geekplay.php";
constexpr const char* kJsonType = "application/json";

constexpr size_t kMaxPlayers = 12;
constexpr size_t kMaxPlayerName = 32;
constexpr size_t kMaxPassword = 128;
// Room for both cookies and their separator: BGG's values are far shorter.
constexpr size_t kMaxSessionCookie = 512;

struct LoggedPlayer {
  std::string name;
  std::string username;  // the player's BGG account, or empty
  bool win = false;
};

struct PlayLog {
  uint32_t gameId = 0;
  int year = 0;
  int month = 0;
  int day = 0;
  std::vector<LoggedPlayer> players;
};

// A real calendar date from 2000 to 2099, leap years included.
bool validDate(int year, int month, int day);

// The date `days` days on (or back, if negative) from a valid date, one day at a time. A step
// that would leave 2000-2099 stops at the edge instead.
void addDays(int& year, int& month, int& day, int days);

// A valid date as YYYYMMDD, which compares in date order.
uint32_t dateNumber(int year, int month, int day);

// A game, a valid date, 1 to kMaxPlayers players, each with a name of printable ASCII up to
// kMaxPlayerName, and a username, if any, of the same.
bool validPlay(const PlayLog& play);

// text as a JSON string's inside: " and \ escaped, and control bytes as \u00XX.
std::string jsonEscape(const std::string& text);

// {"credentials":{"username":...,"password":...}}
std::string loginBody(const std::string& username, const std::string& password);

// The play as the website sends it, or empty if !validPlay(play).
std::string playBody(const PlayLog& play);

// The new play's id from BGG's answer, {"playid":"123",...}. False for anything else,
// including a 200 that doesn't say a play was saved.
bool parsePlayAnswer(const char* body, size_t size, uint32_t& playId);

// From a login answer's Set-Cookie values, one per line as download returns them, the Cookie
// header that keeps the login: "bggusername=...; bggpassword=...". The copies BGG sends with
// Max-Age=0 delete old cookies and are skipped. False unless both are there, with values that
// can't break a header.
bool sessionCookie(const char* setCookies, std::string& cookie);

}  // namespace pocketbgg
