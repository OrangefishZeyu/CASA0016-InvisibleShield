#pragma once
#include "SmokeWeights.h"

struct Mass { uint16_t fine, middle, coarse; };
inline bool orderedMass(Mass m) { return m.fine <= m.middle && m.middle <= m.coarse; }

// One measured CF=1 frame. Ratios are in thousandths; the model does not
// assume that consecutive UART frames are 10 seconds apart.
inline int smokeScore(Mass m) {
  if (!orderedMass(m) || m.coarse >= 5000 || m.middle < smokeMin || m.middle > smokeMax)
    return -1;
  const uint16_t f[] = {m.fine, m.middle, m.coarse,
      uint16_t(1000u * m.fine / m.middle), uint16_t(1000u * m.middle / m.coarse)};
  uint32_t sum = 0;
  for (uint16_t idx : roots) {
    while (splits[idx].feature >= 0) {
      const Split &s = splits[idx];
      idx = f[s.feature] <= s.cut ? s.left : s.right;
    }
    sum += splits[idx].cut;
  }
  return sum / (sizeof(roots) / sizeof(roots[0]));
}

struct SmokeDetector {
  static constexpr uint32_t confirmMs = 2000, maxGapMs = 3000;
  static constexpr uint32_t holdMs = 15000;
  uint32_t firstHit = 0, last = 0, lastConfirmed = 0;
  int score = -1;
  uint16_t hitStreak = 0;
  bool alert = false;
  enum Reason { WAITING, INVALID_MASS, BELOW_DOMAIN, ABOVE_DOMAIN, NO_MATCH,
                FIRST_MATCH, REPEATED_MATCH, HELD } reason = WAITING;

  const char *reasonName() const {
    switch (reason) {
      case INVALID_MASS: return "INVALID_MASS";
      case BELOW_DOMAIN: return "BELOW_MODEL_RANGE";
      case ABOVE_DOMAIN: return "ABOVE_MODEL_RANGE";
      case NO_MATCH: return "PROFILE_NOT_MATCHED";
      case FIRST_MATCH: return "CONFIRMING_SMOKE";
      case REPEATED_MATCH: return "SUSTAINED_SMOKE_MATCH";
      case HELD: return "OVER_RANGE_HOLD";
      default: return "WAITING_FOR_FRAME";
    }
  }

  void reset() {
    hitStreak = 0;
    alert = false;
    score = -1;
    reason = WAITING;
  }

  bool holding() const { return reason == HELD; }

  void expireHold(uint32_t ms) {
    if (holding() && ms - lastConfirmed >= holdMs) {
      alert = false;
      reason = ABOVE_DOMAIN;
    }
  }

  void sample(uint32_t ms, Mass m) {
    if (ms - last > maxGapMs) reset();
    expireHold(ms);
    last = ms;
    score = smokeScore(m);
    // Only bridge unscorable, ordered, very high CF=1 frames after an alarm.
    // A held frame has no score, is not a hit, and cannot extend the deadline.
    if (orderedMass(m) && (m.coarse >= 5000 || m.middle > smokeMax)) {
      hitStreak = 0;
      alert = alert && m.middle > 500 && ms - lastConfirmed < holdMs;
      reason = alert ? HELD : ABOVE_DOMAIN;
      return;
    }
    if (score < alertCutoff) {
      hitStreak = 0;
      alert = false;
      reason = !orderedMass(m) ? INVALID_MASS :
               m.middle < smokeMin ? BELOW_DOMAIN : NO_MATCH;
      return;
    }
    if (!hitStreak) firstHit = ms;
    if (hitStreak < 65535) ++hitStreak;
    alert = alert || (hitStreak >= 2 && ms - firstHit >= confirmMs);
    if (alert) lastConfirmed = ms;
    reason = alert ? REPEATED_MATCH : FIRST_MATCH;
  }
};
