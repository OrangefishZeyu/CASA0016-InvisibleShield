#pragma once
#include <Arduino.h>
#include <wiring_private.h>

// MKR WiFi 1010 D4 = PB10, alternate function F = TCC0/WO[4].
// Hardware PWM keeps the servo pulse steady while DHT and NeoPixel mask interrupts.
inline void beginPointer(uint16_t initialUs) {
  PM->APBCMASK.reg |= PM_APBCMASK_TCC0;
  GCLK->CLKCTRL.reg = GCLK_CLKCTRL_ID_TCC0_TCC1 | GCLK_CLKCTRL_GEN_GCLK0 | GCLK_CLKCTRL_CLKEN;
  while (GCLK->STATUS.bit.SYNCBUSY) {}
  TCC0->CTRLA.bit.SWRST = 1;
  while (TCC0->SYNCBUSY.bit.SWRST || TCC0->CTRLA.bit.SWRST) {}
  TCC0->CTRLA.reg = TCC_CTRLA_PRESCALER_DIV16; // 48 MHz / 16 = 3 ticks/us
  TCC0->WAVE.reg = TCC_WAVE_WAVEGEN_NPWM;
  while (TCC0->SYNCBUSY.bit.WAVE) {}
  TCC0->PER.reg = 60000 - 1; // 20 ms period
  while (TCC0->SYNCBUSY.bit.PER) {}
  TCC0->CC[0].reg = initialUs * 3;
  while (TCC0->SYNCBUSY.bit.CC0) {}
  pinPeripheral(4, PIO_TIMER_ALT);
  TCC0->CTRLA.bit.ENABLE = 1;
  while (TCC0->SYNCBUSY.bit.ENABLE) {}
}

inline void writePointer(uint16_t pulseUs) {
  TCC0->CCB[0].reg = pulseUs * 3;
  while (TCC0->SYNCBUSY.bit.CCB0) {}
}
