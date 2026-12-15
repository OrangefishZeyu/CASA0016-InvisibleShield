// Desktop simulation of the sketch without USB or real peripherals.
// The Python verifier creates empty library include files before compiling this test.
#include <stdint.h>
#include <stddef.h>
#define CIGARETTE_SKETCH_HOST_TEST
#include "print_stub.h"
extern "C" int memcmp(const void *va, const void *vb, size_t size) {
  const uint8_t *a = static_cast<const uint8_t *>(va), *b = static_cast<const uint8_t *>(vb);
  for (size_t i = 0; i < size; ++i) if (a[i] != b[i]) return int(a[i]) - b[i];
  return 0;
}
extern "C" void *memmove(void *dst, const void *src, size_t n) {
  auto d = static_cast<unsigned char *>(dst);
  auto s = static_cast<const unsigned char *>(src);
  if (d <= s) for (size_t i=0; i<n; ++i) d[i] = s[i];
  else for (size_t i=n; i>0; --i) d[i-1] = s[i-1];
  return dst;
}
static uint32_t clockMs, rgb[8];
static uint16_t lastPulse;
void beginPointer(uint16_t pulse) { lastPulse = pulse; }
void writePointer(uint16_t pulse) { lastPulse = pulse; }
constexpr int LED_BUILTIN = 6, OUTPUT = 1, INPUT_PULLUP = 2, LOW = 0;
static bool closed = false, pullup = false, boostRequested = false;
int digitalRead(int pin) { return pin == 7 && closed ? LOW : 1; }
static bool powerWarning = false, boardLed = false;
void pinMode(int pin, int mode) { if (pin == 7) pullup = mode == INPUT_PULLUP; }
void digitalWrite(int, int value) { boardLed = value; }
struct BatteryPower {
  void begin() {}
  void update(uint32_t, bool enable) { boostRequested = enable; }
  bool railReady() { return true; }
  bool indicator(uint32_t ms, bool) { return powerWarning && ms % 1000 < 150; }
  bool needsAttention() { return powerWarning; }
  const char *statusName() { return "EXTERNAL_5V"; }
};
uint32_t millis() { return clockMs; }
#define NEO_GRB 1
#define NEO_KHZ800 2
#define DHT22 22
#define isfinite(x) __builtin_isfinite(x)
struct Adafruit_NeoPixel {
  Adafruit_NeoPixel(int, int, int) {}
  void begin() {}
  void setPixelColor(int i, uint32_t v) { rgb[i]=v; }
  void show() {}
};
struct DHT {
  DHT(int, int) {}
  void begin() {}
  float readHumidity() { return 55; }
  float readTemperature() { return 22; }
};
struct SerialStub {
  const uint8_t *packet = nullptr;
  unsigned remaining = 0;
  const char *input = "";
  char output[4096];
  unsigned outputLength = 0;
  void begin(int) {}
  int available() { return remaining || *input != 0; }
  int read() { if (remaining) { --remaining; return *packet++; } return *input ? *input++ : -1; }
  operator bool() const { return false; }
  size_t write(const uint8_t *bytes, size_t size) {
    for (unsigned i=0; i<size && outputLength<sizeof(output); ++i) output[outputLength++] = bytes[i];
    return size;
  }
  template<typename... Args> void print(Args...) {}
  template<typename... Args> void println(Args...) {}
} Serial, Serial1;
static bool usbOpen = false, usbReady = false;
bool usbLogConnected() { return usbOpen; }
bool usbLogWritable() { return usbReady; }
#include "CigaretteAlert1010.ino"

static void put(uint8_t *frame, int at, uint16_t v) {
  frame[at] = v >> 8;
  frame[at+1] = v & 255;
}
static void frameAt(uint32_t ms, Mass standard, bool checksumOk, uint8_t sensorError = 0,
                    Mass outdoor = {20,61,88}) {
  uint8_t raw[32] = {0x42,0x4D,0,28};
  put(raw, 4, standard.fine);
  put(raw, 6, standard.middle);
  put(raw, 8, standard.coarse);
  put(raw, 10, outdoor.fine); put(raw, 12, outdoor.middle); put(raw, 14, outdoor.coarse);
  raw[29] = sensorError;
  uint16_t sum = 0;
  for (int i=0; i<30; ++i) sum += raw[i];
  put(raw, 30, checksumOk ? sum : sum+1);
  clockMs = ms;
  Serial1.packet = raw;
  Serial1.remaining = sizeof(raw);
  loop();
}
#define EXPECT(cond) do { if (!(cond)) return __LINE__; } while (0)
extern "C" int sketchTest() {
  setup();
  loop();
  EXPECT(pullup && !running && !boostRequested && !lastPulse && !rgb[7]);
  closed = true; clockMs = 10; loop();
  closed = false; clockMs = 20; loop();
  closed = true; clockMs = 30; loop();
  clockMs = 64; loop(); EXPECT(!running);
  clockMs = 65; loop(); EXPECT(running && boostRequested);
  EXPECT(state == NO_DATA && rgb[7] == 0x120012);
  EXPECT(!lastPulse && !servoActive && dialParkUs == 920 && dialPulse(65535) == 1833);
  frameAt(100,{1,1,1},true,2);
  EXPECT(!lastPulse && sensorError == 2 && missingPulses(100) == 3);
  EXPECT(missingPulses(3101) == 2);
  clockMs=500; loop(); EXPECT(rgb[7] == 0x120012);
  frameAt(750,{1,1,1},false);
  EXPECT(!lastPulse && missingPulses(750) == 4 && rgb[7] == 0x120012);
  frameAt(800,{3,1,1},true);
  EXPECT(!lastPulse && invalidMass && sensorError == 0 && missingPulses(800) == 4);
  rejectedFrames = 0;
  const uint16_t expectedUs[] = {1001,1109,1254,1399,1475,1551,1627,1724,1833};
  for (unsigned i = 0; i < dialTicks; ++i) {
    EXPECT(dialMark(dialPm[i]) == dialUs[i]);
    EXPECT(dialPulse(dialPm[i]) == expectedUs[i]);
  }
  for (unsigned pm = 1; pm < 65536; ++pm) EXPECT(dialPulse(pm) >= dialPulse(pm-1));
  EXPECT(dialPulse(1) == 1008 && dialPulse(75) == dialCenterUs);
  EXPECT(dialPulse(5) == 1037 && dialPulse(10) == 1073);
  EXPECT(dialPulse(2132) == 1806 && dialPulse(2500) == 1833);
  DialReading smooth;
  smooth.push(8); smooth.push(8);
  EXPECT(smooth.push(400) == 8 && smooth.push(40) == 40);
  const Mass samples[] = {{1,1,1}, {115,639,1040}, {192,743,1356}, {340,2183,2951}};
  for (unsigned second=1; second<=70; ++second) {
    int sample = second < 50 ? 0 : second < 60 ? 1 : second < 68 ? 2 : 3;
    frameAt(65 + second*1000, samples[sample], true); // relative to debounced ON
    if (second <= 5) EXPECT(!lastPulse && !servoActive && missingPulses(clockMs)==2);
    if (second == 6) EXPECT(lastPulse == dialParkUs && servoActive);
    if (second == 20) EXPECT(state == WARMING && rgb[7] == 0xa);
    if (second == 40) EXPECT(state == PARTICLES && rgb[6] == 0x261000 && rgb[3] == 0);
    if (second == 60) EXPECT(!detector.alert && detector.score == 284);
    if (second == 69) EXPECT(!detector.alert && detector.score == 997);
  }
  EXPECT(state == SUSPECT && detector.score == 997 && barPm == 61);
  clockMs=70400; loop(); EXPECT(rgb[6] == 0x350000 && rgb[7] == rgb[6]);
  clockMs=70800; loop(); EXPECT(rgb[7] == 0);
  EXPECT(rgb[0] == 0x120000 && rgb[5] == 0); // Leftmost history steady, STATE flashes.
  frameAt(71000, samples[3], false);
  EXPECT(state == SUSPECT && rejectedFrames == 1);
  clockMs=73066; loop(); EXPECT(!detector.alert && state == NO_DATA);
  frameAt(74000, samples[3], true);
  EXPECT(state == PARTICLES && hasBar && !detector.alert && detector.hitStreak == 1);
  frameAt(77500, samples[3], true, 1);
  EXPECT(!detector.alert && state == NO_DATA && sensorError == 1);
  EXPECT(memcmp(sourceReason(), "SENSOR_ERROR", 12) == 0);
  clockMs=78000; loop();
  EXPECT(state == NO_DATA && !hasBar && !detector.alert && rgb[7] == 0x120012);
  frameAt(79000, samples[3], true);
  EXPECT(state == WARMING && rgb[7] == 0 && sensorError == 0);
  EXPECT(rgb[0] == 0x120000); // Recovery does not erase a recent event.
  Serial.input = "ALIGNX\n"; loop();
  EXPECT(!aligning);
  Serial.input = "ALIGN\r\n"; loop();
  for (clockMs = 79020; clockMs < 80000; clockMs += 20) loop();
  EXPECT(aligning && lastPulse == dialCenterUs);
  Serial.input = "ZERO\n"; loop();
  for (clockMs = 80020; clockMs < 81000; clockMs += 20) loop();
  EXPECT(aligning && lastPulse == dialPulse(0));
  for (clockMs = 110000; clockMs < 111000; clockMs += 20) loop();
  EXPECT(!aligning && lastPulse == dialParkUs);
  powerWarning = true;
  clockMs = 111000; loop(); EXPECT(boardLed);
  clockMs = 111250; loop(); EXPECT(!boardLed);
  SmokeDetector release;
  release.sample(0xfffffc18u, samples[3]);
  release.sample(999, samples[3]);
  EXPECT(!release.alert);
  release.sample(1000, samples[3]);
  EXPECT(release.alert);
  release.sample(1500, {4, 5, 7});
  EXPECT(!release.alert && release.score == -1);
  release.sample(2000, samples[3]);
  release.sample(6000, samples[3]);
  EXPECT(!release.alert && release.hitStreak == 1);
  release.sample(8000, {600,3000,4000});
  EXPECT(!release.alert && release.reason == SmokeDetector::ABOVE_DOMAIN);
  EXPECT(smokeScore({8,1,3}) == -1 && smokeScore({0,0,0}) == -1);
  EXPECT(smokeScore({325,706,768}) == 997 && smokeScore({148,265,275}) == 873);
  // Visible CF=1 rows from the peak. Over-range frames cannot start a new
  // alarm, extend an existing hold, or masquerade as new matches.
  SmokeDetector peak;
  const Mass overflow = {2042,2564,5238};
  peak.sample(0,overflow);
  EXPECT(!peak.alert && !peak.holding() && peak.score < 0);
  peak.sample(175871,{503,507,507});
  peak.sample(177924,{2001,2004,2004});
  EXPECT(peak.alert && !peak.holding());
  peak.sample(179863,overflow);
  peak.sample(182333,{1600,3200,8698});
  peak.sample(184448,{640,2817,8908});
  peak.sample(186780,{165,2582,8793});
  peak.sample(189118,{219,2451,6921});
  EXPECT(peak.alert && peak.holding() && peak.score == -1 && !peak.hitStreak);
  peak.sample(190506,{260,2301,4990});
  EXPECT(peak.alert && !peak.holding() && peak.hitStreak == 1);
  peak.sample(191000,overflow);
  peak.sample(191500,{1,2,3});
  EXPECT(!peak.alert && !peak.holding());
  peak.sample(192000,samples[3]);
  peak.sample(194000,samples[3]);
  peak.sample(194200,overflow);
  peak.sample(197201,overflow);
  EXPECT(!peak.alert && !peak.holding());
  peak.sample(0xfffff000u,samples[3]);
  peak.sample(0xfffff000u+2000u,samples[3]);
  for (uint32_t t=3000; t<17000; t+=1000) {
    peak.sample(0xfffff000u+t,overflow);
    EXPECT(peak.holding() && peak.alert);
  }
  peak.expireHold(0xfffff000u+17000u);
  EXPECT(!peak.alert && !peak.holding());
  frameAt(181000, {100,20,300}, true);
  EXPECT(state == NO_DATA && invalidMass && !hasBar);
  EXPECT(memcmp(sourceReason(), "INVALID_MASS", 12) == 0);
  frameAt(182000, {5,6,8}, true);
  EXPECT(state == WARMING && !invalidMass && !detector.alert && detector.hitStreak == 0);
  // A valid recovery frame cannot bypass the complete 30-second re-warmup.
  for (unsigned second=183; second<=211; ++second) frameAt(second*1000,{5,6,8},true);
  EXPECT(state == WARMING && !hasBar && !detector.alert);
  for (unsigned second=212; second<=221; ++second) frameAt(second*1000,{5,6,8},true);
  EXPECT(state == PARTICLES && hasBar && !detector.alert); // Ambient frame is 61.
  usbOpen = true;
  // Worst-width diagnostic values must fit together with the first CSV header.
  validFrames = rejectedFrames = diagnostic.dropped = 4294967295u;
  sensorError = 255;
  detector.hitStreak = 65535;
  for (unsigned i=0; i<6; ++i) counts[i] = 65535;
  logSample(4294967295u,true);
  EXPECT(diagnostic.pending());
  for (unsigned i=0; i<30; ++i) diagnostic.pump(Serial,true,true);
  EXPECT(!diagnostic.pending() && Serial.outputLength > 100);
  // The CSV header and data row both preserve the expected thirty columns.
  unsigned lines=0, commas=0;
  for (unsigned i=0; i<Serial.outputLength; ++i) {
    if (Serial.output[i] == ',') ++commas;
    if (Serial.output[i] == '\n') {
      if (lines<2) EXPECT(commas == 29);
      ++lines; commas=0;
    }
  }
  EXPECT(lines == 3);
  closed = false; clockMs = 222000; loop();
  clockMs += 35; loop();
  EXPECT(!running && !online && !hasBar && !stateHistory.started);
  for (auto c : rgb) EXPECT(c == 0);
  EXPECT(parking && boostRequested);
  Serial.input = "ALIGN\n"; Serial1.input = "old frame";
  for (int i=0; i<100; ++i) { clockMs += 20; loop(); }
  EXPECT(!parking && !boostRequested && !lastPulse && pointerUs == dialParkUs);
  EXPECT(!Serial.available() && !Serial1.available() && !aligning);
  closed = true; loop(); clockMs += 35; loop();
  EXPECT(running && boostRequested && !lastPulse && !servoActive && rgb[7] != 0);
  frameAt(clockMs+500, {5,6,8}, true);
  EXPECT(online && state == WARMING && !hasBar && !detector.alert);
  const Mass quiet = {1,2,3}, cigarette = {139,322,383};
  for (int i=0; i<30; ++i) frameAt(clockMs+1000,quiet,true,0,quiet);
  EXPECT(state == BELOW_THRESHOLD && rgb[7] == 0x000400);
  // Single-frame spike, fresh clean frame, then two sustained source profiles.
  frameAt(clockMs+250,cigarette,true);
  EXPECT(state == PARTICLES && rgb[7] == 0x261000 && detector.score == 873);
  frameAt(clockMs+250,quiet,true,0,quiet);
  EXPECT(state == BELOW_THRESHOLD && !detector.hitStreak);
  for (const auto &profile : samples) {
    frameAt(clockMs+250,profile,true);
    frameAt(clockMs+1999,profile,true);
    EXPECT(state != SUSPECT);
    frameAt(clockMs+1,profile,true);
    EXPECT((state == SUSPECT) == (profile.middle == 2183));
    frameAt(clockMs+250,quiet,true,0,quiet);
    EXPECT(state == BELOW_THRESHOLD);
  }
  for (int i=0; i<=8; ++i) frameAt(clockMs+250,cigarette,true);
  EXPECT(state == SUSPECT && detector.alert);
  frameAt(clockMs+600,overflow,true,0,{1361,1709,3491});
  EXPECT(state == SUSPECT && detector.holding() && detector.score == -1);
  frameAt(clockMs+500,overflow,true,1);
  EXPECT(!detector.alert && !detector.holding() && state == NO_DATA);
  clockMs+=7001; loop(); EXPECT(!online && state == NO_DATA);
  frameAt(clockMs+250,cigarette,true);
  EXPECT(state == WARMING && !detector.alert);
  return 0;
}
