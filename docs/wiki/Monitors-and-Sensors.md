# Monitors and sensors

Both read the thing you attach them to, and both need no power.

- The **Inline Monitor** shows the reading on its own display.
- The **Sensor** is a small puck with only a status light. Read it on a [screen](Screens) or the [Handheld Monitor](Handheld-Monitor).

| | Cost |
| --- | --- |
| Research: Flow Monitoring | 10 Reinforced Iron Plate, 50 Cable, 100 Wire |
| Inline Monitor | 1 Reinforced Iron Plate, 4 Cable, 10 Wire |
| Sensor | 2 Iron Plate, 2 Cable |

## Placing them

![An Inline Monitor on a belt, on a pipe, on a machine and on its own feet](images/lineup-mounts.png)

Aim at a belt, pipe, machine, container or power pole. The Inline Monitor changes shape to fit:

- **On a belt or pipe** it has a display on both sides. Scroll to turn it.
- **On top of a building** it stands on its feet, also with two displays. Scroll to turn it.
- **On the side of a building** it is a flat panel with one display. Near a machine's belt or pipe port it snaps above the port, so a row of machines gets a tidy row of monitors.

Conveyor lifts can't be read. Put the monitor on the belt at either end instead.

You can upgrade the belt, pipe or machine underneath. The monitor stays and reads the new one.

## What they read

Each one shows the first number in its row until you pick another under **SHOWS** in its window.

| On | Numbers | Bar is full at |
| --- | --- | --- |
| Belt | **Items a minute**, **Load** | the belt's speed |
| Pipe, pump, valve, junction | **Flow**, **How full** | the pipe's limit |
| Machine, miner, extractor | **Output**, **Efficiency**, **Power used** | its rate at the clock speed you set |
| Generator | **Power output**, **Load**; if it burns fuel also **Fuel use**, **Fuel left** | its capacity |
| Container, fluid buffer, truck station, freight platform | **Contents**, **How full**, **Gain or loss** | what it can hold |
| Power storage | **Charge**, **How full**, **Power in or out** | what it can hold |
| Power pole, switch | **Power used**, **Power produced**, **Load** | what the grid can make |
| AWESOME Sink | **Items a minute**, **Points**, **Coupons** | the speed of the belt that feeds it |
| Drone port | **Items a minute**, **Delivered stock**, **Round trip**, **Drone distance** | no bar |
| Teleporters, spawners and depot ports from our other mods | the flow through them; those with a buffer also **Contents** | the rate you set on a spawner or sink, otherwise no bar |
| Other powered buildings, such as a train station | **Status**, **Power used** | no bar |

Containers, buffers and power storage also show the time until they are full or empty. A machine that makes two things shows the first one.

## Lights

![The four lights: green, orange, red and grey](images/lineup-lights.png)

| Light | Meaning |
| --- | --- |
| Green | running |
| Orange | stopped: idle, paused, blocked, or nothing coming in |
| Red | in alarm, or no power or fuel |
| Grey | attached to nothing |

## Settings

Look at a monitor or sensor and press your interact key (E by default).

![The window of a monitor on a belt, with its name, network, alarms and graph](images/ui-monitor.png)

- **NAME**: without one, it is called after what it reads.
- **NETWORK**: a name that groups monitors, such as one per factory. A screen can show a single network. Everything starts on **Main**. Type a new name to make a network, or click one you already have.
- **SHOWS**: the number to read. Its alarms, graph and rows on screens follow. Picking another clears the alarms.
- **DISPLAY**: how it looks, on its own display and as a tile on a screen.
- **ALARM BELOW** and **ALARM ABOVE**: see below.

At the bottom is a graph of the last 10 minutes. Press **Save** to keep your changes; closing with Esc doesn't.

Tab moves between the buttons and fields, and Enter or Space presses the button with the white outline. It works in the screens' windows too, except for the tiles of a dashboard you lay out yourself.

These are the three looks, for the same generator:

| **Reading** | **Graph** | **Big number** |
| --- | --- | --- |
| ![A generator's power as a reading with a bar](images/look-reading.png) | ![The same power as a graph of the last 10 minutes](images/look-graph.png) | ![The same power as one big number](images/look-sign.png) |

## Alarms

Type a number in **ALARM BELOW**, **ALARM ABOVE** or both. Leave a field blank to turn that alarm off.

In alarm, the light and the reading turn red, and so does its row on every screen, which moves to the top. There is no sound.

Some useful ones:

| To hear about | Attach to | **SHOWS** | Alarm |
| --- | --- | --- | --- |
| a belt that runs short | the belt | **Items a minute** | below what you need |
| a line that stops | the belt | **Items a minute** | below 1 |
| a container that starts to drain | the container | **Gain or loss** | below 0 |
| a container that is nearly full | the container | **How full** | above 90 |
| a grid near its limit | a power pole | **Load** | above 90 |
| a generator low on fuel | the generator | **Fuel left** | below what you want left |

Alarms wait 15 seconds after you load a save or attach a monitor, so a factory that is starting up doesn't set them all off.
