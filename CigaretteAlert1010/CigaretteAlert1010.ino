// Arduino MKR WiFi 1010. PMS5003 TX -> D13/RX, AM2302 DATA -> D2.
// D7 closed to GND = run. Open = software standby, NOT battery isolation.
// Eight NeoPixels on D3 (level shifter recommended). SM-S2309S signal on D4,
// requires regulated 5 V and common ground; see the current assembly power notes.
#include <Adafruit_NeoPixel.h>
#include <DHT.h>
#include "SmokeDetector.h"
#include "Dial.h"
#include "StateHistory.h"
#include "DeferredLog.h"
#ifndef CIGARETTE_SKETCH_HOST_TEST
#include <string.h>
#include "Pointer.h"
#include "BatteryPower.h"
#endif

Adafruit_NeoPixel strip(8, 3, NEO_GRB + NEO_KHZ800);
DHT climate(2, DHT22);
SmokeDetector detector;
DeferredLog diagnostic;
BatteryPower power;
DialReading dialReading;
StateHistory stateHistory;
Indication state = NO_DATA;
const uint32_t intervalMs = 2000, warmupMs = 30000, staleMs = 7000;
uint8_t buf[32];
Mass cf{}, ambient{};
uint16_t counts[6], barPm = 0;
uint32_t streamStart, lastFrame, lastTick;
bool online = false, hasBar = false;
uint16_t pointerUs = dialParkUs;
uint32_t lastPointerMove = 0, alignStart = 0;
bool aligning = false;
uint32_t validFrames = 0, rejectedFrames = 0;
uint8_t sensorError = 0;
bool invalidMass = false;
// Do not keep reporting an old rejection if the UART subsequently goes silent.
uint8_t rejectPulses = 2;
uint32_t rejectedAt = 0;
constexpr uint32_t servoDelayMs = 5000;
void noteRejection(uint32_t now, uint8_t pulses) {
  ++rejectedFrames;
  rejectPulses = pulses;
  rejectedAt = now;
}
uint8_t missingPulses(uint32_t now) {
  return now - rejectedAt <= SmokeDetector::maxGapMs ? rejectPulses : 2;
}
constexpr uint8_t runPin = 7;
bool running = false, switchSample = false, parking = false, servoActive = false;
uint32_t switchSince = 0, parkSince = 0;
unsigned commandLength = 0;

void loseStream() {
  online = hasBar = false;
  detector.reset();
  state = NO_DATA;
}

const char *sourceReason() {
  if (sensorError) return "SENSOR_ERROR";
  if (invalidMass) return "INVALID_MASS";
  if (!online || state == NO_DATA) return "NO_FRESH_DATA";
  if (state == WARMING) return "SENSOR_WARMUP";
  return detector.reasonName();
}


uint16_t wordAt(unsigned i) {
  return uint16_t(buf[i]) << 8 | buf[i+1];
}

void readByte(uint8_t value, uint32_t now) {
  memmove(buf, buf+1, 31);
  buf[31] = value;
  if (buf[0] != 0x42 || buf[1] != 0x4d || wordAt(2) != 28) return;
  uint16_t sum = 0;
  for (unsigned i = 0; i < 30; ++i) sum += buf[i];
  if (sum != wordAt(30)) { noteRejection(now, 4); return; }
  if (buf[29] != 0) {
    noteRejection(now, 3);
    invalidMass = false;
    sensorError = buf[29];
    loseStream();
    return;
  }
  Mass standard{wordAt(4), wordAt(6), wordAt(8)};
  Mass outdoor{wordAt(10), wordAt(12), wordAt(14)};
  if (!orderedMass(standard) || !orderedMass(outdoor)) {
    noteRejection(now, 4);
    sensorError = 0;
    invalidMass = true;
    loseStream();
    return;
  }
  ++validFrames;
  rejectPulses = 2;
  sensorError = 0;
  invalidMass = false;
  cf = standard;
  ambient = outdoor;
  for (unsigned i = 0; i < 6; ++i) counts[i] = wordAt(16 + 2*i);
  if (!online) {
    streamStart = now;
    state = WARMING;
    dialReading.count = 0;
  }
  online = true;
  lastFrame = now;
  barPm = dialReading.push(ambient.middle);
  hasBar = now - streamStart >= warmupMs;
  if (hasBar) {
    detector.sample(now, cf);
    state = indication(detector.alert, cf.middle, ambient.middle);
  } else state = WARMING;
}

void display(uint32_t now, bool refresh = false) {
  static uint32_t previousColors[8] = {};
  static bool displayed = false;
  stateHistory.observe(now, state);
  bool changed = refresh || !displayed;
  for (unsigned i = 0; i < 8; ++i) {
    uint32_t color = i < 6 ? stateHistory.color(i) : statusLight(state, now, missingPulses(now));
    changed |= color != previousColors[i];
    previousColors[i] = color;
    strip.setPixelColor(physicalPixel(i), color);
  }
  if (changed) strip.show();
  displayed = true;
}

// Check the printed centre or zero without changing live PM measurements.
uint16_t alignmentUs = dialCenterUs;
void readAlignmentCommand(uint32_t now) {
  static char command[6];
  unsigned &length = commandLength;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      const bool centre = length == 5 && memcmp(command, "ALIGN", 5) == 0;
      const bool zero = length == 4 && memcmp(command, "ZERO", 4) == 0;
      if (centre || zero) {
        alignmentUs = centre ? dialCenterUs : dialPulse(0);
        alignStart = now;
        aligning = true;
        if (diagnostic.beginPacket(usbLogConnected())) {
          diagnostic.print(centre ? "# ALIGN 75 @ " : "# ZERO 0 @ ");
          diagnostic.print(alignmentUs);
          diagnostic.println(" us for 30 s");
          diagnostic.endPacket();
        }
      }
      length = 0;
    } else if (length < sizeof(command)) {
      command[length++] = c;
    }
  }
}

void updatePointer(uint32_t now) {
  if (aligning && now - alignStart >= 30000) aligning = false;
  const uint16_t target = aligning ? alignmentUs : hasBar ? dialPulse(barPm) : dialParkUs;
  if (now - lastPointerMove < 20 || pointerUs == target) return;
  lastPointerMove = now;
  const int delta = int(target) - int(pointerUs);
  // Limit to 16 us per 20 ms frame to keep transitions gentle at the dial.
  pointerUs += delta > 16 ? 16 : delta < -16 ? -16 : delta;
  writePointer(pointerUs);
}

const char *statusName() {
  switch (state) {
    case WARMING: return "WARMUP";
    case BELOW_THRESHOLD: return "BELOW_PARTICLE_THRESHOLD";
    case PARTICLES: return "PARTICLES_SOURCE_UNKNOWN";
    case SUSPECT: return "SUSPECT_SMOKE";
    default: return "NO_FRESH_DATA";
  }
}

void csvValue(uint16_t v) { diagnostic.print(','); diagnostic.print(v); }

void logSample(uint32_t now, bool usable) {
  static bool headerSent = false;
  if (!usbLogConnected()) { headerSent = false; diagnostic.clear(); return; }
  if (!diagnostic.beginPacket(true)) return;
  if (!headerSent) {
    diagnostic.println("uptime_ms,status,pm1_cf1,pm25_cf1,pm10_cf1,pm1_atm,pm25_atm,pm10_atm,n03,n05,n1,n25,n5,n10,match_per_mille,cf25_over_500,temp_c,rh_pct,power_mode,dial_pm25,pointer_us,aligning,source_reason,hit_streak,frame_age_ms,valid_frames,rejected_frames,sensor_error,counts_saturated,log_dropped");
    headerSent = true;
  }
  diagnostic.print(now); diagnostic.print(','); diagnostic.print(statusName());
  if (usable) {
    csvValue(cf.fine); csvValue(cf.middle); csvValue(cf.coarse);
    csvValue(ambient.fine); csvValue(ambient.middle); csvValue(ambient.coarse);
    for (unsigned i = 0; i < 6; ++i) csvValue(counts[i]);
    diagnostic.print(',');
    if (detector.score >= 0) diagnostic.print(detector.score);
    csvValue(cf.middle > 500 ? 1 : 0);
  } else {
    for (unsigned i = 0; i < 14; ++i) diagnostic.print(',');
  }
  float t = climate.readTemperature(), rh = climate.readHumidity();
  diagnostic.print(','); if (isfinite(t)) diagnostic.print(t, 1);
  diagnostic.print(','); if (isfinite(rh)) diagnostic.print(rh, 1);
  diagnostic.print(','); diagnostic.print(power.statusName());
  diagnostic.print(','); if (hasBar) diagnostic.print(barPm);
  csvValue(servoActive ? pointerUs : 0); csvValue(aligning ? 1 : 0);
  diagnostic.print(','); diagnostic.print(sourceReason());
  csvValue(detector.hitStreak);
  diagnostic.print(','); if (online) diagnostic.print(now - lastFrame);
  diagnostic.print(','); diagnostic.print(validFrames);
  diagnostic.print(','); diagnostic.print(rejectedFrames);
  csvValue(sensorError);
  bool saturated = false;
  for (unsigned i = 0; i < 6; ++i) saturated |= counts[i] == 65535;
  diagnostic.print(','); if (usable) diagnostic.print(saturated ? 1 : 0);
  diagnostic.print(','); diagnostic.print(diagnostic.dropped);
  diagnostic.println();
  diagnostic.print("# PM2.5=");
  if (usable) diagnostic.print(ambient.middle); else diagnostic.print("--");
  diagnostic.print(" ug/m3 | "); diagnostic.print(statusName());
  diagnostic.print(" | match=");
  if (detector.score >= 0) diagnostic.print(detector.score); else diagnostic.print("--");
  diagnostic.print("/1000 | "); diagnostic.print(power.statusName());
  if (usable && cf.middle > 500) diagnostic.print(" | CF1_OVER_RATED_RANGE");
  if (usable && ambient.middle > 500) diagnostic.print(" | DIAL_ESTIMATE");
  diagnostic.print(" | reason="); diagnostic.print(sourceReason());
  if (state == NO_DATA) {
    diagnostic.print(" | purple="); diagnostic.print(missingPulses(now));
  }
  if (detector.holding()) diagnostic.print(" | previous alarm only");
  else if (state == SUSPECT) diagnostic.print(" | cigarette or vape possible");
  diagnostic.println();
  if (!diagnostic.endPacket()) headerSent = false;
}

void updateSwitch(uint32_t now) {
  const bool closed = digitalRead(runPin) == LOW;
  if (closed != switchSample) {
    switchSample = closed;
    switchSince = now;
  }
  if (running == closed || now - switchSince < 35) return;
  running = closed;
  aligning = false;
  commandLength = 0;
  loseStream();
  rejectPulses = 2;
  sensorError = 0;
  invalidMass = false;
  lastTick = now;
  for (auto &b : buf) b = 0;
  while (Serial1.available()) Serial1.read();
  while (Serial.available()) Serial.read();
  if (!running) {
    stateHistory = StateHistory{};
    parking = servoActive;
    parkSince = now;
  } else {
    parking = false;
  }
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);
  pinMode(LED_BUILTIN, OUTPUT);
  power.begin();
  pinMode(runPin, INPUT_PULLUP);
  switchSample = digitalRead(runPin) == LOW;
  switchSince = millis();
  beginPointer(0); // No D4 pulses until the 5 V rail is ready.
  climate.begin();
  strip.begin();
  // Leave DIN low until the 5 V rail comes up.
}

void loop() {
  uint32_t now = millis();
  static bool lastRailReady = false;
  const bool wasRunning = running;
  updateSwitch(now);
  power.update(now, running || parking);
  const bool ready = power.railReady();
  const bool refresh = (ready && !lastRailReady) || wasRunning != running;
  lastRailReady = ready;
  digitalWrite(LED_BUILTIN, power.indicator(now, running && hasBar && now - lastFrame <= staleMs));
  if (!running) {
    if (ready && refresh) {
      for (unsigned i = 0; i < 8; ++i) strip.setPixelColor(i, 0);
      strip.show();
    }
    while (Serial1.available()) Serial1.read();
    while (Serial.available()) Serial.read();
    if (parking && ready) {
      updatePointer(now);
      if (pointerUs != dialParkUs) parkSince = now;
      if (now - parkSince >= 350) parking = false;
    } else parking = false;
    if (!parking && servoActive) {
      writePointer(0);
      servoActive = false;
    }
    diagnostic.pump(Serial, usbLogConnected(), usbLogWritable());
    return;
  }
  if (!ready && servoActive) {
    writePointer(0);
    servoActive = false;
  }
  readAlignmentCommand(now);
  const Indication before = state;
  const bool confirming = detector.reason == SmokeDetector::FIRST_MATCH;
  const bool heldBefore = detector.holding();
  detector.expireHold(now);
  if (heldBefore && !detector.alert) state = indication(false, cf.middle, ambient.middle);
  if (online && (!ready || now - lastFrame > staleMs)) {
    loseStream();
  } else if (online && now - lastFrame > SmokeDetector::maxGapMs) {
    // Forget the alarm promptly. One late frame need not trigger a cold warm-up.
    detector.reset();
    state = NO_DATA;
    hasBar = false;
    dialReading.count = 0;
  }
  // Clock inference from verified frames; the USB reporting period is independent.
  const uint32_t framesBefore = validFrames;
  while (Serial1.available()) {
    const uint8_t byte = Serial1.read();
    if (ready) readByte(byte, now);
  }
  // Separate fan spin-up and the first commanded move. The common rail is
  // still powered. After startup, retain normal parking on loss of data.
  const bool streamSettled = online && state != NO_DATA &&
      now - streamStart >= servoDelayMs && now - lastFrame <= SmokeDetector::maxGapMs;
  if (ready && !servoActive && (streamSettled || aligning)) {
    writePointer(pointerUs);
    servoActive = true;
  }
  // Prefer DHT reads just after a complete packet, between PMS transmissions.
  // A missing sensor must still produce diagnostic rows.
  if (before != state || heldBefore != detector.holding() ||
      confirming != (detector.reason == SmokeDetector::FIRST_MATCH) ||
      (now - lastTick >= intervalMs &&
      (framesBefore != validFrames || !online || now - lastTick >= intervalMs + 1500))) {
    lastTick = now;
    logSample(now, online && hasBar);
  }
  if (ready && servoActive) updatePointer(now);
  if (ready) display(now, refresh);
  diagnostic.pump(Serial, usbLogConnected(), usbLogWritable());
}
