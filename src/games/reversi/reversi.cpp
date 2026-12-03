// Reversi, ported from davozola's CrossPlay fork (ReversiActivity.cpp), against the
// computer at four levels, a second player on the same screen, or a second Sticky
// nearby.
#include "reversi.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/link/match.h"
#include "core/link/name.h"
#include "core/storage.h"
#include "core/text.h"
#include "reversi_flow.h"
#include "reversi_icon.h"
#include "reversi_layout.h"
#include "reversi_link.h"
#include "reversi_save.h"
#include "ui/link/link_screens.h"
#include "ui/ui.h"

namespace {

namespace rv = reversi;
namespace lay = reversi::layout;

constexpr const char* TITLE = "REVERSI";
constexpr const char* GAME_FILE = "reversi";
constexpr const char* RECORD_FILE = "reversi-record";

// Long enough to see one move land before the computer plays its next.
constexpr unsigned long BEAT_MS = 600;

// The computer's four levels, then two players on one screen.
constexpr const char* OPPONENTS[rv::kOpponents] = {"EASY", "MEDIUM", "HARD", "EXPERT", "TWO PLAYERS"};
constexpr const char* BOARDS[rv::kBoardChoices] = {"8 BY 8", "6 BY 6"};
constexpr const char* COLOURS[rv::kColourChoices] = {"BLACK, FIRST", "WHITE"};
constexpr const char* DOTS[rv::kDotsChoices] = {"YES", "NO"};
constexpr const char* CHOICE_NAMES[lay::kChoices] = {"OPPONENT", "BOARD", "YOU PLAY", "SHOW MOVES"};
constexpr const char* RULE =
    "TRAP A LINE OF THE OTHER COLOUR BETWEEN YOUR NEW STONE AND ONE OF YOURS, AND IT TURNS OVER. NO MOVE IS "
    "A PASS. MOST STONES WINS.";

enum class Screen : uint8_t { Menu, Board };

// One dot in four, the only grey there is.
void lightGrey(uint8_t* frame, int left, int top, int width, int height) {
  for (int y = top; y < top + height; y++) {
    for (int x = left; x < left + width; x++) {
      if (x % 2 == 0 && y % 2 == 0) setPixel(frame, x, y, true);
    }
  }
}

void disc(uint8_t* frame, int cx, int cy, int radius, bool black) { drawRing(frame, cx, cy, radius, radius + 1, black); }

// A stone: black filled, white outlined, as the other board games draw a side.
void stone(uint8_t* frame, int cx, int cy, int radius, uint8_t colour) {
  disc(frame, cx, cy, radius, colour == rv::Black);
  if (colour == rv::White) drawRing(frame, cx, cy, radius, 3, true);
}

// The status's cut: Size20, as other boards' capsules have it, stepping down to fit,
// never shortened.
Font fitting(const char* text, int width) {
  if (textWidth(Font::Size20, text) <= width) return Font::Size20;
  return Font::Size14;
}

uint8_t colourOf(const rv::Options& options) { return options.colour == 0 ? rv::Black : rv::White; }

class Reversi final : public Game, public linkplay::MatchHost {
 public:
  const char* name() const override { return "REVERSI"; }
  const uint8_t* icon() const override { return reversiIcon::ICON; }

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

  // The computer's move, one per call and a beat after the last, so each is seen.
  bool update() override {
    if (link_.active()) return link_.update(millis());
    if (screen_ != Screen::Board || !started_ || !rv::computerToMove(match_)) return false;
    const unsigned long now = millis();
    if (now - lastMoveMs_ < BEAT_MS) return false;
    const rv::Played played = rv::computerMove(match_, rng_);
    if (played == rv::Played::No) return false;
    lastMoveMs_ = now;
    note_ = played == rv::Played::YesAndOtherPasses ? "YOU CAN'T MOVE: THE COMPUTER GOES AGAIN" : nullptr;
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

  // Whoever moves first plays black on their own BOARD choice; the other waits for the
  // first move to learn it (see nextColour()).
  void onMatchStart(bool goesFirst) override {
    colour_ = rv::nextColour(net_, colour_, goesFirst);
    if (colour_ == rv::Black) {
      rv::startNearby(net_, record_.options.board == 0 ? 8 : 6);
    } else {
      rv::waitForFirstMove(net_);
    }
    sent_ = 0;
    screen_ = Screen::Board;
  }

  // Kept only if it's our game with a turn of theirs added, so a damaged or foreign
  // packet can't put an impossible board on screen.
  bool takeOpponentState() override {
    rv::LinkState incoming;
    if (!play_.takeOpponent(incoming)) return false;
    rv::Match next;
    if (!rv::isNextMove(net_, incoming, colour_, next)) {
      Serial.println("Reversi: moves from the other device didn't check out, so they're ignored");
      return false;
    }
    net_ = next;
    sent_ = net_.count;
    return true;
  }

  // Over once the last move is sent: until SUBMIT it can still be undone.
  bool matchGameOver() const override { return rv::sideKnown(net_) && rv::finished(net_) && net_.count == sent_; }

  // Nearby games aren't counted, so the final board just stays until ANOTHER GAME?.
  void onMatchEnded() override {}

  void onLinkEnded() override {
    screen_ = Screen::Menu;
    rv::waitForFirstMove(net_);  // so the next match takes its first colour from the coin toss
    sent_ = 0;
  }

 private:
  bool inProgress() const { return started_ && !rv::finished(match_); }

  // --- Nearby ---

  const char* headline() const {
    if (!rv::sideKnown(net_) || !rv::finished(net_)) return TITLE;
    const int mine = net_.board.count(colour_);
    const int theirs = net_.board.count(rv::other(colour_));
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
    rv::waitForFirstMove(net_);
    colour_ = rv::Black;
    sent_ = 0;
    if (!link_.enter(linkplay::GameId::Reversi, linkplay::deviceName())) {
      notice_ = "THE RADIO WOULDN'T START. TRY AGAIN.";
      return TapResult::Redraw;
    }
    notice_ = nullptr;
    return TapResult::Redraw;
  }

  // Moves are held on this Sticky until SUBMIT, and UNDO takes back only those.
  TapResult tapNearby(int x, int y) {
    const bool yourTurn = link_.yourTurn();
    if (lay::undoPill().contains(x, y)) {
      if (!yourTurn || !rv::undoPending(net_, sent_)) return TapResult::Nothing;
      return TapResult::Redraw;
    }
    if (lay::newGamePill().contains(x, y)) {
      if (!yourTurn || !rv::canSubmit(net_, sent_, colour_)) return TapResult::Nothing;
      if (!play_.play(rv::toLink(net_))) return TapResult::Nothing;
      sent_ = net_.count;
      return TapResult::Redraw;
    }
    if (!yourTurn || !rv::canPlace(net_, colour_)) return TapResult::Nothing;
    const int square = lay::board(net_.side).squareAt(x, y);
    if (square < 0 || rv::record(net_, square) == rv::Played::No) return TapResult::Nothing;
    return TapResult::Redraw;
  }

  bool isPending(int square) const {
    for (int i = sent_; i < net_.count; ++i) {
      if (net_.moves[i] == square) return true;
    }
    return false;
  }

  void nearbyStatus(char* out, size_t size) const {
    if (!rv::sideKnown(net_)) {
      snprintf(out, size, "WAITING FOR THE FIRST MOVE");
      return;
    }
    const rv::Board& b = net_.board;
    if (rv::finished(net_) && net_.count == sent_) {
      const int mine = b.count(colour_);
      const int theirs = b.count(rv::other(colour_));
      if (mine == theirs) {
        snprintf(out, size, "A DRAW, %d ALL", mine);
      } else {
        snprintf(out, size, "%s, %d TO %d", mine > theirs ? "YOU WIN" : "THEY WIN", mine > theirs ? mine : theirs,
                 mine > theirs ? theirs : mine);
      }
    } else if (!link_.yourTurn()) {
      snprintf(out, size, "THEIR MOVE");
    } else if (rv::canSubmit(net_, sent_, colour_)) {
      snprintf(out, size, "TAP SUBMIT, OR UNDO TO CHANGE");
    } else if (net_.count > sent_) {
      snprintf(out, size, "THEY CAN'T MOVE: GO AGAIN");
    } else {
      snprintf(out, size, "YOUR MOVE");
    }
  }

  // --- The menu ---

  const char* choiceValue(int i) const {
    const rv::Options& o = record_.options;
    switch (i) {
      case 0:
        return OPPONENTS[o.opponent];
      case 1:
        return BOARDS[o.board];
      case 2:
        return COLOURS[o.colour];
      default:
        return DOTS[o.dots];
    }
  }

  // Your colour only matters against the computer.
  bool choiceDimmed(int i) const { return i == 2 && record_.options.opponent == rv::kTwoPlayers; }

  void drawMenu(uint8_t* frame) {
    ui::drawBand(frame, TITLE, nullptr, true);

    char line[96];
    const int opponent = record_.options.opponent;
    if (opponent == rv::kTwoPlayers) {
      snprintf(line, sizeof(line), "GAMES BETWEEN TWO PLAYERS AREN'T COUNTED");
    } else {
      snprintf(line, sizeof(line), "%s COMPUTER:   %d WON   %d LOST   %d DRAWN", OPPONENTS[opponent], record_.won[opponent],
               record_.lost[opponent], record_.drawn[opponent]);
    }
    ui::drawTextLeft(frame, Font::Size10, lay::kSide, lay::kContentTop, lay::kRecordHeight, line);
    fillRect(frame, lay::kSide, lay::kRecordRuleTop, lay::kBodyWidth, ui::RULE, true);

    for (int i = 0; i < lay::kChoices; ++i) {
      const rv::Rect r = lay::choiceRow(i);
      if (choiceDimmed(i)) lightGrey(frame, r.x, r.y, r.w, r.h);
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
    const rv::Rect nearby = lay::nearbyRow(inProgress());
    ui::drawRow(frame, nearby.y, "PLAY NEARBY", nullptr);
    if (notice_ != nullptr) {
      drawTextInBox(frame, Font::Size14, lay::kSide, nearby.y - 8 - lay::kNoticeHeight, lay::kBodyWidth, lay::kNoticeHeight,
                    notice_);
    }
  }

  // The likeliest tap, filled, as Checkers' menu has it.
  static void drawFilledRow(uint8_t* frame, const rv::Rect& r, const char* label) {
    fillRect(frame, r.x, r.y, r.w, r.h, true);
    ui::drawTextLeft(frame, Font::Size20, r.x + 14, r.y, r.h, label, false);
  }

  TapResult tapMenu(int x, int y) {
    if (lay::nearbyRow(inProgress()).contains(x, y)) return enterNearby();
    notice_ = nullptr;
    for (int i = 0; i < lay::kChoices; ++i) {
      if (!lay::choiceRow(i).contains(x, y)) continue;
      if (choiceDimmed(i)) return TapResult::Nothing;
      rv::Options& o = record_.options;
      if (i == 0) o.opponent = static_cast<uint8_t>((o.opponent + 1) % rv::kOpponents);
      if (i == 1) o.board = static_cast<uint8_t>((o.board + 1) % rv::kBoardChoices);
      if (i == 2) o.colour = static_cast<uint8_t>((o.colour + 1) % rv::kColourChoices);
      if (i == 3) o.dots = static_cast<uint8_t>((o.dots + 1) % rv::kDotsChoices);
      saveRecord();
      return TapResult::Redraw;
    }
    if (inProgress()) {
      if (lay::upperRow().contains(x, y)) {
        // The game goes on as it was begun, and PLAY AGAIN repeats that, as in the source.
        rv::Options& o = record_.options;
        o.opponent = match_.opponent;
        o.board = match_.side == 8 ? 0 : 1;
        if (!rv::twoPlayers(match_)) o.colour = match_.you == rv::Black ? 0 : 1;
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
    const rv::Options& o = record_.options;
    rv::begin(match_, o.opponent, o.board == 0 ? 8 : 6, colourOf(o));
    started_ = true;
    note_ = nullptr;
    screen_ = Screen::Board;
    lastMoveMs_ = millis();
    persist();
    return TapResult::RedrawFull;
  }

  TapResult tapBoard(int x, int y) {
    if (lay::undoPill().contains(x, y)) {
      if (!rv::undo(match_)) return TapResult::Nothing;
      note_ = nullptr;
      persist();
      return TapResult::Redraw;
    }
    if (lay::newGamePill().contains(x, y)) return beginGame();

    const int square = lay::board(match_.side).squareAt(x, y);
    if (square < 0) return TapResult::Nothing;
    const rv::Played played = rv::playerMove(match_, square);
    if (played == rv::Played::No) return TapResult::Nothing;
    lastMoveMs_ = millis();
    note_ = nullptr;
    if (played == rv::Played::YesAndOtherPasses) {
      if (rv::twoPlayers(match_)) {
        note_ = match_.board.turn == rv::Black ? "WHITE CAN'T MOVE: BLACK AGAIN" : "BLACK CAN'T MOVE: WHITE AGAIN";
      } else {
        note_ = "THE COMPUTER CAN'T MOVE: GO AGAIN";
      }
    }
    afterMove();
    return rv::finished(match_) ? TapResult::RedrawFull : TapResult::Redraw;
  }

  // Saved after every move, and the end counted once, the moment it comes.
  void afterMove() {
    if (rv::finished(match_) && !rv::twoPlayers(match_)) {
      const int level = match_.opponent;
      const rv::Result result = rv::resultFor(match_);
      int& tally = result == rv::Result::Won    ? record_.won[level]
                   : result == rv::Result::Lost ? record_.lost[level]
                                                : record_.drawn[level];
      if (tally < rv::MAX_TALLY) ++tally;
      saveRecord();
    }
    persist();
  }

  const char* sideName(uint8_t colour) const {
    if (link_.active()) return colour == colour_ ? "YOU" : "THEM";
    if (rv::twoPlayers(match_)) return colour == rv::Black ? "BLACK" : "WHITE";
    return colour == match_.you ? "YOU" : "COMPUTER";
  }

  void status(char* out, size_t size) const {
    if (link_.active()) {
      nearbyStatus(out, size);
      return;
    }
    const rv::Board& b = match_.board;
    if (rv::finished(match_)) {
      const int black = b.count(rv::Black);
      const int white = b.count(rv::White);
      if (black == white) {
        snprintf(out, size, "A DRAW, %d ALL", black);
      } else {
        const uint8_t winner = black > white ? rv::Black : rv::White;
        const int high = black > white ? black : white;
        const int low = black > white ? white : black;
        if (rv::twoPlayers(match_)) {
          snprintf(out, size, "%s WINS, %d TO %d", sideName(winner), high, low);
        } else {
          snprintf(out, size, "%s, %d TO %d", winner == match_.you ? "YOU WIN" : "THE COMPUTER WINS", high, low);
        }
      }
      return;
    }
    if (note_ != nullptr) {
      snprintf(out, size, "%s", note_);
    } else if (rv::computerToMove(match_)) {
      snprintf(out, size, "THE COMPUTER IS THINKING");
    } else if (rv::twoPlayers(match_)) {
      snprintf(out, size, "%s TO MOVE", b.turn == rv::Black ? "BLACK" : "WHITE");
    } else {
      snprintf(out, size, "YOUR MOVE");
    }
  }

  void drawBoard(uint8_t* frame) {
    ui::drawBand(frame, TITLE, nullptr, true);
    const bool nearby = link_.active();
    const rv::Match& m = nearby ? net_ : match_;
    const rv::Board& b = m.board;
    // The game ends for real once the last move is sent; until then it can be undone.
    const bool known = rv::sideKnown(m);
    const bool over = known && rv::finished(m) && (!nearby || net_.count == sent_);
    if (!known) {
      drawScores(frame, b, false);
      drawStatusAndPills(frame, false);
      return;
    }
    const lay::Board g = lay::board(m.side);

    const int f = lay::kFrame;
    drawRectOutline(frame, g.left - f, g.top - f, g.span() + 2 * f, g.span() + 2 * f, f);
    for (int square = 0; square < g.side * g.side; ++square) {
      const int left = g.left + (square % g.side) * g.cell;
      const int top = g.top + (square / g.side) * g.cell;
      drawRectOutline(frame, left, top, g.cell + 1, g.cell + 1, ui::HAIRLINE);
    }

    const int radius = g.cell / 2 - 6;
    // Dots only where this Sticky's player may go now.
    const bool dots = record_.options.dots == 0 && !over &&
                      (nearby ? link_.yourTurn() && rv::canPlace(net_, colour_) : !rv::computerToMove(match_));
    for (int square = 0; square < g.side * g.side; ++square) {
      const int cx = g.centreX(square);
      const int cy = g.centreY(square);
      const uint8_t colour = b.cell[square];
      if (colour != rv::Empty) {
        stone(frame, cx, cy, radius, colour);
        // The last stone played carries a dot in the other ink.
        if (square == b.last) disc(frame, cx, cy, 5, colour != rv::Black);
      } else if (dots && rv::legal(b, square, b.turn)) {
        disc(frame, cx, cy, 5, true);
      }
      // A stone placed but not yet sent sits in a grey frame.
      if (nearby && isPending(square)) {
        darkGreyFrame(frame, g.left + (square % g.side) * g.cell + 2, g.top + (square / g.side) * g.cell + 2, g.cell - 3, 4);
      }
    }

    drawScores(frame, b, !over);
    drawStatusAndPills(frame, over);
  }

  // A square frame of dark-grey dither, `weight` thick, inside a cell.
  static void darkGreyFrame(uint8_t* frame, int left, int top, int size, int weight) {
    for (int y = top; y < top + size; y++) {
      for (int x = left; x < left + size; x++) {
        const bool edge = x < left + weight || x >= left + size - weight || y < top + weight || y >= top + size - weight;
        if (edge && (x + y) % 2 == 0) setPixel(frame, x, y, true);
      }
    }
  }

  // Each side's stone, name and count, the side to move underlined.
  void drawScores(uint8_t* frame, const rv::Board& b, bool underline) {
    for (int i = 0; i < 2; ++i) {
      const uint8_t colour = i == 0 ? rv::Black : rv::White;
      const rv::Rect r = lay::scoreHalf(i);
      const int box = r.h - 8;
      stone(frame, r.x + 18, r.y + box / 2, 16, colour);
      ui::drawTextLeft(frame, Font::Size14, r.x + 44, r.y, box, sideName(colour));
      char count[8];
      snprintf(count, sizeof(count), "%d", b.count(colour));
      // The name's size, so a two-digit count stays clear of COMPUTER.
      const int cap = capHeight(Font::Size14);
      drawText(frame, Font::Size14, r.x + r.w - 4, r.y + (box - cap) / 2 + cap, count, Align::Right);
      const bool toMove = link_.active() ? (colour == colour_) == link_.yourTurn() : b.turn == colour;
      if (underline && toMove) fillRect(frame, r.x, r.y + r.h - 4, r.w, 4, true);
    }
  }

  void drawStatusAndPills(uint8_t* frame, bool over) {
    // The status capsule: outlined while it changes every move, solid at the end.
    char line[64];
    status(line, sizeof(line));
    const rv::Rect s = lay::statusBox();
    const Font font = fitting(line, s.w - 24);
    if (over) {
      fillRect(frame, s.x, s.y, s.w, s.h, true);
      drawTextInBox(frame, font, s.x, s.y, s.w, s.h, line, false);
    } else {
      drawRectOutline(frame, s.x, s.y, s.w, s.h, ui::RULE);
      drawTextInBox(frame, font, s.x, s.y, s.w, s.h, line);
    }

    const bool nearby = link_.active();
    const bool yourTurn = nearby && link_.yourTurn();
    const bool canUndo = nearby ? yourTurn && rv::canUndoPending(net_, sent_) : rv::canUndo(match_);
    const rv::Rect u = lay::undoPill();
    if (canUndo) {
      ui::drawPill(frame, u.x, u.y, u.w, "UNDO", false);
    } else {
      ui::drawDimmedPill(frame, u.x, u.y, u.w, "UNDO");
    }
    const rv::Rect n = lay::newGamePill();
    if (!nearby) {
      ui::drawPill(frame, n.x, n.y, n.w, over ? "PLAY AGAIN" : "NEW GAME", true);
    } else if (yourTurn && rv::canSubmit(net_, sent_, colour_)) {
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
    uint8_t data[rv::GAME_MAX_BYTES];
    const size_t size = rv::packGame(match_, data);
    gameFailed_ = !storage::save(GAME_FILE, rv::GAME_VERSION, data, size);
  }

  void loadGame() {
    if (!storage::ready()) return;
    uint8_t data[rv::GAME_MAX_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(GAME_FILE, version, data, sizeof(data), size)) return;
    if (version != rv::GAME_VERSION || !rv::unpackGame(data, size, match_)) {
      Serial.println("Reversi: the game didn't check out, so it's set aside");
      match_ = rv::Match{};
      return;
    }
    started_ = true;
  }

  void saveRecord() {
    if (!storage::ready()) return;
    uint8_t data[rv::RECORD_BYTES];
    rv::packRecord(record_, data);
    recordFailed_ = !storage::save(RECORD_FILE, rv::RECORD_VERSION, data, sizeof(data));
  }

  void loadRecord() {
    if (!storage::ready()) return;
    uint8_t data[rv::RECORD_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(RECORD_FILE, version, data, sizeof(data), size)) return;
    if (version != rv::RECORD_VERSION || !rv::unpackRecord(data, size, record_)) {
      Serial.println("Reversi: the record didn't check out, so it starts again");
      record_ = rv::Record{};
    }
  }

  rv::Match match_;
  // A game with a second Sticky: its own board, never saved, so your game here is kept.
  // The Play outlives the Match that uses it, so it comes first.
  linkplay::Play<rv::LinkState> play_;
  linkplay::Match link_{play_, *this};
  rv::Match net_;
  uint8_t colour_ = rv::Black;  // this Sticky's colour; black moves first
  int sent_ = 0;                // net_'s moves the other Sticky has; the rest wait for SUBMIT
  const char* notice_ = nullptr;
  rv::Record record_;
  rv::Rng rng_;
  Screen screen_ = Screen::Menu;
  const char* note_ = nullptr;  // what just happened, in the status capsule until the next move
  unsigned long lastMoveMs_ = 0;
  bool loaded_ = false;
  bool started_ = false;  // match_ is a game the player began, not the empty default
  bool gameFailed_ = false;
  bool recordFailed_ = false;
};

Reversi instance;

}  // namespace

Game& reversiGame() { return instance; }
