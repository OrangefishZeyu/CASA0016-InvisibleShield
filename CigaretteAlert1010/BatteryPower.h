#pragma once

#include <Wire.h>

// MKR WiFi 1010 only. Its USB VBUS and 5 V header share the boosted rail.
// Disconnect the battery before plugging in powered USB after running on boost.
class BatteryPower {
 public:
  void begin() {
    // PA18 also connects to the USB ID contact. R21 pulls it high when released.
    pinMode(PIN_USB_HOST_ENABLE, INPUT);
    Wire.begin();
    startedAt = millis();
    lastPoll = startedAt - pollMs;
  }

  void update(uint32_t now, bool enableBoost = true) {
    if (now - lastPoll < pollMs) return;
    lastPoll = now;

    int status = readRegister(systemStatus);
    if (status < 0) { stop(Fault); return; }
    const int source = status >> 6;  // 0 unknown, 1 USB, 2 adapter, 3 OTG.
    const bool externalGood = source != 3 && (status & 0x04);
    const bool usbHost = USBDevice.connected();
    // Only a deliberate OFF from confirmed battery OTG can enter this interval.
    // An isolated PG sample without source or charging status immediately
    // after releasing our own rail is ambiguous. Keep OTG physically off
    // until it clears; a second sample, USB activity, charging or a classified
    // input uses the ordinary external-source lock. Never retry a fault.
    if (settling && state == Standby && !enableBoost && !usbHost && source == 0 &&
        externalGood && (status & 0x30) == 0 && !pgSeen &&
        now - releasedAt <= 250) {
      pgSeen = true;
      quietSamples = 0;
      return;
    }
    if (externalGood || source == 1 || source == 2 || usbHost) {
      settling = false;
      stop(externalGood ? External : Restart);
      return;
    }

    // Keep boost faults latched, while allowing a newly attached external supply
    // to be reported correctly. USB never clears the battery restart requirement.
    if (state == Fault || state == LowBattery) {
      if (restorePending) restoreMode();
      return;
    }

    // Once a USB/VIN source has been seen, require a battery-only cold start.
    // A sagging input or suspended USB host must never turn this board into a source.
    if (state == External || state == Restart) { state = Restart; return; }

    if (settling) {
      if (source != 0 || (status & 0x30)) {
        quietSamples = 0;
        if (now - releasedAt >= 1500) stop(Fault);
        return;
      }
      if (++quietSamples < 10) return;
      settling = false;
    }
    // D7 can stop OTG, never override the USB interlock or a latched fault.
    if (!enableBoost) {
      if (state == Boost && source == 3) {
        releasedAt = now;
        settling = true;
        pgSeen = false;
        quietSamples = 0;
      }
      if (state != Standby) stop(Standby);
      return;
    }
    if (state == Standby) {
      state = Checking;
      startedAt = now;
    }
    if (state == Checking) {
      if (now - startedAt < 1000) return;
      int misc = readRegister(miscControl);
      int config = readRegister(powerConfig);
      if (source != 0 || misc < 0 || config < 0 || (config & modeMask) == boostMode) {
        stop(Fault);
        return;
      }
      // The stock SAMD core disables BATFET (REG07[5]) when no cell is found.
      if ((misc & 0x20) || analogRead(ADC_BATTERY) < startAdc) { stop(LowBattery); return; }
      previousMode = config & modeMask;
      restorePending = true;
      if (!writeRegister(powerConfig, (config & 0x0f) | boostMode)) { stop(Fault); return; }
      digitalWrite(PIN_USB_HOST_ENABLE, LOW);
      pinMode(PIN_USB_HOST_ENABLE, OUTPUT);  // Q3 inverts PA18 to the PMIC OTG input.
      startedAt = lastWatchdog = now;
      state = Starting;
      return;
    }

    if (analogRead(ADC_BATTERY) < stopAdc) { stop(LowBattery); return; }
    if (source != 3) {
      // TI specifies a 220 ms start delay. Do not retry a failed or overloaded rail.
      if (state == Boost || now - startedAt >= 1000) stop(Fault);
      return;
    }
    state = Boost;
    if (now - lastWatchdog >= 10000) {
      int config = readRegister(powerConfig);
      // REG01[6] must be written twice to service the watchdog (datasheet §8.4.1).
      if (config < 0 || (config & modeMask) != boostMode ||
          !writeRegister(powerConfig, (config & 0x3f) | 0x40) ||
          !writeRegister(powerConfig, (config & 0x3f) | 0x40)) {
        stop(Fault);
        return;
      }
      lastWatchdog = now;
    }
  }

  bool railReady() const { return state == External || state == Boost; }
  bool needsAttention() const { return state == Fault || state == LowBattery || state == Restart; }
  // D6 is visible without a serial cable. It indicates PMIC status and fresh
  // warmed-up frames, never a measurement of the loaded 5 V rail.
  bool indicator(uint32_t ms, bool fresh) const {
    if (state == Boost && fresh) return ms % 5000 < 100;
    const unsigned pulses = state == Restart ? 1 : state == LowBattery ? 2 : state == Fault ? 3 : 0;
    const unsigned phase = ms % 2000;
    return phase < pulses * 300 && phase % 300 < 120;
  }

  const char *statusName() const {
    switch (state) {
      case External: return "EXTERNAL_5V";
      case Restart: return "BATTERY_RESTART_REQUIRED";
      case Checking: return "POWER_CHECK";
      case Starting: return "BOOST_STARTING";
      case Boost: return "BATTERY_BOOST";
      case Standby: return "BATTERY_STANDBY";
      case LowBattery: return "BATTERY_LOW_OR_ABSENT";
      default: return "POWER_FAULT";
    }
  }

 private:
  enum State { Checking, External, Restart, Starting, Boost, Standby, LowBattery, Fault } state = Checking;
  static constexpr uint8_t address = 0x6b, powerConfig = 0x01, miscControl = 0x07,
                           systemStatus = 0x08, modeMask = 0x30, boostMode = 0x20;
  // R8/R9 = 330 kΩ/1.2 MΩ, default 10-bit ADC and 3.3 V reference.
  // Start at approximately 3.45 V, stop at 3.30 V under load; latch until next boot.
  static constexpr uint16_t startAdc = 839, stopAdc = 802, pollMs = 100;
  uint8_t previousMode = 0;
  bool restorePending = false;
  uint32_t releasedAt = 0;
  uint8_t quietSamples = 0;
  bool settling = false, pgSeen = false;
  uint32_t startedAt = 0, lastPoll = 0, lastWatchdog = 0;

  int readRegister(uint8_t reg) {
    // SAMD Wire 1.8.14 leaves its busOwner flag uninitialized on one-byte reads.
    // Read a pair ending at reg; the BQ supports sequential reads through REG08.
    Wire.beginTransmission(address);
    Wire.write(uint8_t(reg - 1));
    if (Wire.endTransmission(false) || Wire.requestFrom(address, uint8_t(2)) != 2) return -1;
    Wire.read();
    return Wire.read();
  }

  bool writeRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
  }

  bool restoreMode() {
    // Keep the core's original charge-enable decision and all charge limits/timers.
    int config = readRegister(powerConfig);
    if (config < 0 || !writeRegister(powerConfig, (config & 0x0f) | previousMode)) return false;
    restorePending = false;
    return true;
  }

  void stop(State next) {
    if (restorePending) {
      pinMode(PIN_USB_HOST_ENABLE, INPUT);
      if (!restoreMode()) next = Fault;
    }
    state = next;
  }
};
