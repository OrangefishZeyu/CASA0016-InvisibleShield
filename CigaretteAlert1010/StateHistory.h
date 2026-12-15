#pragma once
#include <stdint.h>

enum Indication { NO_DATA, WARMING, BELOW_THRESHOLD, PARTICLES, SUSPECT };
inline Indication indication(bool suspect, uint16_t standard, uint16_t ambient) {
  if (suspect) return SUSPECT;
  if (standard >= 35 || ambient >= 35) return PARTICLES;
  return BELOW_THRESHOLD;
}

// 0xRRGGBB. Both dedicated LEDs flash together even when USB is disconnected.
inline uint32_t statusLight(Indication state, uint32_t ms, unsigned violetPulses = 2) {
  switch (state) {
    case SUSPECT:         return ms % 1000 < 500 ? 0x350000 : 0;
    case PARTICLES:       return 0x261000;
    case BELOW_THRESHOLD: return 0x000400;
    case WARMING:         return ms % 2000 < 1000 ? 0x00000a : 0;
    default: { // 2 missing, 3 PMS error byte, 4 checksum or mass order.
      uint32_t phase = ms % 2000;
      return phase < 250 * violetPulses && phase % 250 < 100 ? 0x120012 : 0;
    }
  }
}

// Physical order when viewed from the outside: six history LEDs, two STATE LEDs.
// Set true only if DIN/pixel 0 is at the right-hand end of the fitted strip.
constexpr bool stripReversed = false;
inline unsigned physicalPixel(unsigned logical, bool reversed = stripReversed) {
  return reversed ? 7 - logical : logical;
}

// A rolling 180-second history, with one-second resolution. Each visible LED
// combines 30 seconds. New records enter at the left (0) and age toward 5.
// Bit masks preserve short events even if their state changes within a second.
// Empty startup time stays dark. A restart clears RAM history; USB reconnect
// without a restart does not. Sensor resets never clear this independent buffer.
struct StateHistory {
  static constexpr unsigned seconds = 180;
  uint8_t samples[seconds] = {};
  unsigned head = 0;
  uint32_t secondStart = 0, lastUpdate = 0;
  Indication previous = NO_DATA;
  bool started = false;

  static uint8_t stateMask(Indication state) { return uint8_t(1u << state); }

  void observe(uint32_t now, Indication state) {
    if (!started) {
      started = true;
      secondStart = lastUpdate = now;
    }
    uint32_t steps = (now - secondStart) / 1000u;
    if (steps) {
      // Do not invent valid history if the application was not servicing it.
      uint8_t fill = stateMask(now - lastUpdate <= 2000u ? previous : NO_DATA);
      if (steps >= seconds) {
        for (unsigned i = 0; i < seconds; ++i) samples[i] = fill;
        head = (head + steps % seconds) % seconds;
      } else {
        for (uint32_t i = 0; i < steps; ++i) {
          head = (head + 1) % seconds;
          samples[head] = fill;
        }
      }
      secondStart += steps * 1000u; // unsigned subtraction supports millis wrap
      // At an exact second boundary the old state has no duration in this slot.
      samples[head] = (now == secondStart) ? 0 : fill;
    }
    samples[head] |= stateMask(state);
    previous = state;
    lastUpdate = now;
  }

  uint8_t mask(unsigned pixel) const {
    uint8_t result = 0;
    for (unsigned i = 0; i < 30; ++i)
      result |= samples[(head + seconds - pixel * 30 - i) % seconds];
    return result;
  }

  uint32_t color(unsigned pixel) const {
    uint8_t seen = mask(pixel);
    // Preserve any alarm; otherwise surface gaps before unresolved particles.
    if (seen & stateMask(SUSPECT)) return 0x120000;
    if (seen & stateMask(NO_DATA)) return 0x080008;
    if (seen & stateMask(PARTICLES)) return 0x120800;
    if (seen & stateMask(WARMING)) return 0x000006;
    if (seen & stateMask(BELOW_THRESHOLD)) return 0x000400;
    return 0;
  }
};
