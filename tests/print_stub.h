#pragma once
#include <stddef.h>
#include <stdint.h>
// Only the Print interface used by the firmware. Numeric formatting is exercised
// by the real Arduino build; host tests exercise packet bounds and delivery.
class Print {
 public:
  virtual size_t write(uint8_t) = 0;
  void print(const char *s) { while (*s) write(*s++); }
  void print(char c) { write(c); }
  template<class Number> void print(Number value) {
    if (value < 0) { write('-'); value = -value; }
    unsigned long n = static_cast<unsigned long>(value);
    char digits[24]; unsigned count = 0;
    do { digits[count++] = '0' + n % 10; n /= 10; } while (n);
    while (count) write(digits[--count]);
  }
  void print(float value, int) { print(value); }
  void println() { write('\r'); write('\n'); }
  template<class T> void println(T value) { print(value); println(); }
};
