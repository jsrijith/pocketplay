#include "farkle_save.h"

namespace farkle {

namespace {

void put16(uint8_t* out, size_t& at, uint16_t v) {
  out[at++] = static_cast<uint8_t>(v & 0xFF);
  out[at++] = static_cast<uint8_t>(v >> 8);
}

uint16_t get16(const uint8_t* in, size_t& at) {
  const uint16_t v = static_cast<uint16_t>(in[at] | (in[at + 1] << 8));
  at += 2;
  return v;
}

}  // namespace

size_t packGame(const State& s, uint8_t* out) {
  size_t at = 0;
  for (int p = 0; p < kPlayers; p++) put16(out, at, s.score[p]);
  for (int p = 0; p < kPlayers; p++) out[at++] = s.onBoard[p];
  out[at++] = s.turn;
  for (int i = 0; i < kDice; i++) out[at++] = s.dice[i];
  for (int i = 0; i < kDice; i++) out[at++] = s.kept[i];
  out[at++] = s.keptCount;
  out[at++] = s.selected;
  out[at++] = s.phase;
  out[at++] = s.finalTurnBy;
  out[at++] = s.winner;
  out[at++] = s.hotDice;
  put16(out, at, s.turnPoints);
  put16(out, at, s.lastTurn);
  return at;
}

bool unpackGame(uint8_t version, const uint8_t* in, size_t size, State& state) {
  if (version != GAME_VERSION || size != GAME_BYTES) return false;
  State s{};
  size_t at = 0;
  for (int p = 0; p < kPlayers; p++) s.score[p] = get16(in, at);
  for (int p = 0; p < kPlayers; p++) s.onBoard[p] = in[at++];
  s.turn = in[at++];
  for (int i = 0; i < kDice; i++) s.dice[i] = in[at++];
  for (int i = 0; i < kDice; i++) s.kept[i] = in[at++];
  s.keptCount = in[at++];
  s.selected = in[at++];
  s.phase = in[at++];
  s.finalTurnBy = in[at++];
  s.winner = in[at++];
  s.hotDice = in[at++];
  s.turnPoints = get16(in, at);
  s.lastTurn = get16(in, at);
  if (!valid(s)) return false;
  state = s;
  return true;
}

void addGame(Record& r, const State& finished) {
  if (r.games < UINT16_MAX) r.games++;
  if (finished.winner == kDraw) {
    if (r.draws < UINT16_MAX) r.draws++;
    return;
  }
  if (finished.winner >= kPlayers) return;
  if (r.wins[finished.winner] < UINT16_MAX) r.wins[finished.winner]++;
  if (finished.score[finished.winner] > r.bestWin) r.bestWin = finished.score[finished.winner];
}

bool addTurn(Record& r, int banked) {
  if (banked <= r.bestTurn) return false;
  r.bestTurn = static_cast<uint16_t>(banked > kMaxScore ? kMaxScore : banked);
  return true;
}

size_t packRecord(const Record& r, uint8_t* out) {
  size_t at = 0;
  put16(out, at, r.games);
  for (int p = 0; p < kPlayers; p++) put16(out, at, r.wins[p]);
  put16(out, at, r.draws);
  put16(out, at, r.bestTurn);
  put16(out, at, r.bestWin);
  return at;
}

bool unpackRecord(uint8_t version, const uint8_t* in, size_t size, Record& record) {
  if (version != RECORD_VERSION || size != RECORD_BYTES) return false;
  Record r;
  size_t at = 0;
  r.games = get16(in, at);
  for (int p = 0; p < kPlayers; p++) r.wins[p] = get16(in, at);
  r.draws = get16(in, at);
  r.bestTurn = get16(in, at);
  r.bestWin = get16(in, at);
  if (r.wins[0] + r.wins[1] + r.draws > r.games || r.bestTurn > kMaxScore || r.bestWin > kMaxScore) return false;
  record = r;
  return true;
}

}  // namespace farkle
