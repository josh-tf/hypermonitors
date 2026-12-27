# Models and icons

All our models are our own work. Those of the buildings are built by `scripts/make-models.py` in the game's factory material. The meshes, light textures, icons and `models.json` (sizes, collision boxes, light colours) are in `assets/`, so a build needs nothing else.

To rebuild them (Blender 4.3, headless; it needs the parts kit in `../tools/blender-parts`, which is not in this repo):

```bash
blender -b --factory-startup --python scripts/make-models.py
```

That also renders the icons, and larger pictures into `docs/media/`, which `node scripts/make-banner.mjs` then makes into the banner, logo and line-ups. `ICONS=Monitor,pipe` in front renders only those. Add `-- <folder>` for previews instead, and the names of models after it for only those (`PanelBelt`, `Screen`...). Previews stand on the game's own belt and pipe when `vanilla/` in the Hyperbelt and Hyperpipes repos has them.

**Axes and sizes** are those of [design.md](design.md). Two more that the code relies on:

- A screen's frame is 10 cm wide, so its live display is 20 cm smaller each way than the screen: 380 x 280 and 780 x 380. The dark face behind it is 13 cm out from the wall and the display is drawn at 14.5.
- The scanner over a belt leaves 112 cm above the belt's centre line and 170 cm across, clear of the tallest items. It has no collision, so you can ride the belt through it.

**Slots.** `factory` is the game's shared factory material, which takes paint. `light` is one of `MI_HypermonitorsLight{Good,Warn,Bad,Off}`, set by the building. They are copies of the Dimensional Depot's material with flat textures and a colour from `LIGHTS` in `make-models.py`.

`make-assets.py` imports everything during a build, makes the smaller LODs, and stops the build if a size, slot or collision box is not what `models.json` says.

**The Handheld Monitor** is its own script, `scripts/make-handheld.sh`, with its own 2048 px textures baked in Cycles into `assets/handheld/`. It takes about a minute and a half and also renders the item's icons and the `render-handheld*.png` pictures in `docs/media/`. Its decals are drawn by `scripts/make-handheld-decals.py`, and its materials are made in `make-assets.py` as children of the Object Scanner's.

The mod's own icon is drawn from `assets/icon128.svg`:

```bash
magick -background none -density 384 assets/icon128.svg -resize 128x128 PNG32:Hypermonitors/Resources/Icon128.png
```
