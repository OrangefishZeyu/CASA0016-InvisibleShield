#pragma once
#include <stdint.h>

uint32_t millis();
static constexpr int INPUT = 0, OUTPUT = 1, LOW = 0;
static constexpr int PIN_USB_HOST_ENABLE = 24, ADC_BATTERY = 32;
static int mockOtgPinMode = INPUT, mockBatteryAdc = 930;
inline void pinMode(int pin, int mode) { if (pin == PIN_USB_HOST_ENABLE) mockOtgPinMode = mode; }
inline void digitalWrite(int, int) {}
inline int analogRead(int) { return mockBatteryAdc; }

static struct {
  bool frames = false;
  bool connected() const { return frames; }
} USBDevice;

static struct {
  // Default to stock charger settings on a powered USB port.
  uint8_t registers[11] = {0, 0x1b, 0, 0, 0, 0x9a, 0, 0x0b, 0x44};
  uint8_t reg = 0, value = 0, size = 0;
  unsigned writes = 0;
  bool offline = false;
  void begin() {}
  void beginTransmission(uint8_t) { size = 0; }
  void write(uint8_t data) { if (size++ == 0) reg = data; else value = data; }
  uint8_t endTransmission(bool = true) {
    if (offline || reg >= sizeof(registers)) return 1;
    if (size == 2) { registers[reg] = value; ++writes; }
    return 0;
  }
  unsigned requestFrom(uint8_t, uint8_t count) {
    // Match the supported REG00..REG08 burst and catch one-byte calls in this core.
    return !offline && count == 2 && reg + count <= 9 ? count : 0;
  }
  int read() { return registers[reg++]; }
} Wire;
