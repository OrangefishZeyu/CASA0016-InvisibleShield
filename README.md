# Invisible Shield

**CASA0016 · A portable PM2.5 monitor with three minutes of memory**

A passing cloud of vapour can disappear before you look at a meter. Invisible Shield keeps the last three minutes visible. A needle shows the current particle level, while six lights preserve recent events. Two more lights show the current alert. Everything runs locally on an Arduino MKR WiFi 1010.

[Watch the 13.7-second comparison](media/Comparison.mp4) · [PowerPoint with embedded video](presentation/InvisibleShield.pptx) · [PDF slides](presentation/InvisibleShield.pdf) · [Circuit schematic](hardware/schematic.svg)

[![In the vape test the two lights on the right flash red. In the cooking test they stay amber.](media/comparison-still.png)](media/Comparison.mp4)

The [vape trial](media/Vape.mp4) shows the needle rising, followed by a red flash. In the [stir-fry trial](media/Cooking.mp4) the lights stay amber. A red alert means the readings resemble smoke or vape aerosol. The device cannot confirm the source or tell cigarette smoke from vaping.

## Reading the prototype

<p>
  <img src="media/front.jpg" alt="Finished device with printed PM2.5 dial and eight lights" width="35%">
  <img src="media/inside.jpg" alt="Open case with Arduino, battery, wiring and PMS5003" width="62%">
</p>

- **Needle.** The servo follows the median of the last three atmospheric PM2.5 measurements. Above 500 µg/m³, read the scale as a trend only.
- **AIR HISTORY.** Each of the six lights summarises a 30-second window. The newest window is on the left. Red events remain visible as they move to the right. Standby clears the history.
- **STATE.** Green indicates lower readings. Amber indicates raised particles of uncertain origin. Flashing red indicates suspected smoke or vape aerosol. Blue indicates warm-up and purple indicates missing or invalid data.

The firmware checks PM1, PM2.5 and PM10 from the PMS5003 standard channel, plus two ratios. Eleven decision trees score the particle pattern. To start an alert, at least two consecutive valid scores must reach 700 out of 1,000 and span at least two seconds. The score is a model output, not a probability. The AM2302 logs temperature and humidity separately.

## What changed with the model?

In an offline replay, the model flagged **8 of 21 spray episodes**, down from 17 with a simple PM2.5 threshold. It also missed two more cigarette episodes. The recorded samples were more than 11 seconds apart, so this comparison cannot establish real-time accuracy.

| Episodes flagged | PM2.5 alone | Model |
|---|---:|---:|
| Cigarette smoke | 19 / 23 | 17 / 23 |
| Vape aerosol | 21 / 22 | 21 / 22 |
| Spray | 17 / 21 | 8 / 21 |
| Background | 3 / 5 | 1 / 5 |

[Evaluation, startup logs and reproducible checks](evidence/README.md) explain how we formed the 71 episodes, what failed on the bench and what to test next. The replay uses [public sensor data from MohamedZabad](https://github.com/MohamedZabad/ai-vape-monitor/blob/7454aca226ae2501306b751c5f51735a7395414f/data/real_sensor_data.csv).

## Build and run

1. Follow the [pin map, parts list and assembly guide](hardware/README.md). Files include [case parts](hardware/print/), [pointer alternatives](hardware/pointer/) and [dial and window templates](hardware/dial/).
2. In Arduino IDE, install Arduino SAMD Boards, Adafruit NeoPixel, DHT sensor library and Adafruit Unified Sensor. Select **Arduino MKR WiFi 1010**. Open [CigaretteAlert1010.ino](CigaretteAlert1010/CigaretteAlert1010.ino) with the adjacent headers.
3. Disconnect the battery before connecting powered USB. Upload the sketch, switch ON and open the serial monitor at 115200 baud. Allow about a minute for startup, including 30 seconds of warm-up after the first valid sensor frame.
4. For a battery demonstration, use a separate cold start with USB disconnected. OFF requests standby. It leaves the battery connected.

The rechargeable 3.7 V, 2,000 mAh cell stores a nominal 7.4 Wh. Battery operation worked in the prototype. We still need a full discharge test, a verified charge cycle and measurements of average current under load.

## Presentation

Download the PowerPoint and run it locally. Slide 6 plays the two real recordings side by side at original speed. Slide 7 summarises the results. A hidden eighth slide contains the full circuit schematic for questions.

The photos and recordings show the physical project. The cover illustration uses a project photo as its reference. We used ImageGen for that illustration and Codex for assistance with the presentation, video editing, code checks and replay analysis.
