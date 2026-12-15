# Building the monitor

[Return to the project](../README.md)

[Full circuit schematic](schematic.svg)

![Signal wiring, power rails and the assembled electronics](wiring.png)

## Parts and pin map

The case holds an Arduino MKR WiFi 1010, a PMS5003 laser particle sensor, an AM2302 temperature/humidity module, an SM-S2309S servo, an eight-pixel NeoPixel strip, a 300 Ω resistor on the data line, a slide switch, distribution connectors and an LP585460 rechargeable LiPo cell. The eight pixels are individually addressable.

| Board connection | Destination | Purpose |
|---|---|---|
| D13 / RX | PMS5003 pin 5, TX | Serial1 at 9,600 baud. Only the sensor transmits. |
| D2 | AM2302 DATA | Temperature and humidity logging |
| D3 | 300 Ω in series to LED DIN | Eight pixels, first six for history |
| D4 | Servo signal, white wire | Pulses position the pointer |
| D7 | Switch common contact | The ON contact closes to GND. Leave the other outer contact insulated. |
| 5 V | PMS5003 pin 1, servo supply and NeoPixel 5 V | Shared peripheral supply |
| VCC / 3.3 V | AM2302 VCC | Module supply |
| GND | PMS5003 pin 2, servo, AM2302, strip and ON contact | Common return |
| Battery socket | 3.7 V, 2,000 mAh LP585460 | Single rechargeable cell |

This build uses the module with a data pull-up. A bare AM2302 needs a pull-up on DATA. The LED data resistor limits transients. The strip still receives a 3.3 V logic signal. For a rebuild, consider a suitable level shifter for the 5 V strip. See [Adafruit’s NeoPixel guide](https://learn.adafruit.com/adafruit-neopixel-uberguide/best-practices).

## Power states

D7 uses the internal pull-up. Opening it parks the pointer and clears history. On battery power the controller releases boost, but the board remains connected. With USB power the fan may continue in standby.

This sketch manages the onboard boost converter. Use separate power modes. Disconnect the cell before attaching powered USB for programming. For a battery demonstration disconnect USB first and cold-start on the battery. The board includes charging hardware. We have yet to verify a complete charge cycle in this assembly. Follow the [board datasheet](https://docs.arduino.cc/resources/datasheets/ABX00023-datasheet.pdf) and cell specifications for compatibility. Never bridge the power rails with the switch.

## Fabrication

1. Print one [base](print/wearable-base-mm.stl) and one [cover](print/dial-cover-mm.stl) in millimetres. The five retention part files named *print-four* each specify a part to print four times. The switch coupon and battery spacers are optional. Check actual clearances before assembly. Avoid any compression of the pouch cell.
2. The [pointer directory](pointer/) contains three alternative socket sizes and corresponding test coupons. Try a 4.9 mm coupon first. Select **one** matching pointer after checking the fit on the horn. The sleeve locates the pointer and the centre screw retains it. Verify travel and clearance before closing the cover.
3. The [dial files](dial/) contain outlines for two 3 mm acrylic windows and the printed scale. Print at 100% and check the reference length. Fit the revised scale before fixing the clear cover. Keep the particle intake, exhaust and climate sensor vents open.
4. With the battery disconnected, check alignment over USB. Send `ALIGN` with a newline for the 75 mark or `ZERO` for 0. Each command holds for 30 seconds. This unit uses 1,399 µs and 1,001 µs respectively. Adjust the calibration in [Dial.h](../CigaretteAlert1010/Dial.h) for another unit. The upper scale is for trends above 500 µg/m³.

## Power budget

| Item | Basis | Interpretation |
|---|---|---|
| LP585460 | 3.7 V × 2 Ah | 7.4 Wh nominal stored energy |
| PMS5003 | ≤100 mA active at 5 V | ≤0.50 W for this sensor at nominal supply |
| SM-S2309S | 240 mA ±20% moving without load at 4.8 V | About 1.15 W in that test condition. The servo does not move continuously. |
| Complete monitor | Current and runtime unmeasured | At a hypothetical average **battery-side** draw of 400 mA, ideal runtime would be 2,000 mAh / 400 mA = 5 h. |

Do not add the component ratings as if they were a measured average. The board, LEDs, motor duty cycle, usable cell capacity and conversion losses all matter. A follow-up experiment should log battery-side voltage and current during standby, warm-up, normal operation and movement. Integrate voltage × current over time and record elapsed time until the normal low-voltage stop.

[Arduino pinout](https://docs.arduino.cc/resources/pinouts/ABX00023-full-pinout.pdf) · [PMS5003 manual, p. 3](https://cdn-shop.adafruit.com/product-files/3686/plantower-pms5003-manual_v2-3.pdf) · [Servo specifications, p. 1](https://www.rhydolabz.com/documents/22/SM_S2309S.pdf)
