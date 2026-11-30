#include "minesudoku.h"

#include <Arduino.h>

#include <cstdio>
#include <string>
#include <utility>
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
constexpr int CHOICES = ms::kLevels * ms::kVolumes;

// The board, as Queens lays it out: the status capsule under the band, the board, the rule and
// count, a message line, and four buttons along the bottom.
constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;
constexpr int STATUS_TOP = ui::CONTENT_TOP;
constexpr int STATUS_HEIGHT = 44;
constexpr int TICK = 20;  // the tick on a puzzle solved before
constexpr int CELL = 47;
constexpr int GRID_SIDE = ms::kSide * CELL + 2 * ui::BOARD_FRAME;
constexpr int GRID_LEFT = (SCREEN_WIDTH - GRID_SIDE) / 2;
constexpr int GRID_TOP = STATUS_TOP + STATUS_HEIGHT + 8;
constexpr int CELLS_LEFT = GRID_LEFT + ui::BOARD_FRAME;
constexpr int CELLS_TOP = GRID_TOP + ui::BOARD_FRAME;
constexpr int LINE_HEIGHT = 24;
constexpr int RULE_TOP = GRID_TOP + GRID_SIDE + 6;
constexpr int COUNT_TOP = RULE_TOP + LINE_HEIGHT;
constexpr int BUTTON_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int MESSAGE_TOP = COUNT_TOP + LINE_HEIGHT + 4;
constexpr int MESSAGE_HEIGHT = BUTTON_TOP - 6 - MESSAGE_TOP;
constexpr int BUTTONS = 4;
constexpr int BUTTON_WIDTH = (INNER_WIDTH - (BUTTONS - 1) * GAP) / BUTTONS;
constexpr int MINE_RADIUS = 13;
constexpr int CLEAR_RADIUS = 3;
static_assert(MESSAGE_HEIGHT >= LINE_HEIGHT, "the message line fits above the buttons");

// MORE: a row for each level and volume, and the book under them; then PREVIOUS and START OVER,
// and RULES, anchored at the bottom.
constexpr int ROW_STEP = ui::ROW_HEIGHT + ui::ROW_GAP;
constexpr int BOOK_TOP = ui::CONTENT_TOP + CHOICES * ROW_STEP + 8;
constexpr int STEP_WIDTH = 96;
constexpr int HALF_WIDTH = (INNER_WIDTH - GAP) / 2;
constexpr int MENU_PILLS_TOP = BUTTON_TOP - GAP - ui::PILL_HEIGHT;
static_assert(BOOK_TOP + ui::PILL_HEIGHT + GAP <= MENU_PILLS_TOP, "MORE fits on the screen");

enum class Mode { Board, More, Rules };
enum Button { UNDO, HINT, NEXT, MORE };
enum MenuPill { PREVIOUS, START_OVER, RULES };
enum class Message { Help, WrongMine, WrongDot, Placed, Solved };

const char* const LABELS[BUTTONS] = {"UNDO", "HINT", "NEXT", "MORE"};
const char* const MENU_LABELS[3] = {"PREVIOUS", "START OVER", "RULES"};

constexpr const char* RULES_TEXT[] = {
    "EVERY ROW, EVERY COLUMN AND EVERY 3X3 BOX HOLDS EXACTLY 3 MINES.",
    "A NUMBER IS NEVER A MINE. IT SAYS HOW MANY OF THE 8 SQUARES AROUND IT ARE MINES.",
    "HOLD A SQUARE TO MARK A MINE, AND HOLD IT AGAIN TO TAKE IT OFF. TAP A SQUARE FOR A SMALL DOT, MEANING NO "
    "MINE, AND TAP AGAIN TO TAKE IT OFF. IT'S SOLVED WHEN EVERY MINE IS MARKED: DOTS ARE ONLY YOUR NOTES.",
    "EVERY PUZZLE HAS ONE ANSWER, FOUND BY REASONING. THE BOOKS AND NUMBERS ARE THOSE OF THE PUZZLE FILES ON THE SD "
    "CARD. UP AND DOWN GO TO THE PREVIOUS AND NEXT PUZZLE.",
};

int buttonLeft(int b) { return MARGIN + b * (BUTTON_WIDTH + GAP); }
// PREVIOUS and START OVER side by side, then RULES across the bottom.
int menuPillLeft(int p) { return p == RULES ? MARGIN : MARGIN + p * (HALF_WIDTH + GAP); }
int menuPillTop(int p) { return p == RULES ? BUTTON_TOP : MENU_PILLS_TOP; }
int menuPillWidth(int p) { return p == RULES ? INNER_WIDTH : HALF_WIDTH; }
int rowTop(int c) { return ui::CONTENT_TOP + c * ROW_STEP; }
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

void drawTextRight(uint8_t* frame, Font font, int right, int top, int height, const char* text) {
  ui::drawTextLeft(frame, font, right - textWidth(font, text), top, height, text);
}

void fillDisc(uint8_t* frame, int cx, int cy, int radius) { drawRing(frame, cx, cy, radius, radius, true); }

// The dither of a dimmed control, one dot in four, inside a row that can't be chosen.
void dimRow(uint8_t* frame, int top) {
  const int left = ui::MARGIN;
  const int width = SCREEN_WIDTH - 2 * ui::MARGIN;
  for (int y = top + 2; y < top + ui::ROW_HEIGHT - 2; y++) {
    for (int x = left + 2; x < left + width - 2; x++) {
      if (x % 2 == 0 && y % 2 == 0) setPixel(frame, x, y, true);
    }
  }
}

// Corner brackets inside a square: the one a hint changed.
void drawBrackets(uint8_t* frame, int left, int top) {
  constexpr int arm = 10;
  constexpr int w = 3;
  const int l = left + 3, t = top + 3, r = left + CELL - 3, b = top + CELL - 3;
  fillRect(frame, l, t, arm, w, true);
  fillRect(frame, l, t, w, arm, true);
  fillRect(frame, r - arm, t, arm, w, true);
  fillRect(frame, r - w, t, w, arm, true);
  fillRect(frame, l, b - w, arm, w, true);
  fillRect(frame, l, b - arm, w, arm, true);
  fillRect(frame, r - arm, b - w, arm, w, true);
  fillRect(frame, r - w, b - arm, w, arm, true);
}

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
  // without a restart. The rules show once, on the very first open.
  void open() override {
    bool first = false;
    if (!loaded_) {
      loaded_ = true;
      first = !load();
    }
    scanCard();
    dropFile();
    if (!hasFile(saved_.level, saved_.volume)) chooseAvailable();
    loadPuzzle(false);
    message_ = Message::Help;
    pressCell_ = -1;
    mode_ = first ? Mode::Rules : Mode::Board;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      if (mode_ == Mode::Board) return TapResult::Leave;
      mode_ = Mode::Board;
      return TapResult::Redraw;
    }
    switch (mode_) {
      case Mode::Rules:
        if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) {
          mode_ = Mode::Board;
          return TapResult::Redraw;
        }
        return TapResult::Nothing;
      case Mode::More:
        return tapMore(x, y);
      case Mode::Board:
        break;
    }
    for (int b = 0; b < BUTTONS; b++) {
      if (!ui::isInBox(x, y, buttonLeft(b), BUTTON_TOP, BUTTON_WIDTH, ui::PILL_HEIGHT)) continue;
      if (!canAct(static_cast<Button>(b))) return TapResult::Nothing;
      switch (static_cast<Button>(b)) {
        case UNDO:
          history_.undo(saved_.board);
          hintCell_ = -1;
          return moved(Message::Help);
        case HINT:
          return hint();
        case NEXT:
          return step(1);
        case MORE:
          mode_ = Mode::More;
          return TapResult::Redraw;
      }
    }
    return mark(cellAt(x, y), ms::tapMark);
  }

  // A tap puts a small dot, "no mine", and a hold a mine, as Minesweeper's hold plants a flag.
  bool usesHold() const override { return true; }

  // The square under a finger gets a heavy border while a hold builds: on this panel an unmarked
  // hold looks like a tap that missed.
  TapResult onPress(int x, int y) override {
    const int cell = playable(x, y);
    if (cell < 0) return TapResult::Nothing;
    pressCell_ = cell;
    return TapResult::Redraw;
  }

  TapResult onHold(int x, int y) override { return mark(playable(x, y), ms::holdMark); }

  TapResult onRelease() override {
    if (pressCell_ < 0) return TapResult::Nothing;
    pressCell_ = -1;
    return TapResult::Redraw;
  }

  // As in Queens: on the board, Up and Down go to the previous and next puzzle. On MORE they
  // step through the books.
  TapResult onUpPressed() override { return arrow(-1); }
  TapResult onDownPressed() override { return arrow(1); }

  void draw(uint8_t* frame) override {
    switch (mode_) {
      case Mode::Rules:
        drawRules(frame);
        return;
      case Mode::More:
        drawMore(frame);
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
  bool anyFile() const {
    for (int c = 0; c < CHOICES; c++) {
      if (hasFile(c / ms::kVolumes, c % ms::kVolumes)) return true;
    }
    return false;
  }
  int choice() const { return saved_.level * ms::kVolumes + saved_.volume; }
  int place() const { return saved_.place[saved_.level][saved_.volume]; }
  void setPlace(int p) { saved_.place[saved_.level][saved_.volume] = static_cast<uint16_t>(p); }
  int count() const { return fileCount_ > 0 ? fileCount_ : ms::kPerVolume; }
  bool solved() const { return ready_ && ms::solved(puzzle_, saved_.board); }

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

  // The first level and volume with a file, when the current one has none.
  void chooseAvailable() {
    for (int c = 0; c < CHOICES; c++) {
      if (hasFile(c / ms::kVolumes, c % ms::kVolumes)) {
        saved_.level = static_cast<uint8_t>(c / ms::kVolumes);
        saved_.volume = static_cast<uint8_t>(c % ms::kVolumes);
        return;
      }
    }
  }

  void dropFile() {
    file_.reset();
    fileSize_ = 0;
    fileCount_ = 0;
    fileChoice_ = -1;
  }

  // The current level and volume's file, kept in PSRAM while it's the one in use, so stepping
  // through its puzzles doesn't read the card each time.
  bool readFile() {
    if (fileChoice_ == choice()) return true;
    dropFile();
    if (!hasFile(saved_.level, saved_.volume)) return false;
    const std::string path = std::string(CARD_FOLDER) + "/" + fileName_[saved_.level][saved_.volume];
    size_t size = 0;
    storage::Blob data = storage::readFile(path.c_str(), MAX_FILE, size);
    if (!data) return false;
    file_ = std::move(data);
    fileSize_ = size;
    fileCount_ = ms::countPuzzles(reinterpret_cast<const char*>(file_.get()), fileSize_);
    fileChoice_ = choice();
    return true;
  }

  // The puzzle at the current place onto the board. With `fresh`, the board starts blank, as for
  // a puzzle just moved to; otherwise the saved marks are kept, tidied to the puzzle. ready_ says
  // whether there's a puzzle to play.
  void loadPuzzle(bool fresh) {
    ready_ = false;
    history_.clear();
    hintCell_ = -1;
    if (fresh) saved_.board = ms::Board{};
    if (!readFile() || fileCount_ == 0) return;
    if (place() >= fileCount_) {
      setPlace(0);
      saved_.board = ms::Board{};
    }
    const char* line = nullptr;
    size_t lineSize = 0;
    if (!ms::findPuzzle(reinterpret_cast<const char*>(file_.get()), fileSize_, place() + 1, line, lineSize)) return;
    if (!ms::parseLine(line, lineSize, puzzle_)) return;
    ms::tidy(puzzle_, saved_.board);
    ready_ = true;
  }

  // The square under a screen position, if it's on the board, can be marked and the puzzle is
  // still being played; else -1.
  int playable(int x, int y) const {
    if (mode_ != Mode::Board || !ready_ || solved()) return -1;
    const int cell = cellAt(x, y);
    return cell >= 0 && puzzle_.clue[cell] == ms::kNoClue ? cell : -1;
  }

  // A tap's or a hold's mark on a square, kept for UNDO.
  TapResult mark(int cell, bool (*how)(const ms::Puzzle&, ms::Board&, int)) {
    if (mode_ != Mode::Board || !ready_ || solved() || cell < 0) return TapResult::Nothing;
    const ms::Board before = saved_.board;
    if (!how(puzzle_, saved_.board, cell)) return TapResult::Nothing;
    history_.push(before);
    hintCell_ = -1;
    return moved(Message::Help);
  }

  bool canAct(Button b) const {
    switch (b) {
      case UNDO:
        return ready_ && !solved() && history_.canUndo();
      case HINT:
        return ready_ && !solved();
      case NEXT:
        return fileCount_ > 0;
      case MORE:
        return true;
    }
    return false;
  }

  // A mark changed: saved at once, and a solve counted.
  TapResult moved(Message message) {
    message_ = message;
    if (solved()) {
      message_ = Message::Solved;
      hintCell_ = -1;
      history_.clear();
      persist();
      if (solved_.set(saved_.level, saved_.volume, place() + 1)) persistSolved();
      return TapResult::RedrawFull;
    }
    persist();
    return TapResult::Redraw;
  }

  TapResult hint() {
    const ms::Board before = saved_.board;
    int cell = -1;
    const ms::Hint what = ms::hint(puzzle_, saved_.board, cell);
    if (what == ms::Hint::None) return TapResult::Nothing;
    history_.push(before);
    hintCell_ = cell;
    return moved(what == ms::Hint::WrongMine  ? Message::WrongMine
                 : what == ms::Hint::WrongDot ? Message::WrongDot
                                              : Message::Placed);
  }

  // Another puzzle in the same level and volume, starting blank.
  TapResult goTo(int newPlace) {
    if (fileCount_ == 0) return TapResult::Nothing;
    setPlace(newPlace);
    loadPuzzle(true);
    message_ = Message::Help;
    persist();
    return TapResult::RedrawFull;
  }

  TapResult step(int delta) { return goTo(ms::stepPlace(place(), delta, count())); }

  TapResult arrow(int delta) {
    if (mode_ == Mode::Board) return step(delta);
    if (mode_ == Mode::More && fileCount_ > 0) {
      goTo(ms::stepBook(place(), delta, count()));
      return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  TapResult tapMore(int x, int y) {
    for (int c = 0; c < CHOICES; c++) {
      if (!ui::isInBox(x, y, ui::MARGIN, rowTop(c), SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT)) continue;
      const int level = c / ms::kVolumes, volume = c % ms::kVolumes;
      if (!hasFile(level, volume)) return TapResult::Nothing;
      mode_ = Mode::Board;
      if (c == choice()) return TapResult::Redraw;
      saved_.level = static_cast<uint8_t>(level);
      saved_.volume = static_cast<uint8_t>(volume);
      loadPuzzle(true);
      message_ = Message::Help;
      persist();
      return TapResult::RedrawFull;
    }
    if (fileCount_ > 0) {
      if (ui::isInBox(x, y, MARGIN, BOOK_TOP, STEP_WIDTH, ui::PILL_HEIGHT)) return arrow(-1);
      if (ui::isInBox(x, y, MARGIN + INNER_WIDTH - STEP_WIDTH, BOOK_TOP, STEP_WIDTH, ui::PILL_HEIGHT)) return arrow(1);
    }
    for (int p = 0; p < 3; p++) {
      if (!ui::isInBox(x, y, menuPillLeft(p), menuPillTop(p), menuPillWidth(p), ui::PILL_HEIGHT)) continue;
      switch (static_cast<MenuPill>(p)) {
        case PREVIOUS:
          if (fileCount_ == 0) return TapResult::Nothing;
          mode_ = Mode::Board;
          return step(-1);
        case START_OVER:
          // Clears every mark without asking, as Queens does: it's already a second tap. UNDO
          // can take it back.
          if (!ready_ || !anyMark()) return TapResult::Nothing;
          history_.push(saved_.board);
          saved_.board = ms::Board{};
          hintCell_ = -1;
          mode_ = Mode::Board;
          message_ = Message::Help;
          persist();
          return TapResult::RedrawFull;
        case RULES:
          mode_ = Mode::Rules;
          return TapResult::Redraw;
      }
    }
    return TapResult::Nothing;
  }

  bool anyMark() const {
    for (int i = 0; i < ms::kCells; i++) {
      if (saved_.board.mark[i] != ms::Blank) return true;
    }
    return false;
  }

  void drawBoard(uint8_t* frame) const {
    ui::drawBand(frame, name(), nullptr, true);

    // Outlined while playing, and solid once solved: a fill that appears once, with the full
    // refresh, is the payoff.
    const bool won = solved();
    char text[64];
    if (!ready_) {
      std::snprintf(text, sizeof(text), "NO PUZZLE");
    } else if (won) {
      std::snprintf(text, sizeof(text), "SOLVED   BOOK %d  #%d", ms::bookOf(place()) + 1, ms::inBook(place()) + 1);
    } else {
      std::snprintf(text, sizeof(text), "%s %d   BOOK %d  #%d", ms::kLevelNames[saved_.level], saved_.volume + 1,
                    ms::bookOf(place()) + 1, ms::inBook(place()) + 1);
    }
    if (won) {
      fillRect(frame, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, true);
    } else {
      drawRectOutline(frame, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, 2);
    }
    // A tick on a puzzle solved before, met again unsolved. The text centres in the room left
    // of it, a cut smaller if it has to be.
    const bool ticked = ready_ && !won && solved_.get(saved_.level, saved_.volume, place() + 1);
    const int room = ticked ? INNER_WIDTH - TICK - 20 : INNER_WIDTH;
    const Font font = textWidth(Font::Size20, text) <= room - 8 ? Font::Size20 : Font::Size14;
    drawTextInBox(frame, font, MARGIN, STATUS_TOP, room, STATUS_HEIGHT, text, !won);
    if (ticked) ui::drawTick(frame, MARGIN + INNER_WIDTH - 12 - TICK, STATUS_TOP + (STATUS_HEIGHT - TICK) / 2, TICK);

    drawGrid(frame);

    if (ready_) {
      ui::drawTextLeft(frame, Font::Size14, MARGIN, RULE_TOP, LINE_HEIGHT, "3 MINES PER ROW, COLUMN AND BOX.");
      std::snprintf(text, sizeof(text), "%d OF %d MINES MARKED", ms::minesMarked(saved_.board), ms::kMines);
      ui::drawTextLeft(frame, Font::Size14, MARGIN, COUNT_TOP, LINE_HEIGHT, text);

      // One line at Size20 when it fits, else wrapped at Size14, centred either way.
      char buffer[64];
      const char* message = messageText(buffer, sizeof(buffer));
      if (textWidth(Font::Size20, message) <= INNER_WIDTH) {
        drawTextInBox(frame, Font::Size20, MARGIN, MESSAGE_TOP, INNER_WIDTH, MESSAGE_HEIGHT, message);
      } else {
        const int height = wrappedHeight(Font::Size14, INNER_WIDTH, message);
        drawWrapped(frame, Font::Size14, MARGIN, MESSAGE_TOP + (MESSAGE_HEIGHT - height) / 2, INNER_WIDTH, message, Align::Center);
      }
    }

    for (int b = 0; b < BUTTONS; b++) {
      if (canAct(static_cast<Button>(b))) {
        ui::drawPill(frame, buttonLeft(b), BUTTON_TOP, BUTTON_WIDTH, LABELS[b], true);
      } else {
        ui::drawDimmedPill(frame, buttonLeft(b), BUTTON_TOP, BUTTON_WIDTH, LABELS[b]);
      }
    }
  }

  // Hairlines between squares and rules between boxes, inside the board's frame. Clues are
  // numbers, framed when more mines are marked around them than they say. A mine is a black
  // disc, the player's own mark, and a clear square a small dot. The square a hint changed is
  // bracketed until the next mark.
  void drawGrid(uint8_t* frame) const {
    drawRectOutline(frame, GRID_LEFT, GRID_TOP, GRID_SIDE, GRID_SIDE, ui::BOARD_FRAME);
    if (!ready_) {
      drawEmpty(frame);
      return;
    }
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
        if (ms::clueOverfull(puzzle_, saved_.board, i)) {
          drawRectOutline(frame, cellLeft(i) + 2, cellTop(i) + 2, CELL - 3, CELL - 3, ui::RULE);
        }
        continue;
      }
      if (saved_.board.mark[i] == ms::Mine) {
        fillDisc(frame, cx, cy, MINE_RADIUS);
      } else if (saved_.board.mark[i] == ms::Clear) {
        fillDisc(frame, cx, cy, CLEAR_RADIUS);
      }
      if (i == hintCell_ && !solved()) drawBrackets(frame, cellLeft(i), cellTop(i));
      if (i == pressCell_) drawRectOutline(frame, cellLeft(i) + 1, cellTop(i) + 1, CELL - 1, CELL - 1, ui::FRAME);
    }
  }

  // With nothing to play, the board says where the puzzles go, in the room it has.
  void drawEmpty(uint8_t* frame) const {
    const char* text;
    if (!cardReady_) {
      text = "NO SD CARD. PUZZLES ARE READ FROM THE /MINESUDOKU FOLDER ON THE SD CARD.";
    } else if (!anyFile()) {
      text = "NO PUZZLES ON THE SD CARD YET. COPY LIME-EASY-V1.TSV AND THE OTHER PUZZLE FILES INTO THE /MINESUDOKU "
             "FOLDER, AS THE GAME'S README SAYS, THEN OPEN THE GAME AGAIN.";
    } else {
      text = "THIS PUZZLE COULDN'T BE READ FROM ITS FILE. MORE CHOOSES ANOTHER LEVEL OR VOLUME.";
    }
    const int inset = 24;
    const int width = ms::kSide * CELL - 2 * inset;
    const int top = CELLS_TOP + (ms::kSide * CELL - wrappedHeight(Font::Size20, width, text)) / 2;
    drawWrapped(frame, Font::Size20, CELLS_LEFT + inset, top, width, text, Align::Center);
  }

  const char* messageText(char* buffer, size_t size) const {
    if (solved()) return "SOLVED! NEXT FOR ANOTHER.";
    switch (message_) {
      case Message::WrongMine:
        return "HINT: A WRONG MINE CAME OFF.";
      case Message::WrongDot:
        return "HINT: A MINE BELONGS WHERE THAT DOT WAS.";
      case Message::Placed:
        return "HINT: A MINE BELONGS THERE.";
      case Message::Solved:
      case Message::Help:
        break;
    }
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
    if (ms::minesMarked(saved_.board) == ms::kMines) return "ALL 27 MARKED, BUT ONE IS WRONG.";
    return "TAP FOR A DOT, HOLD FOR A MINE.";
  }

  // Each level and volume with how many you've solved, the one you're on framed and one with no
  // file dimmed; the book you're in; then the lesser actions.
  void drawMore(uint8_t* frame) const {
    ui::drawBand(frame, "MORE", nullptr, true);
    const int width = SCREEN_WIDTH - 2 * ui::MARGIN;
    char text[40];
    for (int c = 0; c < CHOICES; c++) {
      const int level = c / ms::kVolumes, volume = c % ms::kVolumes;
      const int top = rowTop(c);
      const bool present = hasFile(level, volume);
      if (!present) dimRow(frame, top);
      std::snprintf(text, sizeof(text), "%s VOL %d", ms::kLevelNames[level], volume + 1);
      ui::drawRow(frame, top, text, nullptr);
      if (present && c == choice()) drawRectOutline(frame, ui::MARGIN, top, width, ui::ROW_HEIGHT, ui::FRAME);
      if (present) {
        std::snprintf(text, sizeof(text), "SOLVED %d/%d", solved_.count(level, volume), ms::kPerVolume);
      } else {
        std::snprintf(text, sizeof(text), "NO FILE");
      }
      drawTextRight(frame, Font::Size14, ui::MARGIN + width - 14, top, ui::ROW_HEIGHT, text);
    }

    // The book you're in, stepped with - and +, or Up and Down. The steps are signs, drawn a cut
    // bigger than a pill's label so they can be read.
    const bool books = fileCount_ > 0;
    const int plusLeft = MARGIN + INNER_WIDTH - STEP_WIDTH;
    if (books) {
      ui::drawPill(frame, MARGIN, BOOK_TOP, STEP_WIDTH, "", false);
      ui::drawPill(frame, plusLeft, BOOK_TOP, STEP_WIDTH, "", false);
    } else {
      ui::drawDimmedPill(frame, MARGIN, BOOK_TOP, STEP_WIDTH, "");
      ui::drawDimmedPill(frame, plusLeft, BOOK_TOP, STEP_WIDTH, "");
    }
    drawTextInBox(frame, Font::Size30, MARGIN, BOOK_TOP, STEP_WIDTH, ui::PILL_HEIGHT, "-");
    drawTextInBox(frame, Font::Size30, plusLeft, BOOK_TOP, STEP_WIDTH, ui::PILL_HEIGHT, "+");
    std::snprintf(text, sizeof(text), "BOOK %d", ms::bookOf(place()) + 1);
    drawTextInBox(frame, Font::Size30, MARGIN + STEP_WIDTH, BOOK_TOP, INNER_WIDTH - 2 * STEP_WIDTH, ui::PILL_HEIGHT,
                  books ? text : "NO BOOKS");

    for (int p = 0; p < 3; p++) {
      const bool can = p == PREVIOUS ? books : p == START_OVER ? ready_ && anyMark() : true;
      if (can) {
        ui::drawPill(frame, menuPillLeft(p), menuPillTop(p), menuPillWidth(p), MENU_LABELS[p], p != RULES);
      } else {
        ui::drawDimmedPill(frame, menuPillLeft(p), menuPillTop(p), menuPillWidth(p), MENU_LABELS[p]);
      }
    }
  }

  void drawRules(uint8_t* frame) const {
    ui::drawBand(frame, "HOW TO PLAY", nullptr, true);
    // Size20 if every paragraph fits above PLAY, else Size14.
    constexpr int PARAGRAPH_GAP = 16;
    const int room = BUTTON_TOP - GAP - ui::CONTENT_TOP;
    int needed = 0;
    for (const char* paragraph : RULES_TEXT) needed += wrappedHeight(Font::Size20, INNER_WIDTH, paragraph) + PARAGRAPH_GAP;
    const Font font = needed - PARAGRAPH_GAP <= room ? Font::Size20 : Font::Size14;
    int top = ui::CONTENT_TOP;
    for (const char* paragraph : RULES_TEXT) top += drawWrapped(frame, font, MARGIN, top, INNER_WIDTH, paragraph) + PARAGRAPH_GAP;
    ui::drawPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, "PLAY", true);
  }

  // True if there was a save of either kind, so the rules aren't shown again.
  bool load() {
    if (!storage::ready()) return true;
    bool found = false;
    uint8_t data[ms::SAVE_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size)) {
      found = true;
      if (!ms::unpack(version, data, size, saved_)) Serial.println("Ignoring saved Mine Sudoku board");
    }
    const storage::Blob blob = storage::loadBlob(SOLVED_BLOB, size);
    if (blob) {
      found = true;
      if (!ms::unpackSolved(blob.get(), size, solved_)) Serial.println("Ignoring Mine Sudoku's solved puzzles");
    }
    return found;
  }

  // The save is your place in every level and volume, so it outlasts a solved puzzle.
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
  ms::History history_;
  std::string fileName_[ms::kLevels][ms::kVolumes];
  storage::Blob file_;
  size_t fileSize_ = 0;
  int fileCount_ = 0;    // puzzles in file_, 0 with none read
  int fileChoice_ = -1;  // which level and volume file_ is, as choice()
  Message message_ = Message::Help;
  int hintCell_ = -1;
  int pressCell_ = -1;  // the square under a finger that may become a hold
  Mode mode_ = Mode::Board;
  bool ready_ = false;  // puzzle_ is the puzzle at the current place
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
