# Hypermonitors

![Hypermonitors](docs/media/banner.png)

An unofficial [Satisfactory](https://www.satisfactorygame.com/) mod: live monitoring for belts, pipes, machines and power. Put a monitor on a belt, pipe, machine, storage container, drone port or power pole and read its flow, stock or power on the spot, as numbers or a graph. Build a screen and it lists all of them in one place, with alarms for the lines that need you. The Handheld Monitor brings them with you.

Built for Satisfactory 1.2.6 (CL520140) with SML 3.12.1. Windows client, plus Windows and Linux dedicated servers. In beta.

**[Full documentation on the wiki](https://github.com/josh-tf/hypermonitors/wiki)** · [Report a problem](https://github.com/josh-tf/hypermonitors/issues)

## Get started

1. Research **Flow Monitoring** in the MAM's **Hypermonitors** tree. It needs only iron and copper parts.
2. Build an **Inline Monitor** and aim it at a belt. The build menu has it in **Logistics**, next to the game's Conveyor Throughput Monitor. It starts reading at once, with no power or cables.
3. Research **Monitor Screens** and build a **Monitor Screen** on a wall or a floor. It lists your monitors and sensors right away, with nothing to set up.

![Inline Monitor, Sensor, Handheld Monitor, Monitor Screen and Large Monitor Screen](docs/media/lineup.png)

| | Building | What it does | Cost |
| --- | --- | --- | --- |
| <img alt="" src="assets/icons/T_HypermonitorsMonitor_256.png" width="72"> | Inline Monitor | reads what it is on, and shows it on its own display | 1 Reinforced Iron Plate, 4 Cable, 10 Wire |
| <img alt="" src="assets/icons/T_HypermonitorsSensor_256.png" width="72"> | Sensor | the same readings from a small puck with a status light | 2 Iron Plate, 2 Cable |
| <img alt="" src="assets/icons/T_HypermonitorsScreen_256.png" width="72"> | Monitor Screen | 4 x 3 m, lists up to 9 monitors and sensors a page | 4 Reinforced Iron Plate, 10 Copper Sheet, 10 Cable |
| <img alt="" src="assets/icons/T_HypermonitorsScreenLarge_256.png" width="72"> | Large Monitor Screen | 8 x 4 m, lists up to 24 a page | 8 Reinforced Iron Plate, 25 Copper Sheet, 25 Cable |
| <img alt="" src="assets/icons/T_HypermonitorsScreenHuge_256.png" width="72"> | Huge Monitor Screen | 16 x 8 m, lists up to 96 a page | 32 Reinforced Iron Plate, 100 Copper Sheet, 100 Cable |
| <img alt="" src="assets/icons/T_HypermonitorsScreenGiant_256.png" width="72"> | Giant Monitor Screen | 32 x 16 m, the same as the Huge one, readable from twice as far | 64 Reinforced Iron Plate, 250 Copper Sheet, 250 Cable |
| <img alt="" src="assets/icons/T_HypermonitorsScreenStrip_256.png" width="72"> | Strip Monitor Screen | 8 x 1 m, over a door or along a belt | 3 Reinforced Iron Plate, 8 Copper Sheet, 8 Cable |
| <img alt="" src="assets/icons/T_HypermonitorsHandheld_256.png" width="72"> | Handheld Monitor | carried in your hand, made at the Equipment Workshop | 4 Reinforced Iron Plate, 5 Copper Sheet, 10 Cable |

| Research | What it does | Cost |
| --- | --- | --- |
| Flow Monitoring | unlocks the Inline Monitor and the Sensor | 10 Reinforced Iron Plate, 50 Cable, 100 Wire |
| Monitor Screens | unlocks the five screens and the Handheld Monitor | 20 Reinforced Iron Plate, 50 Copper Sheet, 100 Cable |

## Monitors and sensors

![An Inline Monitor on a belt, on a pipe, on a machine and on its own feet](docs/media/lineup-mounts.png)

The Inline Monitor changes shape to fit what you aim it at. Monitors and sensors read:

- **belts and pipes**: items or m³ a minute, against the belt's or pipe's limit
- **machines, miners and generators**: output, efficiency, power and fuel
- **containers, fluid buffers and power storage**: what is in them, and the time to full or empty
- **power poles and switches**: what the grid uses and can make
- **drone ports, AWESOME Sinks, truck stations and freight platforms**

Each one can have a name, a network, a low and a high alarm, and a graph of its last 10 minutes. The light shows its state from a distance:

![The four lights: green for running, orange for stopped, red for an alarm or no power, grey for nothing attached](docs/media/lineup-lights.png)

Everything they read, and how to set up alarms: [Monitors and sensors](https://github.com/josh-tf/hypermonitors/wiki/Monitors-and-Sensors).

## Screens

![A Monitor Screen standing on its legs, and one flat on a wall](docs/media/lineup-screens.png)

Any size stands on its own legs or mounts flat on a wall. A screen shows one network, all of them, or only the monitors you pick, with those in alarm first. Choose rows, tiles, or a board you lay out yourself with graphs, big numbers, headings and totals. When not everything fits, it turns the page.

![A Large Monitor Screen in Tiles, with graphs, readings and big numbers side by side](docs/media/lineup-tiles.png)

Layouts, order and the board: [Screens](https://github.com/josh-tf/hypermonitors/wiki/Screens).

## Handheld Monitor

![The Handheld Monitor scanning a container, showing a dashboard, and with a sensor in alarm and its light red](docs/media/lineup-handheld.png)

Your monitors and sensors in your hand, from anywhere on the map. Primary fire scans what you point it at, sensor or not. Reload (R) pins it to your dashboard, and secondary fire sets the dashboard up. More: [Handheld Monitor](https://github.com/josh-tf/hypermonitors/wiki/Handheld-Monitor).

## Settings

Pause menu > **Mods** > **Hypermonitors** has one setting, **Show in the Hyper build menu tab** (off by default). It moves the buildings from **Logistics** to a **Hyper** tab shared with the other Hyper mods, in your own game only. Everything else is set on each monitor, sensor or screen when you use it, and the game's copy and paste keys copy it to another.

## Before you uninstall

Dismantle your monitors, sensors and screens if you want their parts back, as they go with the mod. What they are attached to is not changed.

Use the same mod version on host and clients, and keep a backup of saves you test with.

## Works with

Hypermonitors needs none of these, but reads their buildings when you have them:

- **[Hyperstorage](https://github.com/josh-tf/hyperstorage)**: every container, silo and fluid tank.
- **[Hyperbelt](https://github.com/josh-tf/hyperbelt)**: belts at their real rate, up to 240,000 items a minute. **[Hyperpipes](https://github.com/josh-tf/hyperpipes)** the same, up to 60,000 m³.
- **[Hypermachines](https://github.com/josh-tf/hypermachines)**: every machine, generator, sink and power storage.
- **[Hyperdrones](https://github.com/josh-tf/hyperdrones)**: drone ports, and where their drone is.
- **[Teleport Logistics](https://github.com/josh-tf/teleport-logistics)** (from 0.7.0): teleporters with their name, route and network icon. Hubs and Personnel Teleporters show whether they are ready.
- **[Hyperspawner](https://github.com/josh-tf/hyperspawner)** (from 0.3.1): spawners and sinks, against the rate you set.
- **[Hyperdepot](https://github.com/josh-tf/hyperdepot)** (from 0.5.1): items a minute through the Hyper Depot Port and Hyper Uploader.

## Help translate

Hypermonitors follows your game's language: English and 12 more. They are machine translations, so corrections are welcome. See [translations](translations/README.md).

## See also

Hypermonitors is part of **[the Hyper series](https://github.com/josh-tf/hyper-series)**. That page shows all the mods and how they work together.

- **[Hyperbelt](https://ficsit.app/mod/Hyperbelt)** ([GitHub](https://github.com/josh-tf/hyperbelt)): six tiers of belt and lift plus the Flux, up to 240,000 items a minute.
- **[Hyperpipes](https://ficsit.app/mod/Hyperpipes)** ([GitHub](https://github.com/josh-tf/hyperpipes)): six tiers of pipe plus the Flux, up to 60,000 m³ of fluid a minute.
- **[Hypermachines](https://ficsit.app/mod/Hypermachines)** ([GitHub](https://github.com/josh-tf/hypermachines)): every production machine, extractor and generator in six tiers plus the Flux, up to 240,000 items a minute.
- **[Hyperdrones](https://github.com/josh-tf/hyperdrones)**: faster drones that carry more, and drone ports with routes of many stops. Hypermonitors reads its ports too.
- **[Hyperdepot](https://ficsit.app/mod/Hyperdepot)** ([GitHub](https://github.com/josh-tf/hyperdepot)): more out of the Dimensional Depot, with belts in and out of it, one-key upload and restock.
- **[Teleport Logistics](https://ficsit.app/mod/TeleportLogistics)** ([GitHub](https://github.com/josh-tf/teleport-logistics)): send items and fluids between distant factories, and travel between your outposts.
- **[Hypertweaks](https://ficsit.app/mod/Hypertweaks)** ([GitHub](https://github.com/josh-tf/hypertweaks)): 27 quality of life settings, all off until you change one.
- **[Hyperspawner](https://ficsit.app/mod/Hyperspawner)** ([GitHub](https://github.com/josh-tf/hyperspawner)): item and fluid spawners and sinks, for testing.

## Development

```sh
bash scripts/build.sh
```

The pictures in `docs/media` come from `node scripts/make-banner.mjs`, out of renders by `scripts/make-models.py` and `scripts/make-handheld.sh`.

`scripts/self-test.sh` builds a version for the Linux dedicated server, into `out/Hypermonitors`, that checks the mod in the game. It takes its content from the last full build, so run `scripts/build.sh` first. Never ship that build.

1. Copy `out/Hypermonitors` into the server's `FactoryGame/Mods`, turn off the server's auto-pause and start a new game. Never use a save you care about.
2. Soon after the world loads, the server's log has `SELFTEST pass` and `FAIL` lines, then `SELFTEST done` with the totals.

[How it works](docs/design.md) · [Models and icons](docs/models.md) · [Translations](translations/README.md)

## Credits

The models are made for this mod and use the game's own materials. The Handheld Monitor's textures are our own. Satisfactory and FICSIT belong to Coffee Stain.
