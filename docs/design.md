# Hypermonitors: design

Shows what belts, pipes, machines and the power grid are doing: on the spot, and gathered on screens.

## Buildings
| Class | Name | What |
| --- | --- | --- |
| `AHypermonitorsMonitor` | Inline Monitor | A sensor with its own display panel. |
| `AHypermonitorsSensor` | Sensor | Small puck with a status light. Same readings, no panel. |
| `AHypermonitorsScreen` | Monitor Screen | 4 x 3 m, up to 9 rows. Wall or floor. |
| `AHypermonitorsLargeScreen` | Large Monitor Screen | 8 x 4 m, up to 2 columns of 12 rows. Wall or floor. |
| `AHypermonitorsHugeScreen` | Huge Monitor Screen | 16 x 8 m, up to 4 columns of 24 rows, so 96 on one page, or 120 a little smaller. |
| `AHypermonitorsGiantScreen` | Giant Monitor Screen | 32 x 16 m, the Huge one's face twice as big. |
| `AHypermonitorsStripScreen` | Strip Monitor Screen | 8 x 1 m, no title or totals. |
| `AHypermonitorsHandheld` | Handheld Monitor | Equipment, not a building: a 15 x 10 cm screen in the hand. |

Monitors and sensors are one thing in code: both read, both can be named, both can join a network, both appear on screens.

## What they attach to, and the headline number
| Target | Headline | Bar (max) | Also |
| --- | --- | --- | --- |
| Belt | items/min past this point | belt speed | item, or "Mixed items" |
| Pipe, pump, valve, junction | m³/min | flow limit | fluid, fill % |
| Machine with a recipe | items or m³/min made (recipe rate x share of the last minute spent producing) | recipe rate at its clock speed | status, efficiency %, MW used |
| Miner, extractor | items or m³/min | extraction rate | status, MW used |
| Generator | MW now | MW capacity | fuel, status |
| Storage, fluid buffer | content | capacity | net change a minute, time to full or empty |
| Power storage | MWh stored | capacity | MW in or out, time to full or empty |
| Power pole, switch | MW used by the grid | MW capacity | MW produced |
| AWESOME Sink | items/min on the belt that feeds it (the game keeps no count per sink) | belt speed | coupons and points a minute, status |
| Drone port | items/min drones bring and take | none | drone status, where to and how far, round trip |
| Another mod's building with `GetFlowReading` | items/min or m³/min through it | its own limit, if it has one | its name and route, buffer fill |
| Truck station, freight platform | content | capacity | its name, loading or unloading, net change a minute, time to full or empty |
| Any other factory building | its name, and what it is doing | none | its hub or linked portal, MW used |

A player can pick another number (`EHypermonitorsMetric`; `MetricsOf` says which a kind has). The server puts it in `Value` and `Max`,
so alarms, history, rows and totals need nothing of their own; the main one stays in `Base`. Changing it clears the history and the
window's alarm fields, as their unit changes. Fuel use is MW / the fuel's energy.

Drone ports: the sensor counts itself, from the cargo of the docked drone between two samples, over the last 8 visits. The game's own
numbers are of the port a drone is paired with now, which Hyperdrones changes every trip; they only fill in until two visits are seen.
Sensors attach to ports, not to drones, as a drone is no building.

A building that makes and holds nothing (`Consumer`: teleporters, hubs, train stations, jump pads, radar towers) draws much the same power all the
time, so its MW are only a choice. `IsState` is its usual look: the name big, with its network's icon, and "Ready", "No power" and so on under
it. `Value` stays its MW, so alarms, order and totals work as they do for others. Its graph is of the MW, and only while they change.

Every display and row starts with what it is on (`Title`): the player's name for it or for the building, else the building, without the "Hyper" of
the series. Under it (`Subject`): the building if a name hides it, the item, the route. Both are drawn smaller where they don't fit (`Fitted`),
never cut. What stands still says why, from its ports, recipe and ingredients (`WhyNoFlow`, `WhyIdle`), and a big number says its share of the limit.

A display is a reading, a graph or one big number (`EHypermonitorsFace`), on screens' tiles too. Graphs and big numbers say when there is no power or fuel. Screens send the graph of every
sensor set to show one; a Board, of every tile that looks like one. A face's texture is at most 3,950 pixels wide.

Units are the game's: items/min, m³/min, MW, MWh. From a million up, numbers are shortened (17.25M), so a row keeps room for its name.

## Common uses, and what serves them
1. Which line is slow? Every reading has a bar against its maximum, coloured by share.
2. What stopped, and why? Status: Running, Idle, Paused, No power, and "Nothing attached".
3. Tell me before it breaks: a low and a high alarm per sensor. Alarmed sensors light red, their rows turn red and go first.
4. How much in total? A screen can show a totals line per item and kind of reading (made, on belts, stored).
5. When does the tank run dry? Time to empty or full from the net change.
6. Did it dip while I was away? The sensor window draws the last 10 minutes.
7. Same setup again: copy and paste settings (the game's own clipboard), and Blueprints keep names, networks and which rows a screen shows.
8. Zero setup: an unnamed sensor is named after what it reads ("Fuel, Pipeline Mk.2"), and a screen with nothing picked shows its whole network.

## Networks
A network is a name (at most 24 characters, trimmed, compared without case; "" is the default network, shown as "Main").
A screen shows one network, or all. With rows picked it shows only those, in that order; otherwise everything on the
network: named ones by name, then unnamed ones by kind of building, as many as there are. Rows and text grow to fill the face (`FitPage`), or the player
picks one column, two columns, tiles or Board. Rows shrink to 80% where that saves a page; what still doesn't fit turns the page every
8 s (`PageSeconds`), spread evenly over the pages, or `PerPage` on each if the player asks and they fit.
There is no limit to the rows. An actor's state goes in one network message of at most 64 KB, so a screen sends its first 50 itself (`Sent`) and
the rest in an `AHypermonitorsRows` per 50, to the players near enough to read it; clients put them together (`Gather`).
Picked by hand it is 2,000 (`MaxPicked`), as the engine sends at most 2,048 of anything in an array. Whether any row is in alarm goes to everyone, for the frame's light.

Order (`EHypermonitorsSort`): the server sorts. By numbers it sorts again only every 10 s, or rows
would dance; numbers of different units are compared as they are.

## Board
A grid of places (`AHypermonitorsScreen::Grid`: 4 x 3, 8 x 4, 12 x 6 on Huge and Giant, 12 x 1 on Strip) with tiles that never
overlap: a sensor, a heading, a network's list or its totals. `Private/HypermonitorsBoard.h` has the rules, used by the editor and by
the server on whatever a client sends. Tiles keep a reference to their sensor, for saves and Blueprints; clients get its session id.
Pasted onto a screen with a smaller grid, tiles that don't fit are left out. Changing the layout keeps the board for later.
`HypermonitorsFaces` draws tiles for the screen and for its editor (`HypermonitorsBoardEditor.h`), so both look the same.

## Handheld Monitor
Asked for by players. `AHypermonitorsHandheld` is equipment held as the game's Object Scanner is: `SetUp` copies its poses and
montages to our class defaults, so no animation of ours, and `PostInitProperties` from there to each handheld: the engine doesn't
copy changed defaults to actors of a C++ class. Made at the Equipment Workshop, unlocked with Monitor Screens.
- **Primary fire scans** what it points at, within 100 m, for 12 s (`Scan`, `Look`). A building with a sensor shows that one's reading, a
  screen shows its rows. Any other building we can read gets a **probe** (`AHypermonitorsProbe`): a sensor nobody sees, on the server only
  and on no network, so a scan reads exactly as a sensor would. A belt takes 4 s to count.
- **Reload pins** what is scanned, or else what it points at. The key is the game's own, free while this is in hand and already rebindable.
  A pinned probe is saved with the game. `Prune` takes away those nobody scans or pinned, and those whose building is gone for 2 minutes.
- **Secondary fire** opens `UHypermonitorsDashboardWindow`, the screens' window on the player's dashboard: pins, network, order, layout and
  Board (4 x 4). `AHypermonitorsScreen::Take`, `Renew` and `List` do the work for both. At most 50 rows, one network message. From it,
  `UHypermonitorsHandheldWindow`: every sensor, near or far, and its last 10 minutes.
- **The dashboard is the player's**, not the item's: `FHypermonitorsPins` in the subsystem's save, by player state. A lost device costs
  nothing.
- **Seen by its holder**, everything in the hand is bent for the field of view by the material (panini), so each material has a `1P`
  twin and `Refresh` picks one by camera. The display's own is `MI_HypermonitorsHandheldScreen(1P)`.
- **Model and textures:** `scripts/make-handheld.sh`, to the detail of the game's hand tools (3,300 to 28,000 triangles and a 2048 px
  set each; ours is 17,400): real screws, vents and bevels, and wear, dirt and stickers baked by Cycles. All our own; the game's
  tools were only looked at.

## Rules
- The server measures; clients draw. `FHypermonitorsReading` holds numbers, classes and enums only, never text: a
  dedicated server never translates. All text comes from `Private/HypermonitorsText.cpp`, on the client.
- Nothing per frame. The subsystem samples every sensor each 0.5 s and rebuilds each screen's rows each 1 s; a value is
  replicated only when it has changed noticeably, row by row (`Settle`). Displays exist only near the local player, and redraw only on change.
- Another mod's fluid tank is read if it has a `GetTankReading` function (`TankFunction`), as Hyperstorage's do. Neither mod needs the other.
- **Other mods** can offer two more functions, found by name and shape, so again neither mod needs the other:
  - `void GetFlowReading(double &Moved, float &Most, float &Content, float &MaxContent, bool &bFluid, bool &bOff, TSubclassOf<UFGItemDescriptor> &Item) const`,
    for a building that moves things itself. `Moved` is a running total (items or m³) that may start from zero again; the sensor works out
    the rate (`FlowRate`). `Most` 0 is no limit, `MaxContent` 0 is no buffer. It wins over what the building is made from, so a Hyper
    Uploader is a rate, not a container. A Blueprint of one of the game's classes can't have it: there its mod has a static
    `GetFlowReadingOf(const AFGBuildable *Building, ...the same)` in a class `U<Mod>Readings`, as Hyperdepot does. All the game asks is on
    the game thread.
  - `void GetMonitorLabel(FText &Name, FText &Route) const`, on any building: what its player called it and the route or network it is on.
    An unnamed sensor takes the name, and the route leads the detail line. This is the one text that comes from the server: names are the
    player's own, and Teleport Logistics' few words in a route replicate with their translation key.
  - `void GetMonitorIcon(FPersistentGlobalIconId &Icon) const`: the icon of the network it is on, one of the game's sign icons. It is drawn
    in front of the name on monitors, screens and the handheld. Unset is none.
  - Totals leave out these rates, as a teleporter's are seen at both ends.
  - Lifts are still not read: put a monitor on the belt at either end.
- Belts are counted by the game's own monitor (`AFGBuildableConveyorMonitor`, our parent class), so an unmonitored belt
  costs nothing and fast Hyperbelts count right.
- A sensor whose belt or pipe is replaced (upgrade, splitter) finds the new one at its place. If nothing is there it stays,
  reading "Nothing attached".
- Each value from a client is clamped on the server.
- No text or code is copied from other mods. FicsIt-Networks is GPL-3: ideas only.

## Axes
cm. Monitor and sensor origins are on the target: the belt's or pipe's centre line, or the machine's surface.
X runs along the belt or pipe; Z is up. Screens: origin at the middle of the back plane, the display facing **+Y**,
X to the viewer's right, Z up; on a floor the legs reach down to z = -(height / 2 + 60).

| Mount | Origin | Panel centres (display 140 x 70 cm, faces the given way) |
| --- | --- | --- |
| Belt | belt centre line (vanilla belt: 178 wide, top at z = 10) | (0, 118, 60) facing +Y; (0, -118, 60) facing -Y |
| Pipe | pipe centre line (radius 75-80) | (0, 8, 145) facing +Y; (0, -8, 145) facing -Y |
| Wall | on the surface, +Y out of it | (0, 12, 0) facing +Y |
| Stand | on the surface, Z out of it | (0, 8, 120) facing +Y; (0, -8, 120) facing -Y |

The sensor is one mesh for every mount: origin at its foot, Z out of the surface, about 30 cm across and 35 high. It sits
on the belt's edge (y = 95, z = 10), on top of the pipe (z = 78) or on the machine's surface.

## Meshes (`/Hypermonitors/Models/`)
`SM_HypermonitorsPanelBelt`, `...PanelPipe`, `...PanelWall`, `...PanelStand`, `...Sensor`, `...Screen`, `...ScreenLarge`,
`...ScreenLegs`, `...ScreenLargeLegs`. Two material slots: `factory` (the game's shared material; takes paint) and `light`.
Light materials: `MI_HypermonitorsLight{Good,Warn,Bad,Off}`. The display faces are flat dark `factory` steel recessed 1 cm;
the live display is a widget drawn 0.5 cm in front of the positions above.
Icons: `/Hypermonitors/Icons/T_Hypermonitors{Monitor,Sensor,Screen,ScreenLarge}_{256,512}`, `T_HyperCategory_128`.
