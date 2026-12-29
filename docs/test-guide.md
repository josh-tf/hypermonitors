# Testing 0.5.0 in the game

About 40 minutes; new in 0.5.0 are steps 22 to 26. The server checks cover the numbers, saving and speed. What they can't see is everything drawn on your
screen, so that is what this is for. Use a copy of a save.

1. **Belt.** Build an Inline Monitor on a moving belt. Both displays are readable, the right way round, and show the item,
   the rate and a bar.
2. **Pipe.** One on a level pipe, one on a vertical pipe. Scroll turns them.
3. **Machine and power.** Aim one at a constructor's belt input: it snaps above it. Do the same on the constructor beside it, and the two line up. One on the bare side of a constructor (50 cm grid), one on top of it, one on a power pole. Then a Sensor on each: its light is green when running, amber when stopped.
4. **Window.** Press E on a monitor. Type a name with the letter E in it, a network, and "Alarm above" 1. Save. Its light and frame turn red.
5. **Screen.** Build a Monitor Screen on a wall (flat, no legs) and a Large one on a floor (on legs, scroll turns it). They list everything on their network, with the alarm at the top and red.
6. **Pick rows.** Press E on a screen, click two sensors, change their order, turn on totals, save. Then try each layout, with 1, 4 and 20 sensors: text grows to fill the screen and nothing is cut off.
7. **Upgrade** the belt under a monitor. It keeps reading within a few seconds.
8. **Blueprint.** Put a belt with a monitor and a screen in a Blueprint. The preview shows the right stand and legs, and the copy reads its own belt.
9. **Walk away and back** (about 40 m from a monitor). The display switches off and on without a hitch. Compare `stat unit` with many in view.
10. **Icons and setting.** All seven have an icon in Logistics, by the game's belt monitor, and so do the MAM tree and its two researches. Then pause menu >
    **Mods** > **Hypermonitors** > **Show in the Hyper build menu tab**: on moves them to the Hyper tab, off moves them back.

11. **What it shows.** On a generator's monitor, press E, pick **Fuel use**, then each of **Reading**, **Graph** and **Big number**, saving each time. Both displays change, and so does its tile on a screen set to Tiles.
12. **Drone port.** Build a monitor on a drone port with a flying drone. The status changes as it flies, docks and unloads, and the distance counts down. Items a minute fills in after two visits.
13. **Old save.** Monitors placed in 0.1.0 look and read as they did.
14. **Big screens.** Build a Huge and a Giant one on a floor, and a Strip over a door. Legs reach the floor, the frame isn't flickering, and the text is readable from as far away as you'd stand.
15. **Board.** Press E on the Huge one and pick **Board**: it fills itself. Drag a tile, drag a corner, drop one on another (they trade places), drag a sensor in from the list, add a heading and type in it, a network list and totals. Undo each. The screen looks as the editor did after Save.
16. **Order.** Try each on a list of containers. With **Highest**, rows change places at most every 10 seconds.
17. **Many.** With over 24 sensors on a Large screen the pages are evenly filled. A container with millions in it still fits its row and tile.
18. **Two players,** on a server or hosted. Both see the same board and readings; one saves a new layout while the other looks at the screen, and it changes for both; a player who joins later sees it too.
19. **Handheld.** Make one at the Equipment Workshop and equip it. The hand holds the grip, the display sits in its frame and is readable, also while walking, sprinting and at a low and a high field of view.
20. **Scan and dashboard.** Left click a machine, belt, container, sensor and screen: each shows its numbers, and after 12 seconds the dashboard is back. Left click at the sky: back at once. R pins and unpins what is scanned, also without a sensor on it. Right click: change title, order and layout, try each layout, lay out a board, save. Pin something in alarm: the light turns red. Save, load, and the dashboard is still there.
21. **Seen by others.** Third person, and a second player: the handheld and what it shows look right from the outside. Drop it: the item lies flat.
22. **Pages.** On a screen with over 20 sensors, set **Per page** to 10 and **Seconds per page** to 3: ten at a time, for 3 seconds each. Blank fits as many as it can again. Type a letter in either and Save: the field says why it isn't saved. The same letter in **Seconds per page** on the Handheld Monitor's dashboard, then **Sensors and graphs**: the window stays.
23. **Over 50 sensors,** with a second player, on a server and in a hosted game. Both see every sensor, and nothing twice when the order changes. With **Alarms first** off and the last sensor in alarm, the frame is red from far away too.
24. **Opened later.** Start in single player with a screen of steady readings, then open the session: the player who joins sees the same rows.
25. **Hyperstorage tank.** A monitor on one shows how full it is, the fluid, and the gain or loss while it fills.
26. **Ribs.** Inline Monitors on the sides of a few machines stand in front of ribs and pipes. Ones placed before stay where they were.
27. **Teleporters.** Name an Item Teleporter, give it a route and put a monitor on it. It shows items a minute, "item, your name" and the channel and route. Rename it, change the route, pause the route: the monitor follows within a second or two. Set it to show Contents.
28. **Hyperspawner and Hyperdepot.** A monitor on a spawner, a sink, a Depot Port and a Hyper Uploader each show a rate.
29. **Names first.** Every display and row starts with the machine ("Item Spawner", "Constructor"), with the item under it, and no name is cut off, in German and Russian too. A spawner with nothing chosen says "Nothing chosen", one without a belt "Not connected", a machine without ingredients "Nothing coming in" and one with a full output "Output blocked".
30. **Buildings that make nothing.** A monitor on a Personnel Teleporter, a Teleporter Hub, a train station and a jump pad shows its name big, its network's icon if it has one, and "Ready" or "No power" under it, in all three looks. Power used is a choice. A truck station and a freight platform show what is in them.

Worth a screenshot if off: display too bright, dark, blurred or mirrored; text cut off; a model floating or sunk in.
