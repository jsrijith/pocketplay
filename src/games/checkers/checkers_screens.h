#pragma once

#include <cstdint>

#include "checkers_rules.h"

// Checkers' screens, after CrossPlay's CheckersScreens.cpp, in PocketPlay's design.
// Each tappable thing has one function that says where it is, used by both the
// drawing and the tap.
namespace checkui {

// --- The board ---

struct BoardModel {
  const checkers::Game* game = nullptr;
  uint8_t seat = checkers::kLight;  // drawn from this side's end
  bool yourTurn = true;
  bool mustTake = false;
  uint64_t movable = 0;  // pieces with a move, marked while nothing is in hand
  int picked = -1;       // the square in hand, or -1
  const uint8_t* destinations = nullptr;
  const uint64_t* takenMasks = nullptr;  // what each landing takes
  int destinationCount = 0;
  int yourPieces = checkers::kMen;
  int theirPieces = checkers::kMen;
};

void drawBoard(uint8_t* frame, const BoardModel& model);

// The square under (x, y), as the rules number it, or -1. Takes the seat, because
// the board is drawn from the playing side's end.
int squareAt(int x, int y, uint8_t seat);

// --- The menu ---

struct MenuModel {
  bool inProgress = false;  // RESUME and NEW GAME, rather than PLAY
  const char* notice = nullptr;
  bool hasHistory = false;
  int wins = 0;
  int losses = 0;
  int draws = 0;
  uint8_t lastOutcome = 2;  // 0 you won, 1 they won, 2 a draw
  int lastYourPieces = 0;
  int lastTheirPieces = 0;
  const uint8_t* lastCells = nullptr;  // turned so your pieces are at the bottom
};

enum class MenuTap : uint8_t { Nothing, Play, Resume, NewGame, Nearby, HowTo };

void drawMenu(uint8_t* frame, const MenuModel& model);
MenuTap menuTapAt(const MenuModel& model, int x, int y);

// --- How to play ---

int howToPages();
void drawHowTo(uint8_t* frame, int page);
bool isOnHowToNext(int x, int y);

// --- The result ---

struct ResultModel {
  checkers::Outcome outcome = checkers::Outcome::Draw;
  uint8_t seat = checkers::kLight;
  int yourPieces = 0;
  int theirPieces = 0;
  const checkers::Game* game = nullptr;  // the final position
};

enum class ResultTap : uint8_t { Nothing, Again, Done };

const char* resultHeadline(checkers::Outcome outcome, uint8_t seat);
void drawResult(uint8_t* frame, const ResultModel& model);
ResultTap resultTapAt(int x, int y);

}  // namespace checkui
