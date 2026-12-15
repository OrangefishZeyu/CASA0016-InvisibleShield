#pragma once

// Fixed-size, whole-packet logging. A stopped USB reader must never hold up
// sensor collection, the PMIC watchdog, LEDs or the pointer. New packets are
// skipped while an older packet is pending; incomplete packets are not replaced.
class DeferredLog : public Print {
 public:
  uint32_t dropped = 0;
  bool beginPacket(bool connected) {
    if (!connected) { clear(); return false; }
    if (pending()) { ++dropped; return false; }
    length = offset = 0;
    overflow = false;
    return true;
  }
  size_t write(uint8_t value) override {
    if (length == sizeof(buffer)) { overflow = true; return 0; }
    buffer[length++] = value;
    return 1;
  }
  bool endPacket() {
    if (overflow) { ++dropped; clear(); return false; }
    return true;
  }
  bool pending() const { return offset < length; }
  void clear() { length = offset = 0; overflow = false; }
  template<class Port>
  void pump(Port &port, bool connected, bool writable) {
    if (!connected) { clear(); return; }
    if (!pending() || !writable) return;
    // Below EPX_SIZE: at most one USB bank, with no wait for another bank.
    size_t amount = length - offset;
    if (amount > 63) amount = 63;
    size_t sent = port.write(buffer + offset, amount);
    if (sent <= amount) offset += sent;
    if (!pending()) clear();
  }
 private:
  uint8_t buffer[1024];
  size_t length = 0, offset = 0;
  bool overflow = false;
};

#ifndef CIGARETTE_SKETCH_HOST_TEST
// SAMD 1.8.14 Serial.availableForWrite() always returns 63, even when busy.
// Check the actual CDC IN bank before calling its blocking write implementation.
inline bool usbLogConnected() { return USBDevice.configured() && Serial.dtr(); }
inline bool usbLogWritable() {
  // CDC endpoint numbers are private to Serial_ and allocated at startup.
  // This sketch has only CDC bulk IN. If a future USB module adds another,
  // suppress diagnostic output rather than inspect an unrelated endpoint.
  unsigned bulkInputs = 0;
  bool ready = false;
  for (unsigned i = 1; i < 8; ++i) {
    const auto &endpoint = USB->DEVICE.DeviceEndpoint[i];
    if (endpoint.EPCFG.bit.EPTYPE1 == 3) { // SAMD21 BULK IN
      ++bulkInputs;
      ready = !endpoint.EPSTATUS.bit.BK1RDY || endpoint.EPINTFLAG.bit.TRCPT1;
    }
  }
  return bulkInputs == 1 && ready;
}
#endif
