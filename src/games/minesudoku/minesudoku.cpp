#include "minesudoku.h"

#include <Arduino.h>

#include <cstdio>
#include <string>
#include <vector>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "minesudoku_icon.h"
#include "minesudoku_rules.h"
#include "minesudoku_save.h"
#include "ui/ui.h"

namespace ms = minesudoku;

namespace {

constexpr const char* SAVE_FILE = "minesudoku";
constexpr const char* SOLVED_BLOB = "minesudoku-solved";
constexpr const char* CARD_FOLDER = "/minesudoku";
// Each level's part of the files' names: lime-<key>-V<volume>.tsv, as the source names them.
constexpr const char* FILE_KEYS[ms::kLevels] = {"easy", "med", "hard"};
constexpr size_t MAX_FILE = 512 * 1024;  // the source's are under 400 KB

constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;
constexpr int BUTTON_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int TICK = 20;

// The board, from the top: the status capsule, a line of counts, the grid, the message, and
// three pills at the bottom.
constexpr int STATUS_TOP = ui::CONTENT_TOP;
constexpr int STATUS_HEIGHT = 44;
constexpr int COUNT_TOP = STATUS_TOP + STATUS_HEIGHT + 4;
constexpr int COUNT_HEIGHT = 30;
constexpr int CELL = 47;
constexpr int GRID_SIDE = ms::kSide * CELL + 2 * ui::BOARD_FRAME;
constexpr int GRID_LEFT = (SCREEN_WIDTH - GRID_SIDE) / 2;
constexpr int GRID_TOP = COUNT_TOP + COUNT_HEIGHT + 8;
constexpr int CELLS_LEFT = GRID_LEFT + ui::BOARD_FRAME;
constexpr int CELLS_TOP = GRID_TOP + ui::BOARD_FRAME;
constexpr int MESSAGE_TOP = GRID_TOP + GRID_SIDE + 8;
constexpr int MESSAGE_HEIGHT = 30;
constexpr int BOARD_BUTTONS = 3;
constexpr int THIRD_WIDTH = (INNER_WIDTH - 2 * GAP) / 3;
constexpr int MINE_RADIUS = 13;
constexpr int CLEAR_RADIUS = 3;
static_assert(MESSAGE_TOP + MESSAGE_HEIGHT <= BUTTON_TOP - GAP, "the message fits above the pills");

// The menu, from the top: the level, the volume, the book, the book's 12 puzzles, a record
// line, and RESUME and RULES at the bottom.
constexpr int LABEL_HEIGHT = 24;
constexpr int LEVEL_LABEL_TOP = ui::CONTENT_TOP;
constexpr int LEVEL_TOP = LEVEL_LABEL_TOP + LABEL_HEIGHT;
constexpr int VOLUME_LABEL_TOP = LEVEL_TOP + ui::PILL_HEIGHT + GAP;
constexpr int VOLUME_TOP = VOLUME_LABEL_TOP + LABEL_HEIGHT;
constexpr int BOOK_TOP = VOLUME_TOP + ui::PILL_HEIGHT + GAP + 8;
constexpr int STEP_WIDTH = 96;
constexpr int GRID_COLUMNS = 4;
constexpr int PICK_TOP = BOOK_TOP + ui::PILL_HEIGHT + GAP + 4;
constexpr int PICK_WIDTH = (INNER_WIDTH - (GRID_COLUMNS - 1) * GAP) / GRID_COLUMNS;
constexpr int PICK_HEIGHT = 80;
constexpr int RECORD_TOP = PICK_TOP + 3 * PICK_HEIGHT + 2 * GAP + 8;
constexpr int RECORD_HEIGHT = 26;
constexpr int NOTE_TOP = RECORD_TOP + RECORD_HEIGHT;
constexpr int HALF_WIDTH = (INNER_WIDTH - GAP) / 2;
static_assert(NOTE_TOP + RECORD_HEIGHT <= BUTTON_TOP - 4, "the record and note lines fit above the pills");

enum class Mode { Menu, Board, Rules };
enum BoardButton { UNDO, RESTART, NEXT };
const char* const BOARD_LABELS[BOARD_BUTTONS] = {"UNDO", "RESTART", "NEXT"};

constexpr const char* RULES_TEXT[] = {
    "EVERY ROW, EVERY COLUMN AND EVERY 3X3 BOX HOLDS EXACTLY 3 MINES.",
    "A NUMBER IS NEVER A MINE. IT SAYS HOW MANY OF THE 8 SQUARES AROUND IT ARE MINES.",
    "TAP A SQUARE TO MARK IT A MINE, TAP AGAIN FOR A DOT (NO MINE), AND AGAIN TO BLANK IT. "
    "IT'S SOLVED WHEN EVERY MINE IS MARKED. DOTS ARE ONLY YOUR NOTES.",
    "EVERY PUZZLE HAS ONE ANSWER, FOUND BY REASONING. THE BOOKS AND NUMBERS ARE THOSE OF THE "
    "PUZZLE FILES ON THE SD CARD.",
};

int boardButtonLeft(int b) { return MARGIN + b * (THIRD_WIDTH + GAP); }
int levelLeft(int l) { return MARGIN + l * (THIRD_WIDTH + GAP); }
int volumeLeft(int v) { return MARGIN + v * (HALF_WIDTH + GAP); }
int pickLeft(int k) { return MARGIN + (k % GRID_COLUMNS) * (PICK_WIDTH + GAP); }
int pickTop(int k) { return PICK_TOP + (k / GRID_COLUMNS) * (PICK_HEIGHT + GAP); }
int cellLeft(int i) { return CELLS_LEFT + ms::colOf(i) * CELL; }
int cellTop(int i) { return CELLS_TOP + ms::rowOf(i) * CELL; }

// The square under a screen position, or -1. draw() places squares with the same sums.
int cellAt(int x, int y) {
  if (x < CELLS_LEFT || y < CELLS_TOP) return -1;
  const int c = (x - CELLS_LEFT) / CELL;
  const int r = (y - CELLS_TOP) / CELL;
  if (c >= ms::kSide || r >= ms::kSide) return -1;
  return r * ms::kSide + c;
}

void fillDisc(uint8_t* frame, int cx, int cy, int radius) { drawRing(frame, cx, cy, radius, radius, true); }

std::string lower(const std::string& s) {
  std::string out = s;
  for (char& c : out) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return out;
}

// "ROW 4", "COLUMN 7" or "BOX 2", counting from 1: boxes go across, then down.
void unitName(int unit, char* out, size_t size) {
  if (unit < ms::kSide) {
    std::snprintf(out, size, "ROW %d", unit + 1);
  } else if (unit < 2 * ms::kSide) {
    std::snprintf(out, size, "COLUMN %d", unit - ms::kSide + 1);
  } else {
    std::snprintf(out, size, "BOX %d", unit - 2 * ms::kSide + 1);
  }
}

class MineSudoku final : public Game {
 public:
  const char* name() const override { return "MINE SUDOKU"; }
  const uint8_t* icon() const override { return minesudokuIcon::ICON; }

  // The card is looked at every time the game opens, so files copied on a computer count
  // without a restart. A puzzle in progress opens on its board.
  void open() override {
    if (!loaded_) {
      loaded_ = true;
      load();
    }
    scanCard();
    note_ = nullptr;
    solvedNow_ = false;
    viewLevel_ = saved_.level;
    viewVolume_ = saved_.volume;
    viewBook_ = saved_.book;
    if (saved_.playing && loadPuzzle(saved_)) {
      if (ms::tidy(puzzle_, saved_.board)) persist();
      mode_ = Mode::Board;
      return;
    }
    if (saved_.playing) {
      // The file went or changed: the puzzle can't be shown, so it's dropped.
      saved_.playing = false;
      persist();
    }
    chooseAvailable();
    mode_ = Mode::Menu;
  }

  TapResult onTap(int x, int y) override {
    switch (mode_) {
      case Mode::Menu:
        return tapMenu(x, y);
      case Mode::Rules:
        if (ui::isOnBack(x, y)) {
          mode_ = Mode::Menu;
          return TapResult::Redraw;
        }
        return TapResult::Nothing;
      case Mode::Board:
        break;
    }
    if (ui::isOnBack(x, y)) {
      mode_ = Mode::Menu;
      note_ = nullptr;
      return TapResult::Redraw;
    }
    for (int b = 0; b < BOARD_BUTTONS; b++) {
      if (!ui::isInBox(x, y, boardButtonLeft(b), BUTTON_TOP, THIRD_WIDTH, ui::PILL_HEIGHT)) continue;
      if (!canAct(static_cast<BoardButton>(b))) return TapResult::Nothing;
      switch (static_cast<BoardButton>(b)) {
        case UNDO:
          history_.undo(saved_.board);
          persist();
          return TapResult::Redraw;
        case RESTART:
          history_.push(saved_.board);
          saved_.board = ms::Board{};
          persist();
          return TapResult::Redraw;
        case NEXT:
          return next();
      }
    }
    if (solvedNow_) return TapResult::Nothing;
    const int cell = cellAt(x, y);
    if (cell < 0) return TapResult::Nothing;
    const ms::Board before = saved_.board;
    if (!ms::cycle(puzzle_, saved_.board, cell)) return TapResult::Nothing;
    history_.push(before);
    if (ms::solved(puzzle_, saved_.board)) return finish();
    persist();
    return TapResult::Redraw;
  }

  // On the menu, Up and Down step through the books.
  TapResult onUpPressed() override { return mode_ == Mode::Menu && anyFile() ? stepBook(-1) : TapResult::Nothing; }
  TapResult onDownPressed() override { return mode_ == Mode::Menu && anyFile() ? stepBook(1) : TapResult::Nothing; }

  void draw(uint8_t* frame) override {
    switch (mode_) {
      case Mode::Menu:
        drawMenu(frame);
        return;
      case Mode::Rules:
        drawRules(frame);
        return;
      case Mode::Board:
        drawBoard(frame);
        return;
    }
  }

  bool saveFailed() const override { return saveFailed_ || solvedFailed_; }
  void retrySave() override {
    if (saveFailed_) persist();
    if (solvedFailed_) persistSolved();
  }

 private:
  bool hasFile(int level, int volume) const { return !fileName_[level][volume].empty(); }
  bool hasLevel(int level) const {
    for (int v = 0; v < ms::kVolumes; v++) {
      if (hasFile(level, v)) return true;
    }
    return false;
  }
  bool anyFile() const {
    for (int l = 0; l < ms::kLevels; l++) {
      if (hasLevel(l)) return true;
    }
    return false;
  }
  static int numberOf(const ms::Saved& s) { return ms::puzzleNumber(s.book, s.puzzle); }
  int number() const { return numberOf(saved_); }

  // Which of the six files are on the card, by name, whatever the case the card reports.
  void scanCard() {
    cardReady_ = storage::ready();
    for (auto& level : fileName_) {
      for (auto& name : level) name.clear();
    }
    if (!cardReady_) return;
    storage::ensureFolder(CARD_FOLDER);
    for (const std::string& file : storage::listFolder(CARD_FOLDER, 200)) {
      for (int l = 0; l < ms::kLevels; l++) {
        for (int v = 0; v < ms::kVolumes; v++) {
          if (lower(file) == std::string("lime-") + FILE_KEYS[l] + "-v" + std::to_string(v + 1) + ".tsv") fileName_[l][v] = file;
        }
      }
    }
  }

  // The menu's level and volume moved to ones on the card, if the chosen ones aren't.
  void chooseAvailable() {
    if (hasFile(viewLevel_, viewVolume_)) return;
    for (int v = 0; v < ms::kVolumes; v++) {
      if (hasFile(viewLevel_, v)) {
        viewVolume_ = v;
        return;
      }
    }
    for (int l = 0; l < ms::kLevels; l++) {
      for (int v = 0; v < ms::kVolumes; v++) {
        if (hasFile(l, v)) {
          viewLevel_ = l;
          viewVolume_ = v;
          return;
        }
      }
    }
  }

  // Reads the chosen puzzle from its file. Kept in memory, so the file is read only when the
  // puzzle changes. False, with note_ saying why, if it can't be had.
  bool loadPuzzle(const ms::Saved& s) {
    const int key = ms::Solved::index(s.level, s.volume, numberOf(s));
    if (puzzleKey_ == key) return true;
    if (!hasFile(s.level, s.volume)) {
      note_ = "THAT FILE ISN'T ON THE SD CARD.";
      return false;
    }
    const std::string path = std::string(CARD_FOLDER) + "/" + fileName_[s.level][s.volume];
    size_t size = 0;
    const storage::Blob data = storage::readFile(path.c_str(), MAX_FILE, size);
    if (!data) {
      note_ = "THE FILE COULDN'T BE READ.";
      return false;
    }
    const char* line = nullptr;
    size_t lineSize = 0;
    if (!ms::findPuzzle(reinterpret_cast<const char*>(data.get()), size, numberOf(s), line, lineSize)) {
      note_ = "THE FILE HAS NO PUZZLE WITH THAT NUMBER.";
      return false;
    }
    if (!ms::parseLine(line, lineSize, puzzle_)) {
      note_ = "THAT PUZZLE'S LINE IN THE FILE ISN'T RIGHT.";
      return false;
    }
    puzzleKey_ = key;
    return true;
  }

  bool isCurrent(int level, int volume, int book, int puzzle) const {
    return saved_.playing && saved_.level == level && saved_.volume == volume && saved_.book == book && saved_.puzzle == puzzle;
  }

  // Opens a puzzle on its board: the one in progress as it was, any other from the start, which
  // lets the one in progress go. False, with note_ saying why, if it can't be read.
  bool start(int level, int volume, int book, int puzzle) {
    const bool same = isCurrent(level, volume, book, puzzle);
    ms::Saved wanted = saved_;
    wanted.level = static_cast<uint8_t>(level);
    wanted.volume = static_cast<uint8_t>(volume);
    wanted.book = static_cast<uint8_t>(book);
    wanted.puzzle = static_cast<uint8_t>(puzzle);
    if (!loadPuzzle(wanted)) return false;
    if (!same) {
      wanted.board = ms::Board{};
      history_.clear();
    }
    wanted.playing = true;
    saved_ = wanted;
    viewLevel_ = level;
    viewVolume_ = volume;
    viewBook_ = book;
    solvedNow_ = false;
    note_ = nullptr;
    mode_ = Mode::Board;
    persist();
    return true;
  }

  // The next puzzle, into the next book after a book's last, and back to book 1 after book 100.
  // One that can't be read goes back to the menu, which says why.
  TapResult next() {
    int book = saved_.book;
    int puzzle = saved_.puzzle + 1;
    if (puzzle == ms::kPerBook) {
      puzzle = 0;
      book = (book + 1) % ms::kBooks;
    }
    if (!start(saved_.level, saved_.volume, book, puzzle)) {
      viewBook_ = book;
      mode_ = Mode::Menu;
    }
    return TapResult::RedrawFull;
  }

  // Solved: the tick is kept, and the save no longer offers this puzzle to resume. The board
  // stays on screen until BACK or NEXT.
  TapResult finish() {
    solvedNow_ = true;
    saved_.playing = false;
    history_.clear();
    persist();
    if (solved_.set(saved_.level, saved_.volume, number())) persistSolved();
    return TapResult::RedrawFull;
  }

  bool canAct(BoardButton b) const {
    switch (b) {
      case UNDO:
        return !solvedNow_ && history_.canUndo();
      case RESTART:
        return !solvedNow_ && ms::minesMarked(saved_.board) + clearMarked() > 0;
      case NEXT:
        return true;
    }
    return false;
  }

  int clearMarked() const {
    int n = 0;
    for (int i = 0; i < ms::kCells; i++) n += saved_.board.mark[i] == ms::Clear ? 1 : 0;
    return n;
  }

  TapResult stepBook(int delta) {
    viewBook_ = (viewBook_ + ms::kBooks + delta) % ms::kBooks;
    note_ = nullptr;
    return TapResult::Redraw;
  }

  TapResult tapMenu(int x, int y) {
    if (ui::isOnBack(x, y)) return TapResult::Leave;
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) {
      mode_ = Mode::Rules;
      return TapResult::Redraw;
    }
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) {
      if (!saved_.playing) return TapResult::Nothing;
      return start(saved_.level, saved_.volume, saved_.book, saved_.puzzle) ? TapResult::RedrawFull : TapResult::Redraw;
    }
    if (!anyFile()) return TapResult::Nothing;
    for (int l = 0; l < ms::kLevels; l++) {
      if (!ui::isInBox(x, y, levelLeft(l), LEVEL_TOP, THIRD_WIDTH, ui::PILL_HEIGHT)) continue;
      if (l == viewLevel_ || !hasLevel(l)) return TapResult::Nothing;
      viewLevel_ = l;
      chooseAvailable();
      note_ = nullptr;
      return TapResult::Redraw;
    }
    for (int v = 0; v < ms::kVolumes; v++) {
      if (!ui::isInBox(x, y, volumeLeft(v), VOLUME_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) continue;
      if (v == viewVolume_ || !hasFile(viewLevel_, v)) return TapResult::Nothing;
      viewVolume_ = v;
      note_ = nullptr;
      return TapResult::Redraw;
    }
    if (ui::isInBox(x, y, MARGIN, BOOK_TOP, STEP_WIDTH, ui::PILL_HEIGHT)) return stepBook(-1);
    if (ui::isInBox(x, y, MARGIN + INNER_WIDTH - STEP_WIDTH, BOOK_TOP, STEP_WIDTH, ui::PILL_HEIGHT)) return stepBook(1);
    for (int k = 0; k < ms::kPerBook; k++) {
      if (!ui::isInBox(x, y, pickLeft(k), pickTop(k), PICK_WIDTH, PICK_HEIGHT)) continue;
      return start(viewLevel_, viewVolume_, viewBook_, k) ? TapResult::RedrawFull : TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  void drawMenu(uint8_t* frame) const {
    ui::drawBand(frame, name(), nullptr, true);
    if (!anyFile()) {
      const char* text = cardReady_
                             ? "NO PUZZLES ON THE SD CARD YET. COPY LIME-EASY-V1.TSV AND THE OTHER PUZZLE FILES INTO "
                               "THE /MINESUDOKU FOLDER, AS THE GAME'S README SAYS, THEN OPEN THE GAME AGAIN."
                             : "NO SD CARD. PUZZLES ARE READ FROM THE /MINESUDOKU FOLDER ON THE SD CARD.";
      drawWrapped(frame, Font::Size20, MARGIN, ui::CONTENT_TOP + 24, INNER_WIDTH, text, Align::Center);
      ui::drawDimmedPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "RESUME");
      ui::drawPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "RULES", false);
      return;
    }

    ui::drawTextLeft(frame, Font::Size14, MARGIN, LEVEL_LABEL_TOP, LABEL_HEIGHT, "LEVEL");
    for (int l = 0; l < ms::kLevels; l++) {
      drawChoice(frame, levelLeft(l), LEVEL_TOP, THIRD_WIDTH, ms::kLevelNames[l], l == viewLevel_, hasLevel(l));
    }
    ui::drawTextLeft(frame, Font::Size14, MARGIN, VOLUME_LABEL_TOP, LABEL_HEIGHT, "VOLUME");
    for (int v = 0; v < ms::kVolumes; v++) {
      char label[16];
      std::snprintf(label, sizeof(label), "VOLUME %d", v + 1);
      drawChoice(frame, volumeLeft(v), VOLUME_TOP, HALF_WIDTH, label, v == viewVolume_, hasFile(viewLevel_, v));
    }

    // The steps are signs, drawn a cut bigger than a pill's label so they can be read.
    ui::drawPill(frame, MARGIN, BOOK_TOP, STEP_WIDTH, "", false);
    drawTextInBox(frame, Font::Size30, MARGIN, BOOK_TOP, STEP_WIDTH, ui::PILL_HEIGHT, "-");
    ui::drawPill(frame, MARGIN + INNER_WIDTH - STEP_WIDTH, BOOK_TOP, STEP_WIDTH, "", false);
    drawTextInBox(frame, Font::Size30, MARGIN + INNER_WIDTH - STEP_WIDTH, BOOK_TOP, STEP_WIDTH, ui::PILL_HEIGHT, "+");
    char text[64];
    std::snprintf(text, sizeof(text), "BOOK %d", viewBook_ + 1);
    drawTextInBox(frame, Font::Size30, MARGIN + STEP_WIDTH, BOOK_TOP, INNER_WIDTH - 2 * STEP_WIDTH, ui::PILL_HEIGHT, text);

    // The book's puzzles: a tick on each solved, and the one in progress framed.
    for (int k = 0; k < ms::kPerBook; k++) {
      const int left = pickLeft(k), top = pickTop(k);
      const bool current = isCurrent(viewLevel_, viewVolume_, viewBook_, k);
      drawRectOutline(frame, left, top, PICK_WIDTH, PICK_HEIGHT, current ? ui::FRAME : ui::HAIRLINE);
      std::snprintf(text, sizeof(text), "%d", k + 1);
      drawTextInBox(frame, Font::Size30, left, top, PICK_WIDTH, PICK_HEIGHT, text);
      if (solved_.get(viewLevel_, viewVolume_, ms::puzzleNumber(viewBook_, k))) {
        ui::drawTick(frame, left + PICK_WIDTH - TICK - 8, top + 8, TICK);
      }
    }

    std::snprintf(text, sizeof(text), "%s VOLUME %d: SOLVED %d OF %d", ms::kLevelNames[viewLevel_], viewVolume_ + 1,
                  solved_.count(viewLevel_, viewVolume_), ms::kPerVolume);
    drawLine(frame, RECORD_TOP, text);
    if (note_ != nullptr) {
      drawLine(frame, NOTE_TOP, note_);
    } else if (saved_.playing) {
      std::snprintf(text, sizeof(text), "IN PROGRESS: %s VOL %d, BOOK %d, #%d", ms::kLevelNames[saved_.level],
                    saved_.volume + 1, saved_.book + 1, saved_.puzzle + 1);
      drawLine(frame, NOTE_TOP, text);
    } else {
      drawLine(frame, NOTE_TOP, "TAP A NUMBER TO PLAY.");
    }

    if (saved_.playing) {
      ui::drawPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "RESUME", true);
    } else {
      ui::drawDimmedPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "RESUME");
    }
    ui::drawPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "RULES", false);
  }

  // A line under the puzzles, a cut smaller if it needs it to fit, never shortened.
  static void drawLine(uint8_t* frame, int top, const char* text) {
    const Font font = textWidth(Font::Size14, text) <= INNER_WIDTH ? Font::Size14 : Font::Size10;
    ui::drawTextLeft(frame, font, MARGIN, top, RECORD_HEIGHT, text);
  }

  // A pill in a row of choices: filled when chosen, outlined when it can be, dimmed when its file
  // isn't on the card.
  static void drawChoice(uint8_t* frame, int left, int top, int width, const char* label, bool chosen, bool available) {
    if (!available) {
      ui::drawDimmedPill(frame, left, top, width, label);
    } else {
      ui::drawPill(frame, left, top, width, label, chosen);
    }
  }

  void drawRules(uint8_t* frame) const {
    ui::drawBand(frame, "RULES", nullptr, true);
    int top = ui::CONTENT_TOP + 8;
    for (const char* text : RULES_TEXT) {
      top += drawWrapped(frame, Font::Size14, MARGIN, top, INNER_WIDTH, text) + 16;
    }
  }

  void drawBoard(uint8_t* frame) const {
    ui::drawBand(frame, name(), nullptr, true);

    // Outlined while playing, and solid once solved, with the full refresh.
    char text[64];
    if (solvedNow_) {
      std::snprintf(text, sizeof(text), "SOLVED!  BOOK %d  #%d", saved_.book + 1, saved_.puzzle + 1);
      fillRect(frame, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, true);
    } else {
      std::snprintf(text, sizeof(text), "%s  VOL %d  BOOK %d  #%d", ms::kLevelNames[saved_.level], saved_.volume + 1,
                    saved_.book + 1, saved_.puzzle + 1);
      drawRectOutline(frame, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, 2);
    }
    const bool ticked = !solvedNow_ && solved_.get(saved_.level, saved_.volume, number());
    const int room = ticked ? INNER_WIDTH - TICK - 20 : INNER_WIDTH;
    const Font font = textWidth(Font::Size20, text) <= room - 8 ? Font::Size20 : Font::Size14;
    drawTextInBox(frame, font, MARGIN, STATUS_TOP, room, STATUS_HEIGHT, text, !solvedNow_);
    if (ticked) ui::drawTick(frame, MARGIN + INNER_WIDTH - 12 - TICK, STATUS_TOP + (STATUS_HEIGHT - TICK) / 2, TICK);

    std::snprintf(text, sizeof(text), "MINES MARKED: %d OF %d", ms::minesMarked(saved_.board), ms::kMines);
    drawTextInBox(frame, Font::Size14, MARGIN, COUNT_TOP, INNER_WIDTH, COUNT_HEIGHT, text);

    drawGrid(frame);

    const char* message = messageText(text, sizeof(text));
    const Font messageFont = textWidth(Font::Size14, message) <= INNER_WIDTH ? Font::Size14 : Font::Size10;
    drawTextInBox(frame, messageFont, MARGIN, MESSAGE_TOP, INNER_WIDTH, MESSAGE_HEIGHT, message);

    for (int b = 0; b < BOARD_BUTTONS; b++) {
      if (canAct(static_cast<BoardButton>(b))) {
        ui::drawPill(frame, boardButtonLeft(b), BUTTON_TOP, THIRD_WIDTH, BOARD_LABELS[b], true);
      } else {
        ui::drawDimmedPill(frame, boardButtonLeft(b), BUTTON_TOP, THIRD_WIDTH, BOARD_LABELS[b]);
      }
    }
  }

  // Hairlines between squares and rules between boxes, inside the board's frame. Clues are
  // numbers, framed when more mines are marked around them than they say. A mine is a black
  // disc, the player's own mark, and a clear square a small dot.
  void drawGrid(uint8_t* frame) const {
    drawRectOutline(frame, GRID_LEFT, GRID_TOP, GRID_SIDE, GRID_SIDE, ui::BOARD_FRAME);
    const int span = ms::kSide * CELL;
    for (int k = 1; k < ms::kSide; k++) {
      const bool box = k % ms::kBox == 0;
      const int w = box ? ui::RULE : ui::HAIRLINE;
      const int at = k * CELL - w / 2;
      fillRect(frame, CELLS_LEFT + at, CELLS_TOP, w, span, true);
      fillRect(frame, CELLS_LEFT, CELLS_TOP + at, span, w, true);
    }
    for (int i = 0; i < ms::kCells; i++) {
      const int cx = cellLeft(i) + CELL / 2;
      const int cy = cellTop(i) + CELL / 2;
      if (puzzle_.clue[i] != ms::kNoClue) {
        char digit[2] = {static_cast<char>('0' + puzzle_.clue[i]), '\0'};
        drawTextInBox(frame, Font::Size30, cellLeft(i), cellTop(i), CELL, CELL, digit);
        if (ms::clueOverfull(puzzle_, saved_.board, i)) drawRectOutline(frame, cellLeft(i) + 2, cellTop(i) + 2, CELL - 3, CELL - 3, ui::RULE);
        continue;
      }
      if (saved_.board.mark[i] == ms::Mine) {
        fillDisc(frame, cx, cy, MINE_RADIUS);
      } else if (saved_.board.mark[i] == ms::Clear) {
        fillDisc(frame, cx, cy, CLEAR_RADIUS);
      }
    }
  }

  const char* messageText(char* buffer, size_t size) const {
    if (solvedNow_) return "SOLVED! NEXT FOR ANOTHER.";
    const int unit = ms::overfullUnit(saved_.board);
    if (unit >= 0) {
      char nameText[16];
      unitName(unit, nameText, sizeof(nameText));
      std::snprintf(buffer, size, "%s HAS MORE THAN 3 MINES.", nameText);
      return buffer;
    }
    for (int i = 0; i < ms::kCells; i++) {
      if (ms::clueOverfull(puzzle_, saved_.board, i)) {
        std::snprintf(buffer, size, "THE FRAMED %d HAS TOO MANY MINES.", puzzle_.clue[i]);
        return buffer;
      }
    }
    if (ms::minesMarked(saved_.board) == ms::kMines) return "ALL 27 MINES ARE MARKED, BUT ONE IS WRONG.";
    return "TAP: A MINE, THEN A DOT, THEN BLANK.";
  }

  void load() {
    if (!storage::ready()) return;
    uint8_t data[ms::SAVE_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size) && !ms::unpack(version, data, size, saved_)) {
      Serial.println("Ignoring saved Mine Sudoku game");
    }
    const storage::Blob blob = storage::loadBlob(SOLVED_BLOB, size);
    if (blob && !ms::unpackSolved(blob.get(), size, solved_)) Serial.println("Ignoring Mine Sudoku's solved puzzles");
  }

  // Saved on every change. The save also says where the menu opens, the last puzzle played, so
  // it's never erased; playing is false once a puzzle is solved, so it isn't offered again.
  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    uint8_t data[ms::SAVE_BYTES];
    const size_t size = ms::pack(saved_, data);
    saveFailed_ = !storage::save(SAVE_FILE, ms::SAVE_VERSION, data, size);
  }

  void persistSolved() {
    if (!storage::ready()) {
      solvedFailed_ = false;
      return;
    }
    uint8_t data[ms::SOLVED_BYTES];
    const size_t size = ms::packSolved(solved_, data);
    solvedFailed_ = !storage::saveBlob(SOLVED_BLOB, data, size);
  }

  ms::Saved saved_;
  ms::Solved solved_;
  ms::Puzzle puzzle_{};
  int puzzleKey_ = -1;  // which puzzle puzzle_ holds, as Solved::index
  ms::History history_;
  std::string fileName_[ms::kLevels][ms::kVolumes];
  const char* note_ = nullptr;
  // What the menu shows. Looking through levels, volumes and books doesn't touch the puzzle in
  // progress; starting another one does.
  int viewLevel_ = 0;
  int viewVolume_ = 0;
  int viewBook_ = 0;
  Mode mode_ = Mode::Menu;
  bool solvedNow_ = false;
  bool cardReady_ = false;
  bool loaded_ = false;
  bool saveFailed_ = false;
  bool solvedFailed_ = false;
};

}  // namespace

Game& mineSudokuGame() {
  static MineSudoku game;
  return game;
}
