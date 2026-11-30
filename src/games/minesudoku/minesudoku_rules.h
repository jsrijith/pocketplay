#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// Mine Sudoku's rules, with no screen or card: a 9x9 grid where every row, column and 3x3 box
// holds exactly 3 mines. A clue square is never a mine, and its number is how many of its eight
// neighbours are. The player marks each other square as a mine or as clear.
//
// The puzzles are lines of the tab-separated files the player copies onto the card:
//   name <tab> type <tab> clues <tab> answer <tab> notes
// where clues is 81 characters, '.' or a digit 0-8, and answer is 81 characters, 'O' for a
// mine and '.' for none, row by row from the top left. Lines starting with '#' and blank lines
// aren't puzzles. A book is 12 puzzles in file order, so book b's puzzle p (from 1) is the
// file's puzzle number (b - 1) * 12 + p.
namespace minesudoku {

constexpr int kSide = 9;
constexpr int kCells = kSide * kSide;
constexpr int kBox = 3;
constexpr int kPerUnit = 3;                  // mines in each row, column and box
constexpr int kMines = kSide * kPerUnit;     // 27
constexpr int kUnits = 3 * kSide;            // 9 rows, 9 columns, 9 boxes
constexpr int kNoClue = -1;

constexpr int kLevels = 3;
constexpr int kVolumes = 2;
constexpr int kBooks = 100;
constexpr int kPerBook = 12;
constexpr int kPerVolume = kBooks * kPerBook;  // 1200
constexpr const char* kLevelNames[kLevels] = {"EASY", "MEDIUM", "HARD"};

constexpr int rowOf(int cell) { return cell / kSide; }
constexpr int colOf(int cell) { return cell % kSide; }
constexpr int boxOf(int cell) { return (rowOf(cell) / kBox) * kBox + colOf(cell) / kBox; }

// Unit u is row u for u < 9, column u - 9 for u < 18, and box u - 18 above that.
constexpr int unitCell(int unit, int slot) {
  if (unit < kSide) return unit * kSide + slot;
  if (unit < 2 * kSide) return slot * kSide + (unit - kSide);
  const int box = unit - 2 * kSide;
  return ((box / kBox) * kBox + slot / kBox) * kSide + (box % kBox) * kBox + slot % kBox;
}

// The squares around a cell, up to 8, into out. Returns how many.
inline int neighbours(int cell, int* out) {
  int n = 0;
  const int r = rowOf(cell), c = colOf(cell);
  for (int dr = -1; dr <= 1; dr++) {
    for (int dc = -1; dc <= 1; dc++) {
      if (dr == 0 && dc == 0) continue;
      const int rr = r + dr, cc = c + dc;
      if (rr < 0 || rr >= kSide || cc < 0 || cc >= kSide) continue;
      out[n++] = rr * kSide + cc;
    }
  }
  return n;
}

struct Puzzle {
  int8_t clue[kCells];  // 0-8, or kNoClue
  bool mine[kCells];
};

// Checks an answer and its clues agree: 3 mines in every unit, no clue on a mine, and every clue
// the count of mines around it.
inline bool consistent(const Puzzle& p) {
  for (int u = 0; u < kUnits; u++) {
    int mines = 0;
    for (int s = 0; s < kSide; s++) mines += p.mine[unitCell(u, s)] ? 1 : 0;
    if (mines != kPerUnit) return false;
  }
  for (int i = 0; i < kCells; i++) {
    if (p.clue[i] == kNoClue) continue;
    if (p.mine[i]) return false;
    int around[8];
    const int n = neighbours(i, around);
    int mines = 0;
    for (int k = 0; k < n; k++) mines += p.mine[around[k]] ? 1 : 0;
    if (mines != p.clue[i]) return false;
  }
  return true;
}

// One line, without its line ending, into a puzzle. False, leaving `out` alone, unless the
// clues and the answer are there, the right length, and agree.
inline bool parseLine(const char* line, size_t size, Puzzle& out) {
  // The fields between tabs: name, type, clues, answer.
  const char* field[4] = {};
  size_t length[4] = {};
  int f = 0;
  size_t start = 0;
  for (size_t i = 0; i <= size && f < 4; i++) {
    if (i == size || line[i] == '\t') {
      field[f] = line + start;
      length[f] = i - start;
      f++;
      start = i + 1;
    }
  }
  if (f < 4) return false;
  const char* clues = field[2];
  const char* answer = field[3];
  size_t answerLength = length[3];
  while (answerLength > 0 && (answer[answerLength - 1] == '\r' || answer[answerLength - 1] == ' ')) answerLength--;
  if (length[2] != kCells || answerLength != kCells) return false;
  Puzzle p;
  for (int i = 0; i < kCells; i++) {
    const char c = clues[i];
    if (c == '.') {
      p.clue[i] = kNoClue;
    } else if (c >= '0' && c <= '8') {
      p.clue[i] = static_cast<int8_t>(c - '0');
    } else {
      return false;
    }
    const char a = answer[i];
    if (a != 'O' && a != '.') return false;
    p.mine[i] = a == 'O';
  }
  if (!consistent(p)) return false;
  out = p;
  return true;
}

inline bool isPuzzleLine(const char* line, size_t size) {
  if (size > 0 && line[0] == '#') return false;
  for (size_t i = 0; i < size; i++) {
    if (line[i] != ' ' && line[i] != '\t' && line[i] != '\r') return true;
  }
  return false;
}

// The file's puzzle number `number` (from 1), as its line without the line ending. False if the
// file has fewer puzzles.
inline bool findPuzzle(const char* text, size_t size, int number, const char*& line, size_t& lineSize) {
  if (number < 1) return false;
  int seen = 0;
  size_t start = 0;
  while (start < size) {
    size_t end = start;
    while (end < size && text[end] != '\n') end++;
    if (isPuzzleLine(text + start, end - start) && ++seen == number) {
      line = text + start;
      lineSize = end - start;
      if (lineSize > 0 && line[lineSize - 1] == '\r') lineSize--;
      return true;
    }
    start = end + 1;
  }
  return false;
}

// How many puzzles a file holds.
inline int countPuzzles(const char* text, size_t size) {
  int count = 0;
  size_t start = 0;
  while (start < size) {
    size_t end = start;
    while (end < size && text[end] != '\n') end++;
    if (isPuzzleLine(text + start, end - start)) count++;
    start = end + 1;
  }
  return count;
}

// A puzzle's place in its file, from 0, as its book and its number in the book, both from 0.
// The file's puzzle number, as findPuzzle() counts, is place + 1.
constexpr int puzzleNumber(int book, int puzzle) { return book * kPerBook + puzzle + 1; }
constexpr int bookOf(int place) { return place / kPerBook; }
constexpr int inBook(int place) { return place % kPerBook; }

// One place on, or back, wrapping round a file of `count` puzzles.
constexpr int stepPlace(int place, int delta, int count) { return ((place + delta) % count + count) % count; }

// The first puzzle of the book before or after, wrapping round the file's books. A file's last
// book can be short, but it always has a first puzzle.
constexpr int stepBook(int place, int delta, int count) {
  const int books = (count + kPerBook - 1) / kPerBook;
  return stepPlace(bookOf(place), delta, books) * kPerBook;
}

// What the player has put on a square. A clue square is always Blank.
enum Mark : uint8_t { Blank = 0, Mine = 1, Clear = 2 };

struct Board {
  uint8_t mark[kCells] = {};
  bool operator==(const Board& o) const {
    for (int i = 0; i < kCells; i++) {
      if (mark[i] != o.mark[i]) return false;
    }
    return true;
  }
};

// A tap marks a dot, "no mine", and takes it off again. A tap on a mine turns it into a dot.
// False on a clue square, which can't be marked.
inline bool tapMark(const Puzzle& p, Board& b, int cell) {
  if (cell < 0 || cell >= kCells || p.clue[cell] != kNoClue) return false;
  b.mark[cell] = b.mark[cell] == Clear ? Blank : Clear;
  return true;
}

// A hold marks a mine, and takes it off again.
inline bool holdMark(const Puzzle& p, Board& b, int cell) {
  if (cell < 0 || cell >= kCells || p.clue[cell] != kNoClue) return false;
  b.mark[cell] = b.mark[cell] == Mine ? Blank : Mine;
  return true;
}

inline int minesMarked(const Board& b) {
  int n = 0;
  for (int i = 0; i < kCells; i++) n += b.mark[i] == Mine ? 1 : 0;
  return n;
}

inline int minesInUnit(const Board& b, int unit) {
  int n = 0;
  for (int s = 0; s < kSide; s++) n += b.mark[unitCell(unit, s)] == Mine ? 1 : 0;
  return n;
}

// The first row, column or box with more than 3 mines marked, or -1.
inline int overfullUnit(const Board& b) {
  for (int u = 0; u < kUnits; u++) {
    if (minesInUnit(b, u) > kPerUnit) return u;
  }
  return -1;
}

// A clue with more mines marked around it than its number.
inline bool clueOverfull(const Puzzle& p, const Board& b, int cell) {
  if (p.clue[cell] == kNoClue) return false;
  int around[8];
  const int n = neighbours(cell, around);
  int mines = 0;
  for (int k = 0; k < n; k++) mines += b.mark[around[k]] == Mine ? 1 : 0;
  return mines > p.clue[cell];
}

// Solved once the mines marked are exactly the answer's. Clear marks don't count either way.
inline bool solved(const Puzzle& p, const Board& b) {
  for (int i = 0; i < kCells; i++) {
    if ((b.mark[i] == Mine) != p.mine[i]) return false;
  }
  return true;
}

// What HINT did, from the answer the file gives: took off a mine that's wrong, else a dot where a
// mine belongs, else marked a mine. The cell it changed is in `cell`.
enum class Hint { None, WrongMine, WrongDot, Placed };

inline Hint hint(const Puzzle& p, Board& b, int& cell) {
  for (int i = 0; i < kCells; i++) {
    if (b.mark[i] == Mine && !p.mine[i]) {
      b.mark[i] = Blank;
      cell = i;
      return Hint::WrongMine;
    }
  }
  for (int i = 0; i < kCells; i++) {
    if (b.mark[i] == Clear && p.mine[i]) {
      b.mark[i] = Blank;
      cell = i;
      return Hint::WrongDot;
    }
  }
  for (int i = 0; i < kCells; i++) {
    if (p.mine[i] && b.mark[i] != Mine) {
      b.mark[i] = Mine;
      cell = i;
      return Hint::Placed;
    }
  }
  return Hint::None;
}

// Drops any mark on a clue square or out of range, for a board saved against an edited file.
// True if it changed anything.
inline bool tidy(const Puzzle& p, Board& b) {
  bool changed = false;
  for (int i = 0; i < kCells; i++) {
    if (b.mark[i] > Clear || (p.clue[i] != kNoClue && b.mark[i] != Blank)) {
      b.mark[i] = Blank;
      changed = true;
    }
  }
  return changed;
}

// Every board before the current one, for UNDO. In memory only. START OVER is one step too, so
// it can be undone.
class History {
 public:
  static constexpr size_t kMax = 200;
  void push(const Board& b) {
    if (past_.size() == kMax) past_.erase(past_.begin());
    past_.push_back(b);
  }
  bool canUndo() const { return !past_.empty(); }
  bool undo(Board& b) {
    if (past_.empty()) return false;
    b = past_.back();
    past_.pop_back();
    return true;
  }
  void clear() { past_.clear(); }

 private:
  std::vector<Board> past_;
};

// Which puzzles are solved: a bit for each, by level, volume and number in the file.
constexpr int kSolvedBits = kLevels * kVolumes * kPerVolume;
constexpr int kSolvedBytes = (kSolvedBits + 7) / 8;

struct Solved {
  uint8_t bits[kSolvedBytes] = {};
  static int index(int level, int volume, int number) { return (level * kVolumes + volume) * kPerVolume + number - 1; }
  bool get(int level, int volume, int number) const {
    if (number < 1 || number > kPerVolume) return false;
    const int i = index(level, volume, number);
    return (bits[i / 8] >> (i % 8)) & 1;
  }
  // True if it wasn't set before.
  bool set(int level, int volume, int number) {
    if (number < 1 || number > kPerVolume || get(level, volume, number)) return false;
    const int i = index(level, volume, number);
    bits[i / 8] = static_cast<uint8_t>(bits[i / 8] | (1u << (i % 8)));
    return true;
  }
  int count(int level, int volume) const {
    int n = 0;
    for (int k = 1; k <= kPerVolume; k++) n += get(level, volume, k) ? 1 : 0;
    return n;
  }
};

}  // namespace minesudoku
