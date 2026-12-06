#include "pocketbgg_queue.h"

#include <strings.h>

#include <cstdio>

namespace pocketbgg {

namespace {

bool samePerson(const std::string& nameA, const std::string& userA, const std::string& nameB, const std::string& userB) {
  if (!userA.empty() || !userB.empty()) return strcasecmp(userA.c_str(), userB.c_str()) == 0;
  return strcasecmp(nameA.c_str(), nameB.c_str()) == 0;
}

}  // namespace

std::string playSummary(const PlayLog& play) {
  static const char* const MONTHS[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  char date[24];
  std::snprintf(date, sizeof(date), "%d %s %d", play.day, MONTHS[(play.month + 11) % 12], play.year);
  std::string out = date;
  for (size_t i = 0; i < play.players.size(); i++) {
    out += i == 0 ? "  -  " : ", ";
    out += play.players[i].name;
    if (play.players[i].win) out += '*';
  }
  return out;
}

std::vector<EditCandidate> editCandidates(const std::vector<Regular>& regulars, const PlayLog& play) {
  std::vector<EditCandidate> out;
  std::vector<bool> placed(play.players.size(), false);
  for (const Regular& r : regulars) {
    EditCandidate c{r.name, r.username, false, false};
    for (size_t i = 0; i < play.players.size(); i++) {
      const LoggedPlayer& p = play.players[i];
      if (placed[i] || !samePerson(r.name, r.username, p.name, p.username)) continue;
      c = EditCandidate{p.name, p.username, true, p.win};
      placed[i] = true;
      break;
    }
    out.push_back(c);
  }
  for (size_t i = 0; i < play.players.size(); i++) {
    if (!placed[i]) out.push_back(EditCandidate{play.players[i].name, play.players[i].username, true, play.players[i].win});
  }
  return out;
}

bool replaceQueued(std::vector<PlayLog>& queue, size_t index, const PlayLog& play) {
  if (index >= queue.size() || !validPlay(play)) return false;
  queue[index] = play;
  return true;
}

bool removeQueued(std::vector<PlayLog>& queue, size_t index) {
  if (index >= queue.size()) return false;
  queue.erase(queue.begin() + static_cast<std::ptrdiff_t>(index));
  return true;
}

}  // namespace pocketbgg
