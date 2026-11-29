// Sea Battle, ported from CrossPlay's BattleshipActivity.cpp: set your fleet down,
// then take turns firing at the other's, against the computer's gunner or another
// device nearby.
#include "seabattle.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>
#include <cstring>

#include "core/link/match.h"
#include "core/link/name.h"
#include "core/storage.h"
#include "seabattle_icon.h"
#include "seabattle_link.h"
#include "seabattle_rules.h"
#include "seabattle_save.h"
#include "seabattle_screens.h"
#include "ui/link/link_screens.h"
#include "ui/ui.h"

namespace {

// The whole game is sent with each move, as CrossPlay sends it, so the two can play.
static_assert(sizeof(bship::Game) == 50, "bship::Game is sent over the link: it must stay CrossPlay's for GameId::Battleship");

constexpr const char* GAME_FILE = "seabattle";
constexpr const char* RECORD_FILE = "seabattle-record";
constexpr int MAX_TALLY = 0xFFFF;  // the record keeps each count in two bytes

constexpr const char* TAP_A_SHIP = "TAP A SHIP TO MOVE IT";

// One game and everything about it that isn't shared: your fleet while you arrange
// it (it lives outside the game, so a state from the other device can't wipe it),
// which side is yours, what's held or aimed at, and the line saying what happened.
struct Session {
  bship::Game game;
  bship::Fleet fleet;
  int side = 0;
  bool committed = false;  // READY tapped
  bool recorded = false;   // this game's ending is in the record
  int selected = -1;
  int aim = -1;
  char report[48] = {};
};

enum class View : uint8_t { Menu, Place, Board };

class SeaBattle final : public Game, public linkplay::MatchHost {
 public:
  const char* name() const override { return "SEA BATTLE"; }
  const uint8_t* icon() const override { return seabattleIcon::ICON; }

  // The menu every time, as in CrossPlay, with a game in play offered as RESUME.
  void open() override {
    if (!loaded_) {
      seed_ = esp_random();
      loadGame();
      loadRecord();
      loaded_ = true;
    }
    view_ = View::Menu;
    notice_ = nullptr;
  }

  TapResult onTap(int x, int y) override {
    if (match_.ownsScreen()) return tapMatchScreen(x, y);
    if (ui::isOnBack(x, y)) {
      if (match_.active()) {
        match_.leave();  // tells them, and onLinkEnded() goes back to the menu
        return TapResult::RedrawFull;
      }
      if (view_ == View::Menu) return TapResult::Leave;
      // Setting up isn't kept: a half-arranged fleet isn't a game. A game in play is
      // saved already, and offered as RESUME.
      if (view_ == View::Place) bship::reset(solo_.game);
      view_ = View::Menu;
      return TapResult::Redraw;
    }
    switch (view_) {
      case View::Menu:
        return tapMenu(x, y);
      case View::Place:
        return tapPlace(x, y);
      case View::Board:
        return tapBoard(x, y);
    }
    return TapResult::Nothing;
  }

  // The computer's shot, one per call, so the repaint showing yours lands before it
  // fires, as CrossPlay defers it a pass. Nearby, the fleet goes over the moment the
  // turn allows it.
  bool update() override {
    if (match_.active()) {
      const bool changed = match_.update(millis());
      return sendFleetIfReady() || changed;
    }
    Session& s = solo_;
    if (view_ != View::Board || !bship::bothPlaced(s.game) || bship::over(s.game)) return false;
    if ((s.game.turn & 1) == s.side) return false;
    const int cell = bship::chooseShot(s.game.side[s.side], seed_);
    if (cell < 0 || !bship::fire(s.game, cell)) return false;
    reportShot(s, true);
    if (bship::over(s.game)) finish(s);
    persist();
    return true;
  }

  // Looking for a player, or a match going on.
  bool busy() const override { return match_.keepAwake(); }

  void draw(uint8_t* frame) override {
    if (match_.ownsScreen()) {
      const bship::Game& game = net_.game;
      const char* headline = bship::over(game) ? (bship::winner(game) == net_.side ? "YOU WIN" : "THEY WIN") : "SEA BATTLE";
      linkui::draw(frame, match_, name(), headline);
      return;
    }
    drawScreen(frame);
    // So the finished board is held on screen from when it was drawn.
    if (match_.active()) match_.notePainted(millis());
  }

  bool saveFailed() const override { return gameFailed_ || recordFailed_; }

  void retrySave() override {
    if (gameFailed_) persist();
    if (recordFailed_) saveRecord();
  }

  // --- linkplay::MatchHost ---

  // Side 0 sets up and fires first, so whoever moves first takes it (see
  // nextSide()). Both start arranging a fleet straight away.
  void onMatchStart(bool goesFirst) override {
    const int side = bship::nextSide(net_.game, net_.side, goesFirst);
    beginPlacement(net_);
    net_.side = side;
  }

  // Kept only if it's our game with one move of theirs added, so a damaged or
  // foreign packet can't put an impossible board on screen.
  bool takeOpponentState() override {
    bship::Game incoming;
    if (!play_.takeOpponent(incoming)) return false;
    if (!bship::isNextMove(net_.game, incoming, net_.side ^ 1)) {
      Serial.println("Sea Battle: a state from the other device didn't check out, so it's ignored");
      return false;
    }
    const bool wasPlacing = !bship::bothPlaced(net_.game);
    net_.game = incoming;
    net_.aim = -1;
    // Their shot, said as theirs. A whole state says nothing about how it was
    // reached, which is why lastShot rides along with it.
    if (net_.game.lastShot != 0) reportShot(net_, true);
    if (wasPlacing && bship::bothPlaced(net_.game)) enterBoard(net_);
    return true;
  }

  bool matchGameOver() const override { return bship::over(net_.game); }

  // The final board stays up, revealed, and the same record as a solo game.
  void onMatchEnded() override {
    finish(net_);
    view_ = View::Board;
  }

  void onLinkEnded() override { view_ = View::Menu; }

 private:
  Session& shown() { return match_.active() ? net_ : solo_; }
  const Session& shown() const { return match_.active() ? net_ : solo_; }

  // Whether the board may be fired on: the rules and, nearby, the link both say it's
  // your turn. Asked before the board is touched, so a shot is never made and then
  // refused.
  bool canAct(const Session& s) const {
    if (!bship::bothPlaced(s.game) || bship::over(s.game) || (s.game.turn & 1) != s.side) return false;
    return !match_.active() || match_.yourTurn();
  }

  bool inProgress() const { return bship::bothPlaced(solo_.game) && !bship::over(solo_.game); }

  void drawScreen(uint8_t* frame) {
    const Session& s = shown();
    switch (view_) {
      case View::Menu: {
        seaui::MenuModel model = menuModel();
        model.notice = notice_;
        model.played = record_.played;
        model.won = record_.won;
        model.streak = record_.streak;
        if (inProgress()) {
          model.picture = &solo_.game.side[1];
        } else if (record_.hasLast) {
          model.picture = &record_.last;
        }
        seaui::drawMenu(frame, model);
        break;
      }
      case View::Place: {
        seaui::PlaceModel model;
        model.fleet = &s.fleet;
        model.selected = s.selected;
        model.report = s.report;
        model.canEdit = !s.committed;
        seaui::drawPlace(frame, model);
        break;
      }
      case View::Board: {
        seaui::BoardModel model;
        model.game = &s.game;
        model.side = s.side;
        model.aim = s.aim;
        model.report = s.report;
        model.canFire = canAct(s) && s.aim >= 0;
        model.yourTurn = canAct(s);
        model.nearby = match_.active();
        seaui::drawBoard(frame, model);
        break;
      }
    }
  }

  seaui::MenuModel menuModel() const {
    seaui::MenuModel model;
    model.inProgress = inProgress();
    return model;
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

  TapResult tapMenu(int x, int y) {
    switch (seaui::menuTapAt(menuModel(), x, y)) {
      case seaui::MenuTap::Nothing:
        return TapResult::Nothing;
      case seaui::MenuTap::Resume:
        solo_.aim = -1;
        solo_.report[0] = '\0';
        view_ = View::Board;
        return TapResult::RedrawFull;
      case seaui::MenuTap::Play:
      case seaui::MenuTap::NewGame:
        beginPlacement(solo_);
        persist();  // erases a game this one replaces
        return TapResult::RedrawFull;
      case seaui::MenuTap::Nearby:
        return startNearby();
    }
    return TapResult::Nothing;
  }

  // Your own game stays saved as it is, and is offered again when the match ends.
  TapResult startNearby() {
    bship::reset(net_.game);
    net_.side = 0;
    if (!match_.enter(linkplay::GameId::Battleship, linkplay::deviceName())) {
      notice_ = "THE RADIO WOULDN'T START. TRY AGAIN.";
      return TapResult::Redraw;
    }
    notice_ = nullptr;
    return TapResult::Redraw;
  }

  // --- Setting up ---

  void beginPlacement(Session& s) {
    bship::reset(s.game);
    bship::randomFleet(s.fleet, seed_);
    s.side = 0;
    s.committed = false;
    s.recorded = false;
    s.selected = -1;
    s.aim = -1;
    snprintf(s.report, sizeof(s.report), "%s", TAP_A_SHIP);
    view_ = View::Place;
  }

  TapResult tapPlace(int x, int y) {
    Session& s = shown();
    if (s.committed) return TapResult::Nothing;
    if (seaui::isOnShuffle(x, y)) {
      bship::randomFleet(s.fleet, seed_);
      s.selected = -1;
      snprintf(s.report, sizeof(s.report), "%s", TAP_A_SHIP);
      return TapResult::Redraw;
    }
    if (seaui::isOnReady(x, y)) return commitFleet(s);
    const int cell = seaui::placeCellAt(x, y);
    if (cell >= 0) return tapPlaceCell(s, cell);
    // Picking a ship by name is the same act as picking it up off the grid.
    const int row = seaui::placeRosterRowAt(x, y);
    if (row >= 0) return selectShip(s, row);
    return TapResult::Nothing;
  }

  TapResult tapPlaceCell(Session& s, int cell) {
    const int ship = bship::shipAt(s.fleet, cell);
    if (ship >= 0) return ship == s.selected ? rotateSelected(s) : selectShip(s, ship);
    if (s.selected < 0) return say(s, TAP_A_SHIP);
    // The tapped cell is where the bow goes; the ship runs right or down from it.
    bship::Ship candidate = s.fleet.ships[s.selected];
    candidate.bow = static_cast<uint8_t>(cell);
    if (!bship::canPlace(s.fleet, s.selected, candidate)) return say(s, "IT WILL NOT FIT THERE");
    s.fleet.ships[s.selected] = candidate;
    snprintf(s.report, sizeof(s.report), "TAP A CELL, OR IT AGAIN TO TURN");
    return TapResult::Redraw;
  }

  TapResult selectShip(Session& s, int ship) {
    if (ship == s.selected) return TapResult::Nothing;
    s.selected = ship;
    snprintf(s.report, sizeof(s.report), "TAP A CELL, OR THE SHIP TO TURN");
    return TapResult::Redraw;
  }

  // Sets the line, or changes nothing if it already says so.
  TapResult say(Session& s, const char* text) {
    if (strcmp(s.report, text) == 0) return TapResult::Nothing;
    snprintf(s.report, sizeof(s.report), "%s", text);
    return TapResult::Redraw;
  }

  // Turning at an edge would run the ship off the board, so the bow walks back along
  // the new line until it fits, rather than refusing, as CrossPlay does.
  TapResult rotateSelected(Session& s) {
    const bship::Ship current = s.fleet.ships[s.selected];
    bship::Ship candidate = current;
    candidate.horizontal = static_cast<uint8_t>(current.horizontal != 0 ? 0 : 1);
    if (bship::canPlace(s.fleet, s.selected, candidate)) {
      s.fleet.ships[s.selected] = candidate;
      return TapResult::Redraw;
    }
    const int length = bship::kShipLength[s.selected];
    for (int back = 1; back < length; ++back) {
      const int row = bship::rowOf(current.bow) - (candidate.horizontal != 0 ? 0 : back);
      const int col = bship::colOf(current.bow) - (candidate.horizontal != 0 ? back : 0);
      if (row < 0 || col < 0) break;
      bship::Ship shifted = candidate;
      shifted.bow = static_cast<uint8_t>(bship::cellOf(row, col));
      if (!bship::canPlace(s.fleet, s.selected, shifted)) continue;
      s.fleet.ships[s.selected] = shifted;
      return TapResult::Redraw;
    }
    return say(s, "IT WILL NOT TURN THERE");
  }

  // The one way out of setting up. Alone, the computer sets its fleet down in the same
  // moment and play begins. Nearby, the fleet goes over once it's your turn.
  TapResult commitFleet(Session& s) {
    s.committed = true;
    s.selected = -1;
    if (match_.active()) {
      snprintf(s.report, sizeof(s.report), "WAITING FOR THEM");
      sendFleetIfReady();
      return TapResult::Redraw;
    }
    bship::Fleet theirs;
    bship::randomFleet(theirs, seed_);
    if (!bship::place(s.game, s.side, s.fleet) || !bship::place(s.game, s.side ^ 1, theirs)) {
      Serial.println("Sea Battle: the rules refused a fleet");
      s.committed = false;
      return TapResult::Nothing;
    }
    enterBoard(s);
    persist();
    return TapResult::RedrawFull;
  }

  // Nearby, both arrange at once but the link takes turns, so setting up is two
  // moves: whoever goes first sends their fleet, the other answers with theirs.
  bool sendFleetIfReady() {
    Session& s = net_;
    if (!s.committed || s.game.side[s.side].placed != 0 || !match_.yourTurn()) return false;
    if ((s.game.turn & 1) != s.side) return false;
    bship::Game after = s.game;
    if (!bship::place(after, s.side, s.fleet) || !play_.play(after)) return false;
    s.game = after;
    if (bship::bothPlaced(s.game)) enterBoard(s);
    return true;
  }

  void enterBoard(Session& s) {
    view_ = View::Board;
    s.aim = -1;
    snprintf(s.report, sizeof(s.report), "%s", match_.active() ? "BOTH FLEETS ARE SET" : "YOUR MOVE");
  }

  // --- Playing ---

  TapResult tapBoard(int x, int y) {
    Session& s = shown();
    if (bship::over(s.game)) {
      if (!seaui::isOnCapsule(x, y)) return TapResult::Nothing;
      if (match_.active()) {
        match_.proposeRematch();
        return TapResult::Redraw;
      }
      beginPlacement(solo_);
      return TapResult::RedrawFull;
    }
    if (seaui::isOnCapsule(x, y)) return fire(s);
    const int cell = seaui::targetCellAt(x, y);
    if (cell < 0 || !canAct(s)) return TapResult::Nothing;
    if (bship::shotAt(s.game.side[s.side ^ 1], cell)) return say(s, "ALREADY FIRED THERE");
    // A second tap on the cell aimed at fires, as the capsule does.
    if (cell == s.aim) return fire(s);
    s.aim = cell;
    return TapResult::Redraw;
  }

  TapResult fire(Session& s) {
    if (!canAct(s) || s.aim < 0) return TapResult::Nothing;
    bship::Game after = s.game;
    if (!bship::fire(after, s.aim)) return TapResult::Nothing;
    if (match_.active() && !play_.play(after)) return TapResult::Nothing;  // the link refused it
    s.game = after;
    s.aim = -1;
    reportShot(s, false);
    if (match_.active()) return TapResult::Redraw;
    if (bship::over(s.game)) finish(s);
    persist();
    return bship::over(s.game) ? TapResult::RedrawFull : TapResult::Redraw;
  }

  void reportShot(Session& s, bool theirs) {
    const bship::Game& game = s.game;
    if (game.lastShot == 0) {
      s.report[0] = '\0';
      return;
    }
    char where[4] = {};
    bship::cellName(game.lastShot - 1, where);
    const int sank = bship::lastShotSank(game);
    const bool hit = bship::lastShotHit(game);
    if (theirs) {
      if (sank >= 0) {
        snprintf(s.report, sizeof(s.report), "THEY SANK YOUR %s", bship::shipName(sank));
      } else {
        snprintf(s.report, sizeof(s.report), hit ? "THEY HIT YOU AT %s" : "THEY MISSED AT %s", where);
      }
      return;
    }
    if (sank >= 0) {
      snprintf(s.report, sizeof(s.report), "YOU SANK THEIR %s", bship::shipName(sank));
    } else {
      snprintf(s.report, sizeof(s.report), hit ? "%s: HIT" : "%s: MISS", where);
    }
  }

  // Counted once a game, solo or nearby, and the result replaces the last shot's line.
  void finish(Session& s) {
    if (s.recorded || !bship::over(s.game)) return;
    s.recorded = true;
    const bool mine = bship::winner(s.game) == s.side;
    if (record_.played < MAX_TALLY) ++record_.played;
    if (mine) {
      if (record_.won < MAX_TALLY) ++record_.won;
      if (record_.streak < MAX_TALLY) ++record_.streak;
    } else {
      record_.streak = 0;
    }
    record_.hasLast = true;
    record_.last = s.game.side[s.side ^ 1];
    const int loser = mine ? s.side ^ 1 : s.side;
    snprintf(s.report, sizeof(s.report), mine ? "YOU WIN IN %d SHOTS" : "THEY WIN IN %d SHOTS",
             bship::shotsTaken(s.game.side[loser]));
    saveRecord();
  }

  // --- Saving ---

  // Only the solo game, once both fleets are set, and erased once it's won.
  void persist() {
    if (!storage::ready()) return;
    if (!inProgress()) {
      gameFailed_ = !storage::erase(GAME_FILE);
      return;
    }
    uint8_t data[bship::GAME_BYTES];
    bship::packGame(solo_.game, data);
    gameFailed_ = !storage::save(GAME_FILE, bship::GAME_VERSION, data, sizeof(data));
  }

  void loadGame() {
    if (!storage::ready()) return;
    uint8_t data[bship::GAME_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(GAME_FILE, version, data, sizeof(data), size)) return;
    if (version != bship::GAME_VERSION || !bship::unpackGame(data, size, solo_.game)) {
      Serial.println("Sea Battle: the game didn't check out, so it's set aside");
      return;
    }
    solo_.side = 0;
    solo_.committed = true;
  }

  void saveRecord() {
    if (!storage::ready()) return;
    uint8_t data[bship::RECORD_BYTES];
    bship::packRecord(record_, data);
    recordFailed_ = !storage::save(RECORD_FILE, bship::RECORD_VERSION, data, sizeof(data));
  }

  void loadRecord() {
    if (!storage::ready()) return;
    uint8_t data[bship::RECORD_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(RECORD_FILE, version, data, sizeof(data), size)) return;
    if (version != bship::RECORD_VERSION || !bship::unpackRecord(data, size, record_)) {
      Serial.println("Sea Battle: the record didn't check out, so it starts again");
    }
  }

  Session solo_;
  View view_ = View::Menu;
  bool loaded_ = false;
  uint32_t seed_ = 1;
  bship::Record record_;
  const char* notice_ = nullptr;
  bool gameFailed_ = false;
  bool recordFailed_ = false;

  // Nearby: the game both devices share. A match isn't saved; your own game above
  // stays as it was.
  Session net_;
  linkplay::Play<bship::Game> play_;
  linkplay::Match match_{play_, *this};
};

SeaBattle instance;

}  // namespace

Game& seaBattleGame() { return instance; }
