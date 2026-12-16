# DirtTownGauges 2.3.7

The wheel loader’s overhead dial shows the tool angle. The upper display shows the payload in metric tonnes. Use Angle Hold to save a working angle or Bucket Auto Level to return to zero after a dump.

**[Download for extraction into mods](downloads/DirtTownGauges-2.3.7-ExtractToMods.zip?raw=1)** · [Leave-zipped version](downloads/DirtTownGauges.zip?raw=1) · [Installation](#install) · [Release notes](https://github.com/testfax/Dirt-Town-Gauges/releases/tag/v2.3.7)

## What changed in 2.3.7

**BucketAngle is now DirtTownGauges.** The mod folder, DLL, ZIPs, loader settings and log messages use the new name. The gauge rendering, Bucket Auto Level, Angle Hold and in-game binding IDs are unchanged from 2.3.6.

**Upgrading from 2.2.1** — Terrain and excavator physics now live in [Dirt Town Experimental Physics](https://github.com/testfax/dirttownexperimentalphysics). Install that mod separately if you want those features. The gauges work on their own.

| Manual dump | Automatic return |
| --- | --- |
| ![Yellow Angle Hold label during a manual dump to −55°](docs/Angle-Hold.png) | ![Green Angle Hold label as the bucket returns through −15° toward +20°](docs/Angle-Hold-Return.png) |

## Controls

Open **Controls → Loader → Switches** to assign keyboard, controller or joystick buttons. Press F1 in the loader to see the current bindings.

| Switch | Default | Behavior |
| --- | --- | --- |
| Angle Hold | Left Alt + K | Captures the angle relative to the horizon. Tap again to turn off. |
| Bucket Auto Level | Left Alt + L | Returns to 0° on activation and after every curl or dump release. |

### Bucket Auto Level

With **AUTO** on, curl or dump to any angle and release the bucket controls. The bucket returns to **0°** even with the lift arm stationary. You can interrupt the return and release again to restart it. No minimum dump angle or second keypress is required.

The gamepad or joystick bucket axis counts as centered from **−10% through +10%**, including both endpoints. A held curl or dump key or deflection beyond that range gives you manual control. Once level, Auto continues to assist as you lift or lower the arm.

### Angle Hold

Press **Alt+K** at the angle you want to save. The orange line stays there. The light blue needle and digits follow the bucket. To change the saved angle, turn Angle Hold off, position the bucket and turn it back on.

- Dump **past −50°** and release the bucket control. The hydraulics automatically curl the bucket back to the orange line, even with the arm stationary. No second keypress is needed. In the previews above, releasing at −55° returns the bucket to +20°.
- Release all curl and dump keys. The gamepad or joystick bucket axis must be within **10% of center** in either direction. Moving it farther or pressing a bucket key pauses the return. Release again to resume.
- A smaller adjustment, including exactly −50°, holds the new position temporarily. The orange line stays fixed for the next deep dump.

**Yellow** means the saved angle is waiting. Curl or dump manually and the label stays yellow after you let go, even if you stop on the orange line. Moving the lift arm alone does not restore the saved angle.

**Green** means the hydraulics are returning to the orange line or holding the saved angle. For example, releasing at −35° after a shallow dump leaves the label yellow. After dumping to −55°, it turns green when the automatic return starts. If hydraulic power is unavailable, it stays yellow until the controller can take over.

Only turning off Angle Hold or enabling Bucket Auto Level switches it off. Leaving the loader or losing control pauses assistance. Resuming control or changing tools captures a fresh angle. Both switches use the cab dial without a notification at the top of the screen.

## Install

Use Windows x64 and [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader/releases) 4.0.0 or a later version that supports your game build. Close Dirt Town before installing.

**Upgrading from BucketAngle** — Move the old `BucketAngle` folder and any BucketAngle ZIPs out of `mods`. The loader can load both names at once. If you customized the fallback shortcuts, rename `mod_configs/BucketAngle.ini` to `mod_configs/DirtTownGauges.ini` before starting the game. If the new file already exists, copy your preferred shortcut values into it. In-game assignments keep their existing IDs.

Choose one installation method for the `mods` folder beside `dirttown.exe`.

- **Extract** [DirtTownGauges-2.3.7-ExtractToMods.zip](downloads/DirtTownGauges-2.3.7-ExtractToMods.zip?raw=1) into `mods`. Check that `mods/DirtTownGauges/` contains both `DirtTownGauges.dll` and `mod.toml`.
- **Leave zipped** by placing [DirtTownGauges.zip](downloads/DirtTownGauges.zip?raw=1) directly in `mods`. An extracted folder takes priority over a ZIP.

Enter a wheel loader and look up and right. In `mods/modloader.log`, look for `DirtTownGauges: v2.3.7` and `First 3D cab instrument submitted with 14 fixed draw slots.` Existing in-game assignments take priority over the INI fallback keys. See [controls and troubleshooting](docs/usage.txt).

Offline tests covered 900 consecutive gauge updates and three Dirt Town builds, including 0.2.0 (`25c710534b58`). The effect on stutter still needs confirmation in live gameplay.

## Build

Use Python 3.9 or later, Zig 0.17.1 and the [Mod Loader 4.0.0 SDK](https://github.com/veilednet/DirtTownModLoader/tree/v4.0.0/sdk). The source archive includes the loader API header in `sdk`. The test commands require a C++17 compiler.

```sh
python build.py --sdk sdk
python build.py --test
python build.py --game path/to/dirttown.exe
```
