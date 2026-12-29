"""Models the Handheld Monitor and bakes its textures, to the detail of the game's own hand tools: rounded edges, screws,
paint worn off the corners, dirt in the seams, stickers. Headless Blender 4.3 (Cycles, on the CPU):

    blender -b --factory-startup --python scripts/make-handheld.py -- <work dir> model            the mesh, and <work dir>/handheld.blend
    blender -b --factory-startup --python scripts/make-handheld.py -- <work dir> bake <pass> [px] [samples]    one of PASSES
    blender -b --factory-startup --python scripts/make-handheld.py -- <work dir> look      renders with the baked textures
    blender -b --factory-startup --python scripts/make-handheld.py -- <work dir> icon      the inventory's icons

scripts/make-handheld.sh runs all of it. Output: assets/SM_HypermonitorsHandheld.obj (slots "factory" and "light"), the same
lying down for conveyors (HandheldItem), and assets/handheld/T_HypermonitorsHandheld_<pass>.png, laid out as the game's
Object Scanner's: BC colour; Refl metallic, roughness, light; AOMasks AO and no paint; N normal, green down.

Axes as docs/design.md, cm: the display faces +Y, the hand is at +X. Mirrored in Y, as Unreal's OBJ import mirrors it back.
The hand leaves room for a grip from y -3.6 to 2 below z 1.5; the thumb lies on its front at x 4 to 6.
"""
import math
import random
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

ROOT = Path(__file__).resolve().parents[1]
TOP = next(p for p in ROOT.parents if (p / "tools/blender-parts").exists())  # the satisfactory folder, from a worktree too
OUT = ROOT / "assets/handheld"
PASSES = ("BC", "Refl", "AOMasks", "N")
WIDTH, HEIGHT, MIDDLE = 15, 10, 8.6  # the display, as AHypermonitorsHandheld has it; its face is at y 2.12

# Colour, metallic, roughness; what shows where it is worn, how much of that, and how rough the surface is.
STUFF = {
    "paint": ((.62, .20, .035), .1, .46, (.42, .41, .39), 1., .012),
    "plate": ((.185, .182, .178), .85, .48, (.46, .46, .46), .8, .012),
    "dark": ((.075, .075, .077), .75, .5, (.34, .34, .35), .7, .012),
    "steel": ((.42, .43, .45), 1., .32, (.62, .63, .64), .6, .006),
    "rubber": ((.022, .022, .023), 0., .72, (.055, .055, .055), .5, .02),
    "knurl": ((.022, .022, .023), 0., .7, (.06, .06, .06), .5, .02),
    "red": ((.45, .022, .015), 0., .4, (.55, .12, .09), .4, .004),
    "glass": ((.004, .0045, .005), 0., .2, (.004, .0045, .005), 0., 0.),
    "light": ((.1, .5, .15), 0., .5, (.1, .5, .15), 0., 0.),
}


# --- Shapes ----------------------------------------------------------------------------------------------------------
def solid(bm, stuff, place=None):
    if place:
        bm.transform(place)
    bm.transform(Matrix.Diagonal((1, -1, 1, 1)))
    bm.normal_update()  # or the next line goes by the normals from before the mirror
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(stuff)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(stuff, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def apply(obj, kind, **settings):
    modifier = obj.modifiers.new(kind, kind)
    for name, value in settings.items():
        setattr(modifier, name, value)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=kind)


def carve(obj, *cutters):
    for cutter in cutters:
        apply(obj, "BOOLEAN", object=cutter, operation="DIFFERENCE", solver="EXACT")
        bpy.data.objects.remove(cutter, do_unlink=True)
    return obj


def soften(obj, width=.12, segments=2):
    apply(obj, "BEVEL", width=width, segments=segments, limit_method="ANGLE", angle_limit=math.radians(28), use_clamp_overlap=True, miter_outer="MITER_ARC")
    return obj


def prism(points, low, high, stuff, hole=None):
    """An (x, z) outline from y low to high; hole: an inner outline with as many points."""
    bm = bmesh.new()
    n = len(points)
    lines = ((points, low), (points, high), (hole, high), (hole, low)) if hole else ((points, low), (points, high))
    loops = [[bm.verts.new((x, y, z)) for x, z in line] for line, y in lines]
    for a, b in zip(loops, loops[1:] + loops[:1] if hole else loops[1:]):
        for i in range(n):
            bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    if not hole:
        for loop in loops:
            bm.faces.new(loop)
    return solid(bm, stuff)


def box(at, size, stuff="plate"):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Translation(at) @ Matrix.Diagonal((*size, 1)))
    return solid(bm, stuff)


def rounded(at, size, stuff="plate", corner=.2):
    """A box whose outline, seen from the front, has cut corners."""
    x, y, z = at
    return prism(octo(x, z, size[0], size[2], corner), y - size[1] / 2, y + size[1] / 2, stuff)


def octo(x, z, width, height, corner):
    w, h, c = width / 2, height / 2, corner
    return [(x + a, z + b) for a, b in ((-w, -h + c), (-w + c, -h), (w - c, -h), (w, -h + c), (w, h - c), (w - c, h), (-w + c, h), (-w, h - c))]


def lathe(profile, stuff, sides=20, place=None, ribs=0.):
    """Spins (radius, height) points; ribs: how far every other side is pushed in, for a knurled knob."""
    bm = bmesh.new()
    rings = []
    for radius, z in profile:
        if radius == 0:
            rings.append([bm.verts.new((0, 0, z))] * sides)
        else:
            rings.append([bm.verts.new(((radius - ribs * (i % 2)) * math.cos(i * math.tau / sides), (radius - ribs * (i % 2)) * math.sin(i * math.tau / sides), z)) for i in range(sides)])
    closed = profile[0][0] != 0
    for a, b in zip(rings, rings[1:] + rings[:1] if closed else rings[1:]):
        for i in range(sides):
            corners = list(dict.fromkeys((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i])))
            if len(corners) > 2:
                bm.faces.new(corners)
    return solid(bm, stuff, place)


def on(at, facing):
    return Matrix.Translation(at) @ Vector(facing).to_track_quat("Z", "Y").to_matrix().to_4x4()


FRONT, BACK, UP = (0, 1, 0), (0, -1, 0), (0, 0, 1)


def screw(at, facing, r=.3):
    """A domed head on a washer, with a socket."""
    lathe([(0, .02 * r), (.42 * r, .02 * r), (.5 * r, .5 * r), (.85 * r, .42 * r), (r, .16 * r), (1.02 * r, .12 * r), (1.35 * r, .1 * r), (1.4 * r, -.2), (0, -.2)], "steel", 12, on(at, facing))


def knob(at, facing, r, high, stuff="rubber", sides=36):
    lathe([(0, -.1), (r * 1.25, -.1), (r * 1.25, .1), (r * 1.1, .16), (0, .16)], "steel", 24, on(at, facing))
    lathe([(0, .1), (r, .1), (r, high * .82), (r * .86, high), (0, high)], stuff, sides, on(at, facing), r * .09)
    mark = box((0, 0, 0), (.1 * r, .62 * r, .05), "steel")
    mark.data.transform(Matrix.Diagonal((1, -1, 1, 1)) @ on(at, facing) @ Matrix.Translation((0, r * .42, high)) @ Matrix.Diagonal((1, -1, 1, 1)))


def sticker(obj, name, x, z, width, height, back=False):
    """Prints a decal on the faces of obj that look forward (or back), centred on (x, z)."""
    layer = obj.data.uv_layers.new(name="decal")
    for face in obj.data.polygons:
        faces = face.normal.y * (1 if back else -1) > .95
        for loop in face.loop_indices:
            at = obj.data.vertices[obj.data.loops[loop].vertex_index].co
            layer.data[loop].uv = ((at.x - x) / width * (-1 if back else 1) + .5, (at.z - z) / height + .5) if faces else (-9, -9)
    obj["decal"] = name
    return obj


# --- The model -------------------------------------------------------------------------------------------------------
def handheld():
    z, w, h = MIDDLE, WIDTH, HEIGHT
    # The head: two painted halves with a rubber seam between them.
    front = prism(octo(0, z, 18.4, 13.4, 1.9), .16, 1.75, "paint")
    soften(carve(front, *[box((x, 1.75, z + s * 6.35), (3.6, .5, .22)) for s in (-1, 1) for x in (-3.4, 3.4)]), .2, 3)
    rear = prism(octo(0, z, 18.4, 13.4, 1.9), -2.45, -.16, "paint")
    carve(rear, prism(octo(0, z + .5, 14.6, 9.8, 1.4), -2.9, -2.1, "paint"), *[box((s * 7.9, -2.45, z + i * .55), (.8, .4, .24)) for s in (-1, 1) for i in range(-3, 4)])
    sticker(soften(rear, .22, 3), "hazard", 0, z - 5.5, 9, .9, True)
    prism(octo(0, z, 18, 13, 1.8), -.3, .3, "rubber")
    # Round the display: a bezel with the status light let into it, then a rubber lip.
    bezel = prism(octo(0, z, 17, 12, 1.2), 1.5, 2.72, "paint", octo(0, z, w + .5, h + .5, .3))
    sticker(soften(carve(bezel, rounded((0, 2.7, z + 5.62), (6.6, .7, .46), corner=.1)), .1), "brand", 0, z - 5.63, 5.2, .41)
    soften(prism(octo(0, z, w + .7, h + .7, .4), 1.7, 2.86, "rubber", octo(0, z, w + .04, h + .04, .1)), .07)
    box((0, 1.95, z), (w + .4, .3, h + .4), "glass")
    soften(rounded((0, 2.5, z + 5.62), (6.4, .5, .3), "light", .08), .06)
    for x in (-1, 1):
        for up in (-1, 1):
            screw((x * 7.75, 2.72, z + up * 5.3), FRONT, .24)
            a, b = 9.5, 7.
            corner = [(a, b - 4.1), (a, b - 1.95), (a - 1.95, b), (a - 4.4, b), (a - 4.15, b - .8), (a - 2.25, b - .8), (a - .8, b - 2.25), (a - .8, b - 3.85)]
            bumper = prism([(x * i, z + up * j) for i, j in corner], -2.62, 2.2, "rubber")
            grooves = []
            for i in (-1, 0, 1):  # across the slanted face
                groove = box((0, 0, 0), (.32, 6, .34))
                groove.data.transform(Matrix.Translation((x * (a - .975 + i * .62), 0, z + up * (b - .975 - i * .62))) @ Matrix.Rotation(-x * up * math.pi / 4, 4, "Y"))
                grooves.append(groove)
            soften(carve(bumper, *grooves), .14)
        # A vent plate on each side, over the seam.
        side = box((x * 9.2, -.1, z), (.6, 2.9, 4.9), "plate")
        soften(carve(side, *[box((x * 9.6, -.1, z + i * .62), (.6, 1.9, .3)) for i in range(-2, 3)]), .1)
        for up in (-1, 1):
            screw((x * 9.5, -.1, z + up * 2.05), (x, 0, 0), .2)
    # The back plate: louvres, the light again for whoever stands behind, and the type plate.
    plate = prism(octo(0, z + .5, 14.2, 9.4, 1.3), -2.85, -1.9, "plate")
    carve(plate, *[box((0, -2.85, z + 2.55 - i * .62), (9.6, .5, .3)) for i in range(5)], rounded((0, -2.85, z + 4.05), (6.6, .6, .56), corner=.1), rounded((0, -2.85, z - 2.2), (6.7, .16, 3.2), corner=.2))
    sticker(soften(plate, .12), "plate", 0, z - 2.2, 6.2, 2.85, True)
    soften(rounded((0, -2.75, z + 4.05), (6.4, .5, .38), "light", .08), .06)
    for x in (-1, 1):
        for up in (-3.2, 4.2):
            screw((x * 6.2, -2.85, z + up), BACK, .26)
    # On top: aerial, light, two knobs.
    top = z + 6.7
    deck = rounded((.45, -.15, top), (9.9, 2.7, .5), "plate", .12)
    soften(carve(deck, box((-.3, -.15, top + .25), (4.4, 1.1, .3))), .09)
    soften(box((-.3, -.15, top + .14), (4.2, .9, .3), "light"), .08)
    knob((3.05, -.15, top + .25), UP, .62, 1.05)
    knob((4.65, -.15, top + .25), UP, .48, .8)
    lean = on((-3.75, -.15, top + .1), Vector((-.16, -.04, 1)))
    lathe([(0, 0), (.95, 0), (.95, .5), (.8, .66), (0, .66)], "steel", 6, lean)
    lathe([(0, .5), (.66, .5), (.66, 1.05), (.52, 1.25), (0, 1.25)], "steel", 20, lean)
    lathe([(0, 1.2), (.42, 1.2), (.42, 1.7), (.34, 1.85), (.3, 5.9), (.42, 6.), (.46, 6.3), (.36, 6.65), (0, 6.75)], "rubber", 16, lean)
    lathe([(.3, 2.3), (.5, 2.3), (.54, 2.4), (.54, 2.7), (.5, 2.8), (.3, 2.8)], "light", 16, lean)
    # The neck and the grip: a plated core in a knurled rubber sleeve.
    soften(prism([(-5.6, 2.3), (-4.9, 1.1), (4.9, 1.1), (5.6, 2.3)], -2.9, 1.7, "plate"), .2, 3)  # clear of the head's front, at 1.75
    soften(prism([(-4.6, 1.4), (4.6, 1.4), (4.3, -8), (-4.3, -8)], -2.6, 1.3, "plate"), .25)
    sleeve = prism([(-4.95, .85), (4.95, .85), (4.65, -7.1), (-4.65, -7.1)], -3.45, .75, "knurl")
    soften(sleeve, .9, 4)
    for up, x in ((.62, 5.02), (-6.85, 4.74)):
        soften(prism([(-x, up), (x, up), (x, up - .32), (-x, up - .32)], -3.5, .85, "rubber"), .1)
    panel = prism([(-3.65, .6), (3.65, .6), (3.45, -6.9), (-3.45, -6.9)], 1., 1.62, "dark")
    holes = [lathe([(0, -.4), (.15, -.4), (.15, .4), (0, .4)], "dark", 8, on((-2.65 + i * .46, 1.62, -4.35 - j * .46), FRONT)) for i in range(5) for j in range(5) if (i, j) not in ((0, 0), (4, 0), (0, 4), (4, 4))]
    sticker(soften(carve(panel, *holes, rounded((1.55, 1.62, -.85), (2.7, .3, 1.5), corner=.2)), .1), "keys", 1.5, -4.75, 2.9, 2.32)
    knob((-1.75, 1.6, -1.6), FRONT, 1.05, .62, "rubber", 48)
    soften(rounded((1.55, 1.75, -.85), (2.2, .5, 1.05), "red", .2), .14, 3)
    for x in (.9, 2.2):
        soften(rounded((x, 1.72, -2.45), (.95, .42, .75), "steel", .15), .1)
    for x in (-1, 1):
        screw((x * 3.05, 1.62, .1), FRONT, .19)
        screw((x * 2.95, 1.62, -6.45), FRONT, .19)
    # The foot: the battery, with a latch and an eye for a lanyard.
    foot = prism([(-4.95, -7.35), (4.95, -7.35), (4.75, -9.5), (3.7, -10.5), (-3.7, -10.5), (-4.75, -9.5)], -3.5, 1.85, "paint")
    carve(foot, rounded((0, 1.85, -8.75), (4.2, .6, 1.9), corner=.3), *[box((x * 4.9, -.8, -8.2 - i * .45), (.6, 3.2, .2)) for x in (-1, 1) for i in range(3)])
    sticker(soften(foot, .2, 3), "warning", 0, -8.95, 1.9, 1.7, True)
    soften(rounded((0, 1.65, -8.75), (3.7, .3, 1.5), "plate", .25), .08)
    soften(carve(rounded((0, 1.85, -8.75), (2.4, .4, .8), "steel", .15), *[box((i * .4, 2.05, -8.75), (.16, .2, 1)) for i in range(-2, 3)]), .05)
    for x in (-1, 1):
        screw((x * 3.3, 1.85, -8.75), FRONT, .26)
        screw((x * 3.5, -3.5, -8.75), BACK, .26)
    eye = Matrix.Translation((0, -.8, -10.75)) @ Matrix.Rotation(math.pi / 2, 4, "X")
    lathe([(.45, -.16), (.8, -.2), (.95, 0), (.8, .2), (.45, .16)], "steel", 20, eye)


def drop_hidden(obj):
    """Deletes the faces no one can see, inside other parts, so the texture isn't spent on them."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    tree = BVHTree.FromBMesh(bm)
    rng = random.Random(1)
    ways = [Vector((rng.gauss(0, 1), rng.gauss(0, 1), rng.gauss(0, 1))).normalized() for _ in range(90)]
    hidden = []
    for face in bm.faces:
        middle, normal = face.calc_center_median(), face.normal
        a, b, c = (v.co for v in face.verts)
        spots = [middle] + [v.co.lerp(middle, .1) for v in face.verts]
        for _ in range(min(60, int(face.calc_area() * 12))):  # a big one can show in only one place
            i, j = sorted((rng.random(), rng.random()))
            spots.append(a * i + b * (j - i) + c * (1 - j))
        spots = [spot + normal * .004 for spot in spots]
        if not any(tree.ray_cast(spot, way)[0] is None for way in ways if way.dot(normal) > .05 for spot in spots):
            hidden.append(face)
    bmesh.ops.delete(bm, geom=hidden, context="FACES")
    bm.to_mesh(obj.data)
    bm.free()
    return len(hidden)


def model(work):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    handheld()
    parts = [o for o in bpy.data.objects if o.type == "MESH"]
    for obj in parts:
        obj.data.materials.clear()
        obj.data.materials.append(material(obj.data.name.split(".")[0], obj.get("decal")))
        if "decal" not in obj.data.uv_layers:
            for loop in obj.data.uv_layers.new(name="decal").data:
                loop.uv = (-9, -9)
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = "Handheld"
    gone = drop_hidden(obj)
    for face in obj.data.polygons:
        face.use_smooth = True
    obj.data.set_sharp_from_angle(angle=math.radians(42))
    apply(obj, "WEIGHTED_NORMAL", keep_sharp=True)
    obj.data.uv_layers.active = obj.data.uv_layers.new(name="UVMap")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(64), island_margin=0, area_weight=.2, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(rotate=True, margin_method="ADD", margin=.0008, shape_method="CONVEX")
    bpy.ops.object.mode_set(mode="OBJECT")
    obj.data.uv_layers["UVMap"].active_render = True
    low, high = ([f(v.co[i] for v in obj.data.vertices) for i in range(3)] for f in (min, max))
    uv = obj.data.uv_layers["UVMap"].data
    corners = [[uv[i].uv for i in f.loop_indices] for f in obj.data.polygons]
    used = sum(abs((b - a).cross(c - a)) / 2 for a, b, c in corners)
    print("MODEL", "%.0f%% of the texture used," % (used * 100), len(obj.data.polygons), "triangles,", gone, "hidden ones dropped,", [round(v, 1) for v in low], [round(v, 1) for v in high])
    bpy.ops.wm.save_as_mainfile(filepath=str(work / "handheld.blend"))
    export(obj)


def export(obj):
    """Two slots. The item lies on its back, its middle over the origin."""
    copy = obj.copy()
    copy.data = obj.data.copy()
    bpy.context.collection.objects.link(copy)
    lit = [copy.data.materials[f.material_index].name.startswith("light") for f in copy.data.polygons]
    copy.data.materials.clear()
    for slot in ("factory", "light"):
        copy.data.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))  # a second "light" would export as light.001
    for face, is_lit in zip(copy.data.polygons, lit):
        face.material_index = int(is_lit)
    copy.data.uv_layers.remove(copy.data.uv_layers["decal"])
    bpy.ops.object.select_all(action="DESELECT")
    copy.select_set(True)
    bpy.context.view_layer.objects.active = copy
    for name, place in (("Handheld", Matrix()), ("HandheldItem", Matrix.Translation((0, 0, 3.6)) @ Matrix.Rotation(-math.pi / 2, 4, "X") @ Matrix.Translation((0, 0, -3)))):
        copy.matrix_world = place
        bpy.ops.wm.obj_export(filepath=str(ROOT / "assets" / ("SM_Hypermonitors%s.obj" % name)), export_selected_objects=True, export_materials=True, export_triangulated_mesh=True, forward_axis="Y", up_axis="Z")
    bpy.data.objects.remove(copy, do_unlink=True)


# --- The surface -----------------------------------------------------------------------------------------------------
def material(stuff, decal):
    """Holds one result per pass; bake() plugs the one it wants into an emission shader. "N" comes from the normal input."""
    name = stuff + ("_" + decal if decal else "")
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    colour, metallic, rough, bare, wear, grain = STUFF[stuff]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    nodes.clear()

    def node(kind, inputs=(), **settings):
        n = nodes.new("ShaderNode" + kind)
        for key, value in settings.items():
            setattr(n, key, value)
        for key, value in dict(inputs).items():
            if isinstance(value, bpy.types.NodeSocket):
                links.new(value, n.inputs[key])
            else:
                n.inputs[key].default_value = value
        return n

    def maths(what, a, b=0., c=0.):
        return node("Math", {0: a, 1: b, 2: c}, operation=what).outputs[0]

    def between(value, low, high):
        return node("MapRange", {"Value": value, "From Min": low, "From Max": high}, interpolation_type="SMOOTHSTEP").outputs[0]

    def mix(share, a, b):
        n = node("Mix", {"Factor": share, 6: a, 7: b}, data_type="RGBA")
        return n.outputs[2]

    at = node("TexCoord").outputs["Object"]
    noise = lambda scale, detail=4, **more: node("TexNoise", {"Vector": at, "Scale": scale, "Detail": detail, "Roughness": .62, **more}).outputs["Fac"]
    rgba = lambda c: (*c, 1)
    # Where hands and knocks reach: the outer edges. Where dirt stays: the corners between parts.
    edge = maths("SUBTRACT", 1, node("AmbientOcclusion", {"Distance": .16}, samples=8, inside=True, only_local=True).outputs["AO"])
    broad = maths("SUBTRACT", 1, node("AmbientOcclusion", {"Distance": .55}, samples=8, inside=True, only_local=True).outputs["AO"])
    open_ = node("AmbientOcclusion", {"Distance": 1.1}, samples=8).outputs["AO"]
    patches, fine = noise(.55), noise(3.2, 7)
    worn = between(maths("ADD", maths("MULTIPLY", edge, 1.25), maths("MULTIPLY", maths("SUBTRACT", fine, .5), 1.5)), .50, .62)
    worn = maths("MULTIPLY", worn, between(maths("ADD", patches, maths("MULTIPLY", broad, .25)), .40, .56))
    # Scratches: thin lines of stretched noise, few.
    scratch = lambda turn: between(node("TexNoise", {"Vector": node("Mapping", {"Vector": at, "Rotation": turn, "Scale": (.35, 9, 9)}).outputs[0], "Scale": 1.6, "Detail": 2}).outputs["Fac"], .735, .76)
    worn = maths("MULTIPLY", maths("MAXIMUM", worn, maths("MULTIPLY", maths("MAXIMUM", scratch((.3, .9, .4)), scratch((.2, -.5, 1.2))), .55)), wear)
    dirt = maths("MULTIPLY", between(open_, .82, .30), between(noise(1.7), .25, .7))
    streak = maths("MULTIPLY", between(noise(.9, 5), .52, .75), .22)

    base = mix(maths("MULTIPLY", maths("SUBTRACT", patches, .35), .5), rgba(colour), rgba([c * .72 for c in colour]))
    metal, roughness = metallic, maths("ADD", rough - .1, maths("MULTIPLY", noise(2.4, 5), .22))
    if decal:
        image = node("TexImage", {"Vector": node("UVMap", uv_map="decal").outputs[0]}, image=bpy.data.images.load(str(OUT / ("decal_%s.png" % decal)), check_existing=True), extension="CLIP")
        ink = maths("MULTIPLY", image.outputs["Alpha"], between(maths("ADD", fine, maths("MULTIPLY", patches, .4)), 1.02, .92))
        base = mix(ink, base, image.outputs["Color"])
        metal = maths("MULTIPLY", maths("SUBTRACT", 1, ink), metallic)
    base = mix(worn, base, rgba(bare))
    base = mix(maths("MAXIMUM", maths("MULTIPLY", dirt, .72), streak), base, (.022, .018, .014, 1))
    metal = maths("MULTIPLY", maths("ADD", maths("MULTIPLY", maths("SUBTRACT", 1, worn), metal), maths("MULTIPLY", worn, 1. if metallic > 0 else 0.)), maths("SUBTRACT", 1, maths("MULTIPLY", dirt, .7)))
    roughness = maths("ADD", maths("ADD", roughness, maths("MULTIPLY", dirt, .25)), maths("MULTIPLY", worn, -.1))
    results = {"BC": base, "Refl": node("CombineColor", {0: metal, 1: roughness, 2: 0.}).outputs[0],
               "AOMasks": node("CombineColor", {0: between(open_, .05, .95), 1: 0., 2: 0.}).outputs[0]}

    height = maths("ADD", maths("MULTIPLY", noise(9, 5), grain), maths("MULTIPLY", worn, -.012))
    if stuff == "knurl":  # diamonds, all round the grip
        x, y, z = node("SeparateXYZ", {0: at}).outputs
        round_ = maths("ADD", x, y)
        lines = [maths("ABSOLUTE", maths("SINE", maths("MULTIPLY", maths(way, round_, z), 5.2))) for way in ("ADD", "SUBTRACT")]
        height = maths("ADD", height, maths("MULTIPLY", between(maths("MINIMUM", *lines), .10, .55), .09))
        results["BC"] = mix(between(maths("MINIMUM", *lines), .35, .05), results["BC"], (.008, .008, .008, 1))
    bump = node("Bump", {"Height": height, "Strength": 1., "Distance": 1., "Normal": node("Bevel", {"Radius": .07}, samples=8).outputs[0]})
    shader = node("BsdfDiffuse", {"Normal": bump.outputs[0]})
    glow = node("Emission")
    out = node("OutputMaterial")
    links.new(shader.outputs[0], out.inputs[0])
    for which, socket in results.items():
        node("Mix", {6: socket}, data_type="RGBA", label=which)  # only a place to find it again
    shader.label, glow.label, out.label = "shader", "glow", "out"
    return m


def bake(work, which, pixels=2048, samples=16):
    bpy.ops.wm.open_mainfile(filepath=str(work / "handheld.blend"))
    obj = bpy.data.objects["Handheld"]
    image = bpy.data.images.new(which, pixels, pixels, alpha=False)
    image.colorspace_settings.name = "sRGB" if which == "BC" else "Non-Color"
    for m in obj.data.materials:
        nodes, links = m.node_tree.nodes, m.node_tree.links
        find = {n.label: n for n in nodes if n.label}
        if which != "N":
            links.new(find[which].inputs[6].links[0].from_socket, find["glow"].inputs[0])
            links.new(find["glow"].outputs[0], find["out"].inputs[0])
        target = nodes.new("ShaderNodeTexImage")
        target.image = image
        nodes.active = target
    scene = bpy.context.scene
    scene.render.engine, scene.cycles.device, scene.cycles.samples = "CYCLES", "CPU", samples
    scene.cycles.use_denoising = False
    scene.render.bake.margin = max(4, pixels // 128)
    scene.render.bake.normal_g = "NEG_Y"
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    obj.data.uv_layers.active = obj.data.uv_layers["UVMap"]
    bpy.ops.object.bake(type="NORMAL" if which == "N" else "EMIT")
    image.filepath_raw, image.file_format = str(OUT / ("T_HypermonitorsHandheld_%s.png" % which)), "PNG"
    image.save()


def textured(glow=(.06, .85, .12)):
    """The baked textures as the game's material reads them, for renders."""
    m = bpy.data.materials.new("textured")
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    shader = nodes["Principled BSDF"]

    def texture(which):
        n = nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(str(OUT / ("T_HypermonitorsHandheld_%s.png" % which)), check_existing=True)
        n.image.colorspace_settings.name = "sRGB" if which == "BC" else "Non-Color"
        return n.outputs[0]

    def channels(colour):
        n = nodes.new("ShaderNodeSeparateColor")
        links.new(colour, n.inputs[0])
        return n.outputs
    shade = nodes.new("ShaderNodeMix")
    shade.data_type, shade.blend_type = "RGBA", "MULTIPLY"
    shade.inputs["Factor"].default_value = .8
    links.new(texture("BC"), shade.inputs[6])
    links.new(channels(texture("AOMasks"))[0], shade.inputs[7])
    links.new(shade.outputs[2], shader.inputs["Base Color"])
    metal, rough, _ = channels(texture("Refl"))
    links.new(metal, shader.inputs["Metallic"])
    links.new(rough, shader.inputs["Roughness"])
    red, green, blue = channels(texture("N"))
    up, joined, normal = nodes.new("ShaderNodeInvert"), nodes.new("ShaderNodeCombineColor"), nodes.new("ShaderNodeNormalMap")
    links.new(green, up.inputs[1])
    for i, socket in enumerate((red, up.outputs[0], blue)):
        links.new(socket, joined.inputs[i])
    links.new(joined.outputs[0], normal.inputs[1])
    links.new(normal.outputs[0], shader.inputs["Normal"])
    light = bpy.data.materials.new("lit")
    light.use_nodes = True
    shader = light.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*(c * .3 for c in glow), 1)
    shader.inputs["Emission Color"].default_value, shader.inputs["Emission Strength"].default_value = (*glow, 1), 1.1
    return m, light


def dressed(work, screen_picture="decal_screen.png", glow=(.06, .85, .12)):
    """The model in its textures, in the open scene, with a picture on its display."""
    bpy.ops.mesh.primitive_plane_add(size=1, location=(0, -2.125, MIDDLE), rotation=(math.pi / 2, 0, 0))
    screen = bpy.context.object
    screen.scale = (WIDTH, HEIGHT, 1)
    shown = bpy.data.materials.new("screen")
    shown.use_nodes = True
    picture, shader = shown.node_tree.nodes.new("ShaderNodeTexImage"), shown.node_tree.nodes["Principled BSDF"]
    picture.image = bpy.data.images.load(str(OUT / screen_picture))
    shown.node_tree.links.new(picture.outputs[0], shader.inputs["Emission Color"])
    shader.inputs["Base Color"].default_value, shader.inputs["Emission Strength"].default_value = (0, 0, 0, 1), .9
    screen.data.materials.append(shown)
    with bpy.data.libraries.load(str(work / "handheld.blend")) as (_, wanted):
        wanted.objects = ["Handheld"]
    obj = wanted.objects[0]
    bpy.context.scene.collection.objects.link(obj)
    lit = [obj.data.materials[f.material_index].name.startswith("light") for f in obj.data.polygons]
    obj.data.materials.clear()
    for m in textured(glow):
        obj.data.materials.append(m)
    for face, is_lit in zip(obj.data.polygons, lit):
        face.material_index = int(is_lit)
    obj.data.uv_layers["UVMap"].active_render = True
    return obj, screen


def look(work):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    dressed(work)
    scene = bpy.context.scene
    scene.render.engine, scene.eevee.taa_render_samples = "BLENDER_EEVEE_NEXT", 16
    scene.render.resolution_x = scene.render.resolution_y = 1000
    scene.view_settings.view_transform = "AgX"
    scene.world = bpy.data.worlds.new("w")
    scene.world.use_nodes = True
    ground = scene.world.node_tree.nodes["Background"]
    ground.inputs[0].default_value, ground.inputs[1].default_value = (.35, .4, .48, 1), .8
    for at, energy in (((1, -1, 1.6), 4), ((-1, -.4, .8), 1.6), ((0, 1, 1), 2.5)):
        sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
        sun.data.energy, sun.rotation_euler = energy, Vector(at).to_track_quat("Z", "Y").to_euler()
        scene.collection.objects.link(sun)
    scene.camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    scene.collection.objects.link(scene.camera)
    scene.camera.data.lens = 70
    for name, way, focus, far in (("front", (.55, -1, .3), (0, 0, 4.5), 62), ("back", (-.7, 1, .4), (0, 0, 4.5), 62), ("grip", (.3, -1, .1), (0, 0, -3.5), 34), ("top", (-.8, -.9, 1), (0, 0, 12), 38)):
        scene.camera.location = Vector(focus) + Vector(way).normalized() * far
        scene.camera.rotation_euler = (Vector(focus) - scene.camera.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = str(work / ("look_%s.png" % name))
        bpy.ops.render.render(write_still=True)


def media(work):
    """The pictures scripts/make-banner.mjs uses, on nothing: as usual, scanning, and in alarm."""
    for name, shown, glow, way in (("handheld", "screen_calm", (.06, .85, .12), (.42, -1, .28)), ("handheld-scan", "screen_scan", (.06, .85, .12), (.42, -1, .28)), ("handheld-alarm", "screen", (.9, .05, .03), (-.42, -1, .28))):
        page_picture(work, "decal_%s.png" % shown, glow, way, ROOT / ("docs/media/render-%s.png" % name))


def icon(work):
    """The inventory's, 512 and 256 px, with every mod's icon camera and light (tools/blender-parts/icons.py)."""
    sys.path.insert(0, str(TOP / "tools/blender-parts"))
    from icons import shoot
    bpy.ops.wm.read_factory_settings(use_empty=True)
    obj, _ = dressed(work, "../boards/Handheld.png")
    shoot([obj], {size: ROOT / ("assets/icons/T_HypermonitorsHandheld_%d.png" % size) for size in (512, 256)}, 30, 14)


def page_picture(work, shown, glow, way, file):
    """1024 px on nothing, as make-models.py's pictures look."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    dressed(work, shown, glow)
    scene = bpy.context.scene
    scene.render.engine, scene.eevee.taa_render_samples, scene.render.film_transparent = "BLENDER_EEVEE_NEXT", 32, True
    scene.view_settings.view_transform, scene.view_settings.exposure = "Standard", -.45
    scene.world = bpy.data.worlds.new("w")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (.8, .82, .86, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = .55
    for at, energy in (((1, -1, 1.6), 4), ((-1, -.4, .8), 2)) + ((((-1, 1, 1.4), 4),) if way[1] > 0 else ()):
        sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
        sun.data.energy, sun.rotation_euler = energy, Vector(at).to_track_quat("Z", "Y").to_euler()
        scene.collection.objects.link(sun)
    scene.camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    scene.collection.objects.link(scene.camera)
    focus, way = Vector((0, 0, 5.2)), Vector(way).normalized()
    scene.camera.data.type, scene.camera.data.ortho_scale = "ORTHO", 34.5
    scene.camera.location, scene.camera.rotation_euler = focus + way * 90, way.to_track_quat("Z", "Y").to_euler()
    scene.render.resolution_x = scene.render.resolution_y = 1024
    scene.render.filepath = str(file)
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    folder, what, *rest = sys.argv[sys.argv.index("--") + 1:]
    folder = Path(folder).resolve()
    if what == "bake":
        bake(folder, rest[0], *map(int, rest[1:]))
    else:
        {"model": model, "look": look, "icon": icon, "media": media}[what](folder)
