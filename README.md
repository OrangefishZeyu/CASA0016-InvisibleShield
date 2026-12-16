# Invisible Shield

**CASA0016 · A portable PM2.5 monitor with three minutes of memory**

A passing cloud of vapour can disappear before you look at a meter. Invisible Shield keeps the last three minutes visible. A needle shows the current particle level, while six lights preserve recent events. Two more lights show the current alert. Everything runs locally on an Arduino MKR WiFi 1010.

[Watch the 13.7-second comparison](media/Comparison.mp4) · [PowerPoint with embedded video](presentation/InvisibleShield.pptx) · [PDF slides](presentation/InvisibleShield.pdf) · [Circuit schematic](hardware/schematic.svg)

[![In the vape test the two lights on the right flash red. In the cooking test they stay amber.](media/comparison-still.png)](media/Comparison.mp4)

In the [vape trial](media/Vape.mp4), the needle rises and the two lights on the right flash red. In the [stir-fry trial](media/Cooking.mp4), they stay amber. We recorded the two trials separately. These clips show how the prototype responded on those occasions. We have not measured its detection accuracy.

## Reading the prototype

<p>
  <a href="media/front.jpg"><img src="media/front.jpg" alt="The printed PM2.5 dial and eight LEDs on the front of the monitor" width="35%"></a>
  <a href="media/inside.jpg"><img src="media/inside.jpg" alt="Open prototype with the servo and LED strip in the lid, and the Arduino, battery and blue PMS5003 sensor in the base" width="35%"></a>
  <a href="media/Humidifier.mp4"><img src="media/humidifier-preview.gif" alt="Humidifier mist reaches the monitor. The needle rises and the status lights change from green to amber." width="26.25%"></a>
</p>

From left to right, the finished monitor, the [open case](media/inside.jpg) and an [11-second humidifier demo](media/Humidifier.mp4). As mist reaches the device, the needle rises and the two status lights change from green to amber.

- **Needle.** The servo follows the median of the last three atmospheric PM2.5 readings. Above 500 µg/m³, use the dial to follow the trend only.
- **AIR HISTORY.** The six lights on the left each cover 30 seconds. The newest interval starts on the left. An alert leaves a red mark that moves right as it ages. Standby clears the history.
- **STATE.** The two lights on the right show the current status. Green means lower particle levels, amber means elevated levels and flashing red suggests smoke or vaping. Blue indicates warm-up and purple indicates missing or invalid data.

## How does the monitor decide when to flash red?

We trained 11 decision trees on 1,970 valid readings from the [public dataset](https://github.com/MohamedZabad/ai-vape-monitor/blob/7454aca226ae2501306b751c5f51735a7395414f/data/real_sensor_data.csv) accompanying [Zabad, Rammal and Sharafeddin (2026), *VapeSense-IoT*](https://doi.org/10.5220/0015369500004979). We grouped cigarette smoke and vape aerosol together. The comparison group contained spray and normal air. The model cannot tell cigarettes from vaping.

The Arduino reads PM1, PM2.5 and PM10 from the PMS5003 standard channel (CF=1). Each tree can use those values and two ratios, PM1/PM2.5 and PM2.5/PM10. The Arduino averages the 11 scores. The AM2302 logs temperature and humidity separately.

These two **simulated examples** show why the same PM2.5 reading can lead to different scores. All concentrations are in µg/m³.

| Example | PM1 | PM2.5 | PM10 | Score out of 1,000 |
|---|---:|---:|---:|---:|
| A | 80 | 150 | 160 | 490 |
| B | 130 | 150 | 160 | 930 |

Only B reaches the score threshold. To start a red alert, at least two consecutive valid readings must score 700 or more and span at least two seconds. A gap of more than three seconds resets the count. The score describes a pattern match. It cannot confirm the source.

The [evaluation notes](evidence/README.md) separate the prototype recordings from the offline replay of 71 public data episodes. They also include the startup logs, sensor faults and steps to reproduce the checks.

## Future work

1. **How far away can we detect smoke?** Compare repeated trials at 0.5, 1, 2 and 3 metres under different airflow conditions. Record missed events and time to the first alert. Check for false alarms during cooking and humidifier use. The detection range is still unknown.
2. **Would walkers notice a vibration?** Compare lights alone with lights plus a brief vibration during a walking task. Count missed simulated alerts and measure how quickly each person responds.
3. **Where is PM2.5 lower nearby?** Compare simultaneous readings from several locations. Suggest a spot with consistently lower PM2.5, then check whether the portable monitor also reads lower after the person moves. The current device measures only its own location.

## Build and run

1. Follow the [pin map, parts list and assembly guide](hardware/README.md). Files include [case parts](hardware/print/), [pointer alternatives](hardware/pointer/) and [dial and window templates](hardware/dial/).
2. In Arduino IDE, install Arduino SAMD Boards, Adafruit NeoPixel, DHT sensor library and Adafruit Unified Sensor. Select **Arduino MKR WiFi 1010**. Open [CigaretteAlert1010.ino](CigaretteAlert1010/CigaretteAlert1010.ino) with the adjacent headers.
3. Disconnect the battery before connecting powered USB. Upload the sketch, switch ON and open the serial monitor at 115200 baud. Allow about a minute for startup, including 30 seconds of warm-up after the first valid sensor frame.
4. For a battery demonstration, use a separate cold start with USB disconnected. OFF requests standby. It leaves the battery connected.

The rechargeable 3.7 V, 2,000 mAh cell stores a nominal 7.4 Wh. Battery operation worked in the prototype. We still need a full discharge test, a verified charge cycle and measurements of average current under load.

## Presentation

Run the [PowerPoint](presentation/InvisibleShield.pptx) locally to play the side-by-side video on slide 10. Slide 6 is a hidden circuit diagram for questions. The [PDF](presentation/InvisibleShield.pdf) contains the ten visible slides and shows a still from the video.

The photos and recordings show the physical prototype. ImageGen created the cover illustration from a project photograph. We used Codex to help prepare the slides, edit the videos, check the firmware and analyse the public data.
