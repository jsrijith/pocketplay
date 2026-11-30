#pragma once

#include <cstddef>
#include <cstdint>

#include "farkle_flow.h"

// Farkle as bytes, with no screen or card: the game in play, value by value, and the record of
// games played. A game that unpacks is also checked with valid(), so a damaged save falls back
// to no game rather than a half-restored one.
namespace farkle {

constexpr uint8_t GAME_VERSION = 1;
constexpr size_t GAME_BYTES = 29;

size_t packGame(const State& state, uint8_t* out);
bool unpackGame(uint8_t version, const uint8_t* in, size_t size, State& state);

struct Record {
  uint16_t games = 0;
  uint16_t wins[kPlayers] = {};
  uint16_t draws = 0;
  uint16_t bestTurn = 0;  // the most banked in one turn
  uint16_t bestWin = 0;   // the highest winning score
};

// A finished game counted: who won, and the scores.
void addGame(Record& record, const State& finished);
// A bank counted towards the best turn. True if it's a new best.
bool addTurn(Record& record, int banked);

constexpr uint8_t RECORD_VERSION = 1;
constexpr size_t RECORD_BYTES = 12;

size_t packRecord(const Record& record, uint8_t* out);
bool unpackRecord(uint8_t version, const uint8_t* in, size_t size, Record& record);

}  // namespace farkle
