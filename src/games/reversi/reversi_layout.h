#pragma once

// Where Reversi's pieces sit on the 480 x 800 portrait screen, with no screen code,
// so the draw code and the taps read the same numbers.
namespace reversi {

struct Rect {
  int x, y, w, h;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

namespace layout {

constexpr int kScreenWidth = 480;
constexpr int kScreenHeight = 800;
constexpr int kContentTop = 108;  // ui::CONTENT_TOP
constexpr int kSide = 16;
constexpr int kBodyWidth = kScreenWidth - 2 * kSide;
constexpr int kGap = 12;
constexpr int kPillHeight = 52;  // ui::PILL_HEIGHT
constexpr int kBottom = kScreenHeight - 16;
constexpr int kPillTop = kBottom - kPillHeight;

// --- The menu: the record, the four choices, the rule, then PLAY at the bottom ---

constexpr int kRowMargin = 12;  // ui::MARGIN, where ui::drawRow() puts a row
constexpr int kRowHeight = 62;  // ui::ROW_HEIGHT
constexpr int kRowGap = 4;      // ui::ROW_GAP
constexpr int kRecordHeight = 26;
constexpr int kRecordRuleTop = kContentTop + kRecordHeight + 6;
constexpr int kChoicesTop = kRecordRuleTop + 3 + 16;
constexpr int kChoices = 4;
constexpr int kRuleTop = kChoicesTop + kChoices * (kRowHeight + kRowGap) + 12;

inline Rect choiceRow(int i) {
  return {kRowMargin, kChoicesTop + i * (kRowHeight + kRowGap), kScreenWidth - 2 * kRowMargin, kRowHeight};
}
// PLAY alone, or RESUME above NEW GAME, anchored at the bottom.
inline Rect lowerRow() { return {kRowMargin, kBottom - kRowHeight, kScreenWidth - 2 * kRowMargin, kRowHeight}; }
inline Rect upperRow() {
  return {kRowMargin, kBottom - 2 * kRowHeight - kRowGap, kScreenWidth - 2 * kRowMargin, kRowHeight};
}

// PLAY NEARBY, above PLAY, or above RESUME and NEW GAME; a notice above it says why
// the radio didn't start.
inline Rect nearbyRow(bool resumeShown) {
  const int rowsBelow = resumeShown ? 2 : 1;
  return {kRowMargin, kBottom - (rowsBelow + 1) * kRowHeight - rowsBelow * kRowGap, kScreenWidth - 2 * kRowMargin,
          kRowHeight};
}
constexpr int kNoticeHeight = 26;

// --- The board: framed under the warning line, the score, the status, then UNDO and NEW GAME ---

constexpr int kFrame = 9;                                  // ui::BOARD_FRAME
constexpr int kBoardRoom = kBodyWidth - 2 * kFrame;        // 430 inside the frame
constexpr int kBoardRoomTop = kContentTop + kFrame;        // 117

struct Board {
  int left, top, cell, side;
  int span() const { return cell * side; }
  // The square under a point, or -1.
  int squareAt(int x, int y) const {
    if (x < left || y < top || x >= left + span() || y >= top + span()) return -1;
    return ((y - top) / cell) * side + (x - left) / cell;
  }
  int centreX(int square) const { return left + (square % side) * cell + cell / 2; }
  int centreY(int square) const { return top + (square / side) * cell + cell / 2; }
};

// 53 px squares for 8 by 8, 71 for 6 by 6, centred in the same frame.
inline Board board(int side) {
  const int cell = kBoardRoom / side;
  const int span = cell * side;
  return {(kScreenWidth - span) / 2, kBoardRoomTop + (kBoardRoom - span) / 2, cell, side};
}

constexpr int kBoardBottom = kBoardRoomTop + kBoardRoom + kFrame;  // 556
constexpr int kStatusTop = kPillTop - kGap - kPillHeight;          // 668
constexpr int kScoreTop = kBoardBottom + 16;                       // 572
constexpr int kScoreHeight = 56;
constexpr int kHalfWidth = (kBodyWidth - kGap) / 2;

inline Rect scoreHalf(int i) { return {kSide + i * (kHalfWidth + kGap), kScoreTop, kHalfWidth, kScoreHeight}; }
inline Rect statusBox() { return {kSide, kStatusTop, kBodyWidth, kPillHeight}; }
inline Rect undoPill() { return {kSide, kPillTop, kHalfWidth, kPillHeight}; }
inline Rect newGamePill() { return {kSide + kHalfWidth + kGap, kPillTop, kHalfWidth, kPillHeight}; }

}  // namespace layout
}  // namespace reversi
