#include "pocketbgg_insights_screen.h"

#include <algorithm>
#include <cstdio>

#include "core/graphics.h"
#include "core/text.h"
#include "ui/ui.h"

namespace pocketbgg {

namespace {

constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;

// The period: < and > pills either side of the year.
constexpr int PERIOD_TOP = ui::CONTENT_TOP;
constexpr int ARROW_WIDTH = 72;
constexpr int EARLIER_LEFT = MARGIN;
constexpr int LATER_LEFT = SCREEN_WIDTH - MARGIN - ARROW_WIDTH;

// The pages' pills along the bottom, the open one filled.
constexpr int TAB_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int TAB_WIDTH = (INNER_WIDTH - 2 * GAP) / 3;
// Short enough that all three take drawPill's Size14, as a row of equals should.
const char* const TAB_LABELS[kInsightsPages] = {"TOTALS", "GAMES", "PEOPLE"};
int tabLeft(int page) { return MARGIN + page * (TAB_WIDTH + GAP); }

// What each page has: below the period, above the pills.
constexpr int BODY_TOP = PERIOD_TOP + ui::PILL_HEIGHT + 16;
constexpr int BODY_BOTTOM = TAB_TOP - 12;

constexpr int CAPTION_HEIGHT = 26;
constexpr int COUNT_WIDTH = 44;  // a horizontal bar's number, on its right

// The totals: two columns of three tiles, each a small label over a large number, so a long
// label such as NEW TO ME never meets its number.
constexpr int CELL_LABEL_HEIGHT = 22;
constexpr int CELL_NUMBER_HEIGHT = 46;
constexpr int CELL_HEIGHT = CELL_LABEL_HEIGHT + CELL_NUMBER_HEIGHT + 8;
constexpr int CELL_WIDTH = (INNER_WIDTH - 2 * GAP) / 2;
constexpr int CELL_INSET = 4;

// The largest of `fonts` that fits `width`, and failing that the smallest.
Font fitting(const char* text, int width, Font large, Font small) { return textWidth(large, text) <= width ? large : small; }

// A label in a column `width` wide. The design says never to shorten text, so it steps down a
// cut first; only a name too long even for Size10, such as a full subtitle, is cut with "..".
void drawLabel(uint8_t* frame, int left, int top, int width, int height, const char* text, Font large = Font::Size14) {
  const Font font = fitting(text, width, large, Font::Size10);
  char cut[96];
  fitText(font, text, width, cut, sizeof(cut));
  ui::drawTextLeft(frame, font, left, top, height, cut);
}

uint32_t most(const std::vector<Bar>& bars) {
  uint32_t m = 1;
  for (const Bar& b : bars) m = std::max(m, b.count);
  return m;
}

// Black bar in a hairline track, as Wordle's guesses chart has it: the bar is the player's own
// numbers, so it earns its black.
void drawTrack(uint8_t* frame, int left, int top, int width, int height, uint32_t count, uint32_t largest) {
  drawRectOutline(frame, left, top, width, height, ui::HAIRLINE);
  if (count > 0) fillRect(frame, left, top, std::max<int>(2, static_cast<int>((static_cast<uint64_t>(width) * count + largest - 1) / largest)), height, true);
}

void drawCount(uint8_t* frame, int left, int top, int height, uint32_t count) {
  char text[12];
  std::snprintf(text, sizeof(text), "%u", static_cast<unsigned>(count));
  drawTextInBox(frame, Font::Size14, left, top, COUNT_WIDTH, height, text);
}

void drawCaption(uint8_t* frame, int top, const char* text) {
  ui::drawTextLeft(frame, Font::Size14, MARGIN, top, CAPTION_HEIGHT, text);
}

// Bars standing up, one a column, each with its number above and its label below. Returns the
// height used.
int drawColumns(uint8_t* frame, int top, int barRoom, const std::vector<Bar>& bars) {
  constexpr int NUMBER_HEIGHT = 22;
  constexpr int LABEL_HEIGHT = 22;
  constexpr int COLUMN_GAP = 4;
  const int n = static_cast<int>(bars.size());
  if (n == 0) return 0;
  // No wider than a month's, so three years read as a chart rather than three blocks.
  constexpr int WIDEST = (INNER_WIDTH - COLUMN_GAP * 11) / 12 * 2;
  const int width = std::min(WIDEST, (INNER_WIDTH - COLUMN_GAP * (n - 1)) / n);
  const int used = width * n + COLUMN_GAP * (n - 1);
  const int left0 = MARGIN + (INNER_WIDTH - used) / 2;
  const int base = top + NUMBER_HEIGHT + barRoom;
  const uint32_t m = most(bars);
  char text[12];
  for (int i = 0; i < n; i++) {
    const int left = left0 + i * (width + COLUMN_GAP);
    const uint32_t count = bars[i].count;
    if (count > 0) {
      const int h = std::max<int>(2, static_cast<int>((static_cast<uint64_t>(barRoom) * count + m - 1) / m));
      fillRect(frame, left, base - h, width, h, true);
      std::snprintf(text, sizeof(text), "%u", static_cast<unsigned>(count));
      drawTextInBox(frame, fitting(text, width, Font::Size14, Font::Size10), left, base - h - NUMBER_HEIGHT, width, NUMBER_HEIGHT, text);
    }
    drawTextInBox(frame, fitting(bars[i].label.c_str(), width, Font::Size14, Font::Size10), left, base + 2, width, LABEL_HEIGHT,
                  bars[i].label.c_str());
  }
  fillRect(frame, MARGIN, base, INNER_WIDTH, ui::HAIRLINE, true);
  return NUMBER_HEIGHT + barRoom + 2 + LABEL_HEIGHT;
}

// Bars lying down, a label on the left, the count on the right. Returns the height used.
int drawRows(uint8_t* frame, int top, int rowHeight, int labelWidth, const std::vector<Bar>& bars) {
  const uint32_t m = most(bars);
  const int trackLeft = MARGIN + labelWidth + 8;
  const int trackWidth = MARGIN + INNER_WIDTH - COUNT_WIDTH - trackLeft;
  for (size_t i = 0; i < bars.size(); i++) {
    const int y = top + static_cast<int>(i) * rowHeight;
    drawLabel(frame, MARGIN, y, labelWidth, rowHeight, bars[i].label.c_str());
    drawTrack(frame, trackLeft, y + 5, trackWidth, rowHeight - 10, bars[i].count, m);
    drawCount(frame, trackLeft + trackWidth, y, rowHeight, bars[i].count);
  }
  return static_cast<int>(bars.size()) * rowHeight;
}

void drawCell(uint8_t* frame, int column, int row, int top, const char* label, uint32_t value) {
  const int left = MARGIN + column * (CELL_WIDTH + 2 * GAP);
  const int y = top + row * CELL_HEIGHT;
  ui::drawTextLeft(frame, Font::Size14, left + CELL_INSET, y, CELL_LABEL_HEIGHT, label);
  char text[12];
  std::snprintf(text, sizeof(text), "%u", static_cast<unsigned>(value));
  ui::drawTextLeft(frame, Font::Size30, left + CELL_INSET, y + CELL_LABEL_HEIGHT, CELL_NUMBER_HEIGHT, text);
}

void drawSummary(uint8_t* frame, const Insights& in) {
  int y = BODY_TOP;
  drawCell(frame, 0, 0, y, "PLAYS", in.plays);
  drawCell(frame, 0, 1, y, "GAMES", in.games);
  drawCell(frame, 0, 2, y, "NEW TO ME", in.newToMe);
  drawCell(frame, 1, 0, y, "DAYS", in.days);
  drawCell(frame, 1, 1, y, "PLAYERS", in.players);
  drawCell(frame, 1, 2, y, "H-INDEX", in.hIndex);
  fillRect(frame, SCREEN_WIDTH / 2, y + 6, ui::HAIRLINE, 3 * CELL_HEIGHT - 12, true);
  y += 3 * CELL_HEIGHT + 4;

  char text[80];
  std::snprintf(text, sizeof(text), "%u %s PLAYED AT LEAST %u %s", static_cast<unsigned>(in.hIndex), in.hIndex == 1 ? "GAME" : "GAMES",
                static_cast<unsigned>(in.hIndex), in.hIndex == 1 ? "TIME" : "TIMES");
  ui::drawTextLeft(frame, Font::Size14, MARGIN + CELL_INSET, y, CAPTION_HEIGHT, text);
  y += CAPTION_HEIGHT;
  if (in.owned > 0) {
    std::snprintf(text, sizeof(text), "%u%% OF OWNED GAMES PLAYED (%u OF %u)",
                  static_cast<unsigned>((in.ownedPlayed * 100 + in.owned / 2) / in.owned), static_cast<unsigned>(in.ownedPlayed),
                  static_cast<unsigned>(in.owned));
    ui::drawTextLeft(frame, Font::Size14, MARGIN + CELL_INSET, y, CAPTION_HEIGHT, text);
  }
  y += CAPTION_HEIGHT + 12;
  fillRect(frame, MARGIN, y, INNER_WIDTH, ui::RULE, true);
  y += ui::RULE + 12;

  drawCaption(frame, y, in.year == kAllTime ? "PLAYS BY YEAR" : "PLAYS BY MONTH");
  y += CAPTION_HEIGHT + 4;
  // The rest of the page, less the number above and the label below.
  drawColumns(frame, y, BODY_BOTTOM - y - 22 - 2 - 22, in.timeline);
}

void drawGames(uint8_t* frame, const Insights& in) {
  int y = BODY_TOP;
  drawCaption(frame, y, "MOST PLAYED");
  y += CAPTION_HEIGHT + 4;
  // Each game a name over a bar, so a long name has the whole width.
  constexpr int NAME_HEIGHT = 24;
  constexpr int BAR_HEIGHT = 16;
  const int row = (BODY_BOTTOM - y) / static_cast<int>(kTopGames);
  const uint32_t m = in.topGames.empty() ? 1 : in.topGames.front().count;
  const int trackWidth = INNER_WIDTH - COUNT_WIDTH;
  for (size_t i = 0; i < in.topGames.size(); i++) {
    const Bar& bar = in.topGames[i];
    const int top = y + static_cast<int>(i) * row;
    drawLabel(frame, MARGIN, top, INNER_WIDTH, NAME_HEIGHT, bar.label.c_str());
    drawTrack(frame, MARGIN, top + NAME_HEIGHT, trackWidth, BAR_HEIGHT, bar.count, m);
    drawCount(frame, MARGIN + trackWidth, top + NAME_HEIGHT - 4, BAR_HEIGHT + 8, bar.count);
  }
}

void drawPeople(uint8_t* frame, const Insights& in) {
  constexpr int ROW = 26;
  int y = BODY_TOP;
  drawCaption(frame, y, "PLAYED WITH");
  y += CAPTION_HEIGHT;
  if (in.playedWith.empty()) {
    ui::drawTextLeft(frame, Font::Size14, MARGIN, y, ROW, "NOBODY RECORDED");
    y += ROW;
  } else {
    y += drawRows(frame, y, ROW, 140, in.playedWith);
  }
  y += 12;
  drawCaption(frame, y, "PLAYS BY PLAYER COUNT");
  y += CAPTION_HEIGHT;
  y += drawColumns(frame, y, 70, in.playerCounts);
  y += 12;
  drawCaption(frame, y, "PLAYS BY DAY OF THE WEEK");
  y += CAPTION_HEIGHT;
  drawColumns(frame, y, 70, in.weekdays);
}

}  // namespace

void drawInsights(uint8_t* frame, const InsightsModel& model) {
  if (model.canEarlier) {
    ui::drawPill(frame, EARLIER_LEFT, PERIOD_TOP, ARROW_WIDTH, "<", false);
  } else {
    ui::drawDimmedPill(frame, EARLIER_LEFT, PERIOD_TOP, ARROW_WIDTH, "<");
  }
  if (model.canLater) {
    ui::drawPill(frame, LATER_LEFT, PERIOD_TOP, ARROW_WIDTH, ">", false);
  } else {
    ui::drawDimmedPill(frame, LATER_LEFT, PERIOD_TOP, ARROW_WIDTH, ">");
  }
  const int periodLeft = EARLIER_LEFT + ARROW_WIDTH + GAP;
  drawTextInBox(frame, Font::Size30, periodLeft, PERIOD_TOP, LATER_LEFT - GAP - periodLeft, ui::PILL_HEIGHT, model.period);

  for (int p = 0; p < kInsightsPages; p++) ui::drawPill(frame, tabLeft(p), TAB_TOP, TAB_WIDTH, TAB_LABELS[p], p == model.page);

  const Insights* in = model.insights;
  const char* empty = nullptr;
  char text[48];
  if (in == nullptr) {
    empty = "NO PLAYS SAVED YET.\n\nTAP BACK, THEN SYNC: IT KEEPS EVERY PLAY FOR THESE STATS.";
  } else if (in->plays == 0) {
    std::snprintf(text, sizeof(text), in->year == kAllTime ? "NO PLAYS LOGGED." : "NO PLAYS IN %d.", in->year);
    empty = text;
  }
  if (empty != nullptr) {
    drawWrapped(frame, Font::Size20, MARGIN, BODY_TOP + 40, INNER_WIDTH, empty, Align::Center);
    return;
  }
  switch (model.page) {
    case 0:
      drawSummary(frame, *in);
      break;
    case 1:
      drawGames(frame, *in);
      break;
    default:
      drawPeople(frame, *in);
      break;
  }
}

InsightsTap insightsTapAt(int x, int y, int& page) {
  if (ui::isInBox(x, y, EARLIER_LEFT, PERIOD_TOP, ARROW_WIDTH, ui::PILL_HEIGHT)) return InsightsTap::Earlier;
  if (ui::isInBox(x, y, LATER_LEFT, PERIOD_TOP, ARROW_WIDTH, ui::PILL_HEIGHT)) return InsightsTap::Later;
  for (int p = 0; p < kInsightsPages; p++) {
    if (ui::isInBox(x, y, tabLeft(p), TAB_TOP, TAB_WIDTH, ui::PILL_HEIGHT)) {
      page = p;
      return InsightsTap::Page;
    }
  }
  return InsightsTap::Nothing;
}

}  // namespace pocketbgg
