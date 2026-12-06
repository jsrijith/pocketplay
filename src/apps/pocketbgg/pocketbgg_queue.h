#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "pocketbgg_logplay.h"
#include "pocketbgg_regulars.h"

// The plays waiting to upload, as the PLAYS WAITING list shows and changes them: a line for each,
// the people to offer when one is edited, and replacing or removing one. No screen, card or
// network, so it's tested off the device.
namespace pocketbgg {

// "3 DEC 2026  -  Alex*, Sam, Me": the date, then who played as they were typed, a * for each
// who won.
std::string playSummary(const PlayLog& play);

// Someone the LOG PLAY screen offers, ticked or not.
struct EditCandidate {
  std::string name;
  std::string username;  // their BGG account, or empty
  bool playing = false;
  bool won = false;
};

// For editing a waiting play: the regulars, as a new play offers them, then anyone in the play who
// isn't one, with the play's players ticked and its winners marked. A player is a regular with
// the same BGG username, or with no username, the same name ignoring case; they keep the name and
// username the play was logged with, so editing changes nothing that isn't touched.
std::vector<EditCandidate> editCandidates(const std::vector<Regular>& regulars, const PlayLog& play);

// Puts `play` in place of the one at `index`. False, changing nothing, if there's no play there
// or `play` isn't validPlay().
bool replaceQueued(std::vector<PlayLog>& queue, size_t index, const PlayLog& play);

// Takes out the play at `index`. False, changing nothing, if there's none.
bool removeQueued(std::vector<PlayLog>& queue, size_t index);

}  // namespace pocketbgg
