// PocketPlay's side of Reversi: a game kept as its moves, UNDO, the saves, and the
// board's taps landing on the square drawn there.

#include <cstdio>
#include <cstring>

#include "reversi_flow.h"
#include "reversi_layout.h"
#include "reversi_save.h"

namespace {
int failures = 0;
void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

using namespace reversi;

// Plays a whole game between the computer and a "player" who takes the first allowed
// square, and checks it all the way.
void wholeGames() {
  Rng rng;
  for (int side = 6; side <= 8; side += 2) {
    for (int level = 0; level < kLevels; ++level) {
      for (int colour = 0; colour < 2; ++colour) {
        Match m;
        begin(m, level, side, colour == 0 ? Black : White);
        int guard = 0;
        while (!finished(m) && guard++ < 200) {
          if (computerToMove(m)) {
            check(computerMove(m, rng) != Played::No, "the computer always has a move on its turn");
            check(playerMove(m, 0) == Played::No || m.board.cell[0] != Empty, "a tap on the computer's turn is refused");
          } else {
            int at = -1;
            for (int i = 0; i < m.side * m.side && at < 0; ++i) {
              if (legal(m.board, i, m.board.turn)) at = i;
            }
            check(at >= 0, "the player has a move on their turn");
            if (at < 0) break;
            check(playerMove(m, at) != Played::No, "an allowed square is played");
          }
          // The board always follows from the moves.
          Match copy = m;
          check(replay(copy) && std::memcmp(copy.board.cell, m.board.cell, sizeof(m.board.cell)) == 0 &&
                    copy.board.turn == m.board.turn,
                "replaying the moves reaches the same board");
        }
        check(finished(m), "a game ends");
        check(!canUndo(m), "there's no UNDO once it has ended");
        uint8_t data[GAME_MAX_BYTES];
        Match read;
        check(!unpackGame(data, packGame(m, data), read), "a finished game isn't taken as a save");
      }
    }
  }
}

void undoing() {
  Rng rng;
  // Against the computer: UNDO takes back your move and its answer.
  Match m;
  begin(m, 0, 8, Black);
  check(!canUndo(m), "nothing to undo at the start");
  check(playerMove(m, 2 * 8 + 3) == Played::Yes, "d3");
  check(!canUndo(m), "no UNDO while the computer is to move");
  check(computerMove(m, rng) != Played::No, "the computer answers");
  check(m.count == 2 && canUndo(m), "UNDO once it's your turn again");
  check(undo(m) && m.count == 0 && m.board.turn == Black && m.board.count(Black) == 2, "back to the opening");

  // Playing white, the computer's opening move stays.
  Match w;
  begin(w, 1, 8, White);
  check(computerMove(w, rng) != Played::No && w.count == 1, "the computer opens as black");
  check(!canUndo(w), "its move alone can't be undone");

  // Between two players, one move at a time.
  Match two;
  begin(two, kTwoPlayers, 6, Black);
  check(!computerToMove(two), "two players: the computer never moves");
  for (int k = 0; k < 3; ++k) {
    for (int i = 0; i < 36; ++i) {
      if (legal(two.board, i, two.board.turn)) {
        playerMove(two, i);
        break;
      }
    }
  }
  check(two.count == 3 && canUndo(two), "three moves made");
  check(undo(two) && two.count == 2 && two.board.turn == Black, "one move back, black to play it again");
}

void saves() {
  Rng rng;
  Match m;
  begin(m, 2, 6, White);
  computerMove(m, rng);
  for (int i = 0; i < 36; ++i) {
    if (legal(m.board, i, m.board.turn)) {
      playerMove(m, i);
      break;
    }
  }
  computerMove(m, rng);
  uint8_t data[GAME_MAX_BYTES];
  const size_t size = packGame(m, data);
  check(size == GAME_HEADER + 3, "three moves packed");
  Match read;
  check(unpackGame(data, size, read), "a game round-trips");
  check(read.opponent == 2 && read.side == 6 && read.you == White && read.count == 3 &&
            std::memcmp(read.board.cell, m.board.cell, sizeof(m.board.cell)) == 0 && read.board.last == m.board.last,
        "to the same game");

  uint8_t bad[GAME_MAX_BYTES];
  auto refused = [&](void (*damage)(uint8_t*), size_t len, const char* what) {
    std::memcpy(bad, data, size);
    damage(bad);
    Match r;
    check(!unpackGame(bad, len, r), what);
  };
  refused([](uint8_t* d) { d[0] = kOpponents; }, size, "an opponent out of range");
  refused([](uint8_t* d) { d[1] = 7; }, size, "a side other than 6 or 8");
  refused([](uint8_t* d) { d[2] = 0; }, size, "no colour");
  refused([](uint8_t* d) { d[3] = 4; }, size, "a count that doesn't match the size");
  refused([](uint8_t* d) { d[GAME_HEADER] = 0; }, size, "a move that isn't allowed");
  refused([](uint8_t* d) { d[GAME_HEADER + 1] = 200; }, size, "a square off the board");
  refused([](uint8_t*) {}, size - 1, "a short save");
  refused([](uint8_t*) {}, 2, "a save shorter than its header");

  Record record;
  record.options = {4, 1, 1, 1};
  record.won[0] = 3;
  record.lost[3] = 0x1234;
  record.drawn[2] = MAX_TALLY;
  uint8_t bytes[RECORD_BYTES];
  packRecord(record, bytes);
  Record back;
  check(unpackRecord(bytes, sizeof(bytes), back), "the record round-trips");
  check(back.options.opponent == 4 && back.options.board == 1 && back.options.colour == 1 && back.options.dots == 1 &&
            back.won[0] == 3 && back.lost[3] == 0x1234 && back.drawn[2] == MAX_TALLY,
        "with every count and choice");
  for (int i = 0; i < 4; ++i) {
    uint8_t broken[RECORD_BYTES];
    std::memcpy(broken, bytes, sizeof(bytes));
    broken[i] = 9;
    check(!unpackRecord(broken, sizeof(broken), back), "a choice out of range is refused");
  }
  check(!unpackRecord(bytes, sizeof(bytes) - 1, back), "a short record is refused");
}

void taps() {
  for (int side = 6; side <= 8; side += 2) {
    const layout::Board g = layout::board(side);
    check(g.top >= layout::kContentTop + layout::kFrame && g.top + g.span() <= layout::kBoardBottom - layout::kFrame,
          "the board fits its frame");
    for (int square = 0; square < side * side; ++square) {
      check(g.squareAt(g.centreX(square), g.centreY(square)) == square, "a tap on a square's middle is that square");
    }
    check(g.squareAt(g.left - 1, g.top) == -1 && g.squareAt(g.left, g.top + g.span()) == -1, "outside is no square");
  }
  check(layout::kScoreTop + layout::kScoreHeight <= layout::kStatusTop, "the score sits above the status");
  check(layout::choiceRow(layout::kChoices - 1).y + layout::kRowHeight < layout::upperRow().y, "the choices clear RESUME");
}

}  // namespace

int main() {
  wholeGames();
  undoing();
  saves();
  taps();
  if (failures == 0) std::printf("reversi game: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
