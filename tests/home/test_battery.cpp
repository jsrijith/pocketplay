// The number in the battery icon and when the battery redraws, checked on the PC.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/battery_state.h"
#include "ui/battery_icon.h"

namespace {

int failures = 0;

void expect(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

void testLabel() {
  char out[8];
  ui::batteryLabel(87, out, sizeof(out));
  expect(std::strcmp(out, "87") == 0, "a percent is written without its sign");
  ui::batteryLabel(100, out, sizeof(out));
  expect(std::strcmp(out, "100") == 0, "a full battery says 100");
  ui::batteryLabel(0, out, sizeof(out));
  expect(std::strcmp(out, "0") == 0, "an empty battery says 0");
  ui::batteryLabel(-1, out, sizeof(out));
  expect(std::strcmp(out, "--") == 0, "unknown says --");
  ui::batteryLabel(150, out, sizeof(out));
  expect(std::strcmp(out, "100") == 0, "above 100 stays 100, so it fits the icon");
}

void testChargingChange() {
  battery::RedrawCheck check;
  check.shown(80, false);
  expect(!check.check(80, false), "nothing changed, no redraw");
  expect(!check.check(80, true), "the first check of a change waits");
  expect(check.check(80, true), "the second check of a change redraws");

  check.shown(80, true);
  expect(!check.check(80, false), "unplugging waits one check too");
  expect(check.check(80, false), "unplugging redraws");
}

void testBlip() {
  battery::RedrawCheck check;
  check.shown(99, true);
  expect(!check.check(99, false), "a one-check blip waits");
  expect(!check.check(99, true), "and goes away without a redraw");
  expect(!check.check(99, false), "a new blip starts counting again");
  expect(!check.check(99, true), "so swinging current never redraws");
}

void testPercent() {
  battery::RedrawCheck check;
  check.shown(80, true);
  expect(!check.check(81, true), "a climbing percent waits one check");
  expect(check.check(81, true), "then redraws while charging");

  check.shown(80, false);
  for (int percent = 79; percent > 70; percent--) {
    expect(!check.check(percent, false), "a falling percent on battery never redraws");
  }
}

void testRedrawResets() {
  battery::RedrawCheck check;
  check.shown(80, false);
  check.check(80, true);
  check.check(80, true);
  check.shown(80, true);
  expect(!check.check(80, true), "once drawn, the same state asks for nothing");
  expect(!check.check(80, false), "and a later change starts counting from zero");
}

void testUnknown() {
  battery::RedrawCheck check;
  check.shown(-1, false);
  expect(!check.check(-1, false), "still unknown, no redraw");
  expect(!check.check(70, false), "a first good reading waits one check");
  expect(check.check(70, false), "then replaces the unknown mark, even on battery");

  check.shown(-1, true);
  expect(!check.check(-1, true), "unknown is not a climbing percent");
}

}  // namespace

int main() {
  testLabel();
  testChargingChange();
  testBlip();
  testPercent();
  testRedrawResets();
  testUnknown();

  if (failures != 0) return EXIT_FAILURE;
  std::printf("battery: all passed\n");
  return EXIT_SUCCESS;
}
