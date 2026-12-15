# Dirt Town Gauges 2.2.1 · Dirt Physics

A pair of cab-mounted instruments for the wheel loader in Dirt Town. The lower dial shows attachment angle. The upper display shows payload in metric tonnes. Both gauges share a bracket on the upper-right side of the cab, leaving the center of the windshield clear.

**[Download BucketAngle.zip for Windows x64](downloads/BucketAngle.zip?raw=1)** · [Installation](#installation) · [Controls and troubleshooting](docs/usage.txt)

Version 2.2.1 redirects soil pushed toward isolated peaks near tracks. Ground protection stays under each tread. It lets new soil settle at the front, back, outer edges and between tracks. Existing wheel loader gauges, Bucket Auto Level and the sleeping excavator fix remain available.

![Gauge renders showing curl at +46 degrees, auto level at zero and dump at -55 degrees](docs/BucketAngle.png)

*Instrument renders with sample loads. The center dial shows auto level engaged.*

## Installation

**Windows x64** requires [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader/releases) 4.0.0 or a later version that recognizes your game build. Version 2.2.1 checks compatibility when the game starts.

Close Dirt Town. Choose one installation method for the `mods` folder beside `dirttown.exe`. An extracted folder takes priority over a ZIP.

- **ZIP installation** — Place [BucketAngle.zip](downloads/BucketAngle.zip?raw=1) in `mods` and leave it zipped. Replace the old ZIP and move any extracted `BucketAngle` folder out of `mods`.
- **Extracted installation** — Extract [BucketAngle-2.2.1-ExtractToMods.zip](downloads/BucketAngle-2.2.1-ExtractToMods.zip?raw=1) into `mods`. Replace both `BucketAngle.dll` and `mod.toml` in `mods/BucketAngle`. Move older BucketAngle ZIPs out of `mods`.

Start the game and look for `BucketAngle: v2.2.1` in `mods/modloader.log`. Enter a wheel loader and look up and right to see the gauges. To uninstall, close the game and remove the folder or ZIP you installed.

## Dirt Physics

Dirt Physics runs in the Gauges DLL in single player and on the multiplayer host. You can park an unoccupied machine without using its parking brake. Guests leave terrain changes to the host.

### Ground under the treads

After 15 stationary ticks, Gauges projects each straight roller row onto the terrain independently. A cell is protected when its center falls within a tread between the two end rollers. The mod adds no longitudinal or side buffer. The footprint follows the machine during its initial departure, releasing cells behind it. A teleport or site change clears it.

The mod reads roller radius and width from recognized wheel descriptions. Unknown descriptions use a 0.60 m estimated tread width. A machine needs at least two parallel rows with three or more rollers each. Tires and unrecognized layouts use actual pressure contacts. Unusual or custom machines can require adjustments.

The 1 mm allowance applies vertically to parked support. The test map uses 25 cm terrain cells, so the horizontal edge is approximate. When the mod knows the roller dimensions, it can allow soil to fill a gap below a suspended tread. Stricter game clearances always apply.

### Soil moved by the tracks

Track motion can push material onto one column before the game processes loose dirt. If that column rises above at least five of its eight neighbors by more than the target grade, Gauges looks for a lower adjacent cell in the same active block. It checks the terrain, track position, pressure and tool clearance for each transfer. This works while driving and when the machine is sitting still.

The game still handles the cut, the amount and type of material, the flow calculation and the final terrain update. Gauges only selects the receiving column. It leaves the original choice in place if no open neighbor qualifies. The feature cannot flatten old spikes. Use the bucket to cut an existing spike back before testing on the same patch of ground.

On startup, look for `Dirt Physics wheel spread ready` in the loader log. The first transfer near a recognized machine can produce `Dirt Physics wheel spread active`. The first actual diversion logs `Dirt Physics redirected wheel soil off a peak`. Set `wheel spread = off` to disable the new behavior independently. It also turns off with either `pile blend` or `bank settling`.

### New deposits

For incoming soil near recognized tracks, the mod tries the requested column first. If adding a layer would exceed the target slope, it looks for capacity in neighboring columns. It can also redirect overflow from a full tread. The default target rise is 55 cm per horizontal metre. The search uses the eight surrounding directions, checks up to five cells away within 1.25 m, and accounts for other offers in the same batch.

During this later stage, only a pending conversion's destination can change. Grain IDs, amounts, materials, heights, flags and request counts stay intact. The game performs each conversion and retains control over soil strength, compaction and collision. If there is no legal destination, the original request stays in the game. Steep slopes can still occur on existing ground, under heavy loads or when the game rejects a conversion. Gauges does not rewrite the saved height field or force sleeping grains to wake.

Each pass considers up to 4,096 requests and caches local height samples. It stops searching when its work budget runs out. Unhandled requests stay with the game. The mod runs on the host only in multiplayer.

### Settings and verification

All soil options default to on in `mod_configs/BucketAngle.ini`. Restart the game after changing them. Keep `dirt physics`, `pile blend`, `bank settling`, `loose dirt` and `pile damping` on for the gentler slope. Turning off either `pile blend` or `bank settling` disables nearby placement. Turning off `pile damping` selects a 70% grade. Turning off `loose dirt` skips overflow from full treads. The separate `excavator rest` setting controls sleeping bucket reactions while Dirt Physics is enabled.

On the host, check `mods/modloader.log` for `Dirt Physics four-sided ground settlement ready`. Park on level ground, wait one second and dump fresh dirt on all four sides. Check the surface under load by driving onto it after it settles. `Dirt Physics tread-only protection ready` confirms a track fit. `Dirt Physics offered` reports the first redirected requests. The game still decides whether to accept them.

### Excavator rest

A small amount of dirt left in the bucket can keep pushing on the attached machine after the driver exits. The game can wake the machine to apply that push even when the load barely changes.

With **excavator rest** enabled, the mod checks the local excavator, its bucket and the bodies linked to the bucket. After 15 ticks of a steady light downward load, the mod skips transferring that push only when the game has already put all those bodies to sleep. The original grain calculations still run. The mod never sets a vehicle position, changes grain locations or commands a body to sleep.

The check requires an unoccupied local excavator with stationary tracks and a coupled bucket. A driver returning, track motion, an awake body, ownership transfer or a large change in load lets the usual reaction through. The thresholds are estimates from one capture. Very small changes in the weight of a sleeping load may be ignored until the machine wakes.

To test, leave a little dirt in the bucket, stop on a pile, get out and watch for at least 20 seconds. Check that moving the excavator again and unloading work normally. In `mods/modloader.log`, `Dirt Physics excavator rest ready` confirms installation. `Dirt Physics steady excavator bucket load` means the filter saw a qualifying load. Only `Dirt Physics skipped a sleeping excavator bucket push` confirms that the mod actually skipped a push. Each message appears once per session.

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

Gauges 2.2.1 looks up game functions and vehicle fields once during startup. It checks call destinations, vehicle data, control bindings and the cab drawing format, then keeps the results in memory for the session. There is no background thread or per-frame code scan.

A changed Steam build ID alone no longer disables Gauges. Mod Loader still has to recognize the game and enable native plugins. Changes to game code or data structures can still require a Gauges update.

This version retains the fix for missing gauges when other mods override files. Mod Loader 4.0.0 installs its file reader before Gauges starts. Gauges recognizes that reader and continues to load the model through it, preserving overrides.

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
| Shared wheel loader layout | Cab and auto level stay off. Soil checks run separately. |
| Soil layout or either ground hook | Stock terrain handling. Gauges and auto level keep their own checks. |
| Wheel transfer calls or a mismatched grid | Wheel spread stays off. The other soil checks run separately. |
| Either optional grain hook or the conversion list layout | The game handles all loose grains. Ground protection remains available. |

## Building from source

Use Python 3.9 or newer, Zig 0.17.1 and the [Mod Loader 4.0.0 SDK](https://github.com/veilednet/DirtTownModLoader/tree/v4.0.0/sdk) (API 5). Supply the folder containing `modloader.h`. The SDK and game files are separate dependencies.

```sh
python build.py --sdk path/to/mods/mod_loader/sdk
```

The script builds the Windows DLL and packages it with the manifest, instructions and source in `build/BucketAngle.zip`. The build also produces a two-file ExtractToMods ZIP for direct installation. Pass `--zig` to specify the Zig executable.

To run the standalone tests with a C++17 compiler, use the following command. Pass `--cxx` to select a compiler such as `g++` or `clang++`.

```sh
python build.py --test
```

To check the current game executable offline, supply its path. The tests read it into a temporary image without launching or changing the game.

```sh
python build.py --game path/to/dirttown.exe
```

The checks cover ten gauge and control call sites, two ground calls, two optional settling calls, two optional wheel transfer calls and one optional bucket reaction call. They also verify that individual features can turn off when signatures conflict or disappear. The standalone tests cover cab mounting, payload calculations, binding registration, manual overrides and simulated hydraulics.

Offline checks used Dirt Town 0.2.0 public build 27366926 (`25c710534b58`). The regression tests include a measured 1.349 m step across neighboring cells, tilted tracks, multi-row layouts, missing contact data, tighter native limits, movement, invalid queues and repeated deposits. The synthetic tests assume the game accepts the offers. They cannot establish in-game traction, compaction, performance or multiplayer behavior.

The wheel test uses a measured 3.046 m of growth attributed to wheels and 0.040 m attributed to tools. It splits the wheel total into synthetic transfers on a 3 by 3 patch, checks that the same volume reaches the ground and tests several transfer sizes. This is an offline approximation. It uses sample heights from different moments and does not reproduce the full simulation.

## Download verification

| Windows x64 download | SHA-256 |
| --- | --- |
| `BucketAngle.zip` | `638ce7f771dfcf4f76225995f201ebbbfddc127adaee5d93c1aa9e46c4105fd2` |
| `BucketAngle-2.2.1-ExtractToMods.zip` | `143e922a63f95e8816a831ef43c7958e7cfbdc40c0d9f60fb227c9b0fd66e25d` |
