#include "settlerdice.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>
#include <cstring>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "settlerdice_icon.h"
#include "settlerdice_layout.h"
#include "settlerdice_rules.h"
#include "settlerdice_save.h"
#include "ui/ui.h"

namespace sd = settlerdice;
using namespace sdlayout;

namespace {

constexpr const char* SAVE_FILE = "settlerdice";

// --- Drawing ---
//
// The faces and the row icons are drawn from shapes at any size, so the same code serves a
// tray die, a die in a slot and the dimmed resource an empty slot waits for. Shapes are
// given in hundredths of half the drawing's size, centred on (cx, cy).

// Draws dots, or only every other one for a dimmed drawing. White always draws in full, so
// a shape's cut-outs stay clean.
struct Pen {
  uint8_t* frame;
  bool dim = false;
  void dot(int x, int y, bool black) const {
    if (dim && black && ((x + y) & 1)) return;
    setPixel(frame, x, y, black);
  }
};

struct Place {
  int cx;
  int cy;
  int half;  // half the drawing's size in pixels
  int x(int u) const { return cx + u * half / 100; }
  int y(int u) const { return cy + u * half / 100; }
  int len(int u) const {
    const int v = u * half / 100;
    return v < 1 ? 1 : v;
  }
};

void disc(const Pen& pen, int cx, int cy, int r, bool black) {
  for (int y = cy - r; y <= cy + r; y++) {
    for (int x = cx - r; x <= cx + r; x++) {
      if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r) pen.dot(x, y, black);
    }
  }
}

// A straight stroke `width` thick with round ends.
void stroke(const Pen& pen, int x0, int y0, int x1, int y1, int width, bool black) {
  const float r = width / 2.0f;
  const int left = (x0 < x1 ? x0 : x1) - width;
  const int right = (x0 > x1 ? x0 : x1) + width;
  const int top = (y0 < y1 ? y0 : y1) - width;
  const int bottom = (y0 > y1 ? y0 : y1) + width;
  const float dx = static_cast<float>(x1 - x0);
  const float dy = static_cast<float>(y1 - y0);
  const float length2 = dx * dx + dy * dy;
  for (int y = top; y <= bottom; y++) {
    for (int x = left; x <= right; x++) {
      float t = length2 > 0 ? ((x - x0) * dx + (y - y0) * dy) / length2 : 0;
      if (t < 0) t = 0;
      if (t > 1) t = 1;
      const float ex = x - (x0 + t * dx);
      const float ey = y - (y0 + t * dy);
      if (ex * ex + ey * ey <= r * r) pen.dot(x, y, black);
    }
  }
}

void box(const Pen& pen, int left, int top, int width, int height, bool black) {
  for (int y = top; y < top + height; y++) {
    for (int x = left; x < left + width; x++) pen.dot(x, y, black);
  }
}

// A polygon given in hundredths, filled by testing each pixel against the outline.
template <int N>
void polygon(const Pen& pen, const Place& at, const int (&points)[N][2], bool black) {
  int xs[N];
  int ys[N];
  int left = at.cx;
  int right = at.cx;
  int top = at.cy;
  int bottom = at.cy;
  for (int i = 0; i < N; i++) {
    xs[i] = at.x(points[i][0]);
    ys[i] = at.y(points[i][1]);
    left = xs[i] < left ? xs[i] : left;
    right = xs[i] > right ? xs[i] : right;
    top = ys[i] < top ? ys[i] : top;
    bottom = ys[i] > bottom ? ys[i] : bottom;
  }
  for (int y = top; y <= bottom; y++) {
    for (int x = left; x <= right; x++) {
      bool inside = false;
      for (int i = 0, j = N - 1; i < N; j = i++) {
        if ((ys[i] > y) != (ys[j] > y) && x < xs[j] + (xs[i] - xs[j]) * (y - ys[j]) / (ys[i] - ys[j])) inside = !inside;
      }
      if (inside) pen.dot(x, y, black);
    }
  }
}

// A polygon's outline, as strokes between its corners.
template <int N>
void outline(const Pen& pen, const Place& at, const int (&points)[N][2], int width, bool black) {
  for (int i = 0, j = N - 1; i < N; j = i++) {
    stroke(pen, at.x(points[j][0]), at.y(points[j][1]), at.x(points[i][0]), at.y(points[i][1]), width, black);
  }
}

// A rounded box's outline, `thick` wide, inside left..left+size.
void roundBox(const Pen& pen, int left, int top, int size, int radius, int thick) {
  auto inside = [&](int x, int y, int inset) {
    const int l = left + inset;
    const int t = top + inset;
    const int s = size - 2 * inset;
    const int r = radius - inset > 0 ? radius - inset : 0;
    if (x < l || y < t || x >= l + s || y >= t + s) return false;
    int dx = 0;
    int dy = 0;
    if (x < l + r) dx = l + r - x;
    if (x >= l + s - r) dx = x - (l + s - r - 1);
    if (y < t + r) dy = t + r - y;
    if (y >= t + s - r) dy = y - (t + s - r - 1);
    return dx * dx + dy * dy <= r * r;
  };
  for (int y = top; y < top + size; y++) {
    for (int x = left; x < left + size; x++) {
      if (inside(x, y, 0) && !inside(x, y, thick)) pen.dot(x, y, true);
    }
  }
}

// Ore: a rock, cut into facets.
void ore(const Pen& pen, const Place& at) {
  static constexpr int kRock[][2] = {{-85, 35}, {-70, -25}, {-25, -65}, {35, -60}, {82, -15}, {88, 40}, {45, 68}, {-45, 68}};
  polygon(pen, at, kRock, true);
  const int w = at.len(9);
  stroke(pen, at.x(-25), at.y(-65), at.x(-5), at.y(5), w, false);
  stroke(pen, at.x(35), at.y(-60), at.x(-5), at.y(5), w, false);
  stroke(pen, at.x(-5), at.y(5), at.x(88), at.y(40), w, false);
  stroke(pen, at.x(-5), at.y(5), at.x(-45), at.y(68), w, false);
}

// Grain: a sheaf of five stalks tied at the waist, heavy with ears.
void grain(const Pen& pen, const Place& at) {
  static constexpr int kTops[][2] = {{-62, -52}, {-32, -76}, {0, -88}, {32, -76}, {62, -52}};
  static constexpr int kFeet[][2] = {{-42, 88}, {-20, 90}, {0, 90}, {20, 90}, {42, 88}};
  const int stalk = at.len(11);
  const int ear = at.len(26);
  const int tieY = 18;
  for (int i = 0; i < 5; i++) {
    stroke(pen, at.x(0), at.y(tieY), at.x(kTops[i][0]), at.y(kTops[i][1]), stalk, true);
    stroke(pen, at.x(0), at.y(tieY), at.x(kFeet[i][0]), at.y(kFeet[i][1]), stalk, true);
    // The ear: the stalk's top half, thickened.
    const int ex = kTops[i][0] * 45 / 100;
    const int ey = tieY + (kTops[i][1] - tieY) * 45 / 100;
    stroke(pen, at.x(ex), at.y(ey), at.x(kTops[i][0] * 92 / 100), at.y(tieY + (kTops[i][1] - tieY) * 92 / 100), ear, true);
  }
  stroke(pen, at.x(-26), at.y(tieY), at.x(26), at.y(tieY), at.len(14), true);
}

// Wool: a sheep in profile, a fleece of curls on four legs, its head black.
void wool(const Pen& pen, const Place& at) {
  static constexpr int kCurls[][2] = {{-28, -12}, {2, -26}, {34, -24}, {58, -2}, {44, 24}, {12, 28}, {-18, 24}};
  const int leg = at.len(15);
  for (int x : {-26, -6, 30, 50}) stroke(pen, at.x(x), at.y(30), at.x(x), at.y(84), leg, true);
  const int r = at.len(28);
  const int line = at.len(14);
  for (const auto& c : kCurls) disc(pen, at.x(c[0]), at.y(c[1]), r, true);
  for (const auto& c : kCurls) disc(pen, at.x(c[0]), at.y(c[1]), r - line, false);
  disc(pen, at.x(-62), at.y(-22), at.len(21), true);
  disc(pen, at.x(-76), at.y(-6), at.len(16), true);
  disc(pen, at.x(-62), at.y(-30), at.len(5), false);
}

// Lumber: three log ends, two below and one on top, each with its rings.
void lumber(const Pen& pen, const Place& at) {
  static constexpr int kLogs[][2] = {{-40, 32}, {40, 32}, {0, -36}};
  for (const auto& l : kLogs) {
    const int cx = at.x(l[0]);
    const int cy = at.y(l[1]);
    const int r = at.len(42);
    disc(pen, cx, cy, r, true);
    disc(pen, cx, cy, r * 80 / 100, false);
    disc(pen, cx, cy, r * 60 / 100, true);
    disc(pen, cx, cy, r * 42 / 100, false);
    disc(pen, cx, cy, r * 18 / 100, true);
  }
}

// Brick: bricks stacked three, two and one.
void brick(const Pen& pen, const Place& at) {
  const int line = at.len(14);
  for (int row = 0; row < 3; row++) {
    const int count = 3 - row;
    const int top = 18 - row * 36;  // bottom row first
    for (int i = 0; i < count; i++) {
      const int left = -31 * count + 62 * i;
      box(pen, at.x(left), at.y(top), at.x(left + 62) - at.x(left) + 1, at.y(top + 36) - at.y(top) + 1, true);
      box(pen, at.x(left) + line, at.y(top) + line, at.x(left + 62) - at.x(left) + 1 - 2 * line,
          at.y(top + 36) - at.y(top) + 1 - 2 * line, false);
    }
  }
}

// Gold: three ingots stacked, two and one, each with a shine.
void gold(const Pen& pen, const Place& at) {
  struct Bar {
    int x;
    int y;
  };
  static constexpr Bar kBars[] = {{-44, 34}, {44, 34}, {0, -14}};
  const int edge = at.len(7);
  for (const Bar& b : kBars) {
    const int shape[][2] = {{b.x - 42, b.y + 24}, {b.x + 42, b.y + 24}, {b.x + 28, b.y - 24}, {b.x - 28, b.y - 24}};
    const int wide[][2] = {{b.x - 50, b.y + 30}, {b.x + 50, b.y + 30}, {b.x + 34, b.y - 30}, {b.x - 34, b.y - 30}};
    polygon(pen, at, wide, false);  // a white edge parts it from the bar below
    polygon(pen, at, shape, true);
    stroke(pen, at.x(b.x - 16), at.y(b.y - 10), at.x(b.x + 6), at.y(b.y - 10), edge, false);
  }
}

void face(const Pen& pen, int cx, int cy, int size, uint8_t which) {
  const Place at{cx, cy, size / 2};
  switch (which) {
    case sd::Ore: ore(pen, at); break;
    case sd::Grain: grain(pen, at); break;
    case sd::Wool: wool(pen, at); break;
    case sd::Lumber: lumber(pen, at); break;
    case sd::Brick: brick(pen, at); break;
    case sd::Gold: gold(pen, at); break;
  }
}

// A die: a rounded square with its face in the middle.
void die(uint8_t* frame, int left, int top, int size, uint8_t which, bool dim = false) {
  const Pen pen{frame, dim};
  roundBox(pen, left, top, size, size / 6, size >= 60 ? 3 : 2);
  face(pen, left + size / 2, top + size / 2, size * 80 / 100, which);
}

// The row icons: a road, a knight, a settlement and a city, outlined.
void buildIcon(uint8_t* frame, int cx, int cy, int size, int build, bool black) {
  const Pen pen{frame, false};
  const Place at{cx, cy, size / 2};
  const int w = at.len(15);
  switch (build) {
    case sd::Road: {
      static constexpr int kBar[][2] = {{-80, -14}, {80, -14}, {80, 14}, {-80, 14}};
      outline(pen, at, kBar, w, black);
      break;
    }
    case sd::Knight: {
      static constexpr int kBody[][2] = {{-40, 76}, {40, 76}, {30, -2}, {-30, -2}};
      outline(pen, at, kBody, w, black);
      const int r = at.len(26);
      disc(pen, at.x(0), at.y(-42), r, black);
      disc(pen, at.x(0), at.y(-42), r - w, !black);
      break;
    }
    case sd::Settlement: {
      static constexpr int kHouse[][2] = {{-52, 72}, {52, 72}, {52, -6}, {0, -58}, {-52, -6}};
      outline(pen, at, kHouse, w, black);
      break;
    }
    case sd::City: {
      static constexpr int kCity[][2] = {{-80, 72}, {80, 72}, {80, -22}, {40, -62}, {0, -22}, {0, 12}, {-80, 12}};
      outline(pen, at, kCity, w, black);
      break;
    }
  }
}

// A frame just outside a picked die.
void pickFrame(uint8_t* frame, int left, int top, int size) {
  drawRoundRectOutline(frame, left - 6, top - 6, size + 12, size + 12, size / 6 + 6, ui::FRAME);
}

// A small coin on a die bought with gold.
void coinMark(uint8_t* frame, int left, int top, int size) {
  const Pen pen{frame, false};
  const int r = size / 9;
  const int cx = left + size - r - 1;
  const int cy = top + r + 1;
  disc(pen, cx, cy, r + 2, false);
  disc(pen, cx, cy, r, true);
  disc(pen, cx, cy, r / 2, false);
}

class SettlerDice final : public Game {
 public:
  const char* name() const override { return "SETTLER DICE"; }
  const uint8_t* icon() const override { return settlerdiceIcon::ICON; }

  void open() override {
    if (loaded_) return;
    loaded_ = true;
    load();
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) return TapResult::Leave;
    if (isOnRoll(x, y)) return rollDice();
    if (isOnNewTurn(x, y)) return newTurn();
    const int d = trayDieAt(x, y);
    if (d >= 0) return tapTray(d);
    const int build = rowAt(x, y);
    if (build >= 0) return tapRow(build, slotAt(x));
    return TapResult::Nothing;
  }

  TapResult onDownPressed() override { return rollDice(); }

  void draw(uint8_t* frame) override {
    ui::drawBand(frame, name(), nullptr, true);
    drawStatus(frame);
    drawCaption(frame);
    drawTray(frame);
    drawTable(frame);
    drawPills(frame);
  }

  bool saveFailed() const override { return saveFailed_; }
  void retrySave() override { persist(); }

 private:
  enum class Note : uint8_t { None, NoRoom, NeedsGold, Traded };

  // --- Taps ---

  TapResult rollDice() {
    if (!sd::roll(turn_, esp_random())) return TapResult::Nothing;
    picked_ = -1;
    note_ = Note::None;
    persist();
    return TapResult::Redraw;
  }

  TapResult newTurn() {
    if (turn_.rolls == 0) return TapResult::Nothing;
    sd::reset(turn_);
    picked_ = -1;
    note_ = Note::None;
    persist();
    return TapResult::RedrawFull;
  }

  TapResult tapTray(int d) {
    if (!sd::usable(turn_, d)) return TapResult::Nothing;
    picked_ = picked_ == d ? -1 : d;
    note_ = Note::None;
    return TapResult::Redraw;
  }

  TapResult tapRow(int build, int slot) {
    if (picked_ < 0) {
      // A die in the table goes back to the tray.
      if (slot < 0) return TapResult::Nothing;
      const int d = sd::occupant(turn_, build, slot);
      if (d < 0 || !sd::lift(turn_, d)) return TapResult::Nothing;
      note_ = Note::None;
      persist();
      return TapResult::Redraw;
    }
    const uint8_t was = turn_.face[picked_];
    const sd::Drop result = sd::drop(turn_, picked_, build, slot);
    Note note = Note::None;
    switch (result) {
      case sd::Drop::Placed: break;
      case sd::Drop::Traded:
        note = Note::Traded;
        noteFace_ = turn_.face[picked_];
        break;
      case sd::Drop::NoRoom: note = Note::NoRoom; break;
      case sd::Drop::NeedsGold: note = Note::NeedsGold; break;
      case sd::Drop::Refused: return TapResult::Nothing;
    }
    if (result == sd::Drop::Placed || result == sd::Drop::Traded) {
      picked_ = -1;
      note_ = note;
      persist();
      return TapResult::Redraw;
    }
    // Refused: the die stays picked, and the caption says why. Saying it again changes nothing.
    if (note_ == note && noteFace_ == was && noteBuild_ == build) return TapResult::Nothing;
    note_ = note;
    noteFace_ = was;
    noteBuild_ = static_cast<uint8_t>(build);
    return TapResult::Redraw;
  }

  // --- Screens ---

  void drawStatus(uint8_t* frame) const {
    char text[24];
    if (turn_.rolls == 0) {
      std::snprintf(text, sizeof(text), "TAP ROLL");
    } else if (sd::traded(turn_)) {
      std::snprintf(text, sizeof(text), "ROLLING DONE");
    } else {
      std::snprintf(text, sizeof(text), "ROLL %d OF %d", turn_.rolls, sd::kRolls);
    }
    // Outlined while rolls are left, solid once rolling is over.
    const bool over = sd::rollingOver(turn_);
    if (over) {
      fillRoundRect(frame, SIDE, STATUS_TOP, BODY_WIDTH, STATUS_HEIGHT, ui::PILL_RADIUS, true);
    } else {
      drawRoundRectOutline(frame, SIDE, STATUS_TOP, BODY_WIDTH, STATUS_HEIGHT, ui::PILL_RADIUS, 2);
    }
    drawTextInBox(frame, Font::Size30, SIDE, STATUS_TOP, BODY_WIDTH, STATUS_HEIGHT, text, !over);
  }

  // What's complete in the table, as "BUILDS: 2 ROADS, 1 KNIGHT", or false if nothing is.
  bool buildsText(char* out, size_t size) const {
    int written = std::snprintf(out, size, "BUILDS:");
    bool any = false;
    for (int b = 0; b < sd::kBuilds; b++) {
      const int n = sd::completed(turn_, b);
      if (n == 0) continue;
      written += std::snprintf(out + written, size - written, "%s %d %s%s", any ? "," : "", n, sd::kRowNames[b],
                               n > 1 ? "S" : "");
      any = true;
    }
    return any;
  }

  void drawCaption(uint8_t* frame) const {
    char text[64];
    if (note_ == Note::NoRoom && noteBuild_ == sd::kGoldRow) {
      std::snprintf(text, sizeof(text), "ONLY GOLD GOES IN THE GOLD ROW");
    } else if (note_ == Note::NoRoom) {
      std::snprintf(text, sizeof(text), "NO ROOM FOR %s IN %s", sd::kFaceNames[noteFace_], sd::kRowNames[noteBuild_]);
    } else if (note_ == Note::NeedsGold) {
      std::snprintf(text, sizeof(text), "ONE GOLD: KEEP IT IN THE GOLD ROW");
    } else if (note_ == Note::Traded) {
      std::snprintf(text, sizeof(text), "2 GOLD TRADED FOR %s", sd::kFaceNames[noteFace_]);
    } else if (picked_ >= 0 && turn_.face[picked_] == sd::Gold) {
      if (sd::spareGold(turn_, picked_) >= 0) {
        std::snprintf(text, sizeof(text), "2 GOLD: TAP THE SLOT YOU WANT");
      } else {
        std::snprintf(text, sizeof(text), "GOLD: TAP THE GOLD ROW TO KEEP IT");
      }
    } else if (picked_ >= 0) {
      std::snprintf(text, sizeof(text), "%s PICKED: TAP A ROW", sd::kFaceNames[turn_.face[picked_]]);
    } else if (turn_.rolls == 0) {
      std::snprintf(text, sizeof(text), "THE FIRST ROLL THROWS ALL SIX");
    } else if (buildsText(text, sizeof(text))) {
      // What the table builds, said above.
    } else if (sd::canRoll(turn_) && sd::trayCount(turn_) < sd::kDice) {
      std::snprintf(text, sizeof(text), "TAP A TABLE DIE TO ROLL IT AGAIN");
    } else {
      std::snprintf(text, sizeof(text), "TAP A DIE, THEN A ROW");
    }
    // The largest cut that fits, never shortened.
    const Font font = textWidth(Font::Size14, text) <= BODY_WIDTH ? Font::Size14 : Font::Size10;
    drawTextInBox(frame, font, SIDE, CAPTION_TOP, BODY_WIDTH, CAPTION_HEIGHT, text);
  }

  void drawTray(uint8_t* frame) const {
    for (int d = 0; d < sd::kDice; d++) {
      const int left = trayDieLeft(d);
      if (turn_.rolls == 0) {
        // Before the first roll the dice are there, dimmed and blank.
        roundBox(Pen{frame, true}, left, TRAY_TOP, DIE, DIE / 6, 3);
        continue;
      }
      if (!sd::inTray(turn_, d)) {
        // Its place keeps a dimmed outline while the die is in the table.
        roundBox(Pen{frame, true}, left, TRAY_TOP, DIE, DIE / 6, 2);
        continue;
      }
      if (sd::spent(turn_, d)) {
        spentDie(frame, left, TRAY_TOP, DIE);
        continue;
      }
      die(frame, left, TRAY_TOP, DIE, turn_.face[d]);
      if (picked_ == d) pickFrame(frame, left, TRAY_TOP, DIE);
    }
  }

  // A gold die spent in a trade: dimmed and struck through.
  static void spentDie(uint8_t* frame, int left, int top, int size) {
    die(frame, left, top, size, sd::Gold, true);
    const Pen pen{frame, false};
    const int in = size / 8;
    stroke(pen, left + in, top + size - in, left + size - in, top + in, 9, false);
    stroke(pen, left + in, top + size - in, left + size - in, top + in, 5, true);
  }

  // The gold row: gold kept from later rolls, and the next place for one dimmed.
  void drawGoldRow(uint8_t* frame) const {
    const int top = rowTop(sd::kGoldRow);
    face(Pen{frame, false}, SIDE + ICON_WIDTH / 2, top + ROW_HEIGHT / 2, 40, sd::Gold);
    const int dieTop = top + (ROW_HEIGHT - SLOT_DIE) / 2;
    bool placeholder = false;
    for (int s = 0; s < sd::kSlots; s++) {
      const int left = slotLeft(s) + (SLOT_WIDTH - SLOT_DIE) / 2;
      const int d = sd::occupant(turn_, sd::kGoldRow, s);
      if (d < 0) {
        if (!placeholder) die(frame, left, dieTop, SLOT_DIE, sd::Gold, true);
        placeholder = true;
        continue;
      }
      if (sd::spent(turn_, d)) {
        spentDie(frame, left, dieTop, SLOT_DIE);
      } else {
        die(frame, left, dieTop, SLOT_DIE, sd::Gold);
      }
    }
  }

  void drawTable(uint8_t* frame) const {
    drawRectOutline(frame, SIDE, TABLE_TOP, BODY_WIDTH, TABLE_HEIGHT, ui::RULE);
    fillRect(frame, SIDE + ICON_WIDTH - 1, TABLE_TOP, ui::RULE, TABLE_HEIGHT, true);
    for (int r = 1; r < sd::kRows; r++) fillRect(frame, SIDE, rowTop(r) - 1, BODY_WIDTH, ui::RULE, true);
    drawGoldRow(frame);
    for (int b = 0; b < sd::kBuilds; b++) {
      const int top = rowTop(b);
      // The icon cell turns solid once the row holds a whole build.
      const bool built = sd::completed(turn_, b) > 0;
      if (built) fillRect(frame, SIDE, top, ICON_WIDTH, ROW_HEIGHT, true);
      buildIcon(frame, SIDE + ICON_WIDTH / 2, top + ROW_HEIGHT / 2, 54, b, !built);

      const int size = sd::kCostSize[b];
      const int shown = sd::copiesShown(turn_, b);
      for (int c = 0; c < shown; c++) {
        if (c > 0) fillRect(frame, slotLeft(c * size) - 2, top + 10, 4, ROW_HEIGHT - 20, true);
        for (int s = c * size; s < (c + 1) * size; s++) {
          const int left = slotLeft(s) + (SLOT_WIDTH - SLOT_DIE) / 2;
          const int dieTop = top + (ROW_HEIGHT - SLOT_DIE) / 2;
          const int d = sd::occupant(turn_, b, s);
          if (d < 0) {
            die(frame, left, dieTop, SLOT_DIE, sd::slotResource(b, s), true);
            continue;
          }
          die(frame, left, dieTop, SLOT_DIE, turn_.face[d]);
          if (turn_.partner[d] != sd::kNone) coinMark(frame, left, dieTop, SLOT_DIE);
        }
        // A whole build is underlined, so it reads as one.
        if (sd::copyComplete(turn_, b, c)) {
          fillRect(frame, slotLeft(c * size) + 6, top + ROW_HEIGHT - 12, size * SLOT_WIDTH - 12, 4, true);
        }
      }
    }
  }

  void drawPills(uint8_t* frame) const {
    if (sd::canRoll(turn_)) {
      ui::drawPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "ROLL", true);
    } else {
      ui::drawDimmedPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "ROLL");
    }
    if (turn_.rolls > 0) {
      ui::drawPill(frame, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, "NEW TURN", false);
    } else {
      ui::drawDimmedPill(frame, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, "NEW TURN");
    }
  }

  // --- Saving ---

  void load() {
    if (!storage::ready()) return;
    uint8_t data[sd::SAVE_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size) && !sd::unpack(version, data, size, turn_)) {
      Serial.println("Ignoring saved Settler Dice turn");
    }
  }

  // A turn that hasn't been rolled has no save.
  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    if (turn_.rolls == 0) {
      saveFailed_ = !storage::erase(SAVE_FILE);
      return;
    }
    uint8_t data[sd::SAVE_BYTES];
    const size_t size = sd::pack(turn_, data);
    saveFailed_ = !storage::save(SAVE_FILE, sd::SAVE_VERSION, data, size);
  }

  sd::Turn turn_{};
  int picked_ = -1;  // the tray die picked to drop, or -1; not saved
  Note note_ = Note::None;
  uint8_t noteFace_ = 0;
  uint8_t noteBuild_ = 0;
  bool loaded_ = false;
  bool saveFailed_ = false;
};

}  // namespace

Game& settlerDiceGame() {
  static SettlerDice game;
  return game;
}
