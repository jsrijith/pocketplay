#pragma once

#include <cstddef>
#include <cstdio>

// The number written inside the battery icon, kept free of drawing so tests/home/ can
// check it on the PC.
namespace ui {

// The percent with no sign, clamped to 0..100, or "--" while it's unknown (below 0).
inline void batteryLabel(int percent, char* out, size_t size) {
  if (percent < 0) {
    snprintf(out, size, "--");
    return;
  }
  snprintf(out, size, "%d", percent > 100 ? 100 : percent);
}

}  // namespace ui
