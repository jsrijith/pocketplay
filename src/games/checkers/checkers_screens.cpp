#include "checkers_screens.h"

#include <cstdio>

#include "core/graphics.h"
#include "core/text.h"
#include "ui/ui.h"

namespace checkui {

namespace {

namespace ck = checkers;

constexpr const char* TITLE = "CHECKERS";
constexpr int SIDE = 16;
constexpr int BODY_WIDTH = SCREEN_WIDTH - 2 * SIDE;
constexpr int BOTTOM = SCREEN_HEIGHT - 16;
constexpr int PILL_TOP = BOTTOM - ui::PILL_HEIGHT;

// CrossPlay's board: 56 px squares, so eight are exactly the 448 px between the
// margins, in a 9 px frame flush against them. The frame starts under the warning
// line.
constexpr int SQUARE = 56;
constexpr int BOARD_SIDE = SQUARE * ck::kSize;
constexpr int BOARD_LEFT = (SCREEN_WIDTH - BOARD_SIDE) / 2;
constexpr int BOARD_TOP = ui::CONTENT_TOP + ui::BOARD_FRAME;
constexpr int PIECE_RADIUS = 23;
constexpr int DOT_RADIUS = 9;

// The pieces each side has left, in two rows under the board.
constexpr int STRIP_RADIUS = 11;
constexpr int STRIP_PITCH = 28;
constexpr int STRIP_LABEL = 72;
constexpr int STRIP_TOP = BOARD_TOP + BOARD_SIDE + ui::BOARD_FRAME + ui::GAP + 4;
constexpr int STRIP_ROW = STRIP_RADIUS * 2 + ui::GAP;

// The menu's and the result's small board.
constexpr int MINI = 34;
constexpr int MINI_SIDE = MINI * ck::kSize;

// The result's buttons.
constexpr int AGAIN_TOP = PILL_TOP - ui::GAP - ui::PILL_HEIGHT;

// Only the dark squares are dithered, so it reads as a board before a piece is
// drawn: one dot in four, the only grey there is.
void lightGrey(uint8_t* frame, int left, int top, int width, int height) {
  for (int y = top; y < top + height; y++) {
    for (int x = left; x < left + width; x++) {
      if (x % 2 == 0 && y % 2 == 0) setPixel(frame, x, y, true);
    }
  }
}

void disc(uint8_t* frame, int cx, int cy, int radius, bool black) { drawRing(frame, cx, cy, radius, radius + 1, black); }

// A piece: round, because everything else on the board is square. Filled means dark,
// whose rather than whose turn. A king carries a ring in the other ink, the stacked
// second piece of the physical game.
void piece(uint8_t* frame, int cx, int cy, int radius, int rim, bool dark, bool king) {
  disc(frame, cx, cy, radius, true);
  disc(frame, cx, cy, radius - rim, dark);
  if (!king) return;
  const int crown = radius / 2 + 1;
  disc(frame, cx, cy, crown, !dark);
  disc(frame, cx, cy, crown - 3, dark);
}

// Corner brackets just inside a square: a mark that changes every move, so never a
// fill.
void bracket(uint8_t* frame, int left, int top, int size, int length, int weight) {
  const int inset = 3;
  const int near = inset;
  const int far = size - inset;
  fillRect(frame, left + near, top + near, length, weight, true);
  fillRect(frame, left + near, top + near, weight, length, true);
  fillRect(frame, left + far - length, top + near, length, weight, true);
  fillRect(frame, left + far - weight, top + near, weight, length, true);
  fillRect(frame, left + near, top + far - weight, length, weight, true);
  fillRect(frame, left + near, top + far - length, weight, length, true);
  fillRect(frame, left + far - length, top + far - weight, length, weight, true);
  fillRect(frame, left + far - weight, top + far - length, weight, length, true);
}

// Where a square is drawn, from the playing side's end, so your own men are always
// nearest you.
int drawnFile(int square, uint8_t seat) {
  const int file = square % ck::kSize;
  return seat == ck::kLight ? file : ck::kSize - 1 - file;
}
int drawnRank(int square, uint8_t seat) {
  const int rank = square / ck::kSize;
  return seat == ck::kLight ? rank : ck::kSize - 1 - rank;
}
int squareLeft(int square, uint8_t seat) { return BOARD_LEFT + drawnFile(square, seat) * SQUARE; }
int squareTop(int square, uint8_t seat) { return BOARD_TOP + drawnRank(square, seat) * SQUARE; }

// A board of cells at any size, drawn as given, for the menu and the result.
void miniBoard(uint8_t* frame, int left, int top, int cell, const uint8_t* cells) {
  const int side = cell * ck::kSize;
  drawRectOutline(frame, left - ui::RULE, top - ui::RULE, side + 2 * ui::RULE, side + 2 * ui::RULE, ui::RULE);
  const int radius = cell * 23 / 56;
  for (int rank = 0; rank < ck::kSize; ++rank) {
    for (int file = 0; file < ck::kSize; ++file) {
      const int x = left + file * cell;
      const int y = top + rank * cell;
      if (ck::playable(file, rank)) lightGrey(frame, x, y, cell, cell);
      drawRectOutline(frame, x, y, cell + 1, cell + 1, ui::HAIRLINE);
      const uint8_t p = cells[ck::indexOf(file, rank)];
      if ((p & ck::kPiece) == 0) continue;
      piece(frame, x + cell / 2, y + cell / 2, radius, 2, (p & ck::kDark) != 0, (p & ck::kKing) != 0);
    }
  }
}

// The menu's rows, anchored to the bottom.
struct MenuRows {
  static constexpr int MAX = 4;
  int count = 0;
  const char* labels[MAX] = {};
  MenuTap taps[MAX] = {};
  int topOf(int i) const { return BOTTOM - ui::ROW_HEIGHT - (count - 1 - i) * (ui::ROW_HEIGHT + ui::ROW_GAP); }
  void add(const char* label, MenuTap tap) {
    labels[count] = label;
    taps[count] = tap;
    ++count;
  }
};

MenuRows menuRows(const MenuModel& model) {
  MenuRows rows;
  if (model.inProgress) {
    rows.add("RESUME", MenuTap::Resume);
    rows.add("NEW GAME", MenuTap::NewGame);
  } else {
    rows.add("PLAY", MenuTap::Play);
  }
  rows.add("PLAY NEARBY", MenuTap::Nearby);
  rows.add("HOW TO PLAY", MenuTap::HowTo);
  return rows;
}

// The first row reads selected, as CrossPlay's does: the likeliest tap is also the
// loudest thing below the rule.
void drawSelectedRow(uint8_t* frame, int top, const char* label) {
  fillRect(frame, ui::MARGIN, top, SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT, true);
  ui::drawTextLeft(frame, Font::Size20, ui::MARGIN + 14, top, ui::ROW_HEIGHT, label, false);
}

const char* const LESSON_TITLES[] = {"MEN AND CROWNS", "TAKING", "KINGS"};
const char* const LESSONS[] = {
    "MEN STEP DIAGONALLY FORWARD. REACH THE FAR ROW AND A MAN IS CROWNED.",
    "IF YOU CAN TAKE, YOU MUST. A CHAIN OF JUMPS IS ONE MOVE.",
    "A CROWNED PIECE MOVES BOTH WAYS. NO MOVES LEFT MEANS YOU HAVE LOST.",
};
constexpr int LESSON_COUNT = sizeof(LESSONS) / sizeof(LESSONS[0]);

// A 3x3 window of the board, with the live board's own marks: a dot is a landing, a
// bracket a piece about to be taken.
void lessonBoard(uint8_t* frame, int left, int top, int cell, int page) {
  // Which parity is dark follows the pieces, so they stand on dark squares.
  const int dark = page == 0 ? 1 : 0;
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      if (((col + row) & 1) == dark) lightGrey(frame, left + col * cell, top + row * cell, cell, cell);
    }
  }
  const int f = ui::BOARD_FRAME;
  drawRectOutline(frame, left - f, top - f, cell * 3 + 2 * f, cell * 3 + 2 * f, f);
  const int radius = cell * 23 / 56;
  const auto at = [&](int col, int row, bool filled, bool king) {
    piece(frame, left + col * cell + cell / 2, top + row * cell + cell / 2, radius, 4, filled, king);
  };
  const auto dot = [&](int col, int row) {
    disc(frame, left + col * cell + cell / 2, top + row * cell + cell / 2, cell * 9 / 56 + 3, true);
  };
  if (page == 0) {
    // A man, its two forward diagonals, and the crown waiting on the far row.
    at(1, 2, false, false);
    dot(0, 1);
    dot(2, 1);
    at(1, 0, false, true);
  } else if (page == 1) {
    // The compulsory jump: your man, theirs bracketed, the landing beyond.
    at(0, 2, false, false);
    at(1, 1, true, false);
    bracket(frame, left + cell, top + cell, cell, cell / 3, ui::FRAME);
    dot(2, 0);
  } else {
    // A king and all four of its diagonals.
    at(1, 1, false, true);
    dot(0, 0);
    dot(2, 0);
    dot(0, 2);
    dot(2, 2);
  }
}

}  // namespace

// --- The board ---

int squareAt(int x, int y, uint8_t seat) {
  const int dx = x - BOARD_LEFT;
  const int dy = y - BOARD_TOP;
  if (dx < 0 || dy < 0 || dx >= BOARD_SIDE || dy >= BOARD_SIDE) return -1;
  const int file = dx / SQUARE;
  const int rank = dy / SQUARE;
  return ck::indexOf(seat == ck::kLight ? file : ck::kSize - 1 - file, seat == ck::kLight ? rank : ck::kSize - 1 - rank);
}

void drawBoard(uint8_t* frame, const BoardModel& model) {
  const ck::Game& game = *model.game;
  ui::drawBand(frame, TITLE, nullptr, true);

  const int f = ui::BOARD_FRAME;
  drawRectOutline(frame, BOARD_LEFT - f, BOARD_TOP - f, BOARD_SIDE + 2 * f, BOARD_SIDE + 2 * f, f);
  for (int square = 0; square < ck::kCells; ++square) {
    const int left = squareLeft(square, model.seat);
    const int top = squareTop(square, model.seat);
    if (ck::playable(square % ck::kSize, square / ck::kSize)) lightGrey(frame, left, top, SQUARE, SQUARE);
    if (ck::occupied(game, square)) {
      piece(frame, left + SQUARE / 2, top + SQUARE / 2, PIECE_RADIUS, 3, ck::isDark(game, square), ck::isKing(game, square));
    }
  }

  // With nothing in hand, every piece that has a move. Under a compulsory capture the
  // set collapses to the pieces that can take, so the board shows the rule.
  if (model.picked < 0 && model.yourTurn) {
    for (int square = 0; square < ck::kCells; ++square) {
      if ((model.movable & (static_cast<uint64_t>(1) << square)) == 0) continue;
      bracket(frame, squareLeft(square, model.seat), squareTop(square, model.seat), SQUARE, 14, 3);
    }
  }

  // The piece in hand, framed outside its square so the frame doesn't eat it.
  if (model.picked >= 0) {
    const int w = ui::FRAME;
    drawRectOutline(frame, squareLeft(model.picked, model.seat) - w, squareTop(model.picked, model.seat) - w, SQUARE + 2 * w,
                    SQUARE + 2 * w, w);
  }

  // Where it may land, and what each landing takes, straight from the rules' list.
  for (int i = 0; i < model.destinationCount; ++i) {
    const int square = model.destinations[i];
    disc(frame, squareLeft(square, model.seat) + SQUARE / 2, squareTop(square, model.seat) + SQUARE / 2, DOT_RADIUS, true);
    for (int taken = 0; taken < ck::kCells; ++taken) {
      if ((model.takenMasks[i] & (static_cast<uint64_t>(1) << taken)) == 0) continue;
      bracket(frame, squareLeft(taken, model.seat), squareTop(taken, model.seat), SQUARE, 18, ui::FRAME);
    }
  }

  // What each side still has: theirs nearest the board, yours nearest you, so
  // which row is longer says who's ahead without counting.
  const bool yoursAreDark = model.seat == ck::kDarkSeat;
  for (int row = 0; row < 2; ++row) {
    const int held = row == 0 ? model.theirPieces : model.yourPieces;
    const bool dark = row == 0 ? !yoursAreDark : yoursAreDark;
    const int cy = STRIP_TOP + row * STRIP_ROW + STRIP_RADIUS;
    ui::drawTextLeft(frame, Font::Size14, BOARD_LEFT, cy - STRIP_RADIUS, STRIP_RADIUS * 2, row == 0 ? "THEM" : "YOU");
    for (int i = 0; i < held; ++i) {
      piece(frame, BOARD_LEFT + STRIP_LABEL + STRIP_RADIUS + i * STRIP_PITCH, cy, STRIP_RADIUS, 2, dark, false);
    }
  }

  // The status capsule, outlined: it changes every move. YOU MUST TAKE is the
  // caption for the marks, saying why so few pieces have them.
  const char* status = model.yourTurn ? (model.mustTake ? "YOU MUST TAKE" : "YOUR MOVE") : "THEIR MOVE";
  drawRectOutline(frame, SIDE, PILL_TOP, BODY_WIDTH, ui::PILL_HEIGHT, ui::RULE);
  drawTextInBox(frame, Font::Size20, SIDE, PILL_TOP, BODY_WIDTH, ui::PILL_HEIGHT, status);
}

// --- The menu ---

void drawMenu(uint8_t* frame, const MenuModel& model) {
  ui::drawBand(frame, TITLE, nullptr, true);

  char record[48];
  snprintf(record, sizeof(record), "%d PLAYED   %d WON", model.wins + model.losses + model.draws, model.wins);
  constexpr int RECORD_HEIGHT = 26;
  ui::drawTextLeft(frame, Font::Size10, SIDE, ui::CONTENT_TOP, RECORD_HEIGHT, record);
  const int ruleTop = ui::CONTENT_TOP + RECORD_HEIGHT + 6;
  fillRect(frame, SIDE, ruleTop, BODY_WIDTH, ui::RULE, true);

  const MenuRows rows = menuRows(model);
  for (int i = 0; i < rows.count; i++) {
    if (i == 0) {
      drawSelectedRow(frame, rows.topOf(i), rows.labels[i]);
    } else {
      ui::drawRow(frame, rows.topOf(i), rows.labels[i], nullptr);
    }
  }
  constexpr int NOTICE = 26;
  const int noticeTop = rows.topOf(0) - 12 - NOTICE;
  if (model.notice != nullptr) drawTextInBox(frame, Font::Size14, SIDE, noticeTop, BODY_WIDTH, NOTICE, model.notice);
  if (!model.hasHistory || model.lastCells == nullptr) return;

  // The last game's final position, and one line saying how it ended. The verb comes
  // from the outcome, never the material: a win by blocking can leave the counts
  // level, or even against the winner.
  constexpr int CAPTION = 24;
  constexpr int BLOCK = MINI_SIDE + 12 + CAPTION;
  const int roomTop = ruleTop + ui::RULE;
  const int room = noticeTop - roomTop;
  const int top = roomTop + (room > BLOCK ? (room - BLOCK) / 2 : 12);
  miniBoard(frame, (SCREEN_WIDTH - MINI_SIDE) / 2, top, MINI, model.lastCells);

  char caption[40];
  const int margin = model.lastYourPieces - model.lastTheirPieces;
  if (model.lastOutcome == 2) {
    snprintf(caption, sizeof(caption), "LAST GAME: A DRAW");
  } else if (model.lastOutcome == 0) {
    if (margin > 0) {
      snprintf(caption, sizeof(caption), "LAST GAME: WON BY %d", margin);
    } else {
      snprintf(caption, sizeof(caption), "LAST GAME: WON");
    }
  } else if (margin < 0) {
    snprintf(caption, sizeof(caption), "LAST GAME: LOST BY %d", -margin);
  } else {
    snprintf(caption, sizeof(caption), "LAST GAME: LOST");
  }
  drawTextInBox(frame, Font::Size14, SIDE, top + MINI_SIDE + 12, BODY_WIDTH, CAPTION, caption);
}

MenuTap menuTapAt(const MenuModel& model, int x, int y) {
  const MenuRows rows = menuRows(model);
  for (int i = 0; i < rows.count; i++) {
    if (ui::isInBox(x, y, ui::MARGIN, rows.topOf(i), SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT)) return rows.taps[i];
  }
  return MenuTap::Nothing;
}

// --- How to play ---

int howToPages() { return LESSON_COUNT; }

void drawHowTo(uint8_t* frame, int page) {
  if (page < 0) page = 0;
  if (page >= LESSON_COUNT) page = LESSON_COUNT - 1;
  char progress[16];
  snprintf(progress, sizeof(progress), "%d OF %d", page + 1, LESSON_COUNT);
  ui::drawBand(frame, "HOW TO PLAY", progress, true, Font::Size20);

  constexpr int TITLE_HEIGHT = 46;
  drawTextInBox(frame, Font::Size30, SIDE, ui::CONTENT_TOP, BODY_WIDTH, TITLE_HEIGHT, LESSON_TITLES[page]);
  const int textTop = ui::CONTENT_TOP + TITLE_HEIGHT + ui::GAP;
  // The tallest caption sets where the lesson goes, so it doesn't move between pages.
  int textHeight = 0;
  for (const char* lesson : LESSONS) {
    const int h = wrappedHeight(Font::Size20, BODY_WIDTH, lesson);
    if (h > textHeight) textHeight = h;
  }
  drawWrapped(frame, Font::Size20, SIDE, textTop, BODY_WIDTH, LESSONS[page], Align::Center);

  ui::drawPill(frame, SIDE, PILL_TOP, BODY_WIDTH, page + 1 < LESSON_COUNT ? "NEXT" : "GOT IT", true);

  constexpr int CELL = 88;
  constexpr int LESSON_SIDE = CELL * 3;
  const int areaTop = textTop + textHeight + ui::GAP;
  const int areaBottom = PILL_TOP - ui::GAP;
  const int top = areaTop + (areaBottom - areaTop - LESSON_SIDE) / 2;
  lessonBoard(frame, (SCREEN_WIDTH - LESSON_SIDE) / 2, top, CELL, page);
}

bool isOnHowToNext(int x, int y) { return ui::isInBox(x, y, SIDE, PILL_TOP, BODY_WIDTH, ui::PILL_HEIGHT); }

// --- The result ---

const char* resultHeadline(ck::Outcome outcome, uint8_t seat) {
  if (outcome == ck::Outcome::Draw) return "A DRAW";
  if (outcome == ck::Outcome::Running) return TITLE;
  const bool won = (seat == ck::kLight && outcome == ck::Outcome::LightWins) ||
                   (seat == ck::kDarkSeat && outcome == ck::Outcome::DarkWins);
  return won ? "YOU WIN" : "THEY WIN";
}

void drawResult(uint8_t* frame, const ResultModel& model) {
  ui::drawBand(frame, resultHeadline(model.outcome, model.seat), nullptr, true);

  ui::drawPill(frame, SIDE, AGAIN_TOP, BODY_WIDTH, "PLAY AGAIN", true);
  ui::drawPill(frame, SIDE, PILL_TOP, BODY_WIDTH, "DONE", true);

  // Pieces left, yours first, then the final position from your end.
  constexpr int SCORE = 80;
  constexpr int LABEL_GAP = 10;
  constexpr int LABEL = 26 + LABEL_GAP;
  char score[16];
  snprintf(score, sizeof(score), "%d - %d", model.yourPieces, model.theirPieces);
  drawTextInBox(frame, Font::Size64, SIDE, ui::CONTENT_TOP, BODY_WIDTH, SCORE, score);
  drawTextInBox(frame, Font::Size14, SIDE, ui::CONTENT_TOP + SCORE + LABEL_GAP, BODY_WIDTH, LABEL - LABEL_GAP,
                "PIECES LEFT: YOURS - THEIRS");

  const char* note = model.outcome == ck::Outcome::Draw ? "FORTY MOVES EACH WITH NOTHING TAKEN." : nullptr;
  const int noteHeight = note ? wrappedHeight(Font::Size14, BODY_WIDTH, note) + ui::GAP : 0;
  if (model.game == nullptr) return;
  uint8_t cells[ck::kCells];
  for (int i = 0; i < ck::kCells; ++i) cells[i] = model.game->cell[model.seat == ck::kLight ? i : ck::kCells - 1 - i];
  const int areaTop = ui::CONTENT_TOP + SCORE + LABEL + ui::GAP;
  const int areaBottom = AGAIN_TOP - ui::GAP;
  const int block = MINI_SIDE + 2 * ui::RULE + noteHeight;
  const int top = areaTop + (areaBottom - areaTop - block) / 2 + ui::RULE;
  miniBoard(frame, (SCREEN_WIDTH - MINI_SIDE) / 2, top, MINI, cells);
  if (note) drawWrapped(frame, Font::Size14, SIDE, top + MINI_SIDE + ui::RULE + ui::GAP, BODY_WIDTH, note, Align::Center);
}

ResultTap resultTapAt(int x, int y) {
  if (ui::isInBox(x, y, SIDE, AGAIN_TOP, BODY_WIDTH, ui::PILL_HEIGHT)) return ResultTap::Again;
  if (ui::isInBox(x, y, SIDE, PILL_TOP, BODY_WIDTH, ui::PILL_HEIGHT)) return ResultTap::Done;
  return ResultTap::Nothing;
}

}  // namespace checkui
