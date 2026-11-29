#pragma once

#include <cstdint>

#include "seabattle_rules.h"

// Sea Battle's screens, after CrossPlay's BattleshipActivity.cpp and
// BattleshipScreens.cpp, in PocketPlay's design. Each grid's geometry is one
// function, used by both the drawing and the tap, so the two can't drift apart.
namespace seaui {

// --- Playing: their water, big, the only thing you tap, and your fleet, small ---

struct BoardModel {
  const bship::Game* game = nullptr;
  int side = 0;          // which half of the game is yours
  int aim = -1;          // the cell aimed at, or -1
  const char* report = "";
  bool canFire = false;  // aimed, and your turn
  bool yourTurn = false;
  bool nearby = false;   // their turn says THEIR MOVE rather than INCOMING
};

void drawBoard(uint8_t* frame, const BoardModel& model);
int targetCellAt(int x, int y);  // a cell of their water, or -1
bool isOnCapsule(int x, int y);  // FIRE, or PLAY AGAIN

// --- Setting up: your fleet, a roster of the five ships, SHUFFLE and READY ---

struct PlaceModel {
  const bship::Fleet* fleet = nullptr;
  int selected = -1;
  const char* report = "";
  bool canEdit = true;  // false once READY is sent, while waiting for the other player
};

void drawPlace(uint8_t* frame, const PlaceModel& model);
int placeCellAt(int x, int y);       // a cell of the grid, or -1
int placeRosterRowAt(int x, int y);  // a ship in the roster, or -1
bool isOnShuffle(int x, int y);
bool isOnReady(int x, int y);

// --- The menu ---

struct MenuModel {
  bool inProgress = false;  // RESUME and NEW GAME, rather than PLAY
  const char* notice = nullptr;
  int played = 0;
  int won = 0;
  int streak = 0;
  // Your shots at them, from the game you'd go back to or the last one finished,
  // or nullptr before any.
  const bship::Side* picture = nullptr;
};

enum class MenuTap : uint8_t { Nothing, Play, Resume, NewGame, Nearby };

void drawMenu(uint8_t* frame, const MenuModel& model);
MenuTap menuTapAt(const MenuModel& model, int x, int y);

}  // namespace seaui
