// Four Queens: two players on one device, or on two devices nearby, each with six queens
// on a 5x5 board, racing to line up four. Tap a queen, then where it goes.
#include "fourqueens.h"

#include <Arduino.h>

#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "core/graphics.h"
#include "core/link/match.h"
#include "core/link/name.h"
#include "core/storage.h"
#include "core/text.h"
#include "fourqueens_icon.h"
#include "fourqueens_layout.h"
#include "fourqueens_link.h"
#include "fourqueens_rules.h"
#include "fourqueens_save.h"
#include "ui/link/link_screens.h"
#include "ui/ui.h"

namespace {

namespace fq = fourqueens;
using namespace fqlayout;

constexpr const char* TITLE = "FOUR QUEENS";
constexpr const char* GAME_FILE = "fourqueens";
constexpr const char* RECORD_FILE = "fourqueens-record";

// The ring left where the last move started.
constexpr int RING_RADIUS = 11;

// The menu's small board, and how to play's.
constexpr int MINI = 34;
constexpr int LESSON = 52;

// --- Drawing ---

void disc(uint8_t* frame, int cx, int cy, int radius, bool black) { drawRing(frame, cx, cy, radius, radius + 1, black); }

// A crown, `width` across, centred on (cx, cy): five corners of a zigzag over a band,
// narrower at the foot, with a ball on each of the three points. Filled by testing each
// pixel against the outline, which is cheap at this size.
void crown(uint8_t* frame, int cx, int cy, int width, bool black) {
  // The outline in hundredths of half the width, going round: the three points and the
  // two notches between them, then the foot.
  static constexpr int kOutline[][2] = {{-100, -40}, {-45, 5}, {0, -60}, {45, 5}, {100, -40}, {72, 55}, {-72, 55}};
  constexpr int kCorners = sizeof(kOutline) / sizeof(kOutline[0]);
  const int half = width / 2;
  int xs[kCorners];
  int ys[kCorners];
  for (int i = 0; i < kCorners; ++i) {
    xs[i] = cx + kOutline[i][0] * half / 100;
    ys[i] = cy + kOutline[i][1] * half / 100;
  }
  for (int y = cy - half; y <= cy + half; ++y) {
    for (int x = cx - half; x <= cx + half; ++x) {
      // Even-odd: a ray to the right crosses the outline an odd number of times inside.
      bool inside = false;
      for (int i = 0, j = kCorners - 1; i < kCorners; j = i++) {
        if ((ys[i] > y) != (ys[j] > y) && x < xs[j] + (xs[i] - xs[j]) * (y - ys[j]) / (ys[i] - ys[j])) inside = !inside;
      }
      if (inside) setPixel(frame, x, y, black);
    }
  }
  const int ball = width / 12 + 1;
  disc(frame, xs[0], ys[0], ball, black);
  disc(frame, xs[2], ys[2], ball, black);
  disc(frame, xs[4], ys[4], ball, black);
}

// A queen: a white one is outlined, a black one filled. Large enough ones wear a crown.
void queen(uint8_t* frame, int cx, int cy, int radius, uint8_t colour) {
  const bool black = colour == fq::kBlack;
  disc(frame, cx, cy, radius, true);
  if (!black) disc(frame, cx, cy, radius - (radius >= 20 ? 4 : 2), false);
  if (radius >= 20) crown(frame, cx, cy + radius / 12, radius * 5 / 4, !black);
}

// Corner brackets just inside a square, for the queen that last moved.
void brackets(uint8_t* frame, int left, int top, int size, int length, int weight) {
  const int near = 4;
  const int far = size - 4;
  fillRect(frame, left + near, top + near, length, weight, true);
  fillRect(frame, left + near, top + near, weight, length, true);
  fillRect(frame, left + far - length, top + near, length, weight, true);
  fillRect(frame, left + far - weight, top + near, weight, length, true);
  fillRect(frame, left + near, top + far - weight, length, weight, true);
  fillRect(frame, left + near, top + far - length, weight, length, true);
  fillRect(frame, left + far - length, top + far - weight, length, weight, true);
  fillRect(frame, left + far - weight, top + far - length, weight, length, true);
}

// A frame just inside a square: the queen in hand, or one of a winning four.
void squareFrame(uint8_t* frame, int left, int top, int size) {
  drawRectOutline(frame, left + 3, top + 3, size - 6, size - 6, ui::FRAME);
}

// A board of any size: hairline squares inside a frame, and the queens on them.
void boardAt(uint8_t* frame, int left, int top, int cell, int frameWeight, const uint8_t* cells) {
  const int side = cell * fq::kSize;
  drawRectOutline(frame, left - frameWeight, top - frameWeight, side + 2 * frameWeight, side + 2 * frameWeight, frameWeight);
  for (int i = 1; i < fq::kSize; ++i) {
    fillRect(frame, left + i * cell, top, ui::HAIRLINE, side, true);
    fillRect(frame, left, top + i * cell, side, ui::HAIRLINE, true);
  }
  const int radius = cell * 33 / 86;
  for (int square = 0; square < fq::kCells; ++square) {
    if (cells[square] == fq::kEmpty) continue;
    const int x = left + (square % fq::kSize) * cell + cell / 2;
    const int y = top + (square / fq::kSize) * cell + cell / 2;
    queen(frame, x, y, radius, cells[square]);
  }
}

const char* colourName(uint8_t colour) { return colour == fq::kWhite ? "WHITE" : "BLACK"; }

const char* const LESSON_TITLES[] = {"MOVING", "WINNING", "DRAWS"};
const char* const LESSONS[] = {
    "TAP ONE OF YOUR QUEENS, THEN WHERE IT GOES. IT SLIDES ANY DISTANCE ALONG A ROW, COLUMN OR DIAGONAL, BUT NEVER "
    "JUMPS OR TAKES.",
    "FOUR OF YOUR QUEENS SIDE BY SIDE IN A ROW, A COLUMN OR A DIAGONAL WINS AT ONCE.",
    "THE SAME POSITION A THIRD TIME, WITH THE SAME PLAYER TO MOVE, IS A DRAW.",
};
constexpr int LESSON_COUNT = sizeof(LESSONS) / sizeof(LESSONS[0]);

class FourQueens final : public Game, public linkplay::MatchHost {
 public:
  const char* name() const override { return TITLE; }
  const uint8_t* icon() const override { return fourqueensIcon::ICON; }

  // The menu every time, with a game in play offered as RESUME.
  void open() override {
    if (!loaded_) {
      fq::start(game_, fq::kWhite);
      loadGame();
      loadRecord();
      loaded_ = true;
    }
    screen_ = Screen::Menu;
    confirming_ = false;
    notice_ = nullptr;
    clearPick();
  }

  TapResult onTap(int x, int y) override {
    if (match_.ownsScreen()) return tapMatchScreen(x, y);
    if (match_.active() && ui::isOnBack(x, y)) {
      match_.leave();  // tells them, and onLinkEnded() goes back to the menu
      return TapResult::RedrawFull;
    }
    if (ui::isOnBack(x, y)) {
      if (screen_ == Screen::Menu) return TapResult::Leave;
      screen_ = Screen::Menu;
      confirming_ = false;
      clearPick();
      return TapResult::Redraw;
    }
    switch (screen_) {
      case Screen::Menu:
        return tapMenu(x, y);
      case Screen::HowTo:
        return tapHowTo(x, y);
      case Screen::Board:
        return tapBoard(x, y);
    }
    return TapResult::Nothing;
  }

  // How to play turns with the buttons too: Down forward and Up back, wrapping round.
  TapResult onUpPressed() override { return stepHowTo(-1); }
  TapResult onDownPressed() override { return stepHowTo(1); }

  bool update() override {
    if (match_.active()) return match_.update(millis());
    return false;
  }

  // Looking for a player, or a match going on.
  bool busy() const override { return match_.keepAwake(); }

  void draw(uint8_t* frame) override {
    if (match_.ownsScreen()) {
      linkui::draw(frame, match_, TITLE, matchHeadline());
      return;
    }
    switch (screen_) {
      case Screen::Menu:
        drawMenu(frame);
        break;
      case Screen::HowTo:
        drawHowTo(frame);
        break;
      case Screen::Board:
        drawBoard(frame);
        break;
    }
    // So the finished board is held on screen from when it was drawn.
    if (match_.active()) match_.notePainted(millis());
  }

  bool saveFailed() const override { return gameFailed_ || recordFailed_; }

  void retrySave() override {
    if (gameFailed_) persist();
    if (recordFailed_) saveRecord();
  }

  // --- linkplay::MatchHost ---

  // Both devices set up the board: there's nothing to deal, so the opening is the same
  // on both, and whoever moves first plays white (see nextColour()).
  void onMatchStart(bool goesFirst) override {
    mine_ = fq::nextColour(net_, mine_, goesFirst);
    fq::startNearby(net_);
    netRecorded_ = false;
    confirming_ = false;
    clearPick();
    screen_ = Screen::Board;
  }

  // Kept only if it's one legal move of theirs on our own game, which it's then added
  // to, so both devices keep the same list of moves.
  bool takeOpponentState() override {
    fq::LinkState incoming;
    if (!play_.takeOpponent(incoming)) return false;
    if (!fq::takeTheirMove(net_, incoming, fq::other(mine_))) {
      Serial.println("Four Queens: a move from the other device didn't check out, so it's ignored");
      return false;
    }
    // Their move may have changed what the queen in hand can do.
    clearPick();
    return true;
  }

  bool matchGameOver() const override { return fq::over(net_); }

  // Counted in the same record as games on one device, once.
  void onMatchEnded() override {
    if (!netRecorded_) {
      netRecorded_ = true;
      fq::addResult(record_, net_);
      saveRecord();
    }
    confirming_ = false;
    clearPick();
  }

  void onLinkEnded() override {
    screen_ = Screen::Menu;
    confirming_ = false;
    clearPick();
  }

 private:
  enum class Screen : uint8_t { Menu, HowTo, Board };

  // A game the players began and haven't finished. A fresh board before the first
  // move counts too, so SWAP's choice is kept.
  bool inProgress() const { return started_ && !fq::over(game_); }

  void clearPick() { picked_ = -1; }

  // The game on screen: the match's while there is one, or else the one on this device.
  const fq::Game& shown() const { return match_.active() ? net_ : game_; }

  const char* matchHeadline() const {
    switch (fq::outcome(net_)) {
      case fq::Outcome::Running:
        return TITLE;
      case fq::Outcome::WhiteWins:
        return mine_ == fq::kWhite ? "YOU WIN" : "THEY WIN";
      case fq::Outcome::BlackWins:
        return mine_ == fq::kBlack ? "YOU WIN" : "THEY WIN";
      default:
        return "A DRAW";
    }
  }

  // --- Taps ---

  TapResult tapMenu(int x, int y) {
    const MenuTap tap = menuTapAt(inProgress(), x, y);
    if (tap != MenuTap::Nothing && tap != MenuTap::Nearby) notice_ = nullptr;
    switch (tap) {
      case MenuTap::Nothing:
        return TapResult::Nothing;
      case MenuTap::Nearby:
        return startNearby();
      case MenuTap::Resume:
        screen_ = Screen::Board;
        return TapResult::RedrawFull;
      case MenuTap::Play:
      case MenuTap::NewGame:
        return beginGame();
      case MenuTap::HowTo:
        howToPage_ = 0;
        screen_ = Screen::HowTo;
        return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  // Your own game stays saved as it is, and is there again when the match ends.
  TapResult startNearby() {
    // A fresh game until the match begins, so the first game's colours come from the
    // coin toss rather than an old match's ending.
    fq::startNearby(net_);
    mine_ = fq::kWhite;
    if (!match_.enter(linkplay::GameId::FourQueens, linkplay::deviceName())) {
      notice_ = "THE RADIO WOULDN'T START. TRY AGAIN.";
      return TapResult::Redraw;
    }
    notice_ = nullptr;
    return TapResult::Redraw;
  }

  TapResult tapMatchScreen(int x, int y) {
    switch (linkui::tapAt(match_, x, y)) {
      case linkui::Tap::PlayAgain:
        match_.proposeRematch();
        return TapResult::Redraw;
      case linkui::Tap::Leave:
        match_.leave();
        return TapResult::RedrawFull;
      case linkui::Tap::Nothing:
        return TapResult::Nothing;
    }
    return TapResult::Nothing;
  }

  TapResult stepHowTo(int step) {
    if (screen_ != Screen::HowTo) return TapResult::Nothing;
    howToPage_ = (howToPage_ + step + LESSON_COUNT) % LESSON_COUNT;
    return TapResult::Redraw;
  }

  TapResult tapHowTo(int x, int y) {
    if (!isOnWidePill(x, y)) return TapResult::Nothing;
    if (howToPage_ + 1 < LESSON_COUNT) {
      ++howToPage_;
    } else {
      screen_ = Screen::Menu;
    }
    return TapResult::Redraw;
  }

  // Picking up and putting down a queen, the same on one device or two. True with
  // `move` filled in when the tap moves the queen in hand; `changed` says whether
  // anything else changed.
  bool tapSquare(const fq::Board& board, int square, fq::Move& move, bool& changed) {
    changed = false;
    if (picked_ >= 0 && fq::canReach(board, picked_, square)) {
      move = fq::Move{static_cast<uint8_t>(picked_), static_cast<uint8_t>(square)};
      return true;
    }
    if (board.cell[square] == board.turn) {
      // Tapping the queen in hand again puts it down.
      picked_ = square == picked_ ? -1 : square;
      changed = true;
    } else if (picked_ >= 0) {
      clearPick();
      changed = true;
    }
    return false;
  }

  // A match: no UNDO, LEAVE in place of NEW GAME, and a queen moves only on your turn,
  // once the link takes it.
  TapResult tapMatchBoard(int x, int y) {
    if (confirming_) {
      confirming_ = false;
      if (isOnRightPill(x, y)) {
        match_.leave();
        return TapResult::RedrawFull;
      }
      return TapResult::Redraw;
    }
    if (fq::over(net_)) {
      if (isOnLeftPill(x, y)) {
        match_.leave();
        return TapResult::RedrawFull;
      }
      if (isOnRightPill(x, y)) {
        match_.proposeRematch();
        return TapResult::Redraw;
      }
      return TapResult::Nothing;
    }
    if (isOnLeftPill(x, y)) return TapResult::Nothing;  // UNDO, dimmed
    if (isOnRightPill(x, y)) {
      // Leaving a game with moves in it asks first.
      if (net_.plies == 0) {
        match_.leave();
        return TapResult::RedrawFull;
      }
      clearPick();
      confirming_ = true;
      return TapResult::Redraw;
    }

    const int square = squareAt(x, y);
    if (square < 0 || !match_.yourTurn()) return TapResult::Nothing;
    fq::Board board;
    fq::replay(net_, board);
    if (board.turn != mine_) return TapResult::Nothing;
    fq::Move move{};
    bool changed = false;
    if (!tapSquare(board, square, move, changed)) return changed ? TapResult::Redraw : TapResult::Nothing;
    fq::Game after = net_;
    if (!fq::play(after, move) || !play_.play(fq::toLink(after))) return TapResult::Nothing;  // the link refused it
    net_ = after;
    clearPick();
    return fq::over(net_) ? TapResult::RedrawFull : TapResult::Redraw;
  }

  TapResult tapBoard(int x, int y) {
    if (match_.active()) return tapMatchBoard(x, y);
    if (confirming_) {
      // NEW GAME starts again. Anything else, KEEP PLAYING or not, goes back to the game:
      // a tap on the board is read as changing your mind, not as a move.
      confirming_ = false;
      if (isOnRightPill(x, y)) return beginGame();
      return TapResult::Redraw;
    }
    if (fq::over(game_)) {
      if (isOnLeftPill(x, y)) {
        screen_ = Screen::Menu;
        return TapResult::Redraw;
      }
      if (isOnRightPill(x, y)) return beginGame();
      return TapResult::Nothing;
    }

    if (isOnLeftPill(x, y)) {
      clearPick();
      if (game_.plies == 0) {
        // SWAP: the other colour starts. Only before the first move.
        fq::start(game_, fq::other(game_.first));
      } else {
        fq::undo(game_);
      }
      persist();
      return TapResult::Redraw;
    }
    if (isOnRightPill(x, y)) {
      if (game_.plies == 0) return TapResult::Nothing;  // nothing to clear, and dimmed
      clearPick();
      confirming_ = true;
      return TapResult::Redraw;
    }

    const int square = squareAt(x, y);
    if (square < 0) return TapResult::Nothing;
    fq::Board board;
    fq::replay(game_, board);
    fq::Move move{};
    bool changed = false;
    if (!tapSquare(board, square, move, changed)) return changed ? TapResult::Redraw : TapResult::Nothing;
    if (!fq::play(game_, move)) return TapResult::Nothing;
    clearPick();
    if (fq::over(game_)) {
      settle();
      persist();
      return TapResult::RedrawFull;
    }
    persist();
    return TapResult::Redraw;
  }

  // A new game, with whoever started the last one starting again: SWAP changes it.
  TapResult beginGame() {
    fq::start(game_, game_.first == fq::kBlack ? fq::kBlack : fq::kWhite);
    started_ = true;
    confirming_ = false;
    clearPick();
    screen_ = Screen::Board;
    persist();
    return TapResult::RedrawFull;
  }

  // The ending goes into the record the moment it's played, so leaving straight away
  // still counts it.
  void settle() {
    fq::addResult(record_, game_);
    saveRecord();
  }

  // --- Screens ---

  void drawMenu(uint8_t* frame) {
    ui::drawBand(frame, TITLE, nullptr, true);

    char record[64];
    if (record_.whiteWins + record_.blackWins + record_.draws == 0) {
      snprintf(record, sizeof(record), "NO GAMES PLAYED YET");
    } else {
      snprintf(record, sizeof(record), "WHITE %u   BLACK %u   DRAWN %u", record_.whiteWins, record_.blackWins,
               record_.draws);
    }
    constexpr int RECORD_HEIGHT = 30;
    ui::drawTextLeft(frame, Font::Size14, SIDE, ui::CONTENT_TOP, RECORD_HEIGHT, record);
    const int ruleTop = ui::CONTENT_TOP + RECORD_HEIGHT + 6;
    fillRect(frame, SIDE, ruleTop, BODY_WIDTH, ui::RULE, true);

    const char* rule = "SLIDE A QUEEN AS IN CHESS, WITH NO JUMPS AND NO TAKING. FOUR OF YOURS IN A LINE WINS.";
    const int ruleTextTop = ruleTop + ui::RULE + ui::GAP;
    const int ruleHeight = drawWrapped(frame, Font::Size14, SIDE, ruleTextTop, BODY_WIDTH, rule);

    const MenuRows rows = menuRows(inProgress());
    for (int i = 0; i < rows.count; ++i) {
      const int top = rows.topOf(i);
      if (i == 0) {
        // The likeliest tap is the loudest thing on the page.
        fillRect(frame, ui::MARGIN, top, SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT, true);
        ui::drawTextLeft(frame, Font::Size20, ui::MARGIN + 14, top, ui::ROW_HEIGHT, rows.labels[i], false);
      } else {
        ui::drawRow(frame, top, rows.labels[i], nullptr);
      }
    }
    constexpr int NOTICE = 26;
    const int noticeTop = rows.topOf(0) - ui::GAP - NOTICE;
    if (notice_ != nullptr) drawTextInBox(frame, Font::Size14, SIDE, noticeTop, BODY_WIDTH, NOTICE, notice_);
    if (!record_.hasLast) return;

    // The last game's final board, and how it ended.
    char caption[48];
    const int moves = record_.lastPlies;
    switch (record_.lastOutcome) {
      case fq::Outcome::WhiteWins:
        snprintf(caption, sizeof(caption), "LAST GAME: WHITE WON IN %d MOVES", moves);
        break;
      case fq::Outcome::BlackWins:
        snprintf(caption, sizeof(caption), "LAST GAME: BLACK WON IN %d MOVES", moves);
        break;
      default:
        snprintf(caption, sizeof(caption), "LAST GAME: A DRAW AFTER %d MOVES", moves);
        break;
    }
    constexpr int MINI_SIDE = MINI * fq::kSize;
    constexpr int CAPTION = 24;
    constexpr int BLOCK = MINI_SIDE + 2 * ui::RULE + ui::GAP + CAPTION;
    const int roomTop = ruleTextTop + ruleHeight;
    const int roomBottom = (notice_ != nullptr ? noticeTop : rows.topOf(0)) - ui::GAP;
    const int top = roomTop + (roomBottom - roomTop - BLOCK) / 2 + ui::RULE;
    boardAt(frame, (SCREEN_WIDTH - MINI_SIDE) / 2, top, MINI, ui::RULE, record_.lastCells);
    drawTextInBox(frame, Font::Size14, SIDE, top + MINI_SIDE + ui::RULE + ui::GAP, BODY_WIDTH, CAPTION, caption);
  }

  void drawHowTo(uint8_t* frame) {
    const int page = howToPage_;
    char progress[24];
    snprintf(progress, sizeof(progress), "%d OF %d", page + 1, LESSON_COUNT);
    ui::drawBand(frame, "HOW TO PLAY", progress, true, Font::Size20);

    constexpr int TITLE_HEIGHT = 46;
    drawTextInBox(frame, Font::Size30, SIDE, ui::CONTENT_TOP, BODY_WIDTH, TITLE_HEIGHT, LESSON_TITLES[page]);
    const int textTop = ui::CONTENT_TOP + TITLE_HEIGHT + ui::GAP;
    // The tallest lesson sets where the board goes, so it doesn't move between pages.
    int textHeight = 0;
    for (const char* lesson : LESSONS) {
      const int h = wrappedHeight(Font::Size20, BODY_WIDTH, lesson);
      if (h > textHeight) textHeight = h;
    }
    drawWrapped(frame, Font::Size20, SIDE, textTop, BODY_WIDTH, LESSONS[page], Align::Center);
    ui::drawPill(frame, SIDE, PILL_TOP, BODY_WIDTH, page + 1 < LESSON_COUNT ? "NEXT" : "GOT IT", true);

    constexpr int SIDE_PX = LESSON * fq::kSize;
    const int areaTop = textTop + textHeight + ui::GAP;
    const int areaBottom = PILL_TOP - ui::GAP;
    const int top = areaTop + (areaBottom - areaTop - SIDE_PX) / 2;
    const int left = (SCREEN_WIDTH - SIDE_PX) / 2;
    lessonBoard(frame, left, top, page);
  }

  // Each lesson's board, with the live board's marks: dots where a queen can go, and
  // frames on a winning four.
  void lessonBoard(uint8_t* frame, int left, int top, int page) {
    fq::Board board;
    std::memset(board.cell, fq::kEmpty, fq::kCells);
    board.turn = fq::kWhite;
    if (page == 0) {
      // A white queen with a black one in its way up, and a white one down-right.
      board.cell[12] = fq::kWhite;
      board.cell[2] = fq::kBlack;
      board.cell[18] = fq::kWhite;
      board.cell[10] = fq::kBlack;
    } else if (page == 1) {
      for (const int i : {4, 8, 12, 16}) board.cell[i] = fq::kWhite;
      for (const int i : {0, 6, 13, 21}) board.cell[i] = fq::kBlack;
    } else {
      fq::startBoard(board, fq::kWhite);
    }
    boardAt(frame, left, top, LESSON, ui::BOARD_FRAME, board.cell);
    if (page == 0) {
      squareFrame(frame, left + 2 * LESSON, top + 2 * LESSON, LESSON);
      uint8_t targets[fq::kMaxTargets];
      const int count = fq::slideTargets(board, 12, targets);
      for (int i = 0; i < count; ++i) {
        const int x = left + (targets[i] % fq::kSize) * LESSON + LESSON / 2;
        const int y = top + (targets[i] / fq::kSize) * LESSON + LESSON / 2;
        disc(frame, x, y, 6, true);
      }
    } else if (page == 1) {
      for (const int i : {4, 8, 12, 16}) {
        squareFrame(frame, left + (i % fq::kSize) * LESSON, top + (i / fq::kSize) * LESSON, LESSON);
      }
    }
  }

  void drawBoard(uint8_t* frame) {
    ui::drawBand(frame, TITLE, nullptr, true);

    fq::Board board;
    fq::Outcome result = fq::Outcome::Running;
    int seen = 1;
    const fq::Game& game = shown();
    fq::replay(game, board, &result, &seen);
    const bool over = result != fq::Outcome::Running;

    boardAt(frame, BOARD_LEFT, BOARD_TOP, CELL, ui::BOARD_FRAME, board.cell);

    if (over) {
      int line[fq::kLine] = {-1, -1, -1, -1};
      if (result == fq::Outcome::WhiteWins) fq::winningLine(board, fq::kWhite, line);
      if (result == fq::Outcome::BlackWins) fq::winningLine(board, fq::kBlack, line);
      for (const int square : line) {
        if (square >= 0) squareFrame(frame, squareLeft(square), squareTop(square), CELL);
      }
    } else if (picked_ >= 0) {
      // Only the queen in hand is marked, not where it can go: working that out is
      // the game. A tap on a square it can't reach lets go of it.
      squareFrame(frame, squareLeft(picked_), squareTop(picked_), CELL);
    } else {
      // The last move, for the player who was just handed the device: a ring where the
      // queen came from and brackets where it went.
      fq::Move last{};
      if (fq::lastMove(game, last)) {
        drawRing(frame, squareLeft(last.from) + CELL / 2, squareTop(last.from) + CELL / 2, RING_RADIUS, 2, true);
        brackets(frame, squareLeft(last.to), squareTop(last.to), CELL, 16, 3);
      }
    }

    drawStatus(frame, board, result);
    drawCaption(frame, game, result, seen);
    drawPills(frame, game, over);
  }

  // Outlined while the game runs. Solid at the end, a fill that comes once, with the
  // full refresh.
  void drawStatus(uint8_t* frame, const fq::Board& board, fq::Outcome result) {
    const bool over = result != fq::Outcome::Running;
    char text[32];
    const bool inMatch = match_.active();
    if (confirming_) {
      snprintf(text, sizeof(text), inMatch ? "LEAVE THIS GAME?" : "END THIS GAME?");
    } else if (inMatch && over) {
      snprintf(text, sizeof(text), "%s", matchHeadline());
    } else if (inMatch) {
      const bool yours = board.turn == mine_ && match_.yourTurn();
      snprintf(text, sizeof(text), yours ? "YOUR MOVE" : "THEIR MOVE");
    } else if (result == fq::Outcome::WhiteWins) {
      snprintf(text, sizeof(text), "WHITE WINS");
    } else if (result == fq::Outcome::BlackWins) {
      snprintf(text, sizeof(text), "BLACK WINS");
    } else if (over) {
      snprintf(text, sizeof(text), "A DRAW");
    } else {
      snprintf(text, sizeof(text), "%s TO MOVE", colourName(board.turn));
    }
    if (over) {
      fillRect(frame, SIDE, STATUS_TOP, BODY_WIDTH, STATUS_HEIGHT, true);
    } else {
      drawRectOutline(frame, SIDE, STATUS_TOP, BODY_WIDTH, STATUS_HEIGHT, ui::RULE);
    }
    drawTextInBox(frame, Font::Size30, SIDE, STATUS_TOP, BODY_WIDTH, STATUS_HEIGHT, text, !over);
  }

  void drawCaption(uint8_t* frame, const fq::Game& game, fq::Outcome result, int seen) {
    char text[64];
    switch (result) {
      case fq::Outcome::WhiteWins:
      case fq::Outcome::BlackWins:
        snprintf(text, sizeof(text), "FOUR IN A LINE AFTER %d MOVES", game.plies);
        break;
      case fq::Outcome::DrawRepeat:
        snprintf(text, sizeof(text), "SAME POSITION THREE TIMES");
        break;
      case fq::Outcome::DrawLimit:
        snprintf(text, sizeof(text), "%d MOVES WITHOUT A LINE", fq::kMaxPlies);
        break;
      case fq::Outcome::DrawStuck:
        snprintf(text, sizeof(text), "NO MOVE LEFT TO PLAY");
        break;
      case fq::Outcome::Running:
        if (seen >= 2) {
          snprintf(text, sizeof(text), "SEEN TWICE: ONCE MORE IS A DRAW");
        } else if (match_.active()) {
          snprintf(text, sizeof(text), "YOU PLAY %s. MOVE %d OF %d", colourName(mine_), game.plies + 1, fq::kMaxPlies);
        } else if (game.plies == 0) {
          snprintf(text, sizeof(text), "SWAP LETS %s START", colourName(fq::other(game.first)));
        } else {
          snprintf(text, sizeof(text), "MOVE %d OF %d", game.plies + 1, fq::kMaxPlies);
        }
        break;
    }
    // Never shortened: a step down a cut if it doesn't fit.
    const Font font = textWidth(Font::Size14, text) <= BODY_WIDTH ? Font::Size14 : Font::Size10;
    drawTextInBox(frame, font, SIDE, CAPTION_TOP, BODY_WIDTH, CAPTION_HEIGHT, text);
  }

  void drawPills(uint8_t* frame, const fq::Game& game, bool over) {
    if (match_.active()) {
      // No UNDO between two devices: a move has already gone to the other one.
      if (confirming_) {
        ui::drawPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "KEEP PLAYING", false);
        ui::drawPill(frame, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, "LEAVE", true);
      } else if (over) {
        ui::drawPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "DONE", false);
        ui::drawPill(frame, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, "PLAY AGAIN", true);
      } else {
        ui::drawDimmedPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "UNDO");
        ui::drawPill(frame, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, "LEAVE", true);
      }
      return;
    }
    if (confirming_) {
      ui::drawPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "KEEP PLAYING", false);
      ui::drawPill(frame, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, "NEW GAME", true);
    } else if (over) {
      ui::drawPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "DONE", false);
      ui::drawPill(frame, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, "PLAY AGAIN", true);
    } else if (game.plies == 0) {
      ui::drawPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "SWAP", false);
      ui::drawDimmedPill(frame, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, "NEW GAME");
    } else {
      ui::drawPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "UNDO", false);
      ui::drawPill(frame, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, "NEW GAME", true);
    }
  }

  // --- Saving ---

  // Only a game in progress has a save, so a finished one isn't offered to resume.
  void persist() {
    if (!storage::ready()) return;
    if (!inProgress()) {
      gameFailed_ = !storage::erase(GAME_FILE);
      return;
    }
    uint8_t data[fq::GAME_MAX_BYTES];
    const size_t size = fq::packGame(game_, data);
    gameFailed_ = !storage::save(GAME_FILE, fq::GAME_VERSION, data, size);
  }

  void loadGame() {
    if (!storage::ready()) return;
    uint8_t data[fq::GAME_MAX_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(GAME_FILE, version, data, sizeof(data), size)) return;
    if (!fq::unpackGame(version, data, size, game_)) {
      Serial.println("Four Queens: the saved game didn't check out, so it's set aside");
      return;
    }
    started_ = true;
  }

  void saveRecord() {
    if (!storage::ready()) return;
    uint8_t data[fq::RECORD_BYTES];
    fq::packRecord(record_, data);
    recordFailed_ = !storage::save(RECORD_FILE, fq::RECORD_VERSION, data, sizeof(data));
  }

  void loadRecord() {
    if (!storage::ready()) return;
    uint8_t data[fq::RECORD_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(RECORD_FILE, version, data, sizeof(data), size)) return;
    if (!fq::unpackRecord(version, data, size, record_)) {
      Serial.println("Four Queens: the record didn't check out, so it starts again");
    }
  }

  fq::Game game_{};
  Screen screen_ = Screen::Menu;
  bool loaded_ = false;
  bool started_ = false;  // game_ is a game the players began, not the empty default
  bool confirming_ = false;
  int howToPage_ = 0;
  fq::Record record_;
  bool gameFailed_ = false;
  bool recordFailed_ = false;

  // The queen in hand, or -1.
  int picked_ = -1;
  // THE RADIO WOULDN'T START, on the menu until the next tap there.
  const char* notice_ = nullptr;

  // Nearby: the game both devices play, kept as its moves on each, and the colour this
  // one plays. A match isn't saved; your own game above stays as it was.
  fq::Game net_{};
  uint8_t mine_ = fq::kWhite;
  bool netRecorded_ = false;
  linkplay::Play<fq::LinkState> play_;
  linkplay::Match match_{play_, *this};
};

FourQueens instance;

}  // namespace

Game& fourQueensGame() { return instance; }
