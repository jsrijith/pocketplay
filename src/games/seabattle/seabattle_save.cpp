#include "seabattle_save.h"

#include "seabattle_link.h"

namespace bship {

namespace {

void put16(uint8_t* out, int value) {
  out[0] = static_cast<uint8_t>(value & 0xFF);
  out[1] = static_cast<uint8_t>((value >> 8) & 0xFF);
}

int get16(const uint8_t* in) { return in[0] | (in[1] << 8); }

void packSide(const Side& side, uint8_t* out) {
  for (int i = 0; i < kShipCount; ++i) {
    out[2 * i] = side.fleet.ships[i].bow;
    out[2 * i + 1] = side.fleet.ships[i].horizontal;
  }
  for (int i = 0; i < kShotBytes; ++i) out[2 * kShipCount + i] = side.shots[i];
  out[2 * kShipCount + kShotBytes] = side.placed;
}

void unpackSide(const uint8_t* in, Side& side) {
  for (int i = 0; i < kShipCount; ++i) {
    side.fleet.ships[i].bow = in[2 * i];
    side.fleet.ships[i].horizontal = in[2 * i + 1];
  }
  for (int i = 0; i < kShotBytes; ++i) side.shots[i] = in[2 * kShipCount + i];
  side.placed = in[2 * kShipCount + kShotBytes];
}

}  // namespace

void packGame(const Game& game, uint8_t* out) {
  packSide(game.side[0], out);
  packSide(game.side[1], out + SIDE_BYTES);
  out[2 * SIDE_BYTES] = game.turn;
  out[2 * SIDE_BYTES + 1] = game.lastShot;
}

bool unpackGame(const uint8_t* data, size_t size, Game& game) {
  if (size != GAME_BYTES) return false;
  Game loaded;
  unpackSide(data, loaded.side[0]);
  unpackSide(data + SIDE_BYTES, loaded.side[1]);
  loaded.turn = data[2 * SIDE_BYTES];
  loaded.lastShot = data[2 * SIDE_BYTES + 1];
  if (!validPlayedGame(loaded) || over(loaded)) return false;
  game = loaded;
  return true;
}

void packRecord(const Record& record, uint8_t* out) {
  put16(out, record.played);
  put16(out + 2, record.won);
  put16(out + 4, record.streak);
  out[6] = record.hasLast ? 1 : 0;
  packSide(record.last, out + 7);
}

bool unpackRecord(const uint8_t* data, size_t size, Record& record) {
  if (size != RECORD_BYTES || data[6] > 1) return false;
  Record loaded;
  loaded.played = get16(data);
  loaded.won = get16(data + 2);
  loaded.streak = get16(data + 4);
  loaded.hasLast = data[6] == 1;
  unpackSide(data + 7, loaded.last);
  if (loaded.won > loaded.played || loaded.streak > loaded.won) return false;
  if (loaded.hasLast && (loaded.last.placed != 1 || !validFleet(loaded.last.fleet) || !validShots(loaded.last))) return false;
  record = loaded;
  return true;
}

}  // namespace bship
