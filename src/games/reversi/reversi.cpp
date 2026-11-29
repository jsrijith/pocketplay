// Reversi, ported from davozola's CrossPlay fork (ReversiActivity.cpp), against the
// computer at four levels or a second player on the same screen.
#include "reversi.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "reversi_flow.h"
#include "reversi_icon.h"
#include "reversi_layout.h"
#include "reversi_save.h"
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
    "PUT A STONE WHERE IT TRAPS A LINE OF THE OTHER COLOUR BETWEEN IT AND ONE OF YOURS. EVERY STONE TRAPPED "
    "TURNS OVER. WITH NOWHERE TO GO, YOU PASS. MOST STONES AT THE END WINS.";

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

class Reversi final : public Game {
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
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      if (screen_ == Screen::Menu) return TapResult::Leave;
      screen_ = Screen::Menu;
      return TapResult::Redraw;
    }
    return screen_ == Screen::Menu ? tapMenu(x, y) : tapBoard(x, y);
  }

  // The computer's move, one per call and a beat after the last, so each is seen.
  bool update() override {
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

  void draw(uint8_t* frame) override {
    if (screen_ == Screen::Menu) {
      drawMenu(frame);
    } else {
      drawBoard(frame);
    }
  }

  bool saveFailed() const override { return gameFailed_ || recordFailed_; }

  void retrySave() override {
    if (gameFailed_) persist();
    if (recordFailed_) saveRecord();
  }

 private:
  bool inProgress() const { return started_ && !rv::finished(match_); }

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
  }

  // The likeliest tap, filled, as Checkers' menu has it.
  static void drawFilledRow(uint8_t* frame, const rv::Rect& r, const char* label) {
    fillRect(frame, r.x, r.y, r.w, r.h, true);
    ui::drawTextLeft(frame, Font::Size20, r.x + 14, r.y, r.h, label, false);
  }

  TapResult tapMenu(int x, int y) {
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
    if (rv::twoPlayers(match_)) return colour == rv::Black ? "BLACK" : "WHITE";
    return colour == match_.you ? "YOU" : "COMPUTER";
  }

  void status(char* out, size_t size) const {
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
    const rv::Board& b = match_.board;
    const lay::Board g = lay::board(match_.side);
    const bool over = rv::finished(match_);

    const int f = lay::kFrame;
    drawRectOutline(frame, g.left - f, g.top - f, g.span() + 2 * f, g.span() + 2 * f, f);
    for (int square = 0; square < g.side * g.side; ++square) {
      const int left = g.left + (square % g.side) * g.cell;
      const int top = g.top + (square / g.side) * g.cell;
      drawRectOutline(frame, left, top, g.cell + 1, g.cell + 1, ui::HAIRLINE);
    }

    const int radius = g.cell / 2 - 6;
    const bool dots = record_.options.dots == 0 && !over && !rv::computerToMove(match_);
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
    }

    // Each side's stone, name and count, the side to move underlined.
    for (int i = 0; i < 2; ++i) {
      const uint8_t colour = i == 0 ? rv::Black : rv::White;
      const rv::Rect r = lay::scoreHalf(i);
      const int box = r.h - 8;
      stone(frame, r.x + 18, r.y + box / 2, 16, colour);
      ui::drawTextLeft(frame, Font::Size14, r.x + 44, r.y, box, sideName(colour));
      char count[8];
      snprintf(count, sizeof(count), "%d", b.count(colour));
      const int cap = capHeight(Font::Size30);
      drawText(frame, Font::Size30, r.x + r.w - 4, r.y + (box - cap) / 2 + cap, count, Align::Right);
      if (!over && b.turn == colour) fillRect(frame, r.x, r.y + r.h - 4, r.w, 4, true);
    }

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

    const rv::Rect u = lay::undoPill();
    if (rv::canUndo(match_)) {
      ui::drawPill(frame, u.x, u.y, u.w, "UNDO", false);
    } else {
      ui::drawDimmedPill(frame, u.x, u.y, u.w, "UNDO");
    }
    const rv::Rect n = lay::newGamePill();
    ui::drawPill(frame, n.x, n.y, n.w, over ? "PLAY AGAIN" : "NEW GAME", true);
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
