# DirtTownGauges 1.1.1

[Extract into mods](downloads/DirtTownGauges_1.1.1.zip?raw=1) · [Leave zipped](downloads/DirtTownGauges.zip?raw=1) · [Installation](#install) · [Build from source](#build)

Version 1.1.1 adds excavator travel bindings and a two-page cab panel for the Liebherr R 9350. Replace the Gauges DLL and manifest together with the game closed. The R 9350 and Dirt Town files stay unchanged.

### Identifying the R9350-Native build

This build keeps version 1.1.1. Close Dirt Town. Extract the **contents** of `DirtTownGauges_1.1.1.zip` into the game's `mods` directory and overwrite the existing files in `DirtTownGauges`. The DLL should be at `mods/DirtTownGauges/DirtTownGauges.dll`. An existing extracted mod can take priority over a ZIP. Leave your saved bindings and the machine's own files in place.

After restarting, check `mods/modloader.log` for `DirtTownGauges: R9350-Native build active`. The version number alone cannot distinguish earlier 1.1.1 builds. On entering the machine, `Scripted input ready for liebherr_r9350` confirms the game supplied the matching controls for the local seat.

## Excavator travel and switches

Open **Controls → Excavator → Travel** for the native excavator. For the format 2 Liebherr, use its machine-specific controls. Both support keyboard, gamepad and HID joystick assignments.

| Section | Control | Assignment |
| --- | --- | --- |
| Travel | Travel | Forward / Reverse |
| Travel | Travel Steer | Left / Right |
| Switches | Depth Perception | Left Alt + P |
| Switches | Screen Page Previous | Left Alt + Page Up |
| Switches | Screen Page Next | Left Alt + Page Down |

Gauges moves **Left track** and **Right track** into **Travel** for each detected scripted excavator. This changes the section only. The track IDs, existing bindings and device overrides stay in place. Brake, swing and the arm controls stay in their original sections.

The combined controls start unbound on a fresh installation. Assign **Travel** to the forward and reverse pedals and **Travel Steer** to a steering axis or two buttons. If you already assigned them, keep those bindings. The stock excavator keeps its native axes.

The game reads each combined axis using an unused channel on the selected machine. Gauges combines those values with direct track input, limits each track to its full range and clears the temporary channels before simulation. Steering at rest pivots the tracks. Avoid assigning a single input to both a direct track and a combined control. If all channels are in use, Gauges reads the corresponding binding directly.

### Liebherr R 9350

On supported builds, Gauges uses the installed game's excavator screen renderer for the paperdoll, bucket outline, ground profile and grade line. It uses the R 9350's five moving parts and maps the longer arm to the stock display scale. The terrain samples and numerical measurements use real world distances. The only additional geometry on this path is for the perception ring, which has three times the normal diameter on the 9350.

### Grade Hold on the R 9350

Open the 9350's **Controls → Grade Hold**. The game supplies **Hold grade**, **Tilt lock**, **Hold offset**, **Grade group**, **Hold offset down** and **Hold offset up** when it accepts the grade configuration. **Hold grade while held** uses your stock excavator binding until you assign the 9350 its own. **Grade grid** remains under **Menus** and uses the shared game setting.

Choose a grade group with grade sticks, then toggle Hold grade or press and hold the momentary control. The R 9350 has a fixed bucket and no tiltrotator. Gauges adjusts the boom toward the selected grade with the chosen offset. The boom lever takes priority above 10% input. The assist stops within 2 cm of the target and limits its correction to 55% boom input. There is no powered tilt axis for Tilt lock to move.

Gauges adds the grade declaration to a temporary copy of the matching R 9350 machine description during loading. It leaves existing grade declarations alone. The original model and scripts stay on disk. The native renderer and grade adapter require verified game interfaces. Other scripted rigs and unsupported screen layouts retain the earlier mesh display where available.

### R 9350 readings

Blade and bucket measurements are separate. On the R 9350, tonnage estimates the mass of grains inside the bucket shell using material densities. It excludes solid rocks. The scan visits up to 2,048 grains per tick and pauses on the compaction page. Depth Perception draws the ring on terrain, loose piles and solid rocks.

Page 2 samples seven stations on each track. Bucket Floor shows `-.-` until an active soil contact falls on the flat plate, clear of the teeth, back and side walls. Hydraulic response uses the stock ram formula. A demand at or below 10% of full rate reads 100%. Above that, each physics step compares the target movement the game retained with the movement requested in that direction. Each value is limited to 0–100%. Pump flow uses the stock power and smoothing calculation with the scripted joints' impulses and rates. The 9350 has no separate pump limit in its description, so the calculation assumes its 2 MW engine rating and a 0.5 s response time. The instrument reports 100% available flow at idle. The pump reading is an estimate. Green starts at 80%, yellow at 60%, and red covers readings below 60%. The R 9350 has no thumb ram or native tiltrotator. Its thumb row reads `--`. Reset Tilt & Turn and Lock Tilt & Turn remain native excavator functions.

### Compatibility

Native excavators use the verified excavator implementation. Scripted machines are identified by an owner-matched pair of tracks, swing or slew, boom, stick or arm, and bucket or curl axes. For an excavator with different arm control names, set `excavator ids` in `mod_configs/DirtTownGauges.ini` to its exact item ID. Separate multiple IDs with commas. Both `track_left` and `track_right` axes are required. The R 9350 needs no INI entry.

A compatible scripted screen needs the base, house, boom, stick and bucket parts, plus `cab_screen`, `cab_screen_x` and `cab_screen_y` on the house. A name cannot supply missing geometry. R 9350 soil sampling and payload calculations only run when the model dimensions match. Other rigs can show unavailable readings.

Gauges recognizes the plain machine ID and the delivered form, including numbered instances. For example, `delivered_liebherr_r9350` uses the controls registered for `liebherr_r9350`. Separate machines retain their own switch settings. The format 2 reader builds the screen on a temporary copy and keeps the original model data. If the fitted model exceeds the 16 MiB limit or the reader rejects it, the original model loads.

Check `mods/modloader.log` for these messages after a full restart, entering the cab and using both inputs.

- `R 9350 native screen=1 grade reader=1 ram feedback=1` confirms all three interfaces loaded.
- `R 9350 grade hold accepted` confirms the game accepted the temporary grade configuration.
- `R 9350 native excavator paperdoll and grade screen submitted` confirms the game's renderer selected the 9350.
- `Format 2 excavator model reader=1` confirms the reader is available.
- `Format 2 cab accepted` confirms the game accepted the fitted mesh.
- `Occupied excavator liebherr_r9350` confirms the seat matched its controls.
- `Scripted excavator cab submitted` confirms Gauges submitted the panel. A full set of parts reports `1f`.
- `Excavator Travel sent to both tracks` and `Excavator Travel Steer sent to both tracks` report the first nonzero input on each axis per session.

Offline checks cover two executable layouts, simulated control inputs and the R 9350 v3 mesh. The tests simulate the callbacks. Cab placement, flicker, grid visibility, grade response, physical controllers and frame times still need a live run.

## Returning to the cab

During the current job, each machine remembers its own Gauges settings when you get out or switch vehicles. Two deliveries of the same model can have different settings. Starting a new job or restarting the game clears this memory.

| Machine | Settings restored on entry |
| --- | --- |
| Excavator | Screen page, Depth Perception and the manual Lock Tilt & Turn setting for the same tiltrotator |
| Large wheel loader | Bucket Auto Level or Angle Hold and its saved angle for the same tool |
| Articulated hauler | Auto Dump and the selected tonnes per second, even if the switch is off |

Dozer instruments are readouts with no Gauges switches. The game manages its own Grade Hold setting. Leaving the seat ends any in-progress reset or dump. Gauges checks the current seat once per tick and looks up preferences on seat changes.

## Stock vehicles and game updates

Gauges uses the built-in item catalog and the same class rule Dirt Town uses in its machine diagnostics. All four supported machines keep their gauges across purchases. For example, a delivery named `dozer_2` belongs to class `dozer`. A name such as `dozer_custom_2` belongs to a different class. Only the final underscore and decimal digits are removed. Custom attachments on a supported machine still use their own live geometry and payload.

| Vehicle | Stock ID | Example delivery |
| --- | --- | --- |
| Large wheel loader | `large_loader` | `large_loader_2` |
| Excavator | `excavator` | `excavator_3` |
| Crawler dozer | `dozer` | `dozer_2` |
| Articulated hauler | `hauler` | `hauler_22` |

At startup the DLL locates the catalog, vehicle methods, gauge data, attachment geometry, controls and hydraulic functions in the loaded game. It checks the native vehicle type before using instance data. The model loader checks the rig when it loads. Switches follow the live control IDs when the registry initializes or the controls menu rebuilds. Normal drawing and input polling use cached results. The mod works independently of Money Matters.

A changed wheel loader method can leave the other three machines working. A conflicting hoist layout disables Auto Dump while retaining verified hauler readings. Changes to shared game structures, the class format, identifiers, model parts, compiler output or the Mod Loader API can still require an update. Check `mods/modloader.log` for `Stock item IDs`, `Startup layout` and the readiness lines for each machine. A successful scan does not confirm in-game cab placement or motion.

## Articulated hauler

The stock articulated hauler has two replacement dials and three cab monitors. They are added to the model as it loads. The loader, dozer and excavator keep their own instruments.

### Auto Dump

Open **Controls → Hauler → Switches**. The two directions have separate button assignments and work while material is flowing. Keyboard, controller and joystick assignments use the game's binding system.

| Switch | Default | Action |
| --- | --- | --- |
| Auto Dump | Left Alt + J | Arm the hoist or turn it off immediately. |
| Dump Rate Up | Left Alt + Page Up | Add 0.5 t/s to the target. |
| Dump Rate Down | Left Alt + Page Down | Subtract 0.5 t/s from the target. |

Auto Dump starts off. The first target is **3.0 t/s**, adjustable from 0.5 to 99.5 t/s. The green **AUTO DUMP ON** strip shows the requested rate. **DUMP RATE** at the bottom shows measured discharge. The truck graphic makes room for the strip while it is on.

1. Turn on Auto Dump and choose a target.
2. Raise the bed manually past **10°** relative to the rear chassis and release the lever. That initial continuous lift starts the cycle. If the bed is already above 10°, center the lever and turn Auto Dump on.
3. The hoist raises, holds or eases the bed down as the load slides out. It uses the bed hinge and the change in payload over simulation time. The material, slope and available hydraulic travel determine the flow you can achieve. The mod never writes payload, grains or joint positions.
4. When empty, the hoist lowers the bed through 10° and keeps the hinge active until the target is zero and the measured angle settles at **0.0°**. Auto Dump stays armed for the next load.

**Manual override** applies during both discharge and return. From **−10% to +10%**, inclusive, the hoist ignores stick drift. Move farther in either direction to take control immediately. The green strip disappears and Auto Dump stays off until you enable it again. The switch can also turn assistance off at any time.

**Empty confirmation** normally takes 0.25 seconds below 0.5 kg. After discharge or at full lift, a stable remainder below 50 kg reads 0.0 t and can start the return after 0.5 seconds. Fresh material at or above 50 kg pauses lowering immediately. A continuous reload for 0.2 seconds resets the cycle. All times use the simulation clock.

Leaving the seat or losing local simulation authority stops the current cycle. On returning to an armed hauler with a raised bed, lower the bed to 10° or less before starting a new lift. Toggling Auto Dump off and on can deliberately start a fresh cycle above 10°. If a load sticks at full lift, switch off to handle it manually.

![Hauler instruments showing the green Auto Dump target and measured flow](docs/Auto-Dump.png)

### Cab layout

Haul Log and Load Split sit on short roof brackets. Dump Body rests on a low base angled to match the dash. All mounts keep their 2.7.2 positions.

![Projected instrument placement with sample readings](docs/Articulated-Hauler.png)

| Location | Reading |
| --- | --- |
| Left dial | Absolute forward or reverse speed in km/h. The needle covers 0–80 km/h. The digital display continues above 80. |
| Right dial | Signed front and rear chassis roll, two moving level indicators and a stability warning. |
| Lower left | A side view with a moving dump bed and hydraulic lift. Bed angle in degrees, payload in tonnes, loose and settled material volume, estimated free volume to the rails in m³ and dumping rate in t/s. |
| Upper right | Left and right percentages of measured wheel loads, front axle versus both rear axles combined, and articulation angle. ARTIC LIMIT turns red at 85% of steering travel. |
| Upper left | Kilometres driven, tonnes unloaded and average tonnes per hour for the current hauler. |

**Volume and Remaining.** Volume adds loose grains to material already recorded in this bed. Remaining shows the estimated space up to the rails. A bed with a capacity of 9.5 m³ will show 6.5 m³ remaining after loading 3.0 m³. Heaping the load above the rails can add weight, and Remaining stays at zero. When the payload falls below 0.5 kg, the screen clears Volume and restores the full capacity on the next display update, even with the bed raised.

The mod reads up to 16 counters for the selected bed without scanning individual grains. It refreshes material volume every 250 ms while loaded and checks immediately on refill. Payload comes from a separate weight reading. If a load has no measurable material volume, the two volume rows show dashes.

**Reading the monitors.** The side and axle percentages reflect wheel forces including the vehicle's own weight. Bumps, braking and lifted wheels can move the split. Dashes indicate missing data or a value beyond the display range.

**Haul log.** Totals are local to the session. Up to 16 recently driven haulers retain separate counters. Distance uses chassis movement while driving, excluding position jumps. Tonnage counts net payload lost with the bed tipped. A partial dump counts, as does material spilled while tipping. Re-entering a hauler keeps its totals. Time away from the controls is excluded from average output. No save file is changed.

**Warnings.** The rollover indicator is an estimate based on the larger of the two chassis rolls and the cab pitch. Caution and rollover normally start at 20° and 30°. Raising the bed can lower those thresholds by up to 8°, and a load split beyond 90/10 lowers them another 4°. The alerts clear with a small margin to prevent flicker. They do not control steering, speed or tipping.

**Performance and fit.** The cab uses reusable mesh ranges. The local hauler display refreshes at most 20 times per second. Auto Dump uses a fixed amount of feedback work on each selected hoist step. The material record is checked at most every 250 ms, bounded to 8,192 entries. No world grain search or per-frame text rasterization is used. The mod reads the needle pivots and spacing once when the model loads. When vertices are available it also checks the depth of dashboard trim. The preview projects the instrument geometry into a simplified outline of the supplied driving view. It uses sample readings. Live clearance can vary with the camera position and still needs a driving check.

In `mods/modloader.log`, look for `Hauler Auto Dump ready`, `Stock articulated hauler ready`, `Hauler cab fitted` and `Hauler submitted two dials and three monitors`. If the stock model or game code changes, diagnostics identify which check failed.

## Wheel loader

The wheel loader’s overhead dial shows the tool angle. The upper display shows the payload in metric tonnes. Use Angle Hold to save a working angle or Bucket Auto Level to return to zero after a dump.

## Changing attachments

Both gauges display the payload Dirt Town reports in kilograms, converted to metric tonnes. Changing capacity does not require calibration. The displays cover 0.00–99.99 t. Dashes mean the reading is unavailable or outside that range.

- **Wheel loader** uses the loader’s current payload and tool orientation. Changing tools clears any pending return. If Angle Hold is on, it captures a fresh angle. A custom bucket’s zero depends on the orientation its author defined.
- **Excavator** reads the current attachment’s payload, including tools with custom names. Changing tools clears the old ground samples.
- **Rock claw** totals the masses of distinct rocks the game registers as held by this claw. The gauge rounds once after adding the masses. Rocks touching the jaws or held by another claw add nothing. A held rock takes priority over the tool’s reported load so the same rock is counted once. Releasing the last rock returns the gauge to the attachment’s own payload.
- **Breaker** normally reads 0.00 t. The attachment’s weight and impact force are excluded. Tools with custom physics need to expose their payload through the game’s standard field.

The tonnage reading works with Depth Perception on or off. The claw checks the game’s active grip records and looks up each held body directly. A stale or missing rock record gives dashes until the reading is available.

## Stock excavator

Open **Controls → Excavator → Switches** to bind a keyboard, controller or joystick button.

| Switch | Default | Action |
| --- | --- | --- |
| Depth Perception | Left Alt + P | Toggle the raised ring below the active attachment. |
| Reset Tilt & Turn | Left Alt + R | Return the fitted tiltrotator to 0° on both axes with one press. |
| Lock Tilt & Turn | Left Alt + T | Hold the current tilt and turn. Press again to restore manual control. |
| Screen Page Previous | Left Alt + Page Up | Go back one page. |
| Screen Page Next | Left Alt + Page Down | Go forward one page. |

Both switches wrap between the two pages. Assign them independently of Depth Perception or the tiltrotator. The excavator and hauler have separate controls, so using these keys in an excavator leaves the hauler's dump rate unchanged.

### Page 2 · Compaction and hydraulics

![Page two rendered offline with sample values](docs/Excavator-Page-2.svg)

**Left Track** and **Right Track** average the soil cells under each track’s rollers. **Bucket Floor** spans the row below them. Its label stays visible, and its value shows `-.-` until the flat underside presses against soil for five sampled ticks on the Planing Bucket or three on other buckets. Lifting the floor clears its reading immediately. A genuine zero shows `0%`.

Each sample averages the soil cells supporting the flat underside, counting each cell once. Contact on the curved back, sides, teeth or cutting edge is excluded, as are rocks and other vehicles. The floor percentage updates at most once every 100 ms using the median of the latest three to five samples. Changing the tool, leaving the seat or switching pages starts a fresh reading.

The Planing Bucket has a long, sloped underside. Gauges measures along it from the heel to the lip and excludes the last 8 cm at the cutting edge. The Digging and Rock buckets retain their existing tooth clearance. Replacement buckets need a compatible shell profile and pose. The floor shows `-.-` with a rock claw, a breaker, a detached tool or unavailable contact data. The track and hydraulic readings continue. Gauges reads existing soil compaction and works independently of experimental physics.

**Hydraulics** shows the game's `rams_kept` ratios for slew, boom, stick, bucket and thumb, plus shared pump flow. These percentages describe hydraulic response. The game does not supply a pressure reading in PSI or bar through these fields. Green starts at 80%, yellow covers 60% to below 80%, and red is below 60%. Gray dashes indicate an unavailable reading. Incline and rollover alerts remain visible on either page.

Page 2 refreshes on entry, when the attachment changes and every 100 ms while selected. An idle bucket checks for a new press about every 33 ms. During contact and for 100 ms afterward the gauge checks every tick. Only live, loaded soil contacts can produce a floor percentage. The cache stores up to 32 distinct cell values between refreshes. Page 1 skips these queries. The startup log reports `Excavator pages=1` along with the available readings. To regenerate the example above, compile `tests/page_preview.cpp` as C++17 with `src` on the include path and redirect its output to the SVG file.

### Page 1 · Digging and status

The cab shows larger depth and tonnage readings. **Depth Perception** and **Lock Tilt & Turn** have separate full-width rows. The second row appears only with a fitted tiltrotator. The rows use the upper part of the digging diagram area. **On** is green and **Off** is red. Depth Perception stays on while the ring hides during digging.

**Yellow Auto** means Grade Hold is active. Both tilt and turn commands pass directly through to the game, including combined movements. Grade Hold interrupts any reset. The two tiltrotator switches wait until Grade Hold is off and the previous lock setting returns. A reset interrupted by Grade Hold needs a fresh press.

![Offline header preview of yellow Auto, green On and red Off](docs/Excavator-Switches.svg)

You can set the bindings before fitting a tiltrotator. The controls and F1 assignments become available when you control a fitted excavator and have local simulation authority. With Grade Hold off, Lock blocks manual tilt and turn only. **Reset works while locked** and leaves the lock on at zero. When unlocked, moving either control past 10% cancels a reset. A stalled reset times out after 30 seconds. Removing or replacing the tiltrotator clears the manual lock.

For a quick check, turn the tiltrotator to one side, engage the lock and move both axes. Check the green **On**, stationary axes and independent bucket curl. Press Reset once, wait for the return to zero and check the lock is still on. Release it, check the red **Off** and test manual input. The log entry `Excavator tiltrotator ready` confirms the motor hook was installed.

### Cab readings and ground ring

- **Depth** keeps the original signed reading on the left half of the top row. **Tonnage** on the right shows the carried payload in metric tonnes, rounded to 0.01 t. A payload of 1,216 kg displays as 1.22 t. An empty tool reads 0.00 t. A detached tool or unavailable measurement shows dashes.
- **To Grade** and the digging diagram stay in place.
- **Incline** replaces Reach. The line shows chassis tilt and the number gives the total inclination from upright. The row turns amber at 20° and red at 30°. The red Rollover alert clears below 28° and the amber Caution alert clears below 18°. The warning uses chassis tilt alone. It cannot predict a tip from load, boom position or momentum.

The ring sits below the bucket teeth, the midpoint between the claw jaws or the breaker chisel. For the claw, the lower jaw determines clearance. Other attachments use the game’s own tip position. The mod also uses that position when the special tool geometry is unavailable.

The 32 cm ring follows the local grade or the top of a loose pile. Its dark rim is 3.4 cm tall at full size so it has a visible edge from a low cab angle. Its face is pale yellow on dirt and loose grains. On a solid boulder, the ring turns black and follows the upper face directly below the tool. This applies to solid rock bodies of any color, including breakable white rocks. After a rock turns to loose gravel, the ring returns to the pale-yellow style. Rocks gripped by your claw are excluded.

Gauges checks up to 96 rock records plus 12 retained candidates per 50 ms refresh. It tests at most 12 nearby shapes under the current tip. A large rock field can take several refreshes to find a new target. The mesh is still part of the 3D scene, so terrain and objects between the camera and the ring can block it. If the rock layout changes, the ground and loose-pile marker still work independently.

**While digging**, the ring hides when the game reports bucket cutting force or the tool tips come within 6 cm of the estimated ground or loose pile. It returns after cutting stops and the tips clear the surface by more than 8 cm. The 2 cm difference helps prevent flicker. You can carry a full bucket and still see the ring. The switch stays on throughout the dig.

The GPU draws a fixed mesh. The CPU updates its placement and orientation. With the switch off or during active cutting, the marker skips terrain, grain and rock queries. Otherwise, terrain samples are cached until the tool enters another cell or 50 ms elapse. Moving the camera leaves the ring’s position and orientation in the world unchanged.

The mod samples nine neighboring cells on the stock grid and reads at most 1,536 local grain records per update. Tagged cargo and loads separated from the pile by an air gap are excluded. The estimate refreshes after 2.5 cm of travel or 50 ms. Sharp edges, very dense piles, falling material and camera obstructions can affect visibility. If the grain index is unavailable the mod uses terrain height. If the cutting-force reading is unavailable the mod uses clearance alone.

### Check the installation

At startup, Gauges checks either the stock drawing routine or Mod Loader’s copy and the destination of its event handler. It keeps the excavator’s original call target so other mods continue to receive the event. This check runs once. Look for `Depth Perception draw path: game` or `Depth Perception draw path: Mod Loader draw_item`. If the ring cannot start, Gauges skips its switch and logs `Depth Perception checks` with the status of each prerequisite. Keep your bindings file intact.

Open Controls and look in `mods/modloader.log` for `Registered Excavator / Switches / Depth Perception` and `Controls menu read Depth Perception`. Look for `Depth Perception surface: terrain and local loose grains` and `Depth Perception ground ring and auto-hide ready. Cutting force=1 tool geometry=1.` on startup. The line `Excavator attachment tips=1 held rock mass=1.` confirms both attachment layouts were recognized. Enter the stock excavator and check for `Excavator cab submitted`. Look for `Rock surfaces=1` on startup. With the attachment lifted clear of the dirt, turn the switch on and check for `Depth Perception submitted the raised ground ring`. The log confirms submission. Verify visibility and frame pacing in the running game.

## Stock crawler dozer

Only the stock dozer gets these three instruments. The D11 and other add-on machines are excluded.

![Offline rendering of the stock dozer gauges under heavy load](docs/Stock-Dozer.png)

- **Engine Load** on the left estimates demand while driving and pushing, from 0 to 100%.
- **Loaded Blade** on the right estimates how many metric tonnes of loose material are against the blade.
- **Track Slip** directly below Loaded Blade lights up from the bottom. Read the color of the highest lit bar.

| Estimated slip | Highest light | What it means |
| --- | --- | --- |
| 0–14% | Green | Travel speed closely matches the tracks. |
| 15–29% | Yellow | The tracks are starting to slip. |
| 30–49% | Orange | Consider raising the blade slightly. |
| 50–100% | Red | At least half of the track speed is being lost to slip. |

The stock dozer can report zero engine load during powered travel. The meter takes the higher of the game’s engine-load signal and the drive effort on the harder-working track. Drive effort measures the share of available force applied in the commanded direction. The two signals can describe the same work, so the mod never adds them together. A small positive pull of at least 0.1% displays as at least 1%. When both signals are zero, the gauge reads zero even if the dozer is rolling. If the game’s drive data cannot be verified at startup the meter uses the original engine signal alone.

The bar compares ground speed along the dozer’s forward axis with the average speed of both tracks. It works in forward and reverse. It stays dark when the tracks counter-rotate, average track speed is below 0.08 m/s or the game’s speed data is unavailable. This estimates slip for the whole machine. Tight turns and slopes can affect the reading.

The mass estimate uses the blade pose, nearby connected bands of loose grains, their 0.00125 m³ volume and material bulk density. It excludes packed ground and tagged container material. A pile extending past the contact region can be underestimated. Detached loose material within that region may still contribute. Dashes indicate an unavailable reading.

### Performance

Only the stock dozer you control gets sampled. Engine Load and Track Slip update up to ten times per second. Loaded Blade updates up to five times per second. The mod checks the local 23 × 23 patch of the game's cell index with a hard limit of 2,048 grains per simulation tick. Large piles can take several ticks. The sampler checks a 50 µs time target between batches. A batch or a scheduling delay can exceed that target. If the index is unavailable and more than 2,048 grains exist, the meter shows dashes and retries on the next reading. Small sites can use a bounded direct count during startup.

The mod prepares the digits and light colors only when a reading changes. The draw callback uses the cached display with 17 fixed draw slots and no per-frame allocations. The gauges leave the terrain and physics unchanged.

In nine alternating offline tests of the 2.5.0 release with 3,840 nearby and 100,000 distant grains, the median CPU time spent sampling per simulated second fell from 488 µs in 2.4.3 to 233 µs in 2.5.0. The main saving comes from counting dirt half as often. Each test simulated 400 seconds at 60 ticks per second with the grain limit enabled and the timing cutoff disabled for comparison. The separate draw-list test measured 119 ns and 74 ns respectively per panel update. These tests cover the standalone C++ code on the build host. Game rendering costs and live frame rates require testing in Dirt Town.

**Upgrading from 2.2.1** — Terrain and excavator physics now live in [Dirt Town Experimental Physics](https://github.com/testfax/dirttownexperimentalphysics). Install that mod separately if you want those features. The gauges work on their own.

| Manual dump | Automatic return |
| --- | --- |
| ![Yellow Angle Hold label during a manual dump to −55°](docs/Angle-Hold.png) | ![Green Angle Hold label as the bucket returns through −15° toward +20°](docs/Angle-Hold-Return.png) |

## Loader controls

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

Only turning off Angle Hold or enabling Bucket Auto Level switches it off. Leaving the loader or losing control pauses assistance. Returning with the same tool restores the saved angle. A replacement tool gets a fresh angle. Both switches use the cab dial without a notification at the top of the screen.

## Install

Use Windows x64 and [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader/releases) 4.0.0 or a later version that supports your game build. Close Dirt Town before installing.

**Upgrading from BucketAngle** — Move the old `BucketAngle` folder and any BucketAngle ZIPs out of `mods`. The loader can load both names at once. If you customized the fallback shortcuts, rename `mod_configs/BucketAngle.ini` to `mod_configs/DirtTownGauges.ini` before starting the game. If the new file already exists, copy your preferred shortcut values into it. In-game assignments keep their existing IDs.

Choose one installation method for the `mods` folder beside `dirttown.exe`.

- **Extract** `DirtTownGauges_1.1.1.zip` into `mods`. Check that `mods/DirtTownGauges/` contains both `DirtTownGauges.dll` and `mod.toml`.
- **Leave zipped** by placing `DirtTownGauges.zip` directly in `mods`. An extracted folder takes priority over a ZIP.

Enter a wheel loader and look up and right. In `mods/modloader.log`, look for `DirtTownGauges: v1.1.1` and `First 3D cab instrument submitted with 14 fixed draw slots.` Existing in-game assignments take priority over the INI fallback keys. See [controls and troubleshooting](docs/usage.txt).

For the stock dozer, look for `Stock dozer instruments ready` on startup, `Stock dozer shelf fitted` when its model loads and `Stock dozer gauges submitted` on the first successful draw. The last line identifies which mount was used. It confirms the draw request. In the cab, check that all three instruments sit clear of the grade screen.

The stock dozer gauges use a separate mount from the loader. In the dozer mesh, X points forward, Y points left and Z points up. The two meters sit 248 mm to either side of the grade screen’s center, 55 mm higher and 45 mm closer to the driver. Both main displays sit 22 mm lower than in 2.5.0 for clearance under the shelf. The light bar is centered directly under Loaded Blade. The backup mount uses the same orientation. The type, class and fitted shelf must all match the stock D5.

With the grade screen mount, the log reports the center in model coordinates and the alignment of the faces. Values near 1 for `Facing seat` and `upright` indicate that the displays face the operator and stand upright. The offline tests check this alignment across 648 combinations of heading, slope and display tilt.

The stock dozer checks passed offline on Dirt Town 0.2.0 builds `3c3449b46d64` and `25c710534b58`. An unrecognized dozer layout disables those displays independently. The offline suite includes 1,200 dozer and 900 loader draw updates. Check placement, readings and frame pacing in the game.

## Build

Use Python 3.9 or later, Zig 0.17.1 and the [Mod Loader 4.0.0 SDK](https://github.com/veilednet/DirtTownModLoader/tree/v4.0.0/sdk). The source archive includes the loader API header in `sdk`. The test commands require a C++17 compiler.

```sh
python build.py --sdk sdk
python build.py --test
python build.py --probe path/to/dirttown.exe
```

Use `--probe` for a new executable. It reports each supported feature without launching or changing the game and returns a nonzero status for incomplete discovery. Use `--game` for the full regression suite with the two baseline 0.2.0 builds `3c3449b46d64` and `25c710534b58`. These tests include fixture-specific assertions. They change private memory copies to simulate moved sensor fields, reordered virtual methods, different control counts, conflicting fields and missing vehicle entries. Both options accept repeated paths.

The offline tests include independent preferences for 64 loaders, vehicle swaps, Grade Hold interruptions, simultaneous tilt and turn, raised-bed re-entry, 144 combined tilt and turn resets, lock and unlock, attachment and authority changes, both switch indicators, 48 simulated dump-and-close cycles, 20 delayed returns, 70 override checks, rate changes during discharge, empty sensor interruptions, ownership changes, hauler sampling, load splits, partial unloading, vehicle changes, mock DIGM mounts and the full bed animation. They also exercise switch registration, rebinding, the cab display and ring placement. The additional callback test simulates terrain, the game API, moving jaws, multiple held rocks, duplicate and stale grip records, release, the breaker and custom tools. Run it on a Linux host from the source root.

```sh
c++ -std=c++17 -O2 -Isrc tests/excavator_runtime.cpp -o /tmp/dtg-excavator-test
/tmp/dtg-excavator-test
```

To reproduce the projected preview, compile `tests/hauler_clearance.cpp` with the same include path and run it with `--svg`, redirecting stdout to an SVG file. Running without that option tests four fitted camera models across five dial positions with nine readings each. For separate face details, compile `tests/hauler_preview.cpp` and redirect its output to an SVG file.


To check a local R 9350 model, compile `tests/scripted.cpp` with C++17 and the `src` include directory. Run it with the path to `liebherr_r9350.mesh` and an optional second argument giving the path to `liebherr_r9350.toml`. With no argument it uses a small synthetic rig. The model is never packaged. Compile `tests/cab_preview.cpp` the same way and redirect standard output to SVG for a preview of the legacy mesh fallback. The native screen requires a running game.
