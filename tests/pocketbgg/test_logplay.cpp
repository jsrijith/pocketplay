// Logging a play: the login and play bodies, BGG's answer, and the cookies kept from a login,
// with no network. Cookie values and names here are made up, shaped like BGG's answers.
#include <cstdio>
#include <cstring>
#include <string>

#include "pocketbgg_logplay.h"

using namespace pocketbgg;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

PlayLog twoPlayers() {
  PlayLog play;
  play.gameId = 526;
  play.year = 2026;
  play.month = 12;
  play.day = 3;
  play.players = {{"Alex", "", false}, {"Sam", "samgeek", true}};
  return play;
}

void testDates() {
  check(validDate(2026, 12, 3), "an ordinary date");
  check(validDate(2028, 2, 29), "29 February in a leap year");
  check(!validDate(2027, 2, 29), "29 February in another year");
  check(validDate(2000, 2, 29), "2000 was a leap year");
  check(!validDate(2026, 4, 31), "31 April");
  check(!validDate(2026, 13, 1) && !validDate(2026, 0, 1) && !validDate(2026, 1, 0), "a month or day out of range");
  check(!validDate(1999, 12, 31) && !validDate(2100, 1, 1), "years outside 2000-2099");
}

bool stepsTo(int y, int m, int d, int days, int wy, int wm, int wd) {
  addDays(y, m, d, days);
  return y == wy && m == wm && d == wd;
}

void testAddDays() {
  check(stepsTo(2026, 12, 3, 1, 2026, 12, 4) && stepsTo(2026, 12, 3, -1, 2026, 12, 2), "a day on and back");
  check(stepsTo(2026, 12, 31, 1, 2027, 1, 1) && stepsTo(2027, 1, 1, -1, 2026, 12, 31), "across a year");
  check(stepsTo(2026, 4, 30, 1, 2026, 5, 1) && stepsTo(2026, 5, 1, -1, 2026, 4, 30), "across a short month");
  check(stepsTo(2028, 2, 28, 1, 2028, 2, 29) && stepsTo(2028, 3, 1, -1, 2028, 2, 29), "a leap day");
  check(stepsTo(2027, 2, 28, 1, 2027, 3, 1) && stepsTo(2027, 3, 1, -1, 2027, 2, 28), "no leap day in 2027");
  check(stepsTo(2026, 12, 3, 0, 2026, 12, 3), "no days");
  check(stepsTo(2026, 12, 3, -365, 2025, 12, 3) && stepsTo(2026, 1, 1, 365, 2027, 1, 1), "a year of days");
  check(stepsTo(2000, 1, 2, -5, 2000, 1, 1) && stepsTo(2099, 12, 30, 5, 2099, 12, 31), "stops at the edges");
  check(stepsTo(2026, 2, 30, 1, 2026, 2, 30), "an invalid date is left alone");
  check(dateNumber(2026, 12, 3) == 20261203 && dateNumber(2026, 12, 3) < dateNumber(2027, 1, 1), "date numbers compare");
}

void testValidPlay() {
  check(validPlay(twoPlayers()), "two players, one a BGG user");

  PlayLog p = twoPlayers();
  p.gameId = 0;
  check(!validPlay(p), "no game");
  p = twoPlayers();
  p.day = 32;
  check(!validPlay(p), "a bad date");
  p = twoPlayers();
  p.players.clear();
  check(!validPlay(p), "no players");
  p = twoPlayers();
  p.players.resize(kMaxPlayers + 1, {"X", "", false});
  check(!validPlay(p), "too many players");
  p = twoPlayers();
  p.players.resize(kMaxPlayers, {"X", "", false});
  check(validPlay(p), "the most players");
  p = twoPlayers();
  p.players[0].name = "";
  check(!validPlay(p), "a player with no name");
  p = twoPlayers();
  p.players[0].name = std::string(kMaxPlayerName, 'a');
  check(validPlay(p), "the longest name");
  p.players[0].name += 'a';
  check(!validPlay(p), "a name too long");
  p = twoPlayers();
  p.players[0].name = "Al\nex";
  check(!validPlay(p), "a control byte in a name");
  p = twoPlayers();
  p.players[1].username = "sam\x01";
  check(!validPlay(p), "a control byte in a username");
  p = twoPlayers();
  for (auto& player : p.players) player.win = false;
  check(validPlay(p), "no winner: a co-op game the players lost");
  for (auto& player : p.players) player.win = true;
  check(validPlay(p), "everyone won");
}

void testJson() {
  check(jsonEscape("plain") == "plain", "plain text is unchanged");
  check(jsonEscape("a\"b\\c") == "a\\\"b\\\\c", "quotes and backslashes are escaped");
  check(jsonEscape(std::string("a\nb\tc\x01", 6)) == "a\\u000ab\\u0009c\\u0001", "control bytes become \\u00XX");
  check(loginBody("alice", "p\"w\\d") == "{\"credentials\":{\"username\":\"alice\",\"password\":\"p\\\"w\\\\d\"}}",
        "the login body escapes the password");

  const std::string body = playBody(twoPlayers());
  check(body ==
            "{\"ajax\":1,\"action\":\"save\",\"objecttype\":\"thing\",\"objectid\":\"526\","
            "\"playdate\":\"2026-12-03\",\"date\":\"2026-12-03T05:00:00.000Z\",\"quantity\":\"1\",\"length\":\"\","
            "\"location\":\"\",\"comments\":\"\",\"incomplete\":false,\"nowinstats\":false,\"players\":["
            "{\"name\":\"Alex\",\"username\":\"\",\"win\":false,\"score\":\"\",\"color\":\"\",\"position\":\"\",\"new\":false},"
            "{\"name\":\"Sam\",\"username\":\"samgeek\",\"win\":true,\"score\":\"\",\"color\":\"\",\"position\":\"\",\"new\":false}]}",
        "the play body, field for field");

  PlayLog quoted = twoPlayers();
  quoted.players[0].name = "Al \"The Ace\"";
  check(playBody(quoted).find("\"name\":\"Al \\\"The Ace\\\"\"") != std::string::npos, "a quote in a name is escaped");

  PlayLog bad = twoPlayers();
  bad.gameId = 0;
  check(playBody(bad).empty(), "an invalid play has no body");
}

bool answer(const char* text, uint32_t& id) { return parsePlayAnswer(text, strlen(text), id); }

void testAnswer() {
  uint32_t id = 0;
  check(answer("{\"playid\":\"121667824\",\"numplays\":61,\"html\":\"Plays: <a href=\\\"\\/plays\\/thing\\/526\\\">61<\\/a>\"}", id) &&
            id == 121667824,
        "BGG's answer, as it came on 2026-12-03");
  check(answer("{\"numplays\":3, \"playid\" : 42}", id) && id == 42, "a number, with spaces, not first");
  id = 7;
  check(!answer("{\"error\":\"You must login to save plays\"}", id) && id == 7, "an error leaves the id alone");
  check(!answer("", id), "an empty answer");
  check(!answer("<html>Login</html>", id), "a web page");
  check(!answer("{\"playid\":\"\"}", id), "an empty id");
  check(!answer("{\"playid\":0}", id), "id 0");
  check(!answer("{\"playid\":\"12x\"}", id), "a quoted id with junk");
  check(!answer("{\"playid\":99999999999}", id), "an id too big");
  check(!parsePlayAnswer(nullptr, 0, id), "no answer at all");
}

// A login answer's Set-Cookie lines, as download hands them over, in BGG's order.
const char* kLogin =
    "bggusername=alice; expires=Sat, 02 Jan 2027 04:27:41 GMT; Max-Age=2592000; path=/; secure; HttpOnly; SameSite=Lax\n"
    "bggpassword=f00dcafe1234; expires=Sat, 02 Jan 2027 04:27:41 GMT; Max-Age=2592000; path=/; secure; HttpOnly; SameSite=Lax\n"
    "bggusername=deleted; expires=Thu, 01 Jan 1970 00:00:01 GMT; Max-Age=0; path=/; domain=.boardgamegeek.com\n"
    "bggpassword=deleted; expires=Thu, 01 Jan 1970 00:00:01 GMT; Max-Age=0; path=/; domain=.boardgamegeek.com\n"
    "SessionID=abc123; expires=Thu, 03 Dec 2026 05:27:41 GMT; Max-Age=3600; path=/; secure; HttpOnly; SameSite=Lax\n";

void testCookies() {
  std::string cookie;
  check(sessionCookie(kLogin, cookie) && cookie == "bggusername=alice; bggpassword=f00dcafe1234",
        "the two 30-day cookies, and not the deleting copies after them");

  const char* deletesFirst =
      "bggpassword=deleted; Max-Age=0\n"
      "bggusername=deleted; max-age=0\n"
      "bggusername=alice; Max-Age=2592000\n"
      "bggpassword=secret9; Max-Age=2592000";
  check(sessionCookie(deletesFirst, cookie) && cookie == "bggusername=alice; bggpassword=secret9",
        "deleting copies first, no newline at the end, max-age in lower case");

  cookie = "kept";
  check(!sessionCookie("SessionID=abc; Max-Age=3600\n", cookie) && cookie == "kept", "a failed login keeps the old cookie");
  check(!sessionCookie("bggusername=alice; Max-Age=2592000\n", cookie), "only one of the two");
  check(!sessionCookie("", cookie), "no cookies at all");
  check(!sessionCookie(nullptr, cookie), "no buffer");
  check(!sessionCookie("bggusername=alice\nbggpassword=a b\n", cookie), "a space in a value");
  check(!sessionCookie("bggusername=alice\nbggpassword=a\rb\n", cookie), "a carriage return in a value");
  check(!sessionCookie("bggusername=alice\nbggpassword=\n", cookie), "an empty value");
  check(!sessionCookie("bggusername=alice\nbggpassword=x; Max-Age=-1\n", cookie), "a negative Max-Age deletes");
  check(sessionCookie("bggusername=alice\nbggpassword=x; Path=/\n", cookie) && cookie == "bggusername=alice; bggpassword=x",
        "cookies with no Max-Age last the session, and are kept");

  std::string longValue(kMaxSessionCookie, 'a');
  const std::string tooLong = "bggusername=alice\nbggpassword=" + longValue + "\n";
  check(!sessionCookie(tooLong.c_str(), cookie), "a cookie too long to save");
}

}  // namespace

int main() {
  testDates();
  testAddDays();
  testValidPlay();
  testJson();
  testAnswer();
  testCookies();
  if (failures) {
    std::printf("pocketbgg logplay: %d failed\n", failures);
    return 1;
  }
  std::printf("pocketbgg logplay: all passed\n");
  return 0;
}
