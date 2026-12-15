#include "StateHistory.h"
#define EXPECT(x) do { if (!(x)) return __LINE__; } while (0)
extern "C" int stateHistoryTest() {
  StateHistory h;
  h.observe(0, BELOW_THRESHOLD);
  for (unsigned i=1; i<6; ++i) EXPECT(h.color(i) == 0);
  EXPECT(h.color(0) == 0x000400);
  // A brief alarm is retained even when cleared in the same second.
  h.observe(10, SUSPECT); h.observe(20, BELOW_THRESHOLD);
  EXPECT(h.color(0) == 0x120000);
  for (uint32_t t=1000; t<180000; t+=1000) {
    h.observe(t, BELOW_THRESHOLD);
    unsigned alarmPixel = t/30000;
    for (unsigned i=0; i<6; ++i) {
      EXPECT((h.color(i) == 0x120000) == (i == alarmPixel));
      if (i > alarmPixel) EXPECT(h.color(i) == 0);
    }
  }
  h.observe(180000, BELOW_THRESHOLD);
  for (unsigned i=0; i<6; ++i) EXPECT(h.color(i) == 0x000400);
  // Short data gaps take precedence over green/yellow, but not an observed alarm.
  h.observe(180010, PARTICLES); EXPECT(h.color(0) == 0x120800);
  h.observe(180020, NO_DATA); EXPECT(h.color(0) == 0x080008);
  h.observe(180030, SUSPECT); EXPECT(h.color(0) == 0x120000);
  h.observe(180040, WARMING); EXPECT(h.color(0) == 0x120000);
  // A long pause is missing history, not a propagated old alarm.
  h.observe(600000, BELOW_THRESHOLD);
  for (unsigned i=0; i<6; ++i) EXPECT(h.color(i) == 0x080008);
  for (uint32_t t=601000; t<=780000; t+=1000) h.observe(t, BELOW_THRESHOLD);
  for (unsigned i=0; i<6; ++i) EXPECT(h.color(i) == 0x000400);
  // Long uptime and wrap-around must preserve direction and expiry.
  StateHistory wrap;
  const uint32_t origin=0xfffff000u;
  wrap.observe(origin, SUSPECT);
  for (uint32_t dt=1000; dt<=180000; dt+=1000) wrap.observe(origin+dt, BELOW_THRESHOLD);
  for (unsigned i=0; i<6; ++i) EXPECT(wrap.color(i) == 0x000400);
  EXPECT(statusLight(SUSPECT, 0) == 0x350000);
  EXPECT(statusLight(SUSPECT, 499) == 0x350000);
  EXPECT(statusLight(SUSPECT, 500) == 0);
  EXPECT(statusLight(SUSPECT, 1000) == 0x350000);
  EXPECT(statusLight(WARMING, 999) == 10 && statusLight(WARMING, 1000) == 0);
  EXPECT(statusLight(NO_DATA, 0) == 0x120012 && statusLight(NO_DATA, 100) == 0);
  EXPECT(statusLight(NO_DATA, 250) == 0x120012 && statusLight(NO_DATA, 350) == 0);
  for (unsigned i=0; i<8; ++i) {
    EXPECT(physicalPixel(i, false) == i);
    EXPECT(physicalPixel(i, true) == 7-i);
  }
  return 0;
}
