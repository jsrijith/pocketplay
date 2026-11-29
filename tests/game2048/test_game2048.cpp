// 2048's rules and saves, checked the way touch-licorice-apps' test_2048.py checks the
// Lua: the slide cases, the four directions, game over and win, a random playthrough to
// game over, a new game keeping the best, and save and reload.
#include <cstdio>
#include <cstring>

#include "game2048_rules.h"
#include "game2048_save.h"

using namespace game2048;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

bool same(const uint32_t* a, const uint32_t* b, int n) { return std::memcmp(a, b, n * sizeof(uint32_t)) == 0; }

void testSlideLine() {
  struct Case {
    uint32_t in[4], out[4];
    uint32_t gained;
    bool changed;
  };
  const Case cases[] = {
      {{2, 2, 0, 0}, {4, 0, 0, 0}, 4, true},  {{2, 2, 2, 2}, {4, 4, 0, 0}, 8, true},
      {{2, 0, 2, 4}, {4, 4, 0, 0}, 4, true},  {{4, 2, 2, 0}, {4, 4, 0, 0}, 4, true},
      {{2, 4, 8, 16}, {2, 4, 8, 16}, 0, false}, {{0, 0, 0, 2}, {2, 0, 0, 0}, 0, true},
      {{2, 2, 4, 4}, {4, 8, 0, 0}, 12, true}, {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, false},
      {{4, 4, 4, 0}, {8, 4, 0, 0}, 8, true},
  };
  for (const Case& c : cases) {
    uint32_t line[4];
    std::memcpy(line, c.in, sizeof(line));
    uint32_t gained = 0;
    const bool changed = slideLine(line, gained);
    check(same(line, c.out, 4) && gained == c.gained && changed == c.changed, "a slide_line case from the source");
  }
}

void testSlide() {
  const uint32_t rows[16] = {2, 2, 0, 0, 0, 4, 4, 0, 2, 0, 0, 2, 0, 0, 0, 0};
  const uint32_t cols[16] = {2, 0, 0, 0, 2, 0, 0, 0, 4, 0, 0, 0, 4, 0, 0, 0};
  uint32_t b[16];
  uint32_t gained = 0;

  std::memcpy(b, rows, sizeof(b));
  const uint32_t left[16] = {4, 0, 0, 0, 8, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0};
  check(slide(b, Dir::Left, gained) && same(b, left, 16) && gained == 16, "left");

  std::memcpy(b, rows, sizeof(b));
  gained = 0;
  const uint32_t right[16] = {0, 0, 0, 4, 0, 0, 0, 8, 0, 0, 0, 4, 0, 0, 0, 0};
  check(slide(b, Dir::Right, gained) && same(b, right, 16) && gained == 16, "right");

  std::memcpy(b, cols, sizeof(b));
  gained = 0;
  const uint32_t up[16] = {4, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  check(slide(b, Dir::Up, gained) && same(b, up, 16) && gained == 12, "up");

  std::memcpy(b, cols, sizeof(b));
  gained = 0;
  const uint32_t down[16] = {0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 8, 0, 0, 0};
  check(slide(b, Dir::Down, gained) && same(b, down, 16) && gained == 12, "down");

  const uint32_t stuck[16] = {2, 4, 2, 4, 4, 2, 4, 2, 2, 4, 2, 4, 4, 2, 4, 2};
  std::memcpy(b, stuck, sizeof(b));
  gained = 0;
  check(!slide(b, Dir::Left, gained) && gained == 0, "a board that can't slide left");
}

void testOverAndWon() {
  const uint32_t over[16] = {2, 4, 2, 4, 4, 2, 4, 2, 2, 4, 2, 4, 4, 2, 4, 2};
  const uint32_t pair[16] = {2, 4, 2, 4, 4, 2, 4, 2, 2, 4, 2, 4, 4, 2, 4, 4};
  const uint32_t hole[16] = {2, 4, 2, 4, 4, 2, 4, 2, 2, 4, 2, 4, 4, 2, 4, 0};
  check(gameOver(over), "a full board with no pairs is over");
  check(!gameOver(pair), "a full board with a pair isn't over");
  check(!gameOver(hole), "a board with a hole isn't over");
  uint32_t goal[16] = {};
  goal[15] = 2048;
  uint32_t short_[16];
  for (uint32_t& v : short_) v = 1024;
  check(hasWon(goal) && !hasWon(short_), "2048 wins, 1024s don't");
}

void testNewGame() {
  uint32_t rng = 12345;
  Game game;
  game.best = 500;
  newGame(game, rng);
  int tiles = 0;
  bool small = true;
  for (uint32_t v : game.board) {
    if (v) tiles++;
    if (v != 0 && v != 2 && v != 4) small = false;
  }
  check(tiles == 2 && small && game.score == 0 && game.best == 500 && !game.won && !game.over,
        "a new game has two small tiles, no score, and keeps the best");
}

void testPlaythrough() {
  uint32_t rng = 1;
  Game game;
  newGame(game, rng);
  uint32_t lastScore = 0;
  int i = 0;
  for (; i < 20000 && !game.over; i++) {
    uint32_t before[16];
    std::memcpy(before, game.board, sizeof(before));
    const MoveResult r = move(game, static_cast<Dir>(nextRandom(rng) % 4), rng);
    if (r == MoveResult::Nothing) {
      check(same(before, game.board, 16), "a move that does nothing leaves the board");
      continue;
    }
    for (uint32_t v : game.board) check(v == 0 || (v & (v - 1)) == 0, "every tile is a power of two");
    check(game.score >= lastScore && game.best >= game.score, "the score only rises, and the best follows it");
    lastScore = game.score;
  }
  check(game.over, "random play ends in game over");
  check(move(game, Dir::Left, rng) == MoveResult::Nothing, "nothing moves once it's over");
  std::printf("playthrough: %d moves, score %u\n", i, game.score);
}

void testSpawnOdds() {
  uint32_t rng = 99;
  int fours = 0;
  const int n = 100000;
  for (int i = 0; i < n; i++) {
    uint32_t b[16] = {};
    spawn(b, rng);
    for (uint32_t v : b) {
      if (v == 4) fours++;
    }
  }
  check(fours > n / 12 && fours < n / 8, "about one spawn in ten is a 4");
  uint32_t full[16];
  for (uint32_t& v : full) v = 2;
  check(!spawn(full, rng), "nothing spawns on a full board");
}

void testWinOnce() {
  uint32_t rng = 5;
  Game game;
  game.board[0] = 1024;
  game.board[1] = 1024;
  check(move(game, Dir::Left, rng) == MoveResult::Won && game.won && game.score == 2048, "making 2048 wins");
  game.board[2] = 0;
  game.board[3] = 0;
  game.board[4] = 2;
  game.board[5] = 2;
  check(move(game, Dir::Left, rng) == MoveResult::Moved, "the win isn't reported again");
}

void testDirOf() {
  check(dirOf(-100, 10) == Dir::Left && dirOf(100, -10) == Dir::Right, "sideways swipes");
  check(dirOf(10, -100) == Dir::Up && dirOf(-10, 100) == Dir::Down, "upright swipes");
}

void testSave() {
  uint32_t rng = 77;
  Game game;
  newGame(game, rng);
  game.board[5] = 2048;
  game.board[6] = 131072;
  game.score = 77;
  game.won = true;
  uint8_t bytes[SAVE_BYTES];
  check(packGame(game, bytes) == SAVE_BYTES, "a save is 21 bytes");
  Game back;
  back.best = 500;
  check(unpackGame(SAVE_VERSION, bytes, SAVE_BYTES, back), "a save loads");
  check(same(back.board, game.board, 16) && back.score == 77 && back.won && back.best == 500, "and comes back the same, keeping the best");

  Game untouched;
  untouched.score = 9;
  uint8_t bad[SAVE_BYTES];
  std::memcpy(bad, bytes, sizeof(bad));
  bad[0] = kMaxPower + 1;
  check(!unpackGame(SAVE_VERSION, bad, SAVE_BYTES, untouched) && untouched.score == 9, "a tile too big is refused");
  std::memcpy(bad, bytes, sizeof(bad));
  bad[kCells + 4] = 0;
  check(!unpackGame(SAVE_VERSION, bad, SAVE_BYTES, untouched), "a 2048 without the won flag is refused");
  bad[kCells + 4] = 2;
  check(!unpackGame(SAVE_VERSION, bad, SAVE_BYTES, untouched), "a won flag that isn't 0 or 1 is refused");
  std::memset(bad, 0, sizeof(bad));
  check(!unpackGame(SAVE_VERSION, bad, SAVE_BYTES, untouched), "an empty board is refused");
  const uint8_t overPowers[16] = {1, 2, 1, 2, 2, 1, 2, 1, 1, 2, 1, 2, 2, 1, 2, 1};
  std::memcpy(bad, overPowers, 16);
  check(!unpackGame(SAVE_VERSION, bad, SAVE_BYTES, untouched), "a game that's over is refused");
  check(!unpackGame(SAVE_VERSION + 1, bytes, SAVE_BYTES, untouched), "another version is refused");
  check(!unpackGame(SAVE_VERSION, bytes, SAVE_BYTES - 1, untouched), "a short save is refused");
  check(untouched.score == 9, "a refused save leaves the game alone");

  uint8_t best[STATS_BYTES];
  uint32_t value = 0;
  check(packBest(123456, best) == STATS_BYTES && unpackBest(STATS_VERSION, best, STATS_BYTES, value) && value == 123456, "the best score round-trips");
  check(!unpackBest(STATS_VERSION, best, STATS_BYTES - 1, value), "a short best is refused");
}

}  // namespace

int main() {
  testSlideLine();
  testSlide();
  testOverAndWon();
  testNewGame();
  testPlaythrough();
  testSpawnOdds();
  testWinOnce();
  testDirOf();
  testSave();
  if (failures) {
    std::printf("%d failure(s)\n", failures);
    return 1;
  }
  std::printf("2048: all tests passed\n");
  return 0;
}
