// Exercise the board power controller against the emulated register bus in power_mock.
#include "BatteryPower.h"

static uint32_t clockMs;
uint32_t millis() { return clockMs; }

static bool nameIs(const BatteryPower &power, const char *expected) {
  const char *name = power.statusName();
  while (*name && *name == *expected) { ++name; ++expected; }
  return *name == *expected;
}

static void resetBoard(uint8_t status) {
  Wire = {};
  Wire.registers[8] = status;
  USBDevice.frames = false;
  mockOtgPinMode = INPUT;
  mockBatteryAdc = 930;
  clockMs = 0;
}

#define EXPECT_POWER(condition) do { if (!(condition)) return __LINE__; } while (0)
extern "C" int batteryPowerTest() {
  resetBoard(0x04);  // PG good, DPDM detection unknown (charge-only USB cable).
  BatteryPower usb;
  usb.begin(); usb.update(0);
  EXPECT_POWER(usb.railReady() && !usb.needsAttention() && nameIs(usb, "EXTERNAL_5V") && Wire.writes == 0);
  Wire.registers[8] = 0;
  usb.update(2000);
  EXPECT_POWER(!usb.railReady() && usb.needsAttention() && nameIs(usb, "BATTERY_RESTART_REQUIRED") && Wire.writes == 0);
  EXPECT_POWER(usb.indicator(2000,false) && !usb.indicator(2300,false));
  Wire.registers[8] = 0x84;
  usb.update(2100);
  EXPECT_POWER(usb.railReady() && Wire.writes == 0 && mockOtgPinMode == INPUT);
  Wire.registers[8] = 0x40;  // USB is known but input is no longer power-good.
  usb.update(2200);
  EXPECT_POWER(!usb.railReady() && Wire.writes == 0);

  resetBoard(0);
  BatteryPower battery;
  battery.begin(); battery.update(0); battery.update(950);
  EXPECT_POWER(!battery.railReady() && Wire.writes == 0);
  battery.update(1050);
  EXPECT_POWER(nameIs(battery, "BOOST_STARTING") && mockOtgPinMode == OUTPUT && Wire.registers[1] == 0x2b);
  Wire.registers[8] = 0xc0;
  battery.update(1350); battery.update(11100);
  EXPECT_POWER(battery.railReady() && nameIs(battery, "BATTERY_BOOST") && Wire.writes == 3);
  EXPECT_POWER(Wire.registers[5] == 0x9a && Wire.registers[7] == 0x0b);
  EXPECT_POWER(battery.indicator(15000,true) && !battery.indicator(15000,false) && !battery.indicator(15100,true));
  USBDevice.frames = true;  // If a host becomes visible despite the physical switch-over procedure.
  battery.update(11200);
  EXPECT_POWER(!battery.railReady() && Wire.registers[1] == 0x1b && mockOtgPinMode == INPUT);

  resetBoard(0);
  mockBatteryAdc = 710;
  BatteryPower low;
  low.begin(); low.update(1200);
  EXPECT_POWER(low.needsAttention() && nameIs(low, "BATTERY_LOW_OR_ABSENT") && Wire.writes == 0);
  Wire.registers[8] = 0x84;
  EXPECT_POWER(low.indicator(2300,false) && !low.indicator(2600,false));
  low.update(1400);
  EXPECT_POWER(low.railReady() && nameIs(low, "EXTERNAL_5V") && Wire.writes == 0);
  Wire.registers[8] = 0;
  low.update(1600);
  EXPECT_POWER(!low.railReady() && nameIs(low, "BATTERY_RESTART_REQUIRED") && Wire.writes == 0);

  resetBoard(0);
  BatteryPower failed;
  failed.begin(); failed.update(1000); failed.update(1500); failed.update(2100);
  EXPECT_POWER(nameIs(failed, "POWER_FAULT") && Wire.registers[1] == 0x1b && mockOtgPinMode == INPUT);
  EXPECT_POWER(failed.indicator(2600,false) && !failed.indicator(2900,false));
  failed.update(10000);
  EXPECT_POWER(Wire.writes == 2 && !failed.railReady() && failed.needsAttention());
  failed.update(11000, false);
  failed.update(13000, true);
  EXPECT_POWER(nameIs(failed, "POWER_FAULT") && Wire.writes == 2);

  resetBoard(0);
  BatteryPower switched;
  switched.begin();
  switched.update(0, false);
  switched.update(3000, false);
  EXPECT_POWER(nameIs(switched, "BATTERY_STANDBY") && !Wire.writes && !switched.needsAttention());
  switched.update(3100, true);
  switched.update(4100, true);
  Wire.registers[8] = 0xc0;
  switched.update(4400, true);
  EXPECT_POWER(switched.railReady() && mockOtgPinMode == OUTPUT);
  switched.update(4500, false);
  EXPECT_POWER(!switched.railReady() && mockOtgPinMode == INPUT && Wire.registers[1] == 0x1b);
  Wire.registers[8] = 0;
  for(int t=4600;t<=5500;t+=100) switched.update(t,true);
  switched.update(6500,true);
  EXPECT_POWER(mockOtgPinMode == OUTPUT);
  switched.update(6800, false);
  EXPECT_POWER(mockOtgPinMode == INPUT && nameIs(switched, "BATTERY_STANDBY"));
  Wire.registers[8] = 0x84;
  switched.update(7000, false);
  EXPECT_POWER(switched.railReady() && nameIs(switched, "EXTERNAL_5V"));
  Wire.registers[8] = 0;
  switched.update(7200, false);
  switched.update(9000, true);
  EXPECT_POWER(nameIs(switched, "BATTERY_RESTART_REQUIRED") && mockOtgPinMode == INPUT);

  resetBoard(0);
  BatteryPower disconnected;
  disconnected.begin(); disconnected.update(1000);
  Wire.offline = true;
  disconnected.update(1600);
  EXPECT_POWER(!disconnected.railReady() && mockOtgPinMode == INPUT);
  Wire.offline = false;
  disconnected.update(1800);
  EXPECT_POWER(Wire.registers[1] == 0x1b && nameIs(disconnected, "POWER_FAULT"));

  // Each case starts on battery with OTG confirmed. Mimic one OFF edge and
  // subsequent status reads. Only an unclassified, isolated PG edge in OFF
  // may settle. All classified inputs, faults and persistent PG stay locked.
  for (int k=0;k<12;++k) {
    resetBoard(0);
    BatteryPower p;
    p.begin();p.update(0);p.update(1000);
    Wire.registers[8]=0xc0;p.update(1400);
    EXPECT_POWER(p.railReady() && mockOtgPinMode==OUTPUT);
    p.update(1500,false);
    EXPECT_POWER(!p.railReady() && mockOtgPinMode==INPUT);
    for (int i=1;i<=35;++i) {
      USBDevice.frames=(k==5 && i==1);
      Wire.registers[8]=0;
      if (i==1) {
        if (k==1||k==2||k==5||k==7||k==8) Wire.registers[8]=4;
        if (k==3) Wire.registers[8]=0x40;
        if (k==4) Wire.registers[8]=0x84;
        if (k==6) Wire.registers[8]=0x14;
      }
      if ((k==2||k==8)&&i==2) Wire.registers[8]=4;
      if (k==9&&i==4) Wire.registers[8]=4;
      if (k==10) mockBatteryAdc=700;
      if (k==11) Wire.registers[8]=0xc0;
      p.update(1500+100*i,i>=3||k==7);
      if (mockOtgPinMode==OUTPUT) {
        EXPECT_POWER(k<=1 && i>=20+k);
        Wire.registers[8]=0xc0;
        p.update(1500+100*i+300,true);
        EXPECT_POWER(p.railReady());
        break;
      }
    }
    if (k<=1) EXPECT_POWER(mockOtgPinMode==OUTPUT);
    else EXPECT_POWER(mockOtgPinMode==INPUT && p.needsAttention());
  }
  return 0;
}
