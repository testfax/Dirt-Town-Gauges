# Dirt Town Gauges

A pair of cab-mounted instruments for the wheel loader in Dirt Town. The lower dial shows attachment angle. The upper display shows payload in metric tonnes. Both gauges share a bracket on the upper-right side of the cab, leaving the center of the windshield clear.

**[Download BucketAngle.zip for Windows x64](downloads/BucketAngle.zip?raw=1)** · Version 1.3.3 · [Detailed controls and troubleshooting](docs/usage.txt)

![Gauge renders showing curl at +46 degrees, auto level at zero and dump at -55 degrees](docs/BucketAngle.png)

*Instrument renders with sample loads. The center dial shows auto level engaged.*

## Installation

This build targets the December 13, 2026 release of Dirt Town 0.2.0, Steam build `27345207` (game ID `3c3449b46d64`). It requires [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader/releases) 4.0.0 or a later version that supports that build.

1. Close Dirt Town and make sure Mod Loader 4.0.0 is installed.
2. Place [BucketAngle.zip](downloads/BucketAngle.zip?raw=1) in the `mods` folder beside `dirttown.exe`. Replace the old ZIP and leave the new one intact. Move any extracted `BucketAngle` folder out of `mods` so the loader picks up the updated DLL and manifest.
3. Start the game, enter a wheel loader and look up and right.

To uninstall, close the game and remove the ZIP. The mod fits the gauges when the cab model loads.

## Controls

| Control | What it does |
| --- | --- |
| **Left Alt + L** | Returns the attachment to 0° even at rest, then keeps it level while you raise or lower the arm. Press again to disable. |
| **F1** | Expands or minimizes the shortcut panel. The loader lists **Bucket Auto Level** below **Bucket** when the active device has a binding. |
| **Manual curl or dump** | Takes priority and cancels the initial return. Leveling can assist the next arm movement. |

Reassign the shortcut under **Controls → Loader → Switches → Bucket Auto Level**. Keyboard, gamepad and joystick bindings are supported. Leaving the loader disables auto level.

## Reading the instruments

- The needle points left at level. Curl raises it toward **+46°** and dumping lowers it toward **−55°**. These are the display limits. The digits turn green within 0.5° of level.
- The payload display reads the game's loader load in **0.01 t** steps, excluding the attachment itself. An empty bucket shows **0.00 t**. Dashes indicate an absent attachment or an invalid or out-of-range reading. Loose objects on forks may not register.
- The angle uses the attachment's forward axis. Custom tools can have an offset working edge. Contact and hydraulic limits can prevent a return to zero. In multiplayer, only the player simulating the loader can enable auto level.

## Building from source

Use Python 3.9 or newer, Zig 0.17.1 and the [Mod Loader 4.0.0 SDK](https://github.com/veilednet/DirtTownModLoader/tree/v4.0.0/sdk) (API 5). Supply the folder containing `modloader.h`. The SDK and game files are separate dependencies.

```sh
python build.py --sdk path/to/mods/mod_loader/sdk
```

The script builds the Windows DLL and packages it with the manifest, instructions and source in `build/BucketAngle.zip`. Pass `--zig` to specify the Zig executable.

To run the standalone tests with a C++17 compiler, use the following command. Pass `--cxx` to select a compiler such as `g++` or `clang++`.

```sh
python build.py --test
```

The tests cover mounting, angle and payload calculations, binding registration, manual override and simulated hydraulic motion. All ten hook targets were checked against the December 13 executable. Live rendering, controls and multiplayer remain unverified.

## Download verification

The SHA-256 of the packaged version 1.3.3 download is `7986673fb0fe658be9be68cf65b0533713bd15f97e8ad0d8d73c6187c53af46e`.
