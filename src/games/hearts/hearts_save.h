#pragma once

#include <cstddef>
#include <cstdint>

#include "hearts_rules.h"

// Hearts' saves as bytes. No screen or card code, so tests/hearts/ can check
// them. A card is one byte as core/cards.h encodes it (suit << 4 | rank, never
// face up), and 0xFF is no card.
namespace hearts {

// The game in play, in the save named "hearts", written after every card and
// erased when the game ends. Numbers of two bytes are high byte first.
//
//   [0..55]     each seat's hand, South, West, North, East: its count, then 13 card bytes
//   [56..61]    the trick: the card each seat has played, its leader, how many are down
//   [62..69]    each seat's running total, two bytes
//   [70..73]    points each seat has taken this hand
//   [74..77]    tricks each seat has won this hand
//   [78..81]    each seat's shown voids, one bit per suit (clubs bit 0 .. hearts bit 3)
//   [82..88]    which of the 52 cards have been played, one bit each, card 0 in bit 0 of [82]
//   [89..104]   each seat's three cards to pass, then the four counts
//   [105..120]  the three cards each seat was passed, then the four counts
//   [121]       whose turn
//   [122]       the phase: passing, playing, trick taken or hand over
//   [123]       1 once hearts are broken
//   [124]       tricks swept this hand, 0 to 13
//   [125..126]  the hand number, which picks the pass direction
//   [127..144]  the last hand's result: points taken and scored by each seat, the
//               totals after it (two bytes each), whether it was a moon, and the shooter
//
// unpackGame() refuses anything out of range, then asks the rules whether the
// position could happen at all (isConsistent), so a torn write is never played.
constexpr uint8_t GAME_VERSION = 1;
constexpr size_t GAME_BYTES = 145;

void packGame(const Game& game, uint8_t* out);
bool unpackGame(const uint8_t* data, size_t size, Game& game);

// The record, in the save named "hearts-record": games played and won, the best
// place, which opponents you chose, and the last finished game's totals for the
// menu.
//
//   [0..1]    games finished
//   [2..3]    games won (finished first, a tie for first included)
//   [4]       best place, 1 to 4, or 0 before any game is finished
//   [5]       opponents: 0 rookie, 1 sharp
//   [6]       1 once a game has finished, so the totals below mean something
//   [7..14]   that game's final totals, South, West, North, East, two bytes each
constexpr uint8_t RECORD_VERSION = 1;
constexpr size_t RECORD_BYTES = 15;

struct Record {
  int played = 0;
  int won = 0;
  int bestPlace = 0;
  bool sharp = true;
  bool hasLast = false;
  int lastTotal[kSeats] = {};
};

// A finished game, where you came `place` (hearts_table.h's placeOf): counts it,
// and keeps your best place and its totals.
void recordGame(Record& record, const Game& game, int place);

void packRecord(const Record& record, uint8_t* out);
// False for a wrong size, more wins than games, a place past 4, a best place
// without a game, or a setting other than 0 or 1.
bool unpackRecord(const uint8_t* data, size_t size, Record& record);

}  // namespace hearts
