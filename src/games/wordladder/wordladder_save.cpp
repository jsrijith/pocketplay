#include "wordladder_save.h"

namespace wordladder {

std::vector<uint8_t> pack(const State& state) {
  std::vector<uint8_t> out;
  out.push_back(SAVE_VERSION);
  out.push_back(static_cast<uint8_t>(state.index & 0xFF));
  out.push_back(static_cast<uint8_t>(state.index >> 8));
  for (size_t b = 0; b < kSolvedBytes; b++) {
    uint8_t byte = 0;
    for (size_t bit = 0; bit < 8; bit++) {
      const size_t k = 8 * b + bit;
      if (k < static_cast<size_t>(kPuzzleCount) && state.solved.test(k)) byte |= static_cast<uint8_t>(1u << bit);
    }
    out.push_back(byte);
  }
  const Ladder& l = state.ladder;
  const size_t n = l.steps.size();
  out.push_back(static_cast<uint8_t>(n));
  out.push_back(l.solved ? 1 : 0);
  for (size_t b = 0; b < (n + 7) / 8; b++) out.push_back(static_cast<uint8_t>(l.hinted >> (8 * b)));
  for (const std::string& w : l.steps) {
    for (char c : w) out.push_back(static_cast<uint8_t>(c));
  }
  return out;
}

namespace {

// The ladder on screen from the bytes at `at`, checked against its puzzle.
bool readLadder(const uint8_t* in, size_t size, size_t& at, int index, Ladder& l) {
  if (size - at < 2) return false;
  const size_t n = in[at];
  const uint8_t solved = in[at + 1];
  at += 2;
  if (n > static_cast<size_t>(kMaxSteps) || solved > 1) return false;
  const size_t hintBytes = (n + 7) / 8;
  if (size - at < hintBytes) return false;
  uint64_t hinted = 0;
  for (size_t b = 0; b < hintBytes; b++) hinted |= static_cast<uint64_t>(in[at + b]) << (8 * b);
  at += hintBytes;
  // The bits past the last step must be clear, so a save is read only one way.
  if (n < 64 && (hinted >> n) != 0) return false;

  start(l, puzzleAt(index));
  const size_t len = l.puzzle.length;
  if (size - at < n * len) return false;
  std::string last = l.puzzle.start;
  for (size_t i = 0; i < n; i++) {
    std::string w(reinterpret_cast<const char*>(in + at), len);
    at += len;
    for (char c : w) {
      if (c < 'a' || c > 'z') return false;
    }
    if (!isWord(w) || !oneApart(last, w) || inLadder(l, w)) return false;
    // Nothing is played after the target.
    if (w == l.puzzle.target && i + 1 != n) return false;
    l.steps.push_back(w);
    last = w;
  }
  l.hinted = hinted;
  l.solved = solved == 1;
  if (l.solved != (n > 0 && last == l.puzzle.target)) return false;
  l.pos = firstOpen(l);
  return true;
}

}  // namespace

bool unpack(const uint8_t* in, size_t size, State& state) {
  if (size < 3 + kSolvedBytes || in[0] != SAVE_VERSION) return false;
  const int index = in[1] | (in[2] << 8);
  if (index >= kPuzzleCount) return false;
  size_t at = 3;
  std::bitset<kPuzzleCount> solved;
  for (size_t b = 0; b < kSolvedBytes; b++, at++) {
    for (size_t bit = 0; bit < 8; bit++) {
      if (((in[at] >> bit) & 1) == 0) continue;
      const size_t k = 8 * b + bit;
      if (k >= static_cast<size_t>(kPuzzleCount)) return false;
      solved.set(k);
    }
  }
  Ladder ladder;
  if (!readLadder(in, size, at, index, ladder) || at != size) return false;
  if (ladder.solved && !solved.test(static_cast<size_t>(index))) return false;
  state.index = index;
  state.solved = solved;
  state.ladder = std::move(ladder);
  state.mode = Mode::Board;
  state.message = state.ladder.solved ? Message::Solved : Message::Help;
  state.word.clear();
  return true;
}

}  // namespace wordladder
