# How we evaluated Invisible Shield

[Project overview](../README.md) · [Hardware and power budget](../hardware/README.md)

## What the camera shows

In the [vape recording](../media/Vape.mp4) the needle moves and the current lights change from green to amber, then flash red. In the [kitchen recording](../media/Cooking.mp4) the lights are already amber at the start and stay amber during stir-frying. We observed no red flash in that recording.

We took 6.0–19.7 seconds from each source, kept real-time playback, stabilised and cropped the view, muted the audio and added captions. The [comparison](../media/Comparison.mp4) aligns the two separate recordings for display. The events were neither simultaneous nor controlled for distance or airflow. The footage does not measure response time from exposure onset.

## How much does the model add?

We used [MohamedZabad/ai-vape-monitor at revision 7454aca](https://github.com/MohamedZabad/ai-vape-monitor/blob/7454aca226ae2501306b751c5f51735a7395414f/data/real_sensor_data.csv). The script fetches and verifies the original CSV separately. We did not redistribute the source dataset.

The 2,005 samples cover 5 June to 2 July 2026. The code splits records at 29 June, trains on one date block and scores the other, then swaps them. The final device uses weights trained on both blocks. We explored thresholds during development, so these results are development estimates.

We start a new episode on a label change or an interval outside 6–30 seconds. Both rules require two consecutive positives in that episode. The baseline flags a standard PM2.5 value of at least 35 µg/m³. The model requires a score of at least 700 out of 1,000 on each record. The counts below refer to episodes with at least one qualifying pair.

| Label | Episodes | PM2.5 alone | Model | Interpretation |
|---|---:|---:|---:|---|
| Cigarette smoke | 23 | 19 | 17 | Target |
| Vape aerosol | 22 | 21 | 21 | Target |
| Spray | 21 | 17 | 8 | False alert |
| Background | 5 | 3 | 1 | False alert |

The model caught 38 of 45 target episodes, compared with 40 of 45 for the simple threshold. It flagged 9 of 26 non-target episodes, compared with 20 of 26. The spray reduction came with two fewer cigarette detections. The shortest sample gap was 11.22 seconds, too long to test the live two-second confirmation rule. Cooking is absent from this dataset.

## Bench records

- [Staged startup](PowerStage-20261215-120651.txt) on USB shows a valid frame at 8.740 s, the first logged servo command at 13.962 s and the first measurement at 39.218 s. This earlier build logged 54 valid frames and zero rejected frames. We delayed the servo command to separate it from fan startup. We have no voltage trace to quantify any improvement.
- [Sensor fault](PMS-dual-check-20261215-183755.txt) records a sensor error and missing fresh data. The [later USB check](PMS-recheck-20261215-184305.txt) ends at 100 valid and 5 rejected frames. New readings resumed, but the cause of the intermittent fault remains open.
- We observed battery-only operation. We have yet to measure whole-device current, complete a timed discharge or verify a full recharge in this assembly. Accelerated software tests cannot establish battery life.

## Reproduce the checks

Run from the repository root using Python 3.12. The analysis uses NumPy 2.3.5. The data download requires internet access. Running the analysis compares the all-data model with the committed weights and leaves them unchanged.

```sh
python -m pip install numpy==2.3.5
python research/get_data.py
python research/smoke_alert.py
```

The hardware simulations use Node.js and a C++ compiler with WebAssembly support. These commands use Zig 0.14.1.

```sh
python tests/wasm.py zig c++
```

The four simulations cover power transitions, the rolling three-minute history, buffered serial logging and the sketch with simulated peripheral input. The Arduino SAMD 1.8.14 build used 36,840 bytes of program storage and 5,092 bytes of static RAM. Its binary matched the recorded battery demo build, SHA-256 `68e889c4bbad79fc0707d8bb2c17d2584ec56fd805525d4795ec5838fc0ace5f`.

## Next experiment

Keep the current scoring rule fixed. Collect labelled trials in new rooms, recording distance, airflow, cooking method and the full serial stream. Count missed targets, false alerts per hour and time from a known event to the first alert. Compare against a reference instrument and repeat after checking the sensor fault. Measure current at the battery under the same test conditions.
