// Hearts against three computer players, ported from CrossPlay's HeartsActivity.cpp.
// Drawn in landscape, as CrossPlay draws it, because four seats and a hand of
// thirteen want the width.
#include "hearts.h"

#include <Arduino.h>
#include <esp_random.h>

#include "core/storage.h"
#include "hearts_icon.h"
#include "hearts_rules.h"
#include "hearts_save.h"
#include "hearts_screens.h"
#include "hearts_table.h"
#include "ui/ui.h"

namespace {

namespace hui = heartsui;
using hearts::Phase;
using hearts::Seat;

constexpr const char* GAME_FILE = "hearts";
constexpr const char* RECORD_FILE = "hearts-record";

const char* seatName(Seat seat) {
  static const char* const NAMES[hearts::kSeats] = {"YOU", "WEST", "NORTH", "EAST"};
  return NAMES[hearts::seatIndex(seat)];
}

class Hearts final : public Game {
 public:
  const char* name() const override { return "HEARTS"; }
  const uint8_t* icon() const override { return heartsIcon::ICON; }
  bool landscape() const override { return true; }

  // The menu every time, with the game in play offered as RESUME.
  void open() override {
    if (!loaded_) {
      loadRecord();
      loadGame();
      loaded_ = true;
    }
    view_ = View::Menu;
    confirmingNew_ = false;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) return back();
    switch (view_) {
      case View::Menu:
        return tapMenu(x, y);
      case View::HowTo:
        return tapHowTo(x, y);
      case View::Table:
        return scoring() ? tapScore(x, y) : tapBoard(x, y);
    }
    return TapResult::Nothing;
  }

  // The rules' pages on the side buttons.
  TapResult onUpPressed() override { return turnPage(-1); }
  TapResult onDownPressed() override { return turnPage(1); }

  // The computer players, one card or one sweep per call, each on its beat.
  bool update() override {
    if (view_ != View::Table || !hasGame_) return false;
    if (!table_.step(millis())) return false;
    if (table_.game.phase == Phase::GameOver) {
      hearts::recordGame(record_, table_.game, hearts::placeOf(table_.game, Seat::South));
      saveRecord();
      hasGame_ = false;
    }
    persist();
    return true;
  }

  void draw(uint8_t* frame) override {
    switch (view_) {
      case View::Menu:
        hui::drawMenu(frame, menuModel());
        return;
      case View::HowTo:
        hui::drawHowTo(frame, howToPage_);
        return;
      case View::Table:
        if (scoring()) {
          hui::ScoreModel model;
          model.game = &table_.game;
          fillSeats(model.seats);
          model.gameOver = table_.game.phase == Phase::GameOver;
          hui::drawScore(frame, model);
        } else {
          char status[64];
          char note[48];
          const hui::BoardModel model = boardModel(status, sizeof(status), note, sizeof(note));
          hui::layoutBoard(model, layout_);
          hui::drawBoard(frame, model, layout_);
        }
        return;
    }
  }

  bool saveFailed() const override { return gameFailed_ || recordFailed_; }

  void retrySave() override {
    if (gameFailed_) persist();
    if (recordFailed_) saveRecord();
  }

 private:
  enum class View : uint8_t { Menu, HowTo, Table };

  // Between hands and at the end, the table shows the score instead.
  bool scoring() const { return table_.game.phase == Phase::HandOver || table_.game.phase == Phase::GameOver; }

  TapResult back() {
    switch (view_) {
      case View::Menu:
        return TapResult::Leave;
      case View::HowTo:
      case View::Table:
        view_ = View::Menu;
        confirmingNew_ = false;
        return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  hui::MenuModel menuModel() const {
    hui::MenuModel model;
    model.hasSave = hasGame_;
    model.savedHand = table_.game.handNumber + 1;
    model.savedHandDone = table_.game.phase == Phase::HandOver;
    model.confirmingNew = confirmingNew_;
    model.record = record_;
    if (hasGame_) {
      model.hasTotals = true;
      model.totalsLive = true;
      for (int s = 0; s < hearts::kSeats; ++s) model.totals[s] = table_.game.total[s];
    } else if (record_.hasLast) {
      model.hasTotals = true;
      for (int s = 0; s < hearts::kSeats; ++s) model.totals[s] = record_.lastTotal[s];
    }
    return model;
  }

  TapResult tapMenu(int x, int y) {
    switch (hui::menuTapAt(menuModel(), x, y)) {
      case hui::MenuTap::Nothing:
        return TapResult::Nothing;
      case hui::MenuTap::Play:
        confirmingNew_ = false;
        if (!hasGame_) return newGame();
        table_.wait(millis());
        view_ = View::Table;
        return TapResult::RedrawFull;
      case hui::MenuTap::NewGame:
        // Asks once before a game in play is thrown away.
        if (!confirmingNew_) {
          confirmingNew_ = true;
          return TapResult::Redraw;
        }
        confirmingNew_ = false;
        return newGame();
      case hui::MenuTap::Opponents:
        confirmingNew_ = false;
        record_.sharp = !record_.sharp;
        table_.skill = record_.sharp ? hearts::Skill::Sharp : hearts::Skill::Rookie;
        saveRecord();
        return TapResult::Redraw;
      case hui::MenuTap::Rules:
        confirmingNew_ = false;
        howToPage_ = 0;
        view_ = View::HowTo;
        return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  TapResult tapHowTo(int x, int y) {
    if (!hui::howToTapAt(x, y)) return TapResult::Nothing;
    if (howToPage_ + 1 < hui::howToPages()) {
      howToPage_++;
    } else {
      view_ = View::Menu;
    }
    return TapResult::Redraw;
  }

  TapResult turnPage(int by) {
    if (view_ != View::HowTo) return TapResult::Nothing;
    const int page = howToPage_ + by;
    if (page < 0 || page >= hui::howToPages()) return TapResult::Nothing;
    howToPage_ = page;
    return TapResult::Redraw;
  }

  TapResult tapBoard(int x, int y) {
    char status[64];
    char note[48];
    const hui::BoardModel model = boardModel(status, sizeof(status), note, sizeof(note));
    hui::layoutBoard(model, layout_);
    const hui::BoardTap tap = hui::boardTapAt(model, layout_, x, y);
    const unsigned long now = millis();
    switch (tap.hit) {
      case hui::BoardHit::Nothing:
        return TapResult::Nothing;
      case hui::BoardHit::Pass:
        if (!table_.pass(now)) return TapResult::Nothing;
        persist();
        return TapResult::Redraw;
      case hui::BoardHit::HandCard:
        break;
    }
    if (table_.game.phase == Phase::Passing) return table_.pick(tap.index) ? TapResult::Redraw : TapResult::Nothing;

    const hearts::Outcome shown = table_.refusal();
    const hearts::Outcome outcome = table_.play(tap.index, now);
    if (outcome == hearts::Outcome::Played) {
      persist();
      return TapResult::Redraw;
    }
    // A refusal already on screen, refused again, changes nothing.
    if (outcome == hearts::Outcome::Ignored || outcome == shown) return TapResult::Nothing;
    return TapResult::Redraw;
  }

  TapResult tapScore(int x, int y) {
    if (!hui::scoreTapAt(x, y)) return TapResult::Nothing;
    if (table_.game.phase == Phase::GameOver) return newGame();
    if (!table_.nextHand(millis())) return TapResult::Nothing;
    persist();
    return TapResult::Redraw;
  }

  TapResult newGame() {
    // The chip's hardware random numbers, so two deals after a wake differ.
    table_.skill = record_.sharp ? hearts::Skill::Sharp : hearts::Skill::Rookie;
    table_.newGame(esp_random(), millis());
    hasGame_ = true;
    view_ = View::Table;
    persist();
    return TapResult::RedrawFull;
  }

  void fillSeats(hui::SeatView* seats) const {
    const hearts::Game& game = table_.game;
    for (int s = 0; s < hearts::kSeats; ++s) {
      const Seat seat = static_cast<Seat>(s);
      seats[s].name = seatName(seat);
      seats[s].initial = seatName(seat)[0];
      seats[s].total = game.total[s];
      seats[s].taken = game.taken[s];
      // The trick being read counts already, so the rail agrees with the line
      // under the table saying who took it.
      if (game.phase == Phase::TrickTaken && game.trick.winner() == seat) seats[s].taken += game.trick.points();
      seats[s].isTurn = game.phase == Phase::Playing && game.turn == seat;
    }
  }

  hui::BoardModel boardModel(char* status, size_t statusSize, char* note, size_t noteSize) const {
    hui::BoardModel model;
    const hearts::Game& game = table_.game;
    model.game = &game;
    fillSeats(model.seats);
    // A grey card is one the rules would refuse now, whoever's turn it is, and
    // nothing is grey during the pass or while a finished trick is read.
    const hearts::Hand& hand = game.hands[hearts::seatIndex(Seat::South)];
    for (int i = 0; i < hand.count; ++i) {
      model.legal[i] = game.phase == Phase::Passing || game.phase == Phase::TrickTaken ||
                       hearts::isLegalCard(hand, game.trick, game.heartsBroken, game.firstTrick(), hand.at(i));
    }
    model.picked = table_.picked;
    model.canPass = table_.canPass();
    table_.status(status, statusSize);
    table_.note(note, noteSize);
    model.status = status;
    model.note = note;
    return model;
  }

  // --- Saving ---

  void persist() {
    if (!storage::ready()) return;
    if (!hasGame_) {
      gameFailed_ = !storage::erase(GAME_FILE);
      return;
    }
    uint8_t data[hearts::GAME_BYTES];
    hearts::packGame(table_.game, data);
    gameFailed_ = !storage::save(GAME_FILE, hearts::GAME_VERSION, data, sizeof(data));
  }

  void loadGame() {
    if (!storage::ready()) return;
    uint8_t data[hearts::GAME_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(GAME_FILE, version, data, sizeof(data), size)) return;
    hearts::Game game;
    if (version != hearts::GAME_VERSION || !hearts::unpackGame(data, size, game)) {
      Serial.println("Hearts: the save didn't check out, so it's set aside");
      return;
    }
    table_.skill = record_.sharp ? hearts::Skill::Sharp : hearts::Skill::Rookie;
    table_.resume(game, esp_random(), millis());
    hasGame_ = true;
  }

  void loadRecord() {
    if (!storage::ready()) return;
    uint8_t data[hearts::RECORD_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(RECORD_FILE, version, data, sizeof(data), size)) return;
    if (version != hearts::RECORD_VERSION || !hearts::unpackRecord(data, size, record_)) {
      Serial.println("Hearts: the record didn't check out, so it starts again");
      record_ = hearts::Record{};
    }
  }

  void saveRecord() {
    if (!storage::ready()) return;
    uint8_t data[hearts::RECORD_BYTES];
    hearts::packRecord(record_, data);
    recordFailed_ = !storage::save(RECORD_FILE, hearts::RECORD_VERSION, data, sizeof(data));
  }

  hearts::Table table_;
  hearts::Record record_;
  hui::Layout layout_;
  View view_ = View::Menu;
  int howToPage_ = 0;
  bool loaded_ = false;
  bool hasGame_ = false;
  bool confirmingNew_ = false;
  bool gameFailed_ = false;
  bool recordFailed_ = false;
};

Hearts instance;

}  // namespace

Game& heartsGame() { return instance; }
