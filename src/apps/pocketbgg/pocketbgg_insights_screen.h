#pragma once

#include <cstdint>

#include "pocketbgg_insights.h"

// STATS: the insights for one period, on three pages: TOTALS, GAMES and PEOPLE. Under the band,
// the period between < and >; along the bottom, a pill for each page.
namespace pocketbgg {

constexpr int kInsightsPages = 3;

struct InsightsModel {
  const Insights* insights = nullptr;  // null before a sync has saved the plays
  const char* period = "";             // "2026" or "ALL TIME"
  bool canEarlier = false;             // < can step back
  bool canLater = false;               // > can step on
  int page = 0;                        // 0 to kInsightsPages - 1
};

void drawInsights(uint8_t* frame, const InsightsModel& model);

enum class InsightsTap { Nothing, Earlier, Later, Page };

// What a tap hits. For Page, `page` says which.
InsightsTap insightsTapAt(int x, int y, int& page);

}  // namespace pocketbgg
