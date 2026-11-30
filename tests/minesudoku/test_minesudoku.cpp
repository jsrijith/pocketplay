// Mine Sudoku: line parsing, puzzle numbering, marking, solving and save packing, on the PC.
// The puzzle here is made up in the test, from a mine layout with 3 in every unit; no puzzle
// from anywhere else is used.
#include <cstdio>
#include <cstring>
#include <string>

#include "minesudoku_rules.h"
#include "minesudoku_save.h"

namespace ms = minesudoku;

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                              \
  do {                                                           \
    checks++;                                                    \
    if (!(cond)) {                                               \
      failures++;                                                \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    }                                                            \
  } while (0)

// A mine in (r, c) when (c + s) % 9 < 3, with s = 3 * (r % 3) + r / 3: each row's three mines
// sit together, and the rows' starts cover every column and box three times.
static bool patternMine(int cell) {
  const int r = ms::rowOf(cell), c = ms::colOf(cell);
  const int s = 3 * (r % 3) + r / 3;
  return (c + s) % 9 < 3;
}

static std::string answerString() {
  std::string a;
  for (int i = 0; i < ms::kCells; i++) a += patternMine(i) ? 'O' : '.';
  return a;
}

static int countAround(const std::string& answer, int cell) {
  int around[8];
  const int n = ms::neighbours(cell, around);
  int mines = 0;
  for (int k = 0; k < n; k++) mines += answer[around[k]] == 'O' ? 1 : 0;
  return mines;
}

// Clues on every non-mine square whose index is a multiple of 5.
static std::string cluesString(const std::string& answer) {
  std::string c(ms::kCells, '.');
  for (int i = 0; i < ms::kCells; i++) {
    if (answer[i] != 'O' && i % 5 == 0) c[i] = static_cast<char>('0' + countAround(answer, i));
  }
  return c;
}

static std::string lineFor(const std::string& name, const std::string& clues, const std::string& answer) {
  return name + "\tlime\t" + clues + "\t" + answer + "\t{\"work\": 9}";
}

static int firstClue(const ms::Puzzle& p) {
  int i = 0;
  while (p.clue[i] == ms::kNoClue) i++;
  return i;
}

static bool parse(const std::string& line, ms::Puzzle& p) { return ms::parseLine(line.data(), line.size(), p); }

static void testParse() {
  const std::string answer = answerString();
  const std::string clues = cluesString(answer);
  ms::Puzzle p;
  CHECK(parse(lineFor("puzzle-1", clues, answer), p));
  int mines = 0;
  for (int i = 0; i < ms::kCells; i++) mines += p.mine[i] ? 1 : 0;
  CHECK(mines == ms::kMines);
  const int clue = firstClue(p);
  CHECK(clue > 0 && p.clue[clue] == countAround(answer, clue));
  CHECK(p.clue[clue + 1] == ms::kNoClue);
  // A Windows line ending and no notes field are both fine.
  CHECK(parse("p\tlime\t" + clues + "\t" + answer + "\r", p));

  // Each kind of bad line is refused, and leaves the puzzle as it was.
  ms::Puzzle before = p;
  CHECK(!parse("p\tlime\t" + clues, p));                                    // no answer
  CHECK(!parse("p\tlime\t" + clues.substr(1) + "\t" + answer, p));          // short clues
  CHECK(!parse("p\tlime\t" + clues + "\t" + answer.substr(1), p));          // short answer
  std::string badChar = clues;
  badChar[1] = '9';
  CHECK(!parse(lineFor("p", badChar, answer), p));                          // a 9 can't be
  std::string wrongClue = clues;
  const size_t at = wrongClue.find_first_not_of('.');
  wrongClue[at] = static_cast<char>(wrongClue[at] == '0' ? '1' : '0');
  CHECK(!parse(lineFor("p", wrongClue, answer), p));                        // count doesn't match
  std::string onMine = clues;
  int mineCell = 0;
  while (answer[mineCell] != 'O') mineCell++;
  onMine[mineCell] = static_cast<char>('0' + countAround(answer, mineCell));
  CHECK(!parse(lineFor("p", onMine, answer), p));                           // clue on a mine
  std::string fourInRow = answer;
  for (int c = 0; c < ms::kSide; c++) {
    if (fourInRow[c] == '.') {
      fourInRow[c] = 'O';
      break;
    }
  }
  CHECK(!parse(lineFor("p", std::string(ms::kCells, '.'), fourInRow), p));  // 4 in row 1
  std::string badAnswer = answer;
  badAnswer[0] = 'X';
  CHECK(!parse(lineFor("p", std::string(ms::kCells, '.'), badAnswer), p));
  CHECK(std::memcmp(&p, &before, sizeof(p)) == 0);
}

static void testNumbering() {
  const std::string answer = answerString();
  const std::string clues = cluesString(answer);
  // Two comment lines and a blank line first, as the source's files have, and a blank line
  // in the middle, which doesn't count.
  std::string file = "# Generated 24 puzzles\n\n# Command line: ...\n";
  for (int k = 1; k <= 24; k++) {
    file += lineFor("puzzle-" + std::to_string(k), clues, answer) + "\r\n";
    if (k == 5) file += "\n";
  }
  const char* line = nullptr;
  size_t size = 0;
  CHECK(ms::findPuzzle(file.data(), file.size(), 1, line, size));
  CHECK(std::string(line, size).rfind("puzzle-1\t", 0) == 0);
  CHECK(line[size - 1] != '\r');
  // Book 2's first puzzle is the 13th.
  CHECK(ms::puzzleNumber(1, 0) == 13);
  CHECK(ms::findPuzzle(file.data(), file.size(), ms::puzzleNumber(1, 0), line, size));
  CHECK(std::string(line, size).rfind("puzzle-13\t", 0) == 0);
  CHECK(ms::findPuzzle(file.data(), file.size(), 24, line, size));
  CHECK(std::string(line, size).rfind("puzzle-24\t", 0) == 0);
  CHECK(!ms::findPuzzle(file.data(), file.size(), 25, line, size));
  CHECK(!ms::findPuzzle(file.data(), file.size(), 0, line, size));
  ms::Puzzle p;
  CHECK(ms::findPuzzle(file.data(), file.size(), 6, line, size) && ms::parseLine(line, size, p));
  CHECK(ms::puzzleNumber(99, 11) == ms::kPerVolume);
}

static void testPlay() {
  const std::string answer = answerString();
  ms::Puzzle p;
  CHECK(parse(lineFor("p", cluesString(answer), answer), p));
  ms::Board b;
  const int clue = firstClue(p);
  // A clue square, or off the board, takes no mark.
  CHECK(!ms::tapMark(p, b, clue) && !ms::holdMark(p, b, clue));
  CHECK(!ms::tapMark(p, b, -1) && !ms::holdMark(p, b, -1));
  CHECK(!ms::tapMark(p, b, ms::kCells) && !ms::holdMark(p, b, ms::kCells));
  // A tap puts a dot and takes it off.
  CHECK(ms::tapMark(p, b, 1) && b.mark[1] == ms::Clear);
  CHECK(ms::tapMark(p, b, 1) && b.mark[1] == ms::Blank);
  // A hold puts a mine and takes it off, from blank or from a dot.
  CHECK(ms::holdMark(p, b, 1) && b.mark[1] == ms::Mine);
  CHECK(ms::holdMark(p, b, 1) && b.mark[1] == ms::Blank);
  CHECK(ms::tapMark(p, b, 1) && ms::holdMark(p, b, 1) && b.mark[1] == ms::Mine);
  // A tap on a mine turns it into a dot.
  CHECK(ms::tapMark(p, b, 1) && b.mark[1] == ms::Clear);
  CHECK(ms::tapMark(p, b, 1) && b.mark[1] == ms::Blank);

  // Row 1's three mines, then one more square in it, overfills the row.
  ms::Board full;
  for (int i = 0; i < ms::kCells; i++) {
    if (p.mine[i]) full.mark[i] = ms::Mine;
  }
  CHECK(ms::solved(p, full));
  CHECK(ms::minesMarked(full) == ms::kMines);
  CHECK(ms::overfullUnit(full) == -1);
  for (int i = 0; i < ms::kCells; i++) CHECK(!ms::clueOverfull(p, full, i));
  // Clear marks on the other squares don't change it.
  ms::Board cleared = full;
  for (int i = 0; i < ms::kCells; i++) {
    if (!p.mine[i] && p.clue[i] == ms::kNoClue) cleared.mark[i] = ms::Clear;
  }
  CHECK(ms::solved(p, cleared));
  // One mine missing, or one too many, isn't solved.
  ms::Board missing = full;
  int firstMine = 0;
  while (!p.mine[firstMine]) firstMine++;
  missing.mark[firstMine] = ms::Clear;
  CHECK(!ms::solved(p, missing));
  ms::Board extra = full;
  int spare = 0;
  while (p.mine[spare] || p.clue[spare] != ms::kNoClue || ms::rowOf(spare) != 0) spare++;
  extra.mark[spare] = ms::Mine;
  CHECK(!ms::solved(p, extra));
  CHECK(ms::overfullUnit(extra) == 0);  // row 1
  CHECK(ms::minesInUnit(extra, 0) == 4);
  // A clue next to the extra mine now has too many around it, if one is there.
  bool anyOver = false;
  for (int i = 0; i < ms::kCells; i++) anyOver = anyOver || ms::clueOverfull(p, extra, i);
  int around[8];
  const int n = ms::neighbours(spare, around);
  bool clueNear = false;
  for (int k = 0; k < n; k++) clueNear = clueNear || p.clue[around[k]] != ms::kNoClue;
  CHECK(anyOver == clueNear);

  // Units: row, column and box indexing agree with rowOf, colOf and boxOf.
  for (int u = 0; u < ms::kUnits; u++) {
    for (int s = 0; s < ms::kSide; s++) {
      const int cell = ms::unitCell(u, s);
      if (u < 9) CHECK(ms::rowOf(cell) == u);
      else if (u < 18) CHECK(ms::colOf(cell) == u - 9);
      else CHECK(ms::boxOf(cell) == u - 18);
    }
  }
  // Corners have 3 neighbours, edges 5, the middle 8.
  CHECK(ms::neighbours(0, around) == 3);
  CHECK(ms::neighbours(4, around) == 5);
  CHECK(ms::neighbours(40, around) == 8);

  // A mark left on a clue square, as from a save against an edited file, is dropped.
  ms::Board stale;
  stale.mark[clue] = ms::Mine;
  stale.mark[1] = ms::Clear;
  CHECK(ms::tidy(p, stale) && stale.mark[clue] == ms::Blank && stale.mark[1] == ms::Clear);
  CHECK(!ms::tidy(p, stale));

  // UNDO goes back a step at a time, and keeps at most kMax.
  ms::History h;
  ms::Board now;
  CHECK(!h.canUndo());
  h.push(now);
  CHECK(ms::holdMark(p, now, 1));
  CHECK(h.canUndo() && h.undo(now) && now.mark[1] == ms::Blank && !h.canUndo());
  for (size_t k = 0; k < ms::History::kMax + 10; k++) h.push(now);
  size_t steps = 0;
  while (h.undo(now)) steps++;
  CHECK(steps == ms::History::kMax);
}

static void testSteps() {
  // Puzzles counted as findPuzzle() numbers them.
  const std::string answer = answerString();
  const std::string line = lineFor("p", cluesString(answer), answer);
  std::string file = "# made up\n\n";
  for (int k = 0; k < 30; k++) file += line + "\n";
  CHECK(ms::countPuzzles(file.data(), file.size()) == 30);
  CHECK(ms::countPuzzles("", 0) == 0);
  CHECK(ms::countPuzzles("# only a comment\n\n", 18) == 0);

  // Places, books and wrapping.
  CHECK(ms::bookOf(0) == 0 && ms::inBook(0) == 0);
  CHECK(ms::bookOf(30) == 2 && ms::inBook(30) == 6);  // book 3, puzzle 7
  CHECK(ms::puzzleNumber(ms::bookOf(30), ms::inBook(30)) == 31);
  CHECK(ms::stepPlace(0, -1, 1200) == 1199);
  CHECK(ms::stepPlace(1199, 1, 1200) == 0);
  CHECK(ms::stepPlace(5, 1, 30) == 6);
  CHECK(ms::stepBook(30, 1, 1200) == 36);
  CHECK(ms::stepBook(30, -1, 1200) == 12);
  CHECK(ms::stepBook(5, -1, 1200) == 1188);     // book 1 back to book 100
  CHECK(ms::stepBook(1195, 1, 1200) == 0);      // book 100 on to book 1
  // A file of 30 has books of 12, 12 and 6, and the last still wraps.
  CHECK(ms::stepBook(13, 1, 30) == 24);
  CHECK(ms::stepBook(25, 1, 30) == 0);
  CHECK(ms::stepBook(0, -1, 30) == 24);

  // HINT: a wrong mine first, then a wrong dot, then a mine where one belongs.
  ms::Puzzle p;
  CHECK(parse(line, p));
  int wrongMine = 0;
  while (p.mine[wrongMine] || p.clue[wrongMine] != ms::kNoClue) wrongMine++;
  int firstMine = 0;
  while (!p.mine[firstMine]) firstMine++;
  int secondMine = firstMine + 1;
  while (!p.mine[secondMine]) secondMine++;
  ms::Board b;
  b.mark[wrongMine] = ms::Mine;
  b.mark[secondMine] = ms::Clear;
  int cell = -1;
  CHECK(ms::hint(p, b, cell) == ms::Hint::WrongMine && cell == wrongMine && b.mark[wrongMine] == ms::Blank);
  CHECK(ms::hint(p, b, cell) == ms::Hint::WrongDot && cell == secondMine && b.mark[secondMine] == ms::Blank);
  CHECK(ms::hint(p, b, cell) == ms::Hint::Placed && cell == firstMine && b.mark[firstMine] == ms::Mine);
  int hints = 1;
  while (ms::hint(p, b, cell) == ms::Hint::Placed) hints++;
  CHECK(hints == ms::kMines && ms::solved(p, b));
  CHECK(ms::hint(p, b, cell) == ms::Hint::None);
}

static void testSave() {
  ms::Saved s;
  s.level = 2;
  s.volume = 1;
  s.place[0][0] = 0;
  s.place[1][1] = 517;
  s.place[2][1] = ms::kPerVolume - 1;
  for (int i = 0; i < ms::kCells; i++) s.board.mark[i] = static_cast<uint8_t>(i % 3);
  uint8_t data[ms::SAVE_BYTES];
  CHECK(ms::pack(s, data) == ms::SAVE_BYTES);
  ms::Saved back;
  CHECK(ms::unpack(ms::SAVE_VERSION, data, sizeof(data), back));
  CHECK(back.level == 2 && back.volume == 1);
  CHECK(back.place[0][0] == 0 && back.place[1][1] == 517 && back.place[2][1] == ms::kPerVolume - 1 && back.place[1][0] == 0);
  CHECK(back.board == s.board);

  // Anything out of range is refused, and leaves the state alone.
  auto refused = [&](size_t at, uint8_t value) {
    uint8_t bad[ms::SAVE_BYTES];
    std::memcpy(bad, data, sizeof(bad));
    bad[at] = value;
    ms::Saved out;
    out.place[0][0] = 7;
    const bool ok = ms::unpack(ms::SAVE_VERSION, bad, sizeof(bad), out);
    return !ok && out.level == 0 && out.place[0][0] == 7;
  };
  CHECK(refused(0, 3));
  CHECK(refused(1, 2));
  CHECK(refused(3, 0x05));                                        // place 0 of easy 1 as 1280
  CHECK(refused(2 + ms::kPlaceBytes, 0xFF));                      // a mark of 3
  CHECK(refused(2 + ms::kPlaceBytes + ms::kMarkBytes - 1, 0xFC)); // spare bits set
  ms::Saved out;
  CHECK(!ms::unpack(ms::SAVE_VERSION - 1, data, sizeof(data), out));
  CHECK(!ms::unpack(ms::SAVE_VERSION, data, sizeof(data) - 1, out));

  // The solved marks.
  ms::Solved solved;
  CHECK(solved.set(0, 0, 1));
  CHECK(!solved.set(0, 0, 1));
  CHECK(solved.set(2, 1, ms::kPerVolume));
  CHECK(!solved.set(1, 0, 0));
  CHECK(!solved.set(1, 0, ms::kPerVolume + 1));
  CHECK(solved.get(0, 0, 1) && solved.get(2, 1, ms::kPerVolume) && !solved.get(0, 0, 2) && !solved.get(1, 0, 1));
  CHECK(solved.count(0, 0) == 1 && solved.count(2, 1) == 1 && solved.count(1, 1) == 0);
  uint8_t blob[ms::SOLVED_BYTES];
  CHECK(ms::packSolved(solved, blob) == ms::SOLVED_BYTES);
  ms::Solved again;
  CHECK(ms::unpackSolved(blob, sizeof(blob), again));
  CHECK(again.get(0, 0, 1) && again.get(2, 1, ms::kPerVolume) && again.count(0, 0) == 1);
  CHECK(!ms::unpackSolved(blob, sizeof(blob) - 1, again));
  blob[0] = 9;
  CHECK(!ms::unpackSolved(blob, sizeof(blob), again));
}

int main() {
  testParse();
  testNumbering();
  testPlay();
  testSteps();
  testSave();
  std::printf("minesudoku: %d checks, %d failed\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
