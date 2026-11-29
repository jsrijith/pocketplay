#pragma once

// Where Sensei Duel's pieces sit on the 480 x 800 portrait screen, with no screen code, so the taps
// can be tested off the device. The Sticky lies flat between two players. PLAYER 1's half is at the
// bottom, upright; PLAYER 2's is the same half turned 180 degrees about the middle of the content
// area, so it faces the player across the table. The common card sits in the middle.
namespace senseiduel {

struct Rect {
  int x, y, w, h;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

constexpr int kScreenWidth = 480;
constexpr int kScreenHeight = 800;
constexpr int kContentTop = 108;  // ui::CONTENT_TOP, under the band and the shell's warning line
constexpr int kMargin = 16;
constexpr int kGap = 16;
// The SWAP row is shorter than ui::PILL_HEIGHT, and the margins under and over it narrower, so
// the cards can have 32 px squares: three cards stand in the screen's height.
constexpr int kPillHeight = 44;
constexpr int kBottom = 10;
constexpr int kRowGap = 6;

// Turning a point or a rectangle 180 degrees about the middle of the content area.
constexpr int kTurnX = kScreenWidth - 1;
constexpr int kTurnY = kContentTop + kScreenHeight - 1;
inline int turnX(int x) { return kTurnX - x; }
inline int turnY(int y) { return kTurnY - y; }
inline Rect turned(const Rect& r) { return {kTurnX + 1 - r.x - r.w, kTurnY + 1 - r.y - r.h, r.w, r.h}; }

// A card: its name across the top, then its 5 x 5 grid.
constexpr int kCardWidth = (kScreenWidth - 2 * kMargin - kGap) / 2;  // 216
constexpr int kCardHeight = 188;
constexpr int kCell = 32;
constexpr int kNameTop = 2;
constexpr int kNameHeight = 22;
constexpr int kGridTop = kNameTop + kNameHeight + 2;

// PLAYER 1's half, from the bottom up: the status capsule and SWAP, then the two cards.
constexpr int kRowTop = kScreenHeight - kBottom - kPillHeight;  // 746
constexpr int kCardTop = kRowTop - kRowGap - kCardHeight;        // 552
constexpr int kHalfTop = kCardTop;

inline Rect handCard(int slot) { return {kMargin + slot * (kCardWidth + kGap), kCardTop, kCardWidth, kCardHeight}; }
inline Rect statusBox() { return {kMargin, kRowTop, kCardWidth, kPillHeight}; }  // or RED PIECES
inline Rect actionPill() { return {kMargin + kCardWidth + kGap, kRowTop, kCardWidth, kPillHeight}; }  // SWAP, or BLUE PIECES
inline Rect half() { return {0, kHalfTop, kScreenWidth, kScreenHeight - kHalfTop}; }

// The middle: the common card, with UNDO and END either side; or END's question.
constexpr int kMiddleTop = kContentTop + (kScreenHeight - kHalfTop);  // 356, where PLAYER 2's half ends
constexpr int kMiddleCentre = (kMiddleTop + kHalfTop) / 2;           // 454
static_assert(2 * kMiddleCentre == kTurnY + 1, "the middle turns onto itself");
constexpr int kSidePillWidth = (kScreenWidth - 2 * kMargin - kCardWidth - 2 * kGap) / 2;  // 100

inline Rect commonCard() { return {(kScreenWidth - kCardWidth) / 2, kMiddleCentre - kCardHeight / 2, kCardWidth, kCardHeight}; }
inline Rect undoPill() { return {kMargin, kMiddleCentre - kPillHeight / 2, kSidePillWidth, kPillHeight}; }
inline Rect endPill() { return {kScreenWidth - kMargin - kSidePillWidth, kMiddleCentre - kPillHeight / 2, kSidePillWidth, kPillHeight}; }
inline Rect askBox() { return {kMargin, kMiddleCentre - kPillHeight - 8, kScreenWidth - 2 * kMargin, 40}; }
inline Rect noPill() { return {kMargin, kMiddleCentre + 8, kCardWidth, kPillHeight}; }
inline Rect yesPill() { return {kMargin + kCardWidth + kGap, kMiddleCentre + 8, kCardWidth, kPillHeight}; }

// Where a player's own piece of their half is on the screen: PLAYER 2's is turned.
inline Rect forPlayer(int player, const Rect& r) { return player == 0 ? r : turned(r); }

// What a tap in a half lands on, for the given player: a card slot, the status box, the action
// pill, or nothing.
enum class HalfTap { Nothing, Card0, Card1, Status, Action };

inline HalfTap halfTapAt(int player, int x, int y) {
  if (player == 1) {
    x = turnX(x);
    y = turnY(y);
  }
  if (handCard(0).contains(x, y)) return HalfTap::Card0;
  if (handCard(1).contains(x, y)) return HalfTap::Card1;
  if (statusBox().contains(x, y)) return HalfTap::Status;
  if (actionPill().contains(x, y)) return HalfTap::Action;
  return HalfTap::Nothing;
}

}  // namespace senseiduel
