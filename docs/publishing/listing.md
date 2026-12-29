<!-- ficsit.app listing for Hypermonitors. Short description (max 128 characters):
Monitors for belts, pipes, machines, drones and power, with graphs and alarms. See them all on screens or on a handheld.
GitHub repo description:
Unofficial Satisfactory mod: monitors and sensors for belts, pipes, machines, storage, drone ports and power, with screens and a handheld that list them all.
-->
<img alt="Hypermonitors" src="https://raw.githubusercontent.com/josh-tf/hypermonitors/main/docs/media/banner.png" width="860">

**See what every belt, pipe and machine is doing.**

Put a monitor on a belt, pipe, machine, storage container, drone port or power pole and read its flow, stock or power on the spot, as numbers or a graph. Build a screen and it lists all of them in one place, with alarms for the lines that need you. The Handheld Monitor brings them with you.

## Get started

1. Research **Flow Monitoring** in the MAM's **Hypermonitors** tree. It needs only iron and copper parts.
2. Build an **Inline Monitor** and aim it at a belt. The build menu has it in **Logistics**, next to the game's Conveyor Throughput Monitor. It starts reading at once, with no power or cables.
3. Research **Monitor Screens** and build a **Monitor Screen** on a wall or a floor. It lists every monitor and sensor you have, with nothing to set up.

<img alt="Inline Monitor, Sensor, Handheld Monitor, Monitor Screen and Large Monitor Screen" src="https://raw.githubusercontent.com/josh-tf/hypermonitors/main/docs/media/lineup.png" width="860">

| Building | What it does | Cost |
| --- | --- | --- |
| Inline Monitor | reads what it is on, and shows it on its own display | 1 Reinforced Iron Plate, 4 Cable, 10 Wire |
| Sensor | the same readings from a small puck with a status light | 2 Iron Plate, 2 Cable |
| Monitor Screen | 4 x 3 m, lists up to 9 monitors and sensors a page | 4 Reinforced Iron Plate, 10 Copper Sheet, 10 Cable |
| Large Monitor Screen | 8 x 4 m, lists up to 24 a page | 8 Reinforced Iron Plate, 25 Copper Sheet, 25 Cable |
| Huge Monitor Screen | 16 x 8 m, up to 96 on one page | 32 Reinforced Iron Plate, 100 Copper Sheet, 100 Cable |
| Giant Monitor Screen | 32 x 16 m, the same as the Huge one, readable from twice as far | 64 Reinforced Iron Plate, 250 Copper Sheet, 250 Cable |
| Strip Monitor Screen | 8 x 1 m, over a door or along a belt | 3 Reinforced Iron Plate, 8 Copper Sheet, 8 Cable |
| Handheld Monitor | carried in your hand, made at the Equipment Workshop | 4 Reinforced Iron Plate, 5 Copper Sheet, 10 Cable |

| Research | What it does | Cost |
| --- | --- | --- |
| Flow Monitoring | unlocks the Inline Monitor and the Sensor | 10 Reinforced Iron Plate, 50 Cable, 100 Wire |
| Monitor Screens | unlocks the five screens and the Handheld Monitor | 20 Reinforced Iron Plate, 50 Copper Sheet, 100 Cable |

## What they read

The bar on a display is the reading against its maximum.

| On | Reads | Bar |
| --- | --- | --- |
| Belt | items a minute past that point | the belt's speed |
| Pipe, pump, valve, junction | m³ a minute | the pipe's limit |
| Machine, miner, extractor | items or m³ made a minute | its rate at the clock speed you set |
| Generator | MW now | its capacity |
| Storage container, fluid buffer | what is in it, and the time to full or empty | how much it holds |
| AWESOME Sink, Hyper Sink | items sunk a minute, with coupons and points a minute | the speed of the belt that feeds it |
| Power storage | MWh stored, and the time to full or empty | how much it holds |
| Power pole, switch | MW the grid uses | MW the grid can make |
| Drone port | items a minute that drones bring and take, what its drone is doing, where it is flying and how far it has left | none |
| Item and Fluid Teleporters ([Teleport Logistics](https://github.com/josh-tf/teleport-logistics)) | items or m³ a minute through it, its name, its channel and route, how full its buffer is | none |
| Hyper Item and Fluid Spawners and Sinks (Hyperspawner) | items or m³ a minute | the rate you set |
| Hyper Depot Port, Hyper Uploader (Hyperdepot) | items a minute that pass through | none |
| Truck station, freight platform | what is in it, its name, loading or unloading, and the time to full or empty | how much it holds |
| Any other factory building, such as a Personnel Teleporter, Teleporter Hub, train station or jump pad | its name, and whether it is ready, running or has no power | none |

## Monitors and sensors

<img alt="An Inline Monitor on a belt, on a pipe, on a machine and on its own feet" src="https://raw.githubusercontent.com/josh-tf/hypermonitors/main/docs/media/lineup-mounts.png" width="860">

The Inline Monitor changes shape to fit what you aim it at. Aim at a machine's belt or pipe port and it snaps above the port, so a row of machines gets a straight row of monitors. Elsewhere on a machine it follows a 50 cm grid, as Sensors do. On a side with ribs, rails or pipes it stands in front of them, up to 1 m out.

Use a monitor or sensor (the interact key) to name it, put it on a network, set alarms and see its last 10 minutes as a graph. Without a name it is called after what it reads. It stays when you upgrade the belt or pipe under it, and reads the new one.

The light on each one shows its state from a distance:

<img alt="The four lights: green for running, orange for stopped, red for an alarm or no power, grey for nothing attached" src="https://raw.githubusercontent.com/josh-tf/hypermonitors/main/docs/media/lineup-lights.png" width="860">

<img alt="Items a minute, a graph and the drone's distance, on three displays of a drone port" src="https://raw.githubusercontent.com/josh-tf/hypermonitors/main/docs/media/lineup-drones.png" width="860">

**What it shows.** Pick another number in the monitor's window. Its alarms, graph and rows on screens follow.

| On | You can also show |
| --- | --- |
| Belt | load |
| Pipe | how full it is |
| Machine, miner, extractor | efficiency, power used |
| Generator | load, and for those that burn fuel: fuel use and fuel left |
| Storage container, fluid buffer | how full it is, gain or loss a minute |
| Power storage | how full it is, power in or out |
| Power pole, switch | power produced, load |
| AWESOME Sink, Hyper Sink | points or coupons a minute |
| Drone port | delivered stock, round trip time, distance its drone has left |
| Truck station, freight platform | how full it is, gain or loss a minute |
| Item or Fluid Teleporter, Hyper Uploader | what it holds |
| Any other factory building | power used |

**How it looks.** Each display can be the usual reading, a graph of the last 10 minutes, or one big number.

<img alt="One generator's power as a reading, a graph and a big number" src="https://raw.githubusercontent.com/josh-tf/hypermonitors/main/docs/media/lineup-looks.png" width="860">

Screens set to Tiles use the same look, for the first 16 monitors on the screen, and a screen with one monitor fills with it.

**Alarms.** Each monitor and sensor can have a low and a high alarm. On **Gain or loss** or **Power in or out**, a low alarm of 0 warns you when it starts to drain. In alarm its light turns red, and so does its row on every screen, which moves to the top.

## Screens

<img alt="A Monitor Screen standing on its legs, and one flat on a wall" src="https://raw.githubusercontent.com/josh-tf/hypermonitors/main/docs/media/lineup-screens.png" width="860">

**Standing or on a wall.** Aim any size at a floor, a foundation or the ground and it stands on its own legs; scroll to turn it. Aim at a wall or the side of a building and it mounts flat, without the legs.

**Networks.** A network is just a name, so give a factory's monitors the same one. A screen shows one network or all of them, or only the monitors you pick, in your order.

**Layout.** Rows and text grow to fill the screen, so four monitors read from much further away than twenty. The screen's window also has One column, Two columns and Tiles, where each monitor gets a box of its own. It can also add up the totals per item.

**Board.** Lay a screen out yourself: click a sensor to add it, drag it where you want it, and drag its corner to make it bigger. Each tile can be a reading, a graph or a big number, next to headings, lists of whole networks and totals. **Arrange for me** fills the screen for you. Every size of screen has it.

**Order.** By name, type, highest, lowest, fullest or emptiest. Monitors in alarm can still go first.

**More than fit?** The screen turns the page every 8 seconds, with the monitors spread evenly over the pages. You can also set how many monitors go on a page and how many seconds it stays. There is no limit to how many monitors a screen shows.

<img alt="A Large Monitor Screen in Tiles, with graphs, readings and big numbers side by side" src="https://raw.githubusercontent.com/josh-tf/hypermonitors/main/docs/media/lineup-tiles.png" width="860">

## Handheld Monitor

<img alt="The Handheld Monitor scanning a container, showing a dashboard, and with a sensor in alarm and its light red" src="https://raw.githubusercontent.com/josh-tf/hypermonitors/main/docs/media/lineup-handheld.png" width="860">

Your monitors and sensors in your hand, from anywhere on the map. Make one at the Equipment Workshop and equip it as you would an Object Scanner.

- **Primary fire** scans what you point it at: a machine, belt, pipe, container, generator, power pole, sensor or screen, up to 100 m away. No sensor needed. After 12 seconds it goes back to your dashboard.
- **Reload** (R) pins what you scanned to your dashboard, or takes it off again. A building without a sensor can be pinned too.
- **Secondary fire** opens the panel. Choose which sensors it shows, in what order, as a list, two columns, tiles or a board you lay out yourself. From there you also get to every sensor's last 10 minutes.
- With nothing pinned it shows all your sensors, those in alarm first. An alarm on your dashboard turns its light red.

Your dashboard belongs to you, not to the device, so losing it loses nothing.

## Copying settings

**Copy and paste** settings between monitors, or between screens, with the game's own keys. Blueprints keep names, networks and what each screen shows.

## Settings

Pause menu > **Mods** > **Hypermonitors**. It is your own game's preference and changes nothing for other players.

| Setting | Default | What it does |
| --- | --- | --- |
| Show in the Hyper build menu tab | off | Off: the seven buildings are in the **Logistics** tab, next to the game's Conveyor Throughput Monitor. On: they move to a **Hyper** tab, shared with the other Hyper mods when installed. |

Everything else is set on each monitor, sensor or screen when you use it.

## Compatibility

Built for Satisfactory 1.2.6 (CL520140) with SML 3.12.1. Windows client, plus Windows and Linux dedicated servers; use the same mod version on host and clients. Beta: keep a backup of your saves.

Dismantle your monitors, sensors and screens before you uninstall if you want their parts back.

## Learn more

[Source](https://github.com/josh-tf/hypermonitors) · [Report a problem](https://github.com/josh-tf/hypermonitors/issues)

## Help translate

Hypermonitors follows your game's language: English and 12 more. They are machine translations, so corrections are welcome in [translations](https://github.com/josh-tf/hypermonitors/tree/main/translations).

## See also

- **[Hyperbelt](https://ficsit.app/mod/Hyperbelt)**: six tiers of belt and lift plus the Flux, up to 240,000 items a minute.
- **[Hyperpipes](https://ficsit.app/mod/Hyperpipes)**: six tiers of pipe plus the Flux, up to 60,000 m³ of fluid a minute.
- **[Hypermachines](https://ficsit.app/mod/Hypermachines)**: every production machine, extractor and generator in six tiers plus the Flux, up to 240,000 items a minute.
- **[Hyperdrones](https://github.com/josh-tf/hyperdrones)**: faster drones that carry more, and drone ports with routes of many stops. Hypermonitors reads its ports too.
- **[Hyperdepot](https://ficsit.app/mod/Hyperdepot)**: more out of the Dimensional Depot, with belts in and out of it, one-key upload and restock.
- **[Teleport Logistics](https://ficsit.app/mod/TeleportLogistics)**: send items and fluids between distant factories, and travel between your outposts.
- **[Hypertweaks](https://ficsit.app/mod/Hypertweaks)**: 27 quality of life settings, all off until you change one.
- **[Hyperspawner](https://ficsit.app/mod/Hyperspawner)**: item and fluid spawners and sinks, for testing.

## Credits

The models are made for this mod and use the game's own materials. The Handheld Monitor's textures are our own. Satisfactory and FICSIT belong to Coffee Stain; this is an unofficial mod.
