"""Builds Hypermonitors' models and their build menu icons. Headless Blender 4.3:

    blender -b --factory-startup --python scripts/make-models.py [-- preview-dir [model ...]]

Output: assets/SM_Hypermonitors*.obj and assets/models.json (imported by make-assets.py), assets/T_HypermonitorsLight*.png
and assets/icons/. With preview-dir it writes previews there instead of the icons, on the game's belt and pipe where those
are exported (Coffee Stain's, in Hyperbelt's and Hyperpipes' vanilla/, kept out of git). Authoring only: the OBJs are
committed, so a build needs none of this. It needs the shared parts kit (../tools/blender-parts, in the satisfactory folder).

Everything is built in the axes and sizes of docs/design.md (cm, Unreal's: a display faces +Y) and mirrored in Y at the end,
because Unreal's OBJ import mirrors it back. Slots: "factory" (the game's shared factory material, by its atlas cells) and
"light" (the status light).
"""
import json
import math
import os
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "tools/blender-parts"))
from parts import *  # noqa: E402,F403

# The status light, sRGB: make-assets.py reads the same list from models.json. Off is dim, not black, so it still reads as a light.
LIGHTS = {"Good": (70, 255, 90), "Warn": (255, 170, 30), "Bad": (255, 60, 45), "Off": (60, 70, 80)}
WIDTH, HEIGHT = 140, 70  # a monitor's display
RIM = 10  # a screen's frame round its display, so the display is 20 smaller each way than the screen


def meshes():
    return [o for o in bpy.data.objects if o.type == "MESH"]


def prism(points, low, high, cell, axis=0, bevel=1.0, hole=None):
    """A flat outline pushed from low to high along axis. The outline is in the two other axes, in order: (y, z) for 0,
    (x, z) for 1, (x, y) for 2. hole: an inner outline with as many points, which makes it a frame."""
    def at(p, d):
        return Vector((d, p[0], p[1]) if axis == 0 else (p[0], d, p[1]) if axis == 1 else (p[0], p[1], d))
    bm = bmesh.new()
    n = len(points)
    if hole:
        loops = [[bm.verts.new(at(p, d)) for p in line] for line, d in ((points, low), (points, high), (hole, high), (hole, low))]
        for a, b in zip(loops, loops[1:] + loops[:1]):
            for i in range(n):
                bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    else:
        ends = [[bm.verts.new(at(p, d)) for p in points] for d in (low, high)]
        for end in ends:
            bm.faces.new(end)
        for i in range(n):
            bm.faces.new((ends[0][i], ends[0][(i + 1) % n], ends[1][(i + 1) % n], ends[1][i]))
    return add(bm, cell, bevel=bevel)


def cut(x, z, width, height, corner):
    """A rectangle with its corners cut off, as (x, z) points round (x, z)."""
    w, h = width / 2, height / 2
    return [(x + a, z + b) for a, b in ((-w, -h + corner), (-w + corner, -h), (w - corner, -h), (w, -h + corner),
                                        (w, h - corner), (w - corner, h), (-w + corner, h), (-w, h - corner))]


def turned(objects, matrix):
    for obj in objects:
        obj.data.transform(matrix)
    return objects


def bolt(at, facing, radius=2.4, height=1.6):
    """A hex bolt head on a washer, standing on at along facing."""
    place = Matrix.Translation(at) @ Vector(facing).to_track_quat("Z", "Y").to_matrix().to_4x4()
    turned([lathe(0, 0, [(0, -.5), (radius * 1.5, -.5), (radius * 1.5, .5), (0, .5)], "steel", 12, False),
            lathe(0, 0, [(0, 0), (radius, 0), (radius, height), (0, height)], "chrome", 6, False)], place)


def rod(a, b, radius, cell, sides=12):
    a, b = Vector(a), Vector(b)
    length = (b - a).length
    place = Matrix.Translation(a) @ (b - a).to_track_quat("Z", "Y").to_matrix().to_4x4()
    turned([lathe(0, 0, [(0, 0), (radius, 0), (radius, length), (0, length)], cell, sides)], place)


def display(y, z, back):
    """A monitor's display face in its housing, its middle at (0, y, z) facing +Y, the housing reaching back to back. The
    face is dark steel 1 cm behind y; the live display is drawn just in front of y (docs/design.md)."""
    before = set(meshes())
    w, h = WIDTH, HEIGHT
    box((0, y - 2, z), (w + 6, 2, h + 6), "steel", 0)
    box((0, (y - 3 + back) / 2, z), (w + 8, y - 3 - back, h + 8), "secondary", 2)
    prism(cut(0, z, w + 20, h + 20, 9), max(back, y - 10), y + 3, "primary", 1, 1.6, cut(0, z, w + 1, h + 1, .6))
    prism(cut(0, z, w + 6, h + 6, 4), y + 2, y + 3.8, "steel", 1, .5, cut(0, z, w + .2, h + .2, .6))  # a dark lip round the display
    for side in (-1, 1):  # the status light: a strip along the top and bottom of the frame, and one down each end
        box((0, y + 3.2, z + side * (h / 2 + 6.5)), (w * .62, 1.6, 3), "glow", .4)
        box((side * (w / 2 + 10), y - 3, z), (1.8, 5, h * .5), "glow", .4)
        for end in (-1, 1):  # vents in the ends, above and below the light
            for i in range(3):
                box((side * (w / 2 + 10), y - 3, z + end * (h * .3 + i * 4)), (1.4, 7, 1.8), "steel", 0)
            bolt((side * (w / 2 + 3.5), y + 3.4, z + end * (h / 2 + 4.5)), (0, 1, 0), 1.7, 1.2)
    return [o for o in meshes() if o not in before]


HALF_TURN = Matrix.Rotation(math.pi, 4, "Z")


def two_displays(y, z, back):
    display(y, z, back)
    turned(display(y, z, back), HALF_TURN)


def panel_belt():
    """An arch over the belt, with a scanner in its beam and a display hung on each side. Nothing between the legs below z
    112, so what the belt carries (100 cm at most, on a top at z 10) passes."""
    two_displays(118, 60, 101)
    outer = [(-107, -16), (-107, 116), (-90, 136), (90, 136), (107, 116), (107, -16)]
    inner = [(-96, -16), (-96, 105), (-86, 116), (86, 116), (96, 105), (96, -16)]
    # Closed at the feet: the frame's last side runs along z -16, no thicker than a line.
    prism(outer, -12, 12, "steel", 0, 1.4, inner)
    for side in (-1, 1):
        # Orange shoulders over the arch's corners.
        prism([(side * y, z) for y, z in ((109, 92), (109, 117), (91, 138.5), (66, 138.5), (66, 134), (88, 134), (104, 115), (104, 92))],
              -15, 15, "primary", 0, 1.2)
        bolt((0, side * 74, 138.5), (0, 0, 1), 3)
        # The feet: a shoe against the belt's rail and a toe under it.
        box((0, side * 98, -4), (44, 15, 26), "secondary", 2)
        box((0, side * 92, -17), (34, 24, 5), "steel", 1)
        for x in (-16, 16):
            bolt((x, side * 105.5, 2), (0, side, 0), 2.6)
            rod((x, side * 100, 9), (x * 1.6, side * 104, 26), 2.2, "chrome")  # struts up to the housing
        rod((9, side * 94, -8), (9, side * 94, 104), 1.6, "rubber")  # the cable to the scanner
        for x in (-46, 46):  # ribs across the housing's back, which faces the belt
            box((x, side * 100.5, 60), (34, 2.4, 62), "steel", .8)
            for i in range(-2, 3):
                box((x, side * 99, 60 + i * 10), (26, 1.6, 4), "rubber", 0)
    # The scanner: a housing in the beam and its light bar looking down.
    box((0, 0, 126), (36, 112, 19), "secondary", 3)
    box((0, 0, 136.5), (24, 84, 4), "steel", 1)
    for i in range(-3, 4):
        box((0, i * 11, 138.6), (18, 5, 1.6), "rubber", .3)
    for x in (-13, 13):  # rails either side of the light bar
        box((x, 0, 115.5), (6, 108, 4), "steel", .8)
    box((0, 0, 115), (10, 100, 4), "glow", .8)
    for x in (-1, 1):
        box((x * 18.2, 0, 127), (1.4, 78, 4), "glow", .4)
        for y in (-48, 48):
            bolt((x * 18, y, 127), (x, 0, 0), 2.2)


def panel_pipe():
    """A two-part clamp round the pipe (radius 75 to 80), bolted at its sides, with the displays on a post on top."""
    lie = Matrix.Rotation(math.pi / 2, 4, "Y")
    turned([ring(0, 0, 77, 87, -19, 19, "steel", 48, 1.5), ring(0, 0, 84, 91, -11, 11, "secondary", 48, 2),
            ring(0, 0, 84, 89, -16, -13, "glow", 48, .5), ring(0, 0, 84, 89, 13, 16, "glow", 48, .5)], lie)
    for side in (-1, 1):
        for z in (-1, 1):  # the halves' flanges
            box((0, side * 96, z * 6), (38, 22, 8), "primary", 1.4)
            for x in (-11, 11):
                bolt((x, side * 99, z * 10), (0, 0, z), 3.4, 3)
        for x in (-11, 11):
            rod((x, side * 99, -10), (x, side * 99, 10), 2, "chrome")
    prism([(-34, 79), (34, 79), (30, 92), (19, 104), (-19, 104), (-30, 92)], -14, 14, "primary", 1, 1.6)
    for side in (-1, 1):
        box((0, side * 14.4, 93), (22, 1.4, 5), "glow", .4)
        for x in (-22, 22):
            bolt((x, side * 14, 88), (0, side, 0), 2)
    box((0, 0, 105), (30, 13, 8), "steel", 1)
    two_displays(8, 145, 0)


def panel_wall():
    """One display flat on a wall, in a bracket with a cable box under it."""
    display(12, 0, 2)
    box((0, 1.5, 0), (WIDTH + 34, 3, 40), "steel", .8)
    for x in (-1, 1):
        for z in (-12, 12):
            bolt((x * (WIDTH / 2 + 13.5), 3, z), (0, 1, 0), 2)
    box((0, 6, -52), (46, 12, 16), "secondary", 2)
    box((0, 12.2, -52), (26, 1.4, 4), "glow", .4)
    for x in (-18, 18):
        bolt((x, 12, -52), (0, 1, 0), 1.8)
    for x in (-10, 0, 10):
        rod((x, 5, -59), (x, 5, -66), 2, "chrome")


def panel_stand():
    """Displays both ways on a post, for on top of a machine or a floor."""
    prism([(-30, -26), (30, -26), (40, -16), (40, 16), (30, 26), (-30, 26), (-40, 16), (-40, -16)], 0, 4, "steel", 2, 1)
    for x in (-31, 31):
        for y in (-16, 16):
            bolt((x, y, 4), (0, 0, 1), 3, 2.4)
    prism([(-24, 4), (24, 4), (15, 18), (-15, 18)], -15, 15, "primary", 1, 1.6)
    prism([(-12, 16), (12, 16), (10, 80), (-10, 80)], -8, 8, "secondary", 1, 1.6)
    for side in (-1, 1):
        box((0, side * 8.2, 47), (4, 1.6, 42), "glow", .4)
        prism([(side * 9, 74), (side * 36, 79), (side * 36, 83), (side * 9, 83)], -5, 5, "steel", 1, .8)  # arms under the housing
        rod((side * 14.5, 0, 16), (side * 12, 0, 78), 1.7, "rubber" if side > 0 else "chrome")
    two_displays(8, 120, 0)


def sensor():
    """A puck about 30 cm across and 35 high: a foot, a body, the status light all round it, a cap and an antenna."""
    lathe(0, 0, [(0, 0), (15, 0), (15, 2.6), (14, 3.6), (0, 3.6)], "steel", 32)
    lathe(0, 0, [(0, 3), (13, 3), (13, 5), (12, 6.5), (12, 11), (0, 11)], "primary", 32)
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        x, y = math.cos(a), math.sin(a)
        box((12.4 * x, 12.4 * y, 7.4), (4, 7, 9), "secondary", .8, a)
        bolt((13.4 * x, 13.4 * y, 3.4), (0, 0, 1), 1.1, .9)
    ring(0, 0, 8, 12.6, 11, 12.4, "steel", 32, .4)
    lathe(0, 0, [(0, 12), (11.6, 12), (11.6, 17), (0, 17)], "glow", 32)
    ring(0, 0, 8, 12.6, 16.6, 18.2, "steel", 32, .4)
    lathe(0, 0, [(0, 22.4), (5, 22), (9, 20.6), (11.4, 18.2), (0, 18.2)], "secondary", 32)
    lathe(0, 0, [(0, 23.6), (3.4, 23.2), (4.2, 21.5), (0, 21.5)], "glow", 24)
    # Off to one side, so the sensor has a front.
    lathe(-7.4, 0, [(0, 25), (1.5, 24.4), (2, 19), (0, 19)], "steel", 12)
    rod((-7.4, 0, 24), (-7.4, 0, 33), .6, "chrome", 8)
    lathe(-7.4, 0, [(0, 35), (.9, 34.6), (1.2, 33.6), (.9, 32.4), (0, 32.2)], "glow", 12)


def screen(width, height):
    """The frame, flat on a wall: all of it in front of y 0. The display's face is dark steel at y 13, the live display
    (width and height less 2 x RIM) is drawn at y 14.5, and the frame's front is y 17."""
    inside = width - 2 * RIM, height - 2 * RIM
    # The corner armour's size: 1 on the 3 and 4 m high ones, less where they would meet, more on the giants.
    c = max(.55, min(1, height / 300)) if height <= 400 else height / 400
    box((0, 7.5, 0), (width - 14, 9, height - 14), "secondary", 1.5)
    panels = round(width / 130)
    for i in range(panels):  # plates and vents on the back, for when it stands on legs; none of it behind y 0
        x = (i + .5 - panels / 2) * (width - 40) / panels
        box((x, 2.5, 0), ((width - 40) / panels - 10, 3, height - 44), "grey", 1.2)
        for j in range(-3, 4) if height > 200 else ():
            box((x, .9, height * .3 + j * 8), ((width - 40) / panels - 50, 1.6, 4), "rubber", 0)
    box((0, 12, 0), (inside[0] + 4, 2, inside[1] + 4), "steel", 0)
    prism(cut(0, 0, width, height, 16), 3, 17, "secondary", 1, 1.6, cut(0, 0, inside[0] + 1, inside[1] + 1, .6))
    prism(cut(0, 0, inside[0] + 5, inside[1] + 5, 3), 16, 18, "steel", 1, .5, cut(0, 0, *inside, .6))
    w, h = width / 2, height / 2
    for x in (-1, 1):
        for z in (-1, 1):  # orange armour on the corners
            corner = [(w + 1.5, h - 62 * c), (w + 1.5, h - 15), (w - 15, h + 1.5), (w - 78 * c, h + 1.5), (w - 66 * c, h - RIM + 1.5), (w - RIM + 1.5, h - RIM + 1.5),
                      (w - RIM + 1.5, h - 50 * c)]
            prism([(x * a, z * b) for a, b in corner], 1.5, 19, "primary", 1, 1.4)
            bolt((x * (w - 5), 19, z * (h - 34 * c)), (0, 1, 0), 2.6, 1.8)
            bolt((x * (w - 50 * c), 19, z * (h - 5)), (0, 1, 0), 2.6, 1.8)
    for z in (-1, 1):  # the status light, along the top and bottom
        box((0, 17.3, z * (h - RIM / 2 + .6)), (width - 156 * c - 54, 1.6, 3.4), "glow", .4)
    for x in (-1, 1):  # and up the sides
        if height > 200:
            box((x * (w - RIM / 2 + .6), 17.3, 0), (3.4, 1.6, height - 124 * c - 36), "glow", .4)
        for i in range(-4, 5):  # vents in the sides
            box((x * w, 9, i * 9), (2, 9, 4), "rubber", 0)
    # The cable box in the middle of the bottom, and lifting eyes on top.
    box((0, 8, -h - 3), (70, 14, 9), "steel", 1.4)
    for x in (-22, 0, 22):
        rod((x, 8, -h - 7), (x, 8, -h - 12), 3, "chrome")
    for x in (-1, 1):
        turned([ring(0, 0, 3.4, 6.4, -2, 2, "chrome", 16, .8)], Matrix.Translation((x * width * .3, 9, h + 5)) @ Matrix.Rotation(math.pi / 2, 4, "X"))


def screen_legs(height, posts, s=1.):
    """Posts behind the frame (y below 0) down to the floor, 60 cm under it, with the cables between them. s: how much stouter."""
    floor, h = -(height / 2 + 60), height / 2
    for x in posts:
        box((x, -.5 - 8.5 * s, (floor + h * .55) / 2), (20 * s, 17 * s, h * .55 - floor), "secondary", 2)
        box((x, 0, floor + 2.5), (56 * s, 104 * s, 5), "steel", 1.2)
        for side in (-1, 1):  # gussets fore and aft, orange
            prism([(-9 + side * 8, floor + 5), (side * 46 * s, floor + 5), (side * 46 * s, floor + 9), (-9 + side * 8, floor + 46)], x - 4 * s, x + 4 * s, "primary", 0, 1)
            for y in (-1, 1):
                bolt((x + side * 21 * s, y * 42 * s, floor + 5), (0, 0, 1), 3.4 * s, 2.6)
        prism([(x - 15 * s, floor + 5), (x + 15 * s, floor + 5), (x + 12 * s, floor + 26), (x - 12 * s, floor + 26)], -.5 - 19.5 * s, 2, "primary", 1, 1.6)
        box((x, -.2, floor + 40), (5 * s, 1.6, 22), "glow", .4)
        for z in (-h * .6, -h * .1, h * .4):  # clamps to the frame
            box((x, -6, z), (44 * s, 8, 12 * s), "steel", 1.4)
            for side in (-1, 1):
                bolt((x + side * 16 * s, -10, z), (0, -1, 0), 2.6 * s)
    for z in (floor + 34, -h * .35, h * .35):
        box(((posts[0] + posts[-1]) / 2, -.5 - 10.5 * s, z), (posts[-1] - posts[0] - 18, 9 * s, 10 * s), "steel", 1.2)
    # Cables from the frame's box down to one on the floor.
    box((0, -2, floor + 10), (64, 30, 20), "secondary", 2)
    box((0, 13.2, floor + 12), (36, 1.4, 4), "glow", .4)
    for x in (-22, 0, 22):
        rod((x, 8, -h - 11), (x * .8, 2, floor + 19), 2.6, "rubber")


# Name after SM_Hypermonitors: the parts, and simple collision (centre, size) for the build gun, the Use key and the player.
# None for the arch's beam: players ride belts, and it would sweep them off.
PANEL_BOX = (WIDTH + 20, HEIGHT + 20)


def legs_boxes(height, posts, s=1.):
    floor = -(height / 2 + 60)
    return [((x, -.5 - 8.5 * s, (floor + height * .275) / 2), (20 * s, 17 * s, height * .275 - floor)) for x in posts] \
        + [((x, 0, floor + 2.5), (56 * s, 104 * s, 5)) for x in posts]


# Width, height, posts and their stoutness, and the columns and rows of the previews.
SCREENS = {"Screen": (400, 300, (-130, 130), 1., 1, 9), "ScreenLarge": (800, 400, (-290, 290), 1., 2, 12), "ScreenHuge": (1600, 800, (-640, -215, 215, 640), 1.5, 3, 14),
           "ScreenGiant": (3200, 1600, (-1350, -810, -270, 270, 810, 1350), 2.5, 3, 14), "ScreenStrip": (800, 100, (-290, 290), 1., 3, 2)}
MODELS = {
    "PanelBelt": (panel_belt, [((0, s * 111, 60), (PANEL_BOX[0], 22, PANEL_BOX[1])) for s in (-1, 1)]
                  + [((0, s * 101, 0), (44, 12, 40)) for s in (-1, 1)]),
    "PanelPipe": (panel_pipe, [((0, 0, 145), (PANEL_BOX[0], 22, PANEL_BOX[1])), ((0, 0, 91), (68, 28, 26))]),
    "PanelWall": (panel_wall, [((0, 7.5, 0), (PANEL_BOX[0], 15, PANEL_BOX[1]))]),
    "PanelStand": (panel_stand, [((0, 0, 120), (PANEL_BOX[0], 22, PANEL_BOX[1])), ((0, 0, 40), (30, 18, 72)), ((0, 0, 2), (80, 52, 4))]),
    "Sensor": (sensor, [((0, 0, 11.5), (28, 28, 23))]),
}
for _name, (_w, _h, _posts, _s, *_) in SCREENS.items():
    MODELS[_name] = (lambda w=_w, h=_h: screen(w, h), [((0, 9.5, 0), (_w + 3, 19, _h + 3))])
    MODELS[_name + "Legs"] = (lambda h=_h, posts=_posts, s=_s: screen_legs(h, posts, s), legs_boxes(_h, _posts, _s))


def build(name):
    """The model in Blender's axes, mirrored from Unreal's: what is +Y in the design faces the viewer at -Y."""
    before = set(meshes())
    MODELS[name][0]()
    ours = [o for o in meshes() if o not in before]
    for obj in ours:
        obj.data.transform(Matrix.Diagonal((1, -1, 1, 1)))
        obj.data.flip_normals()
    return ours


# --- What the displays show in renders: letters and bars, never exported ---------------------------------------------------
FONT_FILE = ROOT.parent / "teleportlogistics/assets/vendor/OpenSans/OpenSans-Bold.ttf"
INK = {"text": (.80, .80, .80), "dim": (.33, .33, .35), "good": (.06, .85, .12), "warn": (1, .38, .02), "bad": (1, .05, .03), "track": (.045, .045, .05),
       "back": (.006, .007, .009)}


def ink(name):
    material = bpy.data.materials.get("ink_" + name) or bpy.data.materials.new("ink_" + name)
    material.use_nodes = True
    shader = material.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (0, 0, 0, 1)
    shader.inputs["Emission Color"].default_value = (*INK[name], 1)
    shader.inputs["Emission Strength"].default_value = .9
    return material


class Mock:
    """Draws on a display whose middle is at (0, y, z), or on the one that faces the other way."""

    def __init__(self, y, z, width, height, back=False):
        self.place = (Matrix.Rotation(math.pi, 4, "Z") if back else Matrix()) @ Matrix.Translation((0, -y, z)) @ Matrix.Rotation(math.pi / 2, 4, "X")
        self.objects, self.layer = [], 0
        self.bar(0, 0, width, height, "back")

    def link(self, obj, x, y, colour):
        self.layer += .05
        obj.data.materials.append(ink(colour))
        obj.matrix_world = self.place @ Matrix.Translation((x, y, self.layer))
        bpy.context.scene.collection.objects.link(obj)
        self.objects.append(obj)

    def bar(self, x, y, width, height, colour):
        mesh = bpy.data.meshes.new("mock")
        mesh.from_pydata([(-width / 2, -height / 2, 0), (width / 2, -height / 2, 0), (width / 2, height / 2, 0), (-width / 2, height / 2, 0)], [], [(0, 1, 2, 3)])
        self.link(bpy.data.objects.new("mock", mesh), x, y, colour)

    def text(self, x, y, size, words, colour="text", align="LEFT"):
        curve = bpy.data.curves.new("mock", "FONT")
        curve.body, curve.size, curve.align_x, curve.align_y = words, size, align, "CENTER"
        if FONT_FILE.exists():
            curve.font = bpy.data.fonts.load(str(FONT_FILE), check_existing=True)
        self.link(bpy.data.objects.new("mock", curve), x, y, colour)


def mock_reading(y, z, back=False, name="Iron Plate, Belt Mk.5", value="720", unit="items/min", share=.92, colour="good"):
    m = Mock(y, z, WIDTH, HEIGHT, back)
    m.text(-64, 25, 9.5, name, "dim")
    m.text(-64, 2, 36, value)
    m.text(64, -3, 13, unit, "dim", "RIGHT")
    m.bar(0, -26, 128, 7, "track")
    m.bar(-64 * (1 - share), -26, 128 * share, 7, colour)
    return m.objects


# Bar colours as HypermonitorsStyle.h's BarColor: green from 90%, red in alarm, else orange; the grid is green until 90%.
ROWS = (("Iron Ingots", "1,140 /min", .95, "good"), ("Copper Sheet", "300 /min", .62, "warn"), ("Coal plant 1", "600 MW", 1, "good"),
        ("Fuel line", "480 m\u00b3/min", .8, "warn"), ("Steel Beam", "45 /min", 1, "good"), ("Water tower", "310 / 400 m\u00b3", .78, "warn"),
        ("Main grid", "1,820 MW", .7, "good"), ("Wire", "270 /min", 1, "good"), ("Rubber buffer", "1,200 / 2,400", .5, "warn"))


def mock_screen(width, height, columns, rows):
    w, h = width - 2 * RIM, height - 2 * RIM
    m = Mock(14.5, 0, w, h)
    m.text(-w / 2 + 12, h / 2 - 19, 23, "Main factory")
    m.bar(0, h / 2 - 37, w - 24, 2.2, "warn")
    step, wide = (h - 48) / rows, (w - 12) / columns
    size = step * .5
    for i in range(columns * rows):
        name, value, share, colour = ROWS[(i * 4 + i // 9) % 9 if columns > 1 else i % 9]
        left, y = -w / 2 + 12 + (i // rows) * wide, h / 2 - 41 - step * (i % rows + .5)
        inner = wide - 14
        m.bar(left + size * .22, y + step * .12, size * .44, size * .44, "good")  # the status light
        m.text(left + size * .8, y + step * .12, size, name)
        m.text(left + inner, y + step * .12, size, value, "text" if colour != "bad" else "bad", "RIGHT")
        m.bar(left + inner / 2, y - step * .33, inner, step * .11, "track")
        m.bar(left + inner * share / 2, y - step * .33, inner * share, step * .11, colour)
    return m.objects


def mock_board(width, height, tiles):
    """A Board: (column, row, columns, rows, name, value, share, colour) on a 12 x 6 grid; a heading has no value."""
    w, h = width - 2 * RIM, height - 2 * RIM
    m, down = Mock(14.5, 0, w, h), 1 if height < 200 else 6
    for x, y, wide, high, name, value, share, colour in tiles:
        tw, th = w / 12 * wide - h * .016, h / down * high - h * .016
        cx, cy = -w / 2 + w / 12 * (x + wide / 2), h / 2 - h / down * (y + high / 2)
        if not value:
            m.text(cx - tw / 2 + th * .08, cy - th * .05, th * .62, name)
            m.bar(cx, cy - th * .46, tw, th * .06, "warn")
            continue
        edge = h * .006
        for sx, sy, bw, bh in ((0, th / 2, tw, edge), (0, -th / 2, tw, edge), (tw / 2, 0, edge, th), (-tw / 2, 0, edge, th)):
            m.bar(cx + sx, cy + sy, bw, bh, "track" if colour != "bad" else "bad")
        size, inner = min(th, tw * .55), tw * .88
        m.text(cx - inner / 2, cy + th * .33, size * .17, name)
        m.text(cx - inner / 2, cy, size * .4, value, "bad" if colour == "bad" else "text")
        m.bar(cx, cy - th * .34, inner, size * .09, "track")
        m.bar(cx - inner * (1 - share) / 2, cy - th * .34, inner * share, size * .09, colour)
    return m.objects


BOARD = ((0, 0, 6, 1, "Power", "", 0, ""), (6, 0, 6, 1, "Iron", "", 0, ""), (0, 1, 4, 3, "Main grid", "1,820", .7, "good"), (4, 1, 2, 3, "Coal", "600", 1, "good"),
         (6, 1, 6, 3, "Iron Ingots", "1,140", .9, "good"), (0, 4, 3, 2, "Fuel line", "480", .8, "warn"), (3, 4, 3, 2, "Water", "310", .78, "warn"),
         (6, 4, 3, 2, "Wire", "86", .11, "bad"), (9, 4, 3, 2, "Plates", "3,120", .65, "warn"))
STRIP = ((0, 0, 4, 1, "Iron Ingots", "1,140", .9, "good"), (4, 0, 4, 1, "Wire", "86", .11, "bad"), (8, 0, 4, 1, "Fuel line", "480", .8, "warn"))


# --- Renders --------------------------------------------------------------------------------------------------------------
def start():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def look(ours, light="Good"):
    # With the game's grunge where Hypermachines' export of it is there, as on the sister mods' icons.
    exports = ROOT.parent / "hypermachines/vanilla/Exports/FactoryGame/Content/FactoryGame"
    factory, glow = game_material("factory_look", exports=exports if exports.exists() else None), game_material("glow_look", glow=linear(LIGHTS[light]))
    shader = glow.node_tree.nodes["Principled BSDF"]  # the kit's strength of 3 washes out to white
    shader.inputs["Base Color"].default_value, shader.inputs["Emission Strength"].default_value = (0, 0, 0, 1), .9
    for obj in ours:
        obj.data.materials[0] = glow if obj.data.materials[0].name.startswith("glow") else factory


def moved(objects, matrix):
    for obj in objects:
        obj.matrix_world = matrix @ obj.matrix_world
    return objects


def game_mesh(path, colour=(.23, .24, .26)):
    """The game's belt or pipe, a few lengths end to end along X, for the previews."""
    if not path.exists():
        print("No", path, "so no game mesh in this preview")
        return
    for obj in import_game_mesh(path, colour):
        ends = [(obj.matrix_world @ Vector(c)).x for c in obj.bound_box]
        length = max(ends) - min(ends)
        for i in range(math.ceil(700 / length)):
            copy = obj.copy()
            bpy.context.scene.collection.objects.link(copy)
            copy.matrix_world = Matrix.Translation((i * length - 350 - min(ends), 0, 0)) @ obj.matrix_world
        bpy.data.objects.remove(obj, do_unlink=True)


def slab(at, size, colour=(.30, .29, .27)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at)
    obj = bpy.context.object
    obj.scale = size
    grey = bpy.data.materials.new("slab")
    grey.use_nodes = True
    grey.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*colour, 1)
    obj.data.materials.append(grey)
    bpy.context.view_layer.update()


GAME = "FactoryGame/Content/FactoryGame/Buildable/Factory/"


def scene_belt(light="Good"):
    ours = build("PanelBelt")
    look(ours, light)
    mock_reading(118, 60)
    mock_reading(118, 60, True)
    return ours


def preview_belt():
    ours = scene_belt()
    game_mesh(ROOT.parent / "hyperbelt/vanilla/SM_ConveyorBelt_Mk6.glb")
    slab((60, 0, 60), (60, 60, 100), (.4, .12, .04))  # the tallest thing a belt carries
    return ours


def preview_pipe():
    ours = build("PanelPipe")
    look(ours)
    mock_reading(8, 145, False, "Fuel line", "480", "m\u00b3/min", .8, "warn")
    mock_reading(8, 145, True, "Fuel line", "480", "m\u00b3/min", .8, "warn")
    game_mesh(ROOT.parent / "hyperpipes/vanilla/Exports" / GAME / "Pipeline/Mesh/SM_Pipe.glb")
    return ours


def preview_wall():
    ours = build("PanelWall")
    look(ours, "Warn")
    mock_reading(12, 0, False, "Coal, Coal Generator", "45", "MW", .6, "warn")
    slab((0, 10, 0), (300, 20, 200))
    return ours


def preview_stand():
    ours = build("PanelStand")
    look(ours, "Bad")
    mock_reading(8, 120, False, "Steel Beam, Foundry", "0", "items/min", .03, "bad")
    mock_reading(8, 120, True, "Steel Beam, Foundry", "0", "items/min", .03, "bad")
    slab((0, 0, -10), (260, 260, 20))
    return ours


def preview_sensor():
    ours = []
    for i, light in enumerate(LIGHTS):
        one = build("Sensor")
        look(one, light)
        ours += moved(one, Matrix.Translation((i * 42 - 63, 0, 0)))
    slab((0, 0, -5), (190, 60, 10))
    return ours


def preview_screen(name, width, height, columns, rows, legs):
    ours = build(name)
    if legs:
        ours += build(name + "Legs")
        slab((0, 0, -(height / 2 + 70)), (width + 300, 500, 20))
    else:
        slab((0, 10, 0), (width + 120, 20, height + 80))
    look(ours)
    mock_screen(width, height, columns, rows)
    return ours


FRONT, BACK = (.45, -1, .35), (-.6, 1, .4)
PREVIEWS = {
    "PanelBelt": (preview_belt, (FRONT, (.9, -.6, .5), (1, -.1, .12), (.2, -1, -.35)), 1.5),
    "PanelPipe": (preview_pipe, (FRONT, (.9, -.5, .3), (.3, -1, -.3)), 1.5),
    "PanelWall": (preview_wall, (FRONT, (-.8, -1, -.3)), 1.4),
    "PanelStand": (preview_stand, (FRONT, (1, -.3, .3)), 1.5),
    "Sensor": (preview_sensor, ((.2, -1, .45), (.6, -.7, .9)), 1.1),
}
for _name, (_w, _h, _, _, _columns, _rows) in SCREENS.items():
    PREVIEWS[_name] = (lambda a_=(_name, _w, _h, _columns, _rows, False): preview_screen(*a_), (FRONT, (.05, -1, .02)), 1.25)
    PREVIEWS[_name + "Legs"] = (lambda a_=(_name, _w, _h, _columns, _rows, True): preview_screen(*a_), (FRONT, BACK), 1.3)


def crop_to(objects, camera, margin=1.04):
    """Slides and backs the camera off until the objects just fill the square."""
    turn = camera.matrix_world.to_quaternion()
    back, half = turn.inverted(), math.tan(math.atan(18 / camera.data.lens)) / margin
    bpy.context.view_layer.update()
    points = [back @ (o.matrix_world @ v.co) for o in objects for v in o.data.vertices]
    # Seen from (x, y, z) every point must satisfy |px - x| <= half * (z - pz), and so for y.
    reach = [[max(sign * p[i] + half * p.z for p in points) for sign in (1, -1)] for i in (0, 1)]
    z = max(sum(pair) for pair in reach) / (2 * half)
    camera.location = turn @ Vector(((reach[0][0] - reach[0][1]) / 2, (reach[1][0] - reach[1][1]) / 2, z))


def page_mount(name, light, reading, height, both=True):
    """A monitor for the page: its mount alone, as nothing of the game's belongs in our pictures."""
    ours = build(name)
    look(ours, light)
    for back in (False, True) if both else (False,):
        mock_reading(*height, back, *reading)
    return ours


def page_sensors():
    """One of each light: running, stopped, alarm, nothing attached."""
    ours = []
    for i, light in enumerate(LIGHTS):
        one = build("Sensor")
        look(one, light)
        ours += moved(one, Matrix.Translation((i * 46 - 69, 0, 0)))
    return ours


def icon(name, make, direction):
    """Transparent, at 1024 for the page and 512 and 256 for the build menu."""
    start()
    ours = make()
    media = ROOT / "docs/media"
    for size, path in ((1024, media / ("render-%s.png" % name.lower())), (512, ROOT / ("assets/icons/T_Hypermonitors%s_512.png" % name)),
                       (256, ROOT / ("assets/icons/T_Hypermonitors%s_256.png" % name))):
        if size == 1024 and name in ("ScreenHuge", "ScreenGiant", "ScreenStrip"):
            continue  # no page or line-up shows these large
        path.parent.mkdir(parents=True, exist_ok=True)
        shot(path, ours, direction, size)


def shot(path, ours, direction, size):
    scene = bpy.context.scene
    # The kit's camera frames by the bounding sphere; an icon should fill its square, so set the scene up small and reframe.
    render_look(path.with_suffix(""), (), size, ours, 1.25, 85, True)
    camera = scene.camera
    camera.rotation_euler = (-Vector(direction)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.view_layer.update()
    crop_to(ours, camera)
    distance = camera.location.length
    camera.data.clip_start, camera.data.clip_end = distance * .4, distance * 2
    scene.eevee.taa_render_samples = 256
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def icon_sensor():
    ours = build("Sensor")
    look(ours)
    return ours


def icon_board(name, legs=True):
    width, height = SCREENS[name][:2]
    ours = build(name) + (build(name + "Legs") if legs else [])
    look(ours)
    mock_board(width, height, BOARD if height > 200 else STRIP)
    return ours


def icon_screen(name, width, height, columns, rows, legs=True):
    ours = build(name) + (build(name + "Legs") if legs else [])
    look(ours)
    mock_screen(width, height, columns, rows)
    return ours


arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
(ROOT / "assets/icons").mkdir(parents=True, exist_ok=True)
made = {}
for name, (_, boxes) in MODELS.items():
    start()
    ours = build(name)
    ours.sort(key=lambda o: o.data.materials[0].name.startswith("glow"))  # the factory slot first
    settle(ours)
    low, high = export(ROOT / "assets" / ("SM_Hypermonitors%s.obj" % name), ours)
    # Back in Unreal's axes.
    made[name] = {"bounds": [[round(v, 2) for v in (low.x, -high.y, low.z)], [round(v, 2) for v in (high.x, -low.y, high.z)]], "boxes": boxes}
    if name == "PanelBelt":  # the design's clearance
        for obj in ours:
            if any(abs(v.co.y) < 85 and 10 < v.co.z < 112 for v in obj.data.vertices):
                raise RuntimeError("A part of the arch is in the way of what the belt carries")
    if name in (*SCREENS, "PanelWall") and made[name]["bounds"][0][1] < -.01:
        raise RuntimeError(name + " reaches into the wall")
(ROOT / "assets/models.json").write_text(json.dumps({"lights": LIGHTS, "models": made}, indent=1) + "\n")
for light, colour in LIGHTS.items():
    for kind, rgba in (("BC", (*colour, 255)), ("Refl", (0, 128, 255, 255)), ("AOMasks", (255, 0, 0, 255)), ("N", (128, 128, 255, 255))):
        flat_texture(ROOT / "assets" / ("T_HypermonitorsLight%s_%s.png" % (light, kind)), rgba)
if arguments:
    folder = Path(arguments[0])
    folder.mkdir(parents=True, exist_ok=True)
    for name in arguments[1:] or PREVIEWS:
        make, directions, distance = PREVIEWS[name]
        start()
        ours = make()
        render_look(folder / name, directions, 900, ours, distance)
else:
    # Fewer rows than in the game, to read at the build menu's 85 px.
    ICONS = {"Monitor": (scene_belt, (.55, -1, .55)), "Sensor": (icon_sensor, (.35, -1, .55)),
             "Screen": (lambda: icon_screen("Screen", 400, 300, 1, 5), (.45, -1, .22)),
             "ScreenLarge": (lambda: icon_screen("ScreenLarge", 800, 400, 2, 5), (.45, -1, .22)),
             "ScreenHuge": (lambda: icon_board("ScreenHuge"), (.45, -1, .22)),
             "ScreenGiant": (lambda: icon_board("ScreenGiant"), (.45, -1, .22)),
             "ScreenStrip": (lambda: icon_board("ScreenStrip", False), (.45, -1, .22))}
    PAGE = {"pipe": (lambda: page_mount("PanelPipe", "Good", ("Fuel line", "480", "m\u00b3/min", .8, "warn"), (8, 145)), (.5, -1, .3)),
            "wall": (lambda: page_mount("PanelWall", "Warn", ("Iron Rod, Constructor", "0", "items/min", 0, "warn"), (12, 0), False), (.5, -1, .3)),
            "stand": (lambda: page_mount("PanelStand", "Bad", ("Steel Ingot, Foundry", "12", "items/min", .27, "bad"), (8, 120)), (.5, -1, .3)),
            "screen-wall": (lambda: icon_screen("Screen", 400, 300, 1, 5, False), (.45, -1, .22)),
            "sensors": (page_sensors, (0, -1, .45))}
    # ICONS=Monitor,pipe renders only those, so several can run side by side.
    wanted = os.environ.get("ICONS", ",".join([*ICONS, *PAGE])).split(",")
    for name in wanted:
        if name in ICONS:
            icon(name, *ICONS[name])
        else:
            make, direction = PAGE[name]
            start()
            shot(ROOT / ("docs/media/render-%s.png" % name), make(), direction, 1024)
