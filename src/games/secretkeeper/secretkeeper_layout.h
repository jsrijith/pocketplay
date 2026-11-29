#pragma once

// Where Secret Keeper's pieces sit on the 480 x 800 portrait screen, with no screen
// code, so the draw code and the taps read the same numbers.
namespace secretkeeper {

struct Rect {
  int x, y, w, h;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
  int right() const { return x + w; }
  int bottom() const { return y + h; }
};

namespace layout {

constexpr int kScreenWidth = 480;
constexpr int kContentTop = 108;  // ui::CONTENT_TOP
constexpr int kSide = 16;
constexpr int kBodyWidth = kScreenWidth - 2 * kSide;
constexpr int kGap = 12;
constexpr int kPillHeight = 52;  // ui::PILL_HEIGHT
constexpr int kBottom = 800 - 16;
constexpr int kPillTop = kBottom - kPillHeight;
constexpr int kHalfWidth = (kBodyWidth - kGap) / 2;

inline Rect wholePill() { return {kSide, kPillTop, kBodyWidth, kPillHeight}; }
inline Rect leftPill() { return {kSide, kPillTop, kHalfWidth, kPillHeight}; }
inline Rect rightPill() { return {kSide + kHalfWidth + kGap, kPillTop, kHalfWidth, kPillHeight}; }

// --- The menu: the players and their steppers, the record, the table, the last 16
// rounds, the rule, then HOW TO PLAY and DEAL at the bottom ---

constexpr int kRowMargin = 12;  // ui::MARGIN, where ui::drawRow() puts a row
constexpr int kRowHeight = 62;  // ui::ROW_HEIGHT
constexpr int kRowGap = 4;      // ui::ROW_GAP
constexpr int kStepper = kRowHeight;
constexpr int kStepperGap = 4;

inline Rect lessStepper() { return {kScreenWidth - kSide - 2 * kStepper - kStepperGap, kContentTop, kStepper, kStepper}; }
inline Rect moreStepper() { return {kScreenWidth - kSide - kStepper, kContentTop, kStepper, kStepper}; }
constexpr int kMenuRuleTop = kContentTop + kStepper + kGap;  // 182
constexpr int kRecordTop = kMenuRuleTop + 3 + kGap;          // 197
constexpr int kTableLabelTop = kRecordTop + 22 + 18;         // 237
constexpr int kChair = 50;
constexpr int kChairGap = 6;
constexpr int kChairsTop = kTableLabelTop + 22 + 8;  // 267
constexpr int kRecentLabelTop = kChairsTop + kChair + 22;  // 339
constexpr int kRecentWidth = 398;
constexpr int kRecentHeight = 94;
constexpr int kRecentTop = kRecentLabelTop + 22 + 30;  // 391, with its brackets 20 outside
constexpr int kMenuRuleTextTop = kRecentTop + kRecentHeight + 20 + 12;  // 517

inline Rect dealRow() { return {kRowMargin, kBottom - kRowHeight, kScreenWidth - 2 * kRowMargin, kRowHeight}; }
inline Rect rulesRow() {
  return {kRowMargin, kBottom - 2 * kRowHeight - kRowGap, kScreenWidth - 2 * kRowMargin, kRowHeight};
}

// --- Passing the Sticky round: face down the whole page below the band answers, face
// up only the pill does ---

inline Rect passFaceDown() { return {0, kContentTop, kScreenWidth, 800 - kContentTop}; }
inline Rect passCard() { return {kSide, kContentTop, kBodyWidth, kPillTop - kGap - kContentTop}; }
constexpr int kPassDot = 34;
constexpr int kPassDotGap = 12;

// --- The vote: eight seats in two rows of four, NOBODY WAS, a hint, then the pill ---

constexpr int kVoteColumns = 4;
constexpr int kVoteChipGap = 14;
constexpr int kVoteChip = (kBodyWidth - (kVoteColumns - 1) * kVoteChipGap) / kVoteColumns;  // 101
constexpr int kVoteGridTop = kContentTop + 52;
inline Rect voteSeat(int seat) {
  return {kSide + (seat % kVoteColumns) * (kVoteChip + kVoteChipGap),
          kVoteGridTop + (seat / kVoteColumns) * (kVoteChip + kVoteChipGap), kVoteChip, kVoteChip};
}
constexpr int kVoteHintHeight = 44;
constexpr int kVoteHintTop = kPillTop - kGap - kVoteHintHeight;
inline Rect nobodyRow() { return {kSide, kVoteHintTop - kGap - kRowHeight, kBodyWidth, kRowHeight}; }

// --- How to play: a tap anywhere below the band turns the page ---

inline Rect tutorialPage() { return passFaceDown(); }

}  // namespace layout
}  // namespace secretkeeper
