"""Run inside the CSS Unreal Editor: imports Hypermonitors' models, lights and icons, and creates its MAM research.

The buildings are C++ classes (HypermonitorsBuildings.h) that load the models by name. Names, costs and unlocks are set
at runtime (Hypermonitors.cpp). The models, their sizes and collision boxes and the light colours come from
scripts/make-models.py, which writes them to assets/.
"""
import json
from pathlib import Path

import unreal

assets = Path(__file__).resolve().parents[1] / "assets"
built = json.loads((assets / "models.json").read_text())
tools = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary


def table_text(key):
    """Translatable text from the string table Hypermonitors.cpp registers; a plain Python string would stay English."""
    text = unreal.TextLibrary.text_from_string_table("Hypermonitors", key)
    if not text.is_from_string_table() or "MISSING" in str(text):
        raise RuntimeError("No string table entry " + key)
    return text


def save(asset):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError("Could not save " + asset.get_name())
    return asset


def vanilla(path):
    asset = unreal.EditorAssetLibrary.load_asset("/Game/FactoryGame/" + path)
    if asset is None:
        raise RuntimeError("Missing game asset: " + path)
    return asset


def blueprint(name, parent_class):
    if parent_class is None:
        raise RuntimeError("Missing parent class for " + name)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    asset = tools.create_asset(name, "/Hypermonitors", unreal.Blueprint, factory)
    if asset is None:
        raise RuntimeError("Could not create " + name)
    unreal.BlueprintEditorLibrary.compile_blueprint(asset)
    return save(asset)


def import_file(path, folder, options=None):
    task = unreal.AssetImportTask()
    task.filename, task.destination_path = str(assets / path), "/Hypermonitors/" + folder
    task.automated = task.replace_existing = True
    if options:
        task.options, task.factory = options, unreal.FbxFactory()
    tools.import_asset_tasks([task])
    asset = unreal.EditorAssetLibrary.load_asset("/Hypermonitors/%s/%s" % (folder, Path(path).stem))
    if asset is None:
        raise RuntimeError("Import failed: " + path)
    return asset


# The lights: the game's Dimensional Depot material with flat textures and a colour of ours.
light_parent = vanilla("Buildable/Factory/CentralStorage/Material/MI_CentralStorage_01")


def light(name, colour):
    """Every inherited parameter is set on the instance itself: the build gun's materialise effect copies only an
    instance's own (as Hyperbelt's make-assets.py)."""
    material = tools.create_asset("MI_HypermonitorsLight" + name, "/Hypermonitors/Models", unreal.MaterialInstanceConstant,
                                  unreal.MaterialInstanceConstantFactoryNew())
    if material is None:
        raise RuntimeError("Could not create the light " + name)
    L.set_material_instance_parent(material, light_parent)
    for kind in ("texture", "scalar", "vector"):
        get = getattr(L, "get_material_instance_%s_parameter_value" % kind)
        put = getattr(L, "set_material_instance_%s_parameter_value" % kind)
        for parameter in getattr(L, "get_%s_parameter_names" % kind)(light_parent):
            put(material, parameter, get(material, parameter))
    for parameter, kind, compression in (("Albedo", "BC", None), ("ReflectionMap", "Refl", unreal.TextureCompressionSettings.TC_MASKS),
                                         ("AOMasks", "AOMasks", unreal.TextureCompressionSettings.TC_MASKS),
                                         ("Normal", "N", unreal.TextureCompressionSettings.TC_NORMALMAP)):
        texture = import_file("T_HypermonitorsLight%s_%s.png" % (name, kind), "Models")
        if compression:
            texture.set_editor_property("srgb", False)
            texture.set_editor_property("compression_settings", compression)
        L.set_material_instance_texture_parameter_value(material, parameter, save(texture))
        if L.get_material_instance_texture_parameter_value(material, parameter) != texture:
            raise RuntimeError("The light %s did not take its %s" % (name, parameter))
    glow = unreal.LinearColor(*[(channel / 255) ** 2.2 for channel in colour], 1.0)  # at or below 1: brighter washes out
    L.set_material_instance_vector_parameter_value(material, "Emissive Color", glow)
    kept = L.get_material_instance_vector_parameter_value(material, "Emissive Color")
    if max(abs(kept.r - glow.r), abs(kept.g - glow.g), abs(kept.b - glow.b)) > .01:
        raise RuntimeError("The light %s did not take its colour" % name)
    L.update_material_instance(material)
    return save(material)


lights = {name: light(name, colour) for name, colour in built["lights"].items()}
# Off until the building says otherwise.
slots = {"factory": vanilla("-Shared/Material/MI_Factory_Base_01"), "light": lights["Off"]}

# The Handheld Monitor's (scripts/make-handheld.py), as children of the Object Scanner's. Each has a "1P" twin for the player who
# holds it: the game bends what is in the hand for the field of view, in the material.
scanner = {"": vanilla("Equipment/ObjectScanner/Material/MI_ObjectScanner_01"), "1P": vanilla("Equipment/ObjectScanner/Material/MI_ObjectScanner_01_1p")}


def handheld(name, textures, glow=None):
    for view, parent in scanner.items():
        material = tools.create_asset("MI_HypermonitorsHandheld" + name + view, "/Hypermonitors/Models", unreal.MaterialInstanceConstant,
                                      unreal.MaterialInstanceConstantFactoryNew())
        L.set_material_instance_parent(material, parent)
        for parameter, texture in textures.items():
            L.set_material_instance_texture_parameter_value(material, parameter, texture)
            if L.get_material_instance_texture_parameter_value(material, parameter) != texture:
                raise RuntimeError("The handheld's %s did not take its %s" % (name, parameter))
        if glow:
            L.set_material_instance_vector_parameter_value(material, "Emissive Color", glow)
        L.update_material_instance(material)
        save(material)


skin = {}
for parameter, kind, compression in (("Albedo", "BC", None), ("ReflectionMap", "Refl", unreal.TextureCompressionSettings.TC_MASKS),
                                     ("AOMasks", "AOMasks", unreal.TextureCompressionSettings.TC_MASKS),
                                     ("Normal", "N", unreal.TextureCompressionSettings.TC_NORMALMAP)):
    skin[parameter] = import_file("handheld/T_HypermonitorsHandheld_%s.png" % kind, "Models")
    if compression:
        skin[parameter].set_editor_property("srgb", False)
        skin[parameter].set_editor_property("compression_settings", compression)
    save(skin[parameter])
handheld("Body", skin)
for name, material in lights.items():
    handheld(name, {parameter: L.get_material_instance_texture_parameter_value(material, parameter) for parameter in skin},
             L.get_material_instance_vector_parameter_value(material, "Emissive Color"))
for view in scanner:  # the live display: what the widget draws, unlit; in the hand bent as the Object Scanner's screen is
    material = tools.create_asset("MI_HypermonitorsHandheldScreen" + view, "/Hypermonitors/Models", unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    picture = L.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D, -400, 0)
    picture.set_editor_property("parameter_name", "SlateUI")  # the name UWidgetComponent sets
    picture.set_editor_property("texture", unreal.EditorAssetLibrary.load_asset("/Engine/EngineResources/Black"))
    wired = L.connect_material_property(picture, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if view:
        nothing = L.create_material_expression(material, unreal.MaterialExpressionGetMaterialAttributes, -1000, 400)
        bend = L.create_material_expression(material, unreal.MaterialExpressionMaterialFunctionCall, -700, 400)
        bend.set_editor_property("material_function", vanilla("PostProcess/MF_ApplyPaniniProjection"))
        wired = wired and L.connect_material_expressions(nothing, "", bend, "") and L.connect_material_property(bend, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    if not wired:
        raise RuntimeError("The handheld's screen material could not be wired")
    L.recompile_material(material)
    save(material)
handheld_slots = {"factory": unreal.EditorAssetLibrary.load_asset("/Hypermonitors/Models/MI_HypermonitorsHandheldBody"),
                  "light": unreal.EditorAssetLibrary.load_asset("/Hypermonitors/Models/MI_HypermonitorsHandheldOff")}

options = unreal.FbxImportUI()
options.import_mesh = True
options.import_as_skeletal = options.import_materials = options.import_textures = False
options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
options.static_mesh_import_data.combine_meshes = True
options.static_mesh_import_data.auto_generate_collision = False
options.static_mesh_import_data.generate_lightmap_u_vs = False
options.static_mesh_import_data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
reduction = unreal.StaticMeshReductionOptions()
reduction.set_editor_property("auto_compute_lod_screen_size", False)
levels = []
# Unreal's reducer pulls single corners out of a shape, so it bends. These distances keep that under a pixel; models under
# 2,500 triangles stay full, as the sensor bent up close.
for triangles, screen in ((1.0, 1.0), (0.5, 0.2), (0.2, 0.07)):
    level = unreal.StaticMeshReductionSettings()
    level.set_editor_property("percent_triangles", triangles)
    level.set_editor_property("screen_size", screen)
    levels.append(level)
reduction.set_editor_property("reduction_settings", levels)


def model(name, bounds, boxes, slots=slots):
    """bounds and boxes are what make-models.py built, in the building's axes (docs/design.md)."""
    mesh = import_file("SM_Hypermonitors%s.obj" % name, "Models", options)
    found = [str(slot.material_slot_name) for slot in mesh.static_materials]
    if sorted(found) != sorted(slots):
        raise RuntimeError("%s has the material slots %s" % (name, found))
    for index, slot in enumerate(found):
        mesh.set_material(index, slots[slot])
    box = mesh.get_bounding_box()
    for got, want in zip((box.min, box.max), bounds):
        if max(abs(a - b) for a, b in zip((got.x, got.y, got.z), want)) > 2:
            raise RuntimeError("%s was imported with the wrong size or axes: %s" % (name, box))
    if mesh.get_num_triangles(0) >= 2500 and editor.set_lods(mesh, reduction) != len(levels):
        raise RuntimeError("Could not make LODs for " + name)
    # Boxes, for the build gun, the Use key and the player to hit.
    editor.remove_collisions(mesh)
    geometry = unreal.KAggregateGeom()
    elements = []
    for centre, size in boxes:
        element = unreal.KBoxElem()
        element.set_editor_property("center", unreal.Vector(*centre))
        for axis, length in zip(("x", "y", "z"), size):
            element.set_editor_property(axis, length)
        elements.append(element)
    geometry.set_editor_property("box_elems", elements)
    mesh.get_editor_property("body_setup").set_editor_property("agg_geom", geometry)
    if editor.get_simple_collision_count(mesh) != len(boxes):
        raise RuntimeError("%s did not keep its collision boxes" % name)
    save(mesh)


for name, about in built["models"].items():
    model(name, about["bounds"], about["boxes"])


# As make-handheld.py built it, in Unreal's axes. No collision: it is held, or lies on a conveyor.
model("Handheld", ((-9.6, -3.6, -11.7), (9.6, 2.9, 22.1)), [], handheld_slots)
model("HandheldItem", ((-9.6, -19.1, 0), (9.6, 14.7, 6.5)), [], handheld_slots)


def ui_icon(name):
    icon = import_file("icons/T_%s.png" % name, "Icons")
    icon.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    icon.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    # Mips, as the game's own icons have: the build menu draws them at about 85 px, and without mips they look jagged.
    icon.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    icon.set_editor_property("never_stream", True)
    save(icon)


ui_icon("HyperCategory_128")  # the shared Hyper build menu tab: Hyperspawner's file, keep the mods' copies alike
for name in ("Monitor", "Sensor", "Screen", "ScreenLarge", "ScreenHuge", "ScreenGiant", "ScreenStrip", "Handheld"):
    for size in (256, 512):
        ui_icon("Hypermonitors%s_%d" % (name, size))

# The MAM researches: where each sits in the tree, and which one it leads on from. Researches in Hypermonitors.cpp has the same names.
RESEARCHES = {"Research_HypermonitorsFlow": ((3, 0), None),
              "Research_HypermonitorsScreens": ((3, 1), "Research_HypermonitorsFlow")}
for name in RESEARCHES:
    blueprint(name, unreal.load_class(None, "/Script/Hypermonitors.HypermonitorsSchematic"))

# The node data is a Blueprint struct, so it is filled in from text with the game's own field names (as Hyperpipes' make-assets.py).
X, Y = "X_2_3FF107F84D30EB52DD50898C7D2CAD67", "Y_4_F18C5B824136D7759146338CAA496F0A"


def coordinate(at):
    return "(%s=%d,%s=%d)" % (X, at[0], Y, at[1])


tree = blueprint("ResearchTree_Hypermonitors", unreal.FGResearchTree)
tree_class = tree.generated_class()
tree_defaults = unreal.get_default_object(tree_class)
node_class = unreal.EditorAssetLibrary.load_blueprint_class("/Game/FactoryGame/Schematics/Research/BPD_ResearchTreeNode")
nodes = []
for name, (at, parent) in RESEARCHES.items():
    # A road is straight down: both researches are in one column.
    roads = ["(%s, (Points_10_9533B9104470D8E053E7ACA5C4C9F865=(%s)))" % (coordinate(child), coordinate(child))
             for child, leads_from in RESEARCHES.values() if leads_from == name]
    data = ["Schematic_27_3663A42446FDB4387D0C81AFC23E225B=\"/Script/Engine.BlueprintGeneratedClass'/Hypermonitors/%s.%s_C'\"" % (name, name),
            "Coordinates_23_5A3DE6C040C7026EDEA49E9CE8612292=" + coordinate(at)]
    if parent:
        data.append("Parents_20_7A099B96409362536B743BA1CC77C234=(%s)" % coordinate(RESEARCHES[parent][0]))
    if roads:
        data.append("ChildrenAndRoads_34_758C9E0D4F09DAF4BBAD309358952A0A=(%s)" % ",".join(roads))
    node = unreal.new_object(node_class, outer=tree_defaults, name="HypermonitorsNode" + name)
    struct = node.get_editor_property("mNodeDataStruct")
    struct.import_text("(" + ",".join(data) + ")")
    node.set_editor_property("mNodeDataStruct", struct)
    kept = node.get_editor_property("mNodeDataStruct").export_text()
    if name + "_C" not in kept or kept.count("Points_10_") != len(roads) or ("Parents_20_7A099B96409362536B743BA1CC77C234=((" in kept) != bool(parent):
        raise RuntimeError("%s's node did not take its data: %s" % (name, kept))
    nodes.append(node)
unreal.FGResearchTree.set_nodes(tree_class, nodes)
for name, key in (("mDisplayName", "ResearchTree"), ("mPreUnlockDisplayName", "ResearchTree"),
                  ("mPreUnlockDescription", "ResearchTreeBefore"), ("mPostUnlockDescription", "ResearchTreeAfter")):
    tree_defaults.set_editor_property(name, table_text(key))
unreal.BlueprintEditorLibrary.compile_blueprint(tree)
save(tree)
if len(unreal.FGResearchTree.get_nodes(tree.generated_class())) != len(RESEARCHES):
    raise RuntimeError("The research tree lost its nodes")
unreal.log("Hypermonitors: models, icons and research tree created")
