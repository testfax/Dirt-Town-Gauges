# Dirt Town Gauges 2.1.9 · Dirt Physics

A pair of cab-mounted instruments for the wheel loader in Dirt Town. The lower dial shows attachment angle. The upper display shows payload in metric tonnes. Both gauges share a bracket on the upper-right side of the cab, leaving the center of the windshield clear.

**[Download BucketAngle.zip for Windows x64](downloads/BucketAngle.zip?raw=1)** · [Installation](#installation) · [Controls and troubleshooting](docs/usage.txt)

Version 2.1.9 adds Dirt Physics. It limits new dirt buildup under parked machines, shapes the pile around a dozer and helps an unoccupied excavator stay still when dirt presses on its bucket.

![Gauge renders showing curl at +46 degrees, auto level at zero and dump at -55 degrees](docs/BucketAngle.png)

*Instrument renders with sample loads. The center dial shows auto level engaged.*

## Installation

**Windows x64** requires [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader/releases) 4.0.0 or a later version that recognizes your game build. Version 2.1.9 checks compatibility when the game starts.

Close Dirt Town. Choose one installation method for the `mods` folder beside `dirttown.exe`. An extracted folder takes priority over a ZIP.

- **ZIP installation** — Place [BucketAngle.zip](downloads/BucketAngle.zip?raw=1) in `mods` and leave it zipped. Replace the old ZIP and move any extracted `BucketAngle` folder out of `mods`.
- **Extracted installation** — Extract [BucketAngle-2.1.9-ExtractToMods.zip](downloads/BucketAngle-2.1.9-ExtractToMods.zip?raw=1) into `mods`. Replace both `BucketAngle.dll` and `mod.toml` in `mods/BucketAngle`. Move older BucketAngle ZIPs out of `mods`.

Start the game and look for `BucketAngle: v2.1.9` in `mods/modloader.log`. Enter a wheel loader and look up and right to see the gauges. To uninstall, close the game and remove the folder or ZIP you installed.

## Dirt Physics

Dirt Physics runs in the Gauges DLL in single player and on the multiplayer host. You can park an unoccupied machine without using its parking brake. Guests leave terrain changes to the host.

### Excavator rest in 2.1.9

A small amount of dirt left in the bucket can keep pushing on the attached machine after the driver exits. The game can wake the machine to apply that push even when the load barely changes.

With **excavator rest** enabled, the mod checks the local excavator, its bucket and the bodies linked to the bucket. After 15 ticks of a steady light downward load, the mod skips transferring that push only when the game has already put all those bodies to sleep. The original grain calculations still run. The mod never sets a vehicle position, changes grain locations or commands a body to sleep.

The check requires an unoccupied local excavator with stationary tracks and a coupled bucket. A driver returning, track motion, an awake body, ownership transfer or a large change in load lets the usual reaction through. The thresholds are estimates from one capture. Very small changes in the weight of a sleeping load may be ignored until the machine wakes.

To test, leave a little dirt in the bucket, stop on a pile, get out and watch for at least 20 seconds. Check that moving the excavator again and unloading work normally. In `mods/modloader.log`, `Dirt Physics excavator rest ready` confirms installation. `Dirt Physics steady excavator bucket load` means the filter saw a qualifying load. Only `Dirt Physics skipped a sleeping excavator bucket push` confirms that the mod actually skipped a push. Each message appears once per session.

### Rear bank in 2.1.8

In 2.1.7 the slope stopped at the rear corners. The clearance needed for the blade also extended behind the machine, leaving loose grains against a tall wall of solid ground. This update starts the rear slope 50 cm past the last roller. It follows both corners into the side slopes. Each cell checks for support along the direction the bank rises. The same damping used beside the cab now covers the rear bank.

The mod checks the axle directions on both tracks to find the rear. When they agree, the longer clearance stays at the blade end. If the direction is unclear, both ends keep the longer clearance and the slope starts outside it.

The mod identifies dozers using the game's own list for dozer diagnostics. No blade position or gauge value enters the calculation. Other tracked vehicles retain the 2.1.6 profile. If the list cannot be verified, the mod uses that same profile for all tracked vehicles. The taper requires two recognized track rows, a grid spacing of 50 cm or less, and both pile blend and bank settling enabled.

The game controls actual grain movement. The profile never moves material, rewrites terrain heights or wakes sleeping grains. Dirt can remain visible as individual clumps where the profile leaves less room for solid ground. Test on fresh ground. An existing wall stays in the saved terrain until it is moved.

### Repeated surface motion

The damping introduced in 2.1.5 remains active beside the body. Two rises and falls of about 4 cm or more must return to a similar height in the same cell within 180 simulation ticks. The mod then limits new buildup in that cell for 30 ticks and gradually restores room for the previous rise over another 30 ticks. At 60 Hz the entire adjustment lasts one second. A substantial change in grade or departure ends it early. While a cell is being damped, the bank settling feature pauses there.

### Pulling away from a pile

A dozer with two recognized roller rows keeps the original grade beneath the tracks, between them and in the short space at each end. The longer front clearance protects the blade linkage.

When you pull away, the mod follows the track positions. Overlapping cells keep their original limits, cells just entering the footprint use their current surface height, and cells behind the machine can settle as they clear. Protection ends when the dozer clears its original parking area. Stopping for 15 ticks starts a new parking area while preserving the limits on cells still covered.

This only prevents new buildup. Existing mounds stay in place. Normal blade contact, traction and terrain collision remain active. Test on fresh ground to see the change.

### Pile appearance

The transition begins 50 cm from the roller centerline. The dozer profile extends 2.55 m outward from this edge. The allowed rise per metre decreases over the first metre, then stays at 1.32 m per metre. Extra room is limited by both neighbors and the curved profile. The previous 1.20 m transition remains on other machines.

When parked, the mod may postpone turning elevated grains directly over the machine into terrain. During departure it lets the game process those grains subject to the occupied ground limits. The mod never erases a live grain or writes a new terrain height. Filtering is limited to 4,096 requests in a batch of at most 65,536.

### Scope and controls

- Parking requires 15 stationary ticks. Vehicle speed must be within 0.03 m/s and tread speed within 0.01 m/s. Small rocking movements are tolerated.
- The mod estimates the heading, length and spacing of two roller rows. It protects the area up to 1.75 m beyond the end rollers. The actual blade and attachments may vary. This estimate can miss unusually shaped machines. Other track layouts use the previous roller or contact limits. Tires keep pressure-based parking protection.
- Teleports, machine replacement, large changes to roller geometry or a site change invalidate the old profile. Stricter native clearances still apply.
- All six soil options default to on. Edit `mod_configs/BucketAngle.ini` and restart to change them.

| Setting | Effect |
| --- | --- |
| `excavator rest = off` | Keep the game’s normal bucket reactions when the excavator sleeps. |
| `bank settling = off` | Restore the 2.1.5 exterior limits and keep the existing drive-off protection. |
| `pile damping = off` | Disable the temporary limits on repeated rises and falls. |
| `pile blend = off` | Remove the exterior transition, bank settling and damping while keeping the underbody and departure controls. |
| `loose dirt = off` | Let the game handle elevated grain conversion. Excavator rest has its own switch. The ground limits and exterior transition remain available. |
| `dirt physics = off` | Disable soil changes and keep the instruments and auto level. |

### Check the result

Park on flat, undisturbed ground for a second. Dump directly behind the dozer and around one rear corner. Move the bucket clear and leave the dozer parked for several seconds. Check for a vertical seam between the clumps and the solid bank, then pull straight forward. Check whether the dozer rises as you apply throttle and whether the soil settles behind it. Repeat in reverse on a fresh patch.

Look for `Dirt Physics dozer bank taper active` in `mods/modloader.log` after parking the dozer. A positive `rear cells` count confirms that the shorter rear clearance was used. If you see `Dirt Physics dozer list unverified`, the standard tracked profile remains active.

`Dirt Physics bank settling opened` reports the first increase in available space outside a parked track. `Dirt Physics bank fill observed` reports a surface at least 4 cm above the initial limit in an opened cell. The second message measures ground height. It cannot determine whether that height came from grains or sideways flow.

`Dirt Physics pile damping ready` means monitoring has started. `Dirt Physics pile damping at tick` reports a repeated rise and fall, its position, the measured heights and the number of cells with additional limits. A count of zero means the existing limits already leave no additional room to restrict. Reports are spaced at least 300 ticks apart. Capture the scene while the pile moves if the behavior persists.

Look for `Dirt Physics underbody protection ready` when parked and `Dirt Physics drive-off protection active` when departing. The messages are logged once per session. `Dirt Physics compact pile blend active` indicates that the exterior profile was prepared. `Dirt Physics deferred` reports the first batch of elevated grain requests only.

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

Gauges 2.1.9 looks up game functions and vehicle fields once during startup. It checks call destinations, vehicle data, control bindings and the cab drawing format, then keeps the results in memory for the session. There is no background thread or per-frame code scan.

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
| Either optional grain hook or the conversion list layout | The game handles all loose grains. Ground protection and the exterior transition remain available. |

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

The checks cover ten gauge and control call sites, two ground calls, two optional settling calls and one optional bucket reaction call. They also verify that individual features can turn off when signatures conflict or disappear. The standalone tests cover cab mounting, payload calculations, binding registration, manual overrides and simulated hydraulics.

The target for this update is Dirt Town 0.2.0, Steam public build 27366926 (`25c710534b58`). Offline checks cover both file reader configurations, altered and duplicate signatures, changed field locations and independent feature shutdown.

The excavator test uses the 21 recorded bucket part forces from tick 41560, totaling 3.40 kN downward. The last 1,200 frames of history contained 25 sudden drops after zero velocity, followed by 50 contacts with a nonzero impulse. The recording does not include each body's sleep flag at the point where the game applies grain reactions. Tests therefore simulate those flags, exercise the filter and check that the original list is restored. Confirm the effect on movement in the game.

The rear test uses the 25 cm strip centered at Z 63.125 m from tick 59838. The captured solid heights at X 77.875 and 78.125 m were 30.120 and 33.067 m. The test re-offers the solid and loose volume of each column in 20 mm layers on fresh level ground. It estimates the roller positions from the recorded pressure footprint and uses the frame rotation for the axles. The modeled difference at that pair is 0.30 m. The result assumes all the material is available to settle in its own cell. Flow, contact with the vehicle and the game's decisions about sleeping grains can change the in-game result.

The dozer regression test uses the terrain cross-section at X 71.625 m from tick 28005. It offers those heights against both profiles in small increments on level ground. The largest modeled step is 0.64 m with the taper and 2.42 m with the previous profile. The measured in-game step in the reference capture was 2.56 m. The replay checks temporary limits. It cannot predict loose grain redistribution or the final rendered slope.

Additional regression tests use recorded pressure and height samples with simulated driving and deposition. At tick 18017, a strip 25 cm wide contained 345 exterior grains above four capped cells. The test re-offers these grains to a capacity model using the measured surface and the mod's limits. It also checks both track cells, a diagonal machine, a site boundary, an existing stricter clearance, damping and departure. These checks measure available space. Grain conversion, visual results and multiplayer behavior still require in-game verification.

## Download verification

| Windows x64 download | SHA-256 |
| --- | --- |
| `BucketAngle.zip` | `ca2b6630f40d1617f5ef850e80397a68fb6ad46a70629028ba3350afb665550b` |
| `BucketAngle-2.1.9-ExtractToMods.zip` | `642a2561c2d91e30904a20d930f98c62da009463095ad706ca4b7f87cea786d1` |
