#pragma once

// The two decks' patches, read off the game's cards: '#' is a square, '.' is empty, and '|'
// starts the next row. Each deck is in the order of its card numbers, S01..S10 and P01..P30.
// No screen or card, so it can be tested off the device.
namespace patchworkdoodle {

struct Shape {
  const char* rows;
};

constexpr int kMaxWidth = 5;
constexpr int kMaxHeight = 4;

// The starter cards, each 7 squares.
constexpr Shape kStarter[] = {
    {"..#|.##|.#.|###"},      // S01
    {".#..|####|#..#"},       // S02
    {"..###|..#..|###.."},    // S03
    {"..#.|####|.##."},       // S04
    {".#..|####|.#..|.#.."},  // S05
    {"..#..|###..|..###"},    // S06
    {".#.|###|.#.|##."},      // S07
    {"..#..|#####|..#.."},    // S08
    {"##..|.#.#|.###"},       // S09
    {".#...|#####|...#."},    // S10
};

// The play cards, 1 to 6 squares.
constexpr Shape kPlay[] = {
    {"###|.#."},         // P01
    {".#.|###|.#."},     // P02
    {"##"},              // P03
    {"##"},              // P04
    {"###"},             // P05
    {"##|#."},           // P06
    {".#.|.#.|###"},     // P07
    {"####|#..#"},       // P08
    {"###|..#"},         // P09
    {"##|#."},           // P10
    {"#"},               // P11
    {"#####|..#.."},     // P12
    {".#.|###|##."},     // P13
    {"####"},            // P14
    {"###|#.#"},         // P15
    {"##.|.##"},         // P16
    {"..#.|####|..#."},  // P17
    {"##|##"},           // P18
    {"##"},              // P19
    {"###|..#|..#"},     // P20
    {"#"},               // P21
    {"###"},             // P22
    {"#"},               // P23
    {"#..|##.|.##"},     // P24
    {"##..|.###"},       // P25
    {"##.|.##|##."},     // P26
    {"#..|###|..#"},     // P27
    {"#..|##.|###"},     // P28
    {"###|##."},         // P29
    {"####|.#.."},       // P30
};

constexpr int kStarterCount = sizeof(kStarter) / sizeof(kStarter[0]);
constexpr int kPlayCount = sizeof(kPlay) / sizeof(kPlay[0]);

// Squares across the widest row.
inline int width(const Shape& shape) {
  int widest = 0, run = 0;
  for (const char* p = shape.rows; *p != '\0'; p++) {
    if (*p == '|') {
      run = 0;
    } else if (++run > widest) {
      widest = run;
    }
  }
  return widest;
}

inline int height(const Shape& shape) {
  int rows = 1;
  for (const char* p = shape.rows; *p != '\0'; p++) {
    if (*p == '|') rows++;
  }
  return rows;
}

inline bool filled(const Shape& shape, int x, int y) {
  int row = 0, column = 0;
  for (const char* p = shape.rows; *p != '\0'; p++) {
    if (*p == '|') {
      row++;
      column = 0;
      continue;
    }
    if (row == y && column == x) return *p == '#';
    column++;
  }
  return false;
}

inline int squares(const Shape& shape) {
  int n = 0;
  for (const char* p = shape.rows; *p != '\0'; p++) {
    if (*p == '#') n++;
  }
  return n;
}

}  // namespace patchworkdoodle
