// Dots and Boxes, ported from davozola's CrossPlay fork (BoxesActivity.cpp), against
// the computer at three levels, a second player on the same screen, or a second
// Sticky nearby.
#include "dotsandboxes.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/link/match.h"
#include "core/link/name.h"
#include "core/storage.h"
#include "core/text.h"
#include "dotsandboxes_flow.h"
#include "dotsandboxes_icon.h"
#include "dotsandboxes_layout.h"
#include "dotsandboxes_link.h"
#include "dotsandboxes_save.h"
#include "ui/link/link_screens.h"
#include "ui/ui.h"

namespace {

namespace bx = boxes;
namespace lay = boxes::layout;

constexpr const char* TITLE = "DOTS AND BOXES";
constexpr const char* GAME_FILE = "dotsandboxes";
constexpr const char* RECORD_FILE = "dotsandboxes-record";

// Long enough to see the line the computer drew before it draws another, as the
// source waits.
constexpr unsigned long BEAT_MS = 500;

// The computer's three levels, then two players on one screen.
constexpr const char* OPPONENTS[bx::kOpponents] = {"EASY", "MEDIUM", "HARD", "TWO PLAYERS"};
constexpr const char* BOARDS[bx::kBoardChoices] = {"4 BY 4", "5 BY 5", "6 BY 6", "3 BY 3"};
constexpr const char* FIRST_SOLO[bx::kFirstChoices] = {"YOU", "COMPUTER"};
constexpr const char* FIRST_TWO[bx::kFirstChoices] = {"PLAYER 1", "PLAYER 2"};
constexpr const char* CHOICE_NAMES[lay::kChoices] = {"OPPONENT", "BOARD", "FIRST LINE"};
constexpr const char* RULE =
    "TAKE TURNS DRAWING ONE LINE BETWEEN TWO DOTS. DRAW THE FOURTH SIDE OF A SQUARE AND IT'S YOURS, AND YOU GO "
    "AGAIN. MOST SQUARES WINS.";

enum class Screen : uint8_t { Menu, Board };

// One dot in four, the only grey there is.
void lightGrey(uint8_t* frame, int left, int top, int width, int height) {
  for (int y = top; y < top + height; y++) {
    for (int x = left; x < left + width; x++) {
      if (x % 2 == 0 && y % 2 == 0) setPixel(frame, x, y, true);
    }
  }
}

void disc(uint8_t* frame, int cx, int cy, int radius) { drawRing(frame, cx, cy, radius, radius + 1, true); }

// A side's mark: player 1's squares are solid, player 2's grey in an outline, as the
// source fills them.
void mark(uint8_t* frame, int left, int top, int size, uint8_t player) {
  if (player == bx::kYou) {
    fillRect(frame, left, top, size, size, true);
  } else {
    lightGrey(frame, left, top, size, size);
    drawRectOutline(frame, left, top, size, size, ui::HAIRLINE);
  }
}

// The status's cut: Size20, as other boards' capsules have it, stepping down to fit,
// never shortened.
Font fitting(const char* text, int width) {
  if (textWidth(Font::Size20, text) <= width) return Font::Size20;
  return Font::Size14;
}

class DotsAndBoxes final : public Game, public linkplay::MatchHost {
 public:
  const char* name() const override { return "DOTS AND BOXES"; }
  const uint8_t* icon() const override { return dotsandboxesIcon::ICON; }

  void open() override {
    if (!loaded_) {
      loadRecord();
      loadGame();
      rng_.state = esp_random() | 1u;
      loaded_ = true;
    }
    screen_ = Screen::Menu;
    notice_ = nullptr;
  }

  TapResult onTap(int x, int y) override {
    if (link_.ownsScreen()) return tapMatchScreen(x, y);
    if (link_.active() && ui::isOnBack(x, y)) {
      link_.leave();  // tells them, and onLinkEnded() goes back to the menu
      return TapResult::RedrawFull;
    }
    if (ui::isOnBack(x, y)) {
      if (screen_ == Screen::Menu) return TapResult::Leave;
      screen_ = Screen::Menu;
      return TapResult::Redraw;
    }
    if (screen_ == Screen::Menu) return tapMenu(x, y);
    return link_.active() ? tapNearby(x, y) : tapBoard(x, y);
  }

  // The computer's line, one per call and a beat after the last, so each is seen.
  bool update() override {
    if (link_.active()) return link_.update(millis());
    if (screen_ != Screen::Board || !started_ || !bx::computerToMove(match_)) return false;
    const unsigned long now = millis();
    if (now - lastMoveMs_ < BEAT_MS) return false;
    if (bx::computerMove(match_, rng_) < 0) return false;
    lastMoveMs_ = now;
    note_ = nullptr;
    afterMove();
    return true;
  }

  // Looking for a player, or a match going on.
  bool busy() const override { return link_.keepAwake(); }

  void draw(uint8_t* frame) override {
    if (link_.ownsScreen()) {
      linkui::draw(frame, link_, TITLE, headline());
      return;
    }
    if (screen_ == Screen::Menu) {
      drawMenu(frame);
    } else {
      drawBoard(frame);
    }
    // So the finished board is held on screen from when it was drawn.
    if (link_.active()) link_.notePainted(millis());
  }

  bool saveFailed() const override { return gameFailed_ || recordFailed_; }

  void retrySave() override {
    if (gameFailed_) persist();
    if (recordFailed_) saveRecord();
  }

  // --- linkplay::MatchHost ---

  // Whoever draws first is seat 1 and sets the board size from their own BOARD
  // choice; the other waits for the first line to learn it (see nextSeat()).
  void onMatchStart(bool goesFirst) override {
    seat_ = bx::nextSeat(net_, seat_, goesFirst);
    if (seat_ == 1) {
      bx::startNearby(net_, bx::kBoardSides[record_.options.board]);
    } else {
      bx::waitForFirstLine(net_);
    }
    sent_ = 0;
    screen_ = Screen::Board;
  }

  // Kept only if it's our game with a turn of theirs added, so a damaged or foreign
  // packet can't put an impossible board on screen.
  bool takeOpponentState() override {
    bx::LinkState incoming;
    if (!play_.takeOpponent(incoming)) return false;
    bx::Match next;
    if (!bx::isNextMove(net_, incoming, seat_, next)) {
      Serial.println("Dots and Boxes: lines from the other device didn't check out, so they're ignored");
      return false;
    }
    net_ = next;
    sent_ = net_.count;
    return true;
  }

  // Over once the last line is sent: until SUBMIT it can still be undone.
  bool matchGameOver() const override { return bx::sideKnown(net_) && bx::finished(net_) && net_.count == sent_; }

  // Nearby games aren't counted, so the final board just stays until ANOTHER GAME?.
  void onMatchEnded() override {}

  void onLinkEnded() override {
    screen_ = Screen::Menu;
    bx::waitForFirstLine(net_);  // so the next match takes its first seat from the coin toss
    sent_ = 0;
  }

 private:
  bool inProgress() const { return started_ && !bx::finished(match_); }

  // --- Nearby ---

  const char* headline() const {
    if (!bx::sideKnown(net_) || !bx::finished(net_)) return TITLE;
    const int mine = net_.board.score[seat_];
    const int theirs = net_.board.score[3 - seat_];
    return mine > theirs ? "YOU WIN" : mine < theirs ? "THEY WIN" : "A DRAW";
  }

  TapResult tapMatchScreen(int x, int y) {
    switch (linkui::tapAt(link_, x, y)) {
      case linkui::Tap::PlayAgain:
        link_.proposeRematch();
        return TapResult::Redraw;
      case linkui::Tap::Leave:
        link_.leave();
        return TapResult::RedrawFull;
      case linkui::Tap::Nothing:
        return TapResult::Nothing;
    }
    return TapResult::Nothing;
  }

  // Your own game stays saved as it is, and is offered again when the match ends.
  TapResult enterNearby() {
    bx::waitForFirstLine(net_);
    seat_ = 1;
    sent_ = 0;
    if (!link_.enter(linkplay::GameId::DotsAndBoxes, linkplay::deviceName())) {
      notice_ = "THE RADIO WOULDN'T START. TRY AGAIN.";
      return TapResult::Redraw;
    }
    notice_ = nullptr;
    return TapResult::Redraw;
  }

  // Lines are held on this Sticky until SUBMIT, and UNDO takes back only those.
  TapResult tapNearby(int x, int y) {
    const bool yourTurn = link_.yourTurn();
    if (lay::undoPill().contains(x, y)) {
      if (!yourTurn || !bx::undoPending(net_, sent_)) return TapResult::Nothing;
      return TapResult::Redraw;
    }
    if (lay::newGamePill().contains(x, y)) {
      if (!yourTurn || !bx::canSubmit(net_, sent_, seat_)) return TapResult::Nothing;
      if (!play_.play(bx::toLink(net_))) return TapResult::Nothing;
      sent_ = net_.count;
      return TapResult::Redraw;
    }
    if (!yourTurn || !bx::canDraw(net_, seat_)) return TapResult::Nothing;
    const int line = lay::grid(net_.side).lineAt(net_.board, x, y);
    if (line < 0 || bx::record(net_, line) < 0) return TapResult::Nothing;
    return TapResult::Redraw;
  }

  // --- The menu ---

  const char* choiceValue(int i) const {
    const bx::Options& o = record_.options;
    switch (i) {
      case 0:
        return OPPONENTS[o.opponent];
      case 1:
        return BOARDS[o.board];
      default:
        return o.opponent == bx::kTwoPlayers ? FIRST_TWO[o.first] : FIRST_SOLO[o.first];
    }
  }

  void drawMenu(uint8_t* frame) {
    ui::drawBand(frame, TITLE, nullptr, true);

    char line[96];
    const int opponent = record_.options.opponent;
    if (opponent == bx::kTwoPlayers) {
      snprintf(line, sizeof(line), "GAMES BETWEEN TWO PLAYERS AREN'T COUNTED");
    } else {
      snprintf(line, sizeof(line), "%s COMPUTER:   %d WON   %d LOST   %d DRAWN", OPPONENTS[opponent], record_.won[opponent],
               record_.lost[opponent], record_.drawn[opponent]);
    }
    ui::drawTextLeft(frame, Font::Size10, lay::kSide, lay::kContentTop, lay::kRecordHeight, line);
    fillRect(frame, lay::kSide, lay::kRecordRuleTop, lay::kBodyWidth, ui::RULE, true);

    for (int i = 0; i < lay::kChoices; ++i) {
      const bx::Rect r = lay::choiceRow(i);
      ui::drawRow(frame, r.y, CHOICE_NAMES[i], nullptr);
      const int cap = capHeight(Font::Size20);
      drawText(frame, Font::Size20, r.x + r.w - 14, r.y + (r.h - cap) / 2 + cap, choiceValue(i), Align::Right);
    }
    drawWrapped(frame, Font::Size14, lay::kSide, lay::kRuleTop, lay::kBodyWidth, RULE);

    if (inProgress()) {
      drawFilledRow(frame, lay::upperRow(), "RESUME");
      ui::drawRow(frame, lay::lowerRow().y, "NEW GAME", nullptr);
    } else {
      drawFilledRow(frame, lay::lowerRow(), "PLAY");
    }
    const bx::Rect nearby = lay::nearbyRow(inProgress());
    ui::drawRow(frame, nearby.y, "PLAY NEARBY", nullptr);
    if (notice_ != nullptr) {
      drawTextInBox(frame, Font::Size14, lay::kSide, nearby.y - 8 - lay::kNoticeHeight, lay::kBodyWidth, lay::kNoticeHeight,
                    notice_);
    }
  }

  // The likeliest tap, filled, as Checkers' menu has it.
  static void drawFilledRow(uint8_t* frame, const bx::Rect& r, const char* label) {
    fillRect(frame, r.x, r.y, r.w, r.h, true);
    ui::drawTextLeft(frame, Font::Size20, r.x + 14, r.y, r.h, label, false);
  }

  TapResult tapMenu(int x, int y) {
    if (lay::nearbyRow(inProgress()).contains(x, y)) return enterNearby();
    notice_ = nullptr;
    for (int i = 0; i < lay::kChoices; ++i) {
      if (!lay::choiceRow(i).contains(x, y)) continue;
      bx::Options& o = record_.options;
      if (i == 0) o.opponent = static_cast<uint8_t>((o.opponent + 1) % bx::kOpponents);
      if (i == 1) o.board = static_cast<uint8_t>((o.board + 1) % bx::kBoardChoices);
      if (i == 2) o.first = static_cast<uint8_t>((o.first + 1) % bx::kFirstChoices);
      saveRecord();
      return TapResult::Redraw;
    }
    if (inProgress()) {
      if (lay::upperRow().contains(x, y)) {
        // The game goes on as it was begun, and PLAY AGAIN repeats that, as in the source.
        bx::Options& o = record_.options;
        o.opponent = match_.opponent;
        for (int k = 0; k < bx::kBoardChoices; ++k) {
          if (bx::kBoardSides[k] == match_.side) o.board = static_cast<uint8_t>(k);
        }
        o.first = match_.first == bx::kYou ? 0 : 1;
        saveRecord();
        screen_ = Screen::Board;
        note_ = nullptr;
        lastMoveMs_ = millis();
        return TapResult::RedrawFull;
      }
      if (lay::lowerRow().contains(x, y)) return beginGame();
    } else if (lay::lowerRow().contains(x, y)) {
      return beginGame();
    }
    return TapResult::Nothing;
  }

  // --- The board ---

  TapResult beginGame() {
    const bx::Options& o = record_.options;
    bx::begin(match_, o.opponent, bx::kBoardSides[o.board], o.first == 0 ? bx::kYou : bx::kComputer);
    started_ = true;
    note_ = nullptr;
    screen_ = Screen::Board;
    lastMoveMs_ = millis();
    persist();
    return TapResult::RedrawFull;
  }

  TapResult tapBoard(int x, int y) {
    if (lay::undoPill().contains(x, y)) {
      if (!bx::undo(match_)) return TapResult::Nothing;
      note_ = nullptr;
      persist();
      return TapResult::Redraw;
    }
    if (lay::newGamePill().contains(x, y)) return beginGame();

    if (bx::finished(match_) || bx::computerToMove(match_)) return TapResult::Nothing;
    const int line = lay::grid(match_.side).lineAt(match_.board, x, y);
    if (line < 0) return TapResult::Nothing;
    const uint8_t mover = match_.board.turn;
    const int closed = bx::playerMove(match_, line);
    if (closed < 0) return TapResult::Nothing;
    lastMoveMs_ = millis();
    note_ = nullptr;
    if (closed > 0 && !bx::finished(match_)) {
      if (bx::twoPlayers(match_)) {
        note_ = mover == 1 ? "PLAYER 1'S SQUARE: GO AGAIN" : "PLAYER 2'S SQUARE: GO AGAIN";
      } else {
        note_ = "YOUR SQUARE: GO AGAIN";
      }
    }
    afterMove();
    return bx::finished(match_) ? TapResult::RedrawFull : TapResult::Redraw;
  }

  // Saved after every line, and the end counted once, the moment it comes.
  void afterMove() {
    if (bx::finished(match_) && !bx::twoPlayers(match_)) {
      const int level = match_.opponent;
      const bx::Result result = bx::resultFor(match_);
      int& tally = result == bx::Result::Won    ? record_.won[level]
                   : result == bx::Result::Lost ? record_.lost[level]
                                                : record_.drawn[level];
      if (tally < bx::MAX_TALLY) ++tally;
      saveRecord();
    }
    persist();
  }

  const char* sideName(uint8_t player) const {
    if (link_.active()) return player == seat_ ? "YOU" : "THEM";
    if (bx::twoPlayers(match_)) return player == 1 ? "PLAYER 1" : "PLAYER 2";
    return player == bx::kYou ? "YOU" : "COMPUTER";
  }

  void status(char* out, size_t size) const {
    if (link_.active()) {
      nearbyStatus(out, size);
      return;
    }
    const bx::Board& b = match_.board;
    if (bx::finished(match_)) {
      const int one = b.score[1];
      const int two = b.score[2];
      if (one == two) {
        snprintf(out, size, "A DRAW, %d ALL", one);
      } else {
        const uint8_t winner = one > two ? 1 : 2;
        const int high = one > two ? one : two;
        const int low = one > two ? two : one;
        if (bx::twoPlayers(match_)) {
          snprintf(out, size, "%s WINS, %d TO %d", sideName(winner), high, low);
        } else {
          snprintf(out, size, "%s, %d TO %d", winner == bx::kYou ? "YOU WIN" : "THE COMPUTER WINS", high, low);
        }
      }
      return;
    }
    if (note_ != nullptr) {
      snprintf(out, size, "%s", note_);
    } else if (bx::computerToMove(match_)) {
      snprintf(out, size, "THE COMPUTER IS DRAWING");
    } else if (bx::twoPlayers(match_)) {
      snprintf(out, size, "%s TO DRAW", sideName(b.turn));
    } else {
      snprintf(out, size, "YOUR LINE");
    }
  }

  void nearbyStatus(char* out, size_t size) const {
    if (!bx::sideKnown(net_)) {
      snprintf(out, size, "WAITING FOR THE FIRST LINE");
      return;
    }
    const bx::Board& b = net_.board;
    if (bx::finished(net_) && net_.count == sent_) {
      const int mine = b.score[seat_];
      const int theirs = b.score[3 - seat_];
      if (mine == theirs) {
        snprintf(out, size, "A DRAW, %d ALL", mine);
      } else {
        snprintf(out, size, "%s, %d TO %d", mine > theirs ? "YOU WIN" : "THEY WIN", mine > theirs ? mine : theirs,
                 mine > theirs ? theirs : mine);
      }
    } else if (!link_.yourTurn()) {
      snprintf(out, size, "THEIR LINE");
    } else if (bx::canSubmit(net_, sent_, seat_)) {
      snprintf(out, size, "TAP SUBMIT, OR UNDO TO CHANGE");
    } else if (net_.count > sent_) {
      snprintf(out, size, "YOUR SQUARE: DRAW AGAIN");
    } else {
      snprintf(out, size, "YOUR LINE");
    }
  }

  // How a side's squares and mark look: yours solid, the other grey. Solo, player 1
  // is solid, as the source has it.
  uint8_t styleOf(uint8_t player) const {
    if (!link_.active()) return player;
    return player == seat_ ? 1 : 2;
  }

  void drawBoard(uint8_t* frame) {
    ui::drawBand(frame, TITLE, nullptr, true);
    const bool nearby = link_.active();
    const bx::Match& m = nearby ? net_ : match_;
    const bx::Board& b = m.board;
    // The game ends for real once the last line is sent; until then it can be undone.
    const bool over = bx::sideKnown(m) && bx::finished(m) && (!nearby || net_.count == sent_);
    if (!bx::sideKnown(m)) {
      drawScores(frame, b, false);
      drawStatusAndPills(frame, over);
      return;
    }
    const lay::Grid g = lay::grid(m.side);

    // Owned squares first, so the lines sit on top of them.
    // Inset a fifth of a square, so the lines stay clear and a full board isn't a slab of black.
    const int inset = g.cell / 5;
    for (int box = 0; box < b.w * b.h; ++box) {
      if (b.owner[box] == 0) continue;
      mark(frame, g.dotX(box % b.w) + inset, g.dotY(box / b.w) + inset, g.cell - 2 * inset, styleOf(b.owner[box]));
    }

    const int across = b.across();
    for (int line = 0; line < b.lines(); ++line) {
      const bool isAcross = line < across;
      const int k = isAcross ? line : line - across;
      const int x = g.dotX(isAcross ? k % b.w : k % (b.w + 1));
      const int y = g.dotY(isAcross ? k / b.w : k / (b.w + 1));
      if (b.line[line] && nearby && isPending(line)) {
        // Drawn but not yet sent: dark grey, the weight of a real line.
        if (isAcross) {
          darkGrey(frame, x, y - 4, g.cell, 8);
        } else {
          darkGrey(frame, x - 4, y, 8, g.cell);
        }
      } else if (b.line[line]) {
        // The last line drawn is heavier, so the computer's can be found.
        const int weight = line == b.last ? 10 : 6;
        if (isAcross) {
          fillRect(frame, x, y - weight / 2, g.cell, weight, true);
        } else {
          fillRect(frame, x - weight / 2, y, weight, g.cell, true);
        }
      } else {
        // Where a line could go: a row of specks.
        const int step = g.cell / 6;
        for (int s = step; s < g.cell - step / 2; s += step) {
          fillRect(frame, isAcross ? x + s - 1 : x - 1, isAcross ? y - 1 : y + s - 1, 2, 2, true);
        }
      }
    }
    for (int row = 0; row <= b.h; ++row) {
      for (int col = 0; col <= b.w; ++col) disc(frame, g.dotX(col), g.dotY(row), lay::kDotRadius);
    }

    drawScores(frame, b, !over);
    drawStatusAndPills(frame, over);
  }

  bool isPending(int line) const {
    for (int i = sent_; i < net_.count; ++i) {
      if (net_.lines[i] == line) return true;
    }
    return false;
  }

  // Half the dots of one in four's grey, then the other half: a dark grey.
  static void darkGrey(uint8_t* frame, int left, int top, int width, int height) {
    for (int y = top; y < top + height; y++) {
      for (int x = left; x < left + width; x++) {
        if ((x + y) % 2 == 0) setPixel(frame, x, y, true);
      }
    }
  }

  // Each side's mark, name and squares, the side to move underlined. Nearby, you're on
  // the left.
  void drawScores(uint8_t* frame, const bx::Board& b, bool underline) {
    for (int i = 0; i < 2; ++i) {
      const uint8_t player = link_.active() ? static_cast<uint8_t>(i == 0 ? seat_ : 3 - seat_) : static_cast<uint8_t>(i + 1);
      const bx::Rect r = lay::scoreHalf(i);
      const int box = r.h - 8;
      mark(frame, r.x + 2, r.y + box / 2 - 15, 30, styleOf(player));
      ui::drawTextLeft(frame, Font::Size14, r.x + 44, r.y, box, sideName(player));
      char count[8];
      snprintf(count, sizeof(count), "%d", b.score[player]);
      const int cap = capHeight(Font::Size30);
      drawText(frame, Font::Size30, r.x + r.w - 4, r.y + (box - cap) / 2 + cap, count, Align::Right);
      const bool toMove = link_.active() ? (player == seat_) == link_.yourTurn() : b.turn == player;
      if (underline && toMove) fillRect(frame, r.x, r.y + r.h - 4, r.w, 4, true);
    }
  }

  void drawStatusAndPills(uint8_t* frame, bool over) {
    // The status capsule: outlined while it changes every line, solid at the end.
    char text[64];
    status(text, sizeof(text));
    const bx::Rect s = lay::statusBox();
    const Font font = fitting(text, s.w - 24);
    if (over) {
      fillRect(frame, s.x, s.y, s.w, s.h, true);
      drawTextInBox(frame, font, s.x, s.y, s.w, s.h, text, false);
    } else {
      drawRectOutline(frame, s.x, s.y, s.w, s.h, ui::RULE);
      drawTextInBox(frame, font, s.x, s.y, s.w, s.h, text);
    }

    const bool nearby = link_.active();
    const bool yourTurn = nearby && link_.yourTurn();
    const bool canUndo = nearby ? yourTurn && bx::canUndoPending(net_, sent_) : bx::canUndo(match_);
    const bx::Rect u = lay::undoPill();
    if (canUndo) {
      ui::drawPill(frame, u.x, u.y, u.w, "UNDO", false);
    } else {
      ui::drawDimmedPill(frame, u.x, u.y, u.w, "UNDO");
    }
    const bx::Rect n = lay::newGamePill();
    if (!nearby) {
      ui::drawPill(frame, n.x, n.y, n.w, over ? "PLAY AGAIN" : "NEW GAME", true);
    } else if (yourTurn && bx::canSubmit(net_, sent_, seat_)) {
      ui::drawPill(frame, n.x, n.y, n.w, "SUBMIT", true);
    } else {
      ui::drawDimmedPill(frame, n.x, n.y, n.w, "SUBMIT");
    }
  }

  // --- Saving ---

  void persist() {
    if (!storage::ready()) return;
    if (!inProgress()) {
      gameFailed_ = !storage::erase(GAME_FILE);
      return;
    }
    uint8_t data[bx::GAME_MAX_BYTES];
    const size_t size = bx::packGame(match_, data);
    gameFailed_ = !storage::save(GAME_FILE, bx::GAME_VERSION, data, size);
  }

  void loadGame() {
    if (!storage::ready()) return;
    uint8_t data[bx::GAME_MAX_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(GAME_FILE, version, data, sizeof(data), size)) return;
    if (version != bx::GAME_VERSION || !bx::unpackGame(data, size, match_)) {
      Serial.println("Dots and Boxes: the game didn't check out, so it's set aside");
      match_ = bx::Match{};
      return;
    }
    started_ = true;
  }

  void saveRecord() {
    if (!storage::ready()) return;
    uint8_t data[bx::RECORD_BYTES];
    bx::packRecord(record_, data);
    recordFailed_ = !storage::save(RECORD_FILE, bx::RECORD_VERSION, data, sizeof(data));
  }

  void loadRecord() {
    if (!storage::ready()) return;
    uint8_t data[bx::RECORD_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(RECORD_FILE, version, data, sizeof(data), size)) return;
    if (version != bx::RECORD_VERSION || !bx::unpackRecord(data, size, record_)) {
      Serial.println("Dots and Boxes: the record didn't check out, so it starts again");
      record_ = bx::Record{};
    }
  }

  bx::Match match_;
  // A game with a second Sticky: its own board, never saved, so your game here is kept.
  // The Play outlives the Match that uses it, so it comes first.
  linkplay::Play<bx::LinkState> play_;
  linkplay::Match link_{play_, *this};
  bx::Match net_;
  uint8_t seat_ = 1;  // 1 draws first
  int sent_ = 0;      // net_'s lines the other Sticky has; the rest wait for SUBMIT
  const char* notice_ = nullptr;
  bx::Record record_;
  bx::Rng rng_;
  Screen screen_ = Screen::Menu;
  const char* note_ = nullptr;  // what just happened, in the status capsule until the next line
  unsigned long lastMoveMs_ = 0;
  bool loaded_ = false;
  bool started_ = false;  // match_ is a game the player began, not the empty default
  bool gameFailed_ = false;
  bool recordFailed_ = false;
};

DotsAndBoxes instance;

}  // namespace

Game& dotsAndBoxesGame() { return instance; }
