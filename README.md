# DirtTownGauges 1.1.1

Cab gauges and controls for Dirt Town on Windows x64. Requires [Dirt Town Mod Loader 4.0.0 or newer](https://github.com/veilednet/DirtTownModLoader/releases).

## Install

Close Dirt Town. [Download DirtTownGauges_1.1.1.zip](downloads/DirtTownGauges_1.1.1.zip?raw=1) and extract it into `Dirt Town/mods`. Overwrite the existing `DirtTownGauges` folder. Remove any older `BucketAngle` copy.

Prefer to leave it zipped? Put [DirtTownGauges.zip](downloads/DirtTownGauges.zip?raw=1) in `mods` and remove the extracted copy.

## Controls

| Machine | Features | Default shortcuts |
| --- | --- | --- |
| Wheel loader | Bucket angle and payload | Alt+L Auto Level, Alt+K Angle Hold |
| Excavator | Depth, payload, incline, compaction and hydraulics | Alt+P Depth Perception, Alt+Page Up/Down to switch pages |
| Dozer | Engine load, blade tonnage and track slip | Always displayed |
| Articulated hauler | Axle loads, payload, bed angle and trip totals | Alt+J Auto Dump |

On the **Liebherr R 9350**, bind **Travel** and **Travel Steer** under **Controls → Travel**. Grade controls are under **Grade Hold**. Pump flow is estimated.

[Full controls and settings](docs/usage.txt) · [Releases](https://github.com/testfax/Dirt-Town-Gauges/releases)

## Build

With Python 3.9+ and Zig 0.17.1 on your PATH, run `python build.py --sdk sdk`. The ZIPs are written to `build/`.
