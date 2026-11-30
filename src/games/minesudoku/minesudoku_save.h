#pragma once

#include <cstddef>
#include <cstdint>

#include "minesudoku_rules.h"

// Mine Sudoku as bytes, with no screen or card: the level and volume you're on, your place in
// every level and volume, and the marks on the board, 2 bits a square. The board is the puzzle
// at your place in the current level and volume. The solved marks are a blob of their own: 900
// bytes is more than a save holds.
namespace minesudoku {

struct Saved {
  uint8_t level = 0;
  uint8_t volume = 0;
  uint16_t place[kLevels][kVolumes] = {};  // each one's puzzle, from 0
  Board board;
};

constexpr uint8_t SAVE_VERSION = 2;
constexpr size_t kMarkBytes = (kCells * 2 + 7) / 8;  // 21
constexpr size_t kPlaceBytes = kLevels * kVolumes * 2;
constexpr size_t SAVE_BYTES = 2 + kPlaceBytes + kMarkBytes;

size_t pack(const Saved& saved, uint8_t* out);

// False, leaving `saved` alone, unless the version is known and every value is in range. A place
// past a file's end is caught when the file is read.
bool unpack(uint8_t version, const uint8_t* in, size_t size, Saved& saved);

// The solved blob: a version byte, then the bits.
constexpr uint8_t SOLVED_VERSION = 1;
constexpr size_t SOLVED_BYTES = 1 + kSolvedBytes;

size_t packSolved(const Solved& solved, uint8_t* out);
bool unpackSolved(const uint8_t* in, size_t size, Solved& solved);

}  // namespace minesudoku
