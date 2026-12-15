#pragma once
#include <stdint.h>

// Fixed artwork coordinates (10 units per degree, centre at 1500).
// research/print_gauge.py reads both arrays. Never apply servo trim to the print.
constexpr uint16_t dialPm[] = {0, 15, 35, 75, 150, 300, 500, 1000, 2500};
constexpr uint16_t dialUs[] = {1100, 1233, 1367, 1500, 1570, 1640, 1710, 1800, 1900};
constexpr unsigned dialTicks = sizeof(dialPm) / sizeof(dialPm[0]);
static_assert(sizeof(dialUs) == sizeof(dialPm), "each tick needs a servo position");

// First trial: 1109 us points to 15 (1233), 1399 us to 75 (1500).
// 965 us landed one small division left of 0 (1100 - 133/3).
// Interpolate that short section separately, keeping 15 and above unchanged.
// 144 us per four divisions gives 36 us per division, or 108/133 per unit.
constexpr uint16_t fittedPulse(int mark) {
  return mark < 1233 ? (1001 * 133 + (mark - 1100) * 108 + 66) / 133
                     : (1109 * 47 + (mark - 1233) * 51 + 23) / 47;
}
// Keep the tested park position inside the SM-S2309S 900..2100 us range.
constexpr uint16_t dialParkUs = 920, dialCenterUs = fittedPulse(dialUs[3]);
static_assert(dialParkUs >= 900 && dialParkUs < fittedPulse(dialUs[0]) &&
              fittedPulse(dialUs[dialTicks-1]) <= 1900, "check fitted travel");

inline uint16_t dialMark(uint16_t pm) {
  for (unsigned i = 1; i < dialTicks; ++i) {
    if (pm <= dialPm[i]) {
      const uint16_t span = dialPm[i] - dialPm[i - 1];
      return dialUs[i - 1] + (uint32_t(pm - dialPm[i - 1]) *
               (dialUs[i] - dialUs[i - 1]) + span / 2) / span;
    }
  }
  return dialUs[dialTicks - 1];
}

inline uint16_t dialPulse(uint16_t pm) {
  return fittedPulse(dialMark(pm));
}

// Median of three adjacent sensor frames rejects single-frame spikes on the dial.
// Source classification always sees the unfiltered CF=1 channels.
struct DialReading {
  uint16_t previous = 0, older = 0;
  uint8_t count = 0;

  uint16_t push(uint16_t value) {
    uint16_t result = value;
    if (count >= 2) {
      const uint16_t low = older < previous ? older : previous;
      const uint16_t high = older > previous ? older : previous;
      if (value < low) result = low;
      if (value > high) result = high;
    }
    older = previous;
    previous = value;
    if (count < 2) ++count;
    return result;
  }
};
