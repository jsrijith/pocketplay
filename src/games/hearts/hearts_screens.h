#pragma once

#include <cstdint>

#include "core/text.h"
#include "hearts_rules.h"
#include "hearts_save.h"
#include "hearts_table.h"

// Hearts' screens, in landscape, 800 x 480, on core/ and ui/. The table is
// CrossPlay's: the seats down the left in play order, the trick where each
// player sits, and your hand along the foot.
namespace heartsui {

// The row under the table: the status on the left and its note on the right.
// tests/hearts/ measures every line the table can say against this.
constexpr Font STATUS_FONT = Font::Size20;
constexpr Font NOTE_FONT = Font::Size10;
constexpr int STATUS_GAP = 16;
constexpr int STATUS_ROW_WIDTH = 800 - 2 * 16;

// One seat, as the rail and the score show it.
struct SeatView {
  const char* name = "";
  char initial = '?';
  int total = 0;  // the running score before this hand
  int taken = 0;  // points taken this hand, the trick being read included
  bool isTurn = false;
};

// --- The table ---

struct BoardModel {
  const hearts::Game* game = nullptr;
  SeatView seats[hearts::kSeats];
  // Which cards of your hand the rules would take now. A card they'd refuse is
  // drawn grey.
  bool legal[hearts::kHandSize] = {};
  const bool* picked = nullptr;  // the cards picked to pass
  bool canPass = false;
  const char* status = "";
  const char* note = "";
};

enum class BoardHit : uint8_t { Nothing, HandCard, Pass };

struct BoardTap {
  BoardHit hit = BoardHit::Nothing;
  int index = 0;  // which card of your hand
};

// Where everything on the table is. layoutBoard() works it out from the model,
// and drawBoard() and boardTapAt() both read it, so a tap lands on what was drawn.
struct Layout {
  int handCount = 0;
  int handLeft[hearts::kHandSize] = {};
  int handVisible[hearts::kHandSize] = {};  // how much of each card's width shows
  int step = 0;
  bool fanned = false;
  // During the pass, the three picked cards shown big on the table, and which
  // card of the hand each one is (-1 for an empty place).
  int trayLeft[hearts::kPassCount] = {};
  int trayFrom[hearts::kPassCount] = {};
  int trayTop = 0;
};

void layoutBoard(const BoardModel& model, Layout& layout);
void drawBoard(uint8_t* frame, const BoardModel& model, const Layout& layout);
BoardTap boardTapAt(const BoardModel& model, const Layout& layout, int x, int y);

// --- The menu ---

struct MenuModel {
  bool hasSave = false;
  int savedHand = 0;         // counted from 1
  bool savedHandDone = false;  // the saved hand has been scored: it opens on the score
  bool confirmingNew = false;  // NEW GAME was tapped once and asks before discarding
  hearts::Record record;
  // The scores beside the record: the game in play's, or else the last finished
  // game's, or none.
  bool hasTotals = false;
  bool totalsLive = false;
  int totals[hearts::kSeats] = {};
};

enum class MenuTap : uint8_t { Nothing, Play, NewGame, Opponents, Rules };

void drawMenu(uint8_t* frame, const MenuModel& model);
MenuTap menuTapAt(const MenuModel& model, int x, int y);

// --- Between hands ---

struct ScoreModel {
  const hearts::Game* game = nullptr;
  SeatView seats[hearts::kSeats];
  bool gameOver = false;
};

void drawScore(uint8_t* frame, const ScoreModel& model);
// True for NEXT HAND, or PLAY AGAIN once the game is over.
bool scoreTapAt(int x, int y);

// --- How to play ---

int howToPages();
void drawHowTo(uint8_t* frame, int page);
// True for NEXT, or GOT IT on the last page.
bool howToTapAt(int x, int y);

}  // namespace heartsui
