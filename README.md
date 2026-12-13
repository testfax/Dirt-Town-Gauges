# Dirt Town Gauges

A pair of cab-mounted instruments for the wheel loader in Dirt Town. The lower dial shows attachment angle. The upper display shows payload in metric tonnes. Both gauges share a bracket on the upper-right side of the cab, leaving the center of the windshield clear.

**[Download BucketAngle.zip for Windows x64](downloads/BucketAngle.zip?raw=1)** · Version 2.0.1 · [Detailed controls and troubleshooting](docs/usage.txt)

![Gauge renders showing curl at +46 degrees, auto level at zero and dump at -55 degrees](docs/BucketAngle.png)

*Instrument renders with sample loads. The center dial shows auto level engaged.*

## Installation

**Windows x64** requires [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader/releases) 4.0.0 or a later version that recognizes your game build. Version 2.0.1 checks compatibility when the game starts.

1. Close Dirt Town and install a compatible version of Mod Loader if needed.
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

## After a game update

Gauges 2.0.1 looks up game functions and vehicle fields once during startup. It checks call destinations, vehicle data, control bindings and the cab drawing format, then keeps the results in memory for the session. There is no background thread or per-frame scan.

A changed Steam build ID alone no longer disables Gauges. Mod Loader still has to recognize the game and enable native plugins. Changes to game code or data structures can still require a Gauges update.

Version 2.0.1 fixes missing gauges when other mods override files. Mod Loader 4.0.0 installs its file reader before Gauges starts. Gauges recognizes that reader and continues to load the model through it, preserving overrides.

Look for **BucketAngle** in `mods/modloader.log`. Check these messages in order.

1. `Cab=1` means the cab checks passed. The next line shows `reader=Mod Loader` when the loader handles file overrides or `reader=game` for the original reader.
2. `Cab hooks ready` confirms that the mod installed all three cab hooks.
3. `Mounted overhead instrument` means the mod fitted the gauges to the model. The first time the game draws the instrument, look for `First 3D cab instrument submitted`.

| If this check fails | What to expect |
| --- | --- |
| Payload or attachment type | Dashes for unavailable weight or a generic TOOL label. |
| Hydraulic controls or local simulation | Auto level stays off. The cab gauges can still work. |
| Native binding support | The mod uses its loader shortcut, Alt + L by default. |
| F1 list | The shortcut still works without the panel entry. |
| Cab rendering | The original mesh stays in place. Auto level can still work. |
| Shared wheel loader layout | Gauges installs no hooks. |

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

To check a game executable offline, supply its path. Repeat `--game` to compare multiple builds. The tests read each file into a temporary image without launching or changing the game.

```sh
python build.py --game path/to/dirttown.exe
```

The checks report all ten call sites, exercise conflicting and missing signatures, and test how individual features respond. The standalone tests cover cab mounting, payload calculations, binding registration, manual overrides and simulated hydraulics.

Both the December 10 and December 13 builds of Dirt Town 0.2.0 (Steam `27290801` and `27345207`) passed offline checks with the original reader and a simulated Mod Loader 4 file override. Live rendering, controls and multiplayer remain unverified.

## Download verification

The SHA-256 of the packaged version 2.0.1 download is `7d724731c5c0413326a737c29480ba7e523c6504d1b35a4234c70297d3f5f679`.
