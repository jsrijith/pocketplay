// core/graphics with no panel: getPixel() reads back what setPixel() and the shapes
// drew, in portrait and landscape, and the edges of the screen read as white.
#include <cstdio>
#include <cstring>
#include <vector>

#include "core/graphics.h"

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

void checkOrientation(Orientation o, const char* name) {
  setOrientation(o);
  std::vector<uint8_t> frame(EInkDisplay::DISPLAY_WIDTH_BYTES * EInkDisplay::DISPLAY_HEIGHT, 0xFF);
  const int w = screenWidth();
  const int h = screenHeight();
  bool allWhite = true;
  for (int y = 0; y < h; y += 7) {
    for (int x = 0; x < w; x += 5) allWhite = allWhite && !getPixel(frame.data(), x, y);
  }
  check(allWhite, name);
  // Each corner and a point in the middle, one at a time, and only that pixel turns black.
  const int points[][2] = {{0, 0}, {w - 1, 0}, {0, h - 1}, {w - 1, h - 1}, {w / 2 + 3, h / 3 + 1}};
  for (const auto& p : points) {
    setPixel(frame.data(), p[0], p[1], true);
    check(getPixel(frame.data(), p[0], p[1]), "a black pixel reads black");
    check(!getPixel(frame.data(), p[0] + (p[0] == 0 ? 1 : -1), p[1]), "its neighbour stays white");
    setPixel(frame.data(), p[0], p[1], false);
    check(!getPixel(frame.data(), p[0], p[1]), "and white again");
  }
  check(!getPixel(frame.data(), -1, 0) && !getPixel(frame.data(), w, 0) && !getPixel(frame.data(), 0, h), "off the screen is white");
  fillRect(frame.data(), 10, 20, 30, 40, true);
  int black = 0;
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) black += getPixel(frame.data(), x, y);
  }
  check(black == 30 * 40 && getPixel(frame.data(), 10, 20) && getPixel(frame.data(), 39, 59) && !getPixel(frame.data(), 40, 59), "a rectangle reads back exactly");
}

}  // namespace

int main() {
  checkOrientation(Orientation::Portrait, "portrait starts white");
  checkOrientation(Orientation::Landscape, "landscape starts white");
  setOrientation(Orientation::Portrait);
  if (failures) {
    std::printf("graphics: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("graphics: all passed\n");
  return 0;
}
