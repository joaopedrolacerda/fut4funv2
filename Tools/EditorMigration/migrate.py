"""Run from UnrealEditor-Cmd with -run=pythonscript. Never overwrite curated assets."""
from pathlib import Path
import csv
import traceback
import unreal as u

ROOT = "/Game/Fut4Fun/"
BASE = Path(__file__).resolve().parent
LIB = u.EditorAssetLibrary
ASSETS = u.AssetToolsHelpers.get_asset_tools()
MAT = u.MaterialEditingLibrary
FAILED = []


def run(label, function, *args):
    try:
        function(*args)
        u.log("Fut4Fun OK " + label)
    except Exception:
        FAILED.append(label)
        u.log_error("Fut4Fun " + label + "\n" + traceback.format_exc())


def required(value, label):
    if not value:
        raise RuntimeError(str(label))
    return value


def asset(path, cls, factory, configure=None):
    full = ROOT + path
    if LIB.does_asset_exist(full):
        current = required(LIB.load_asset(full), full)
        if not isinstance(current, cls):
            raise TypeError(full + " already has another type")
        return current
    folder, name = full.rsplit("/", 1)
    item = required(ASSETS.create_asset(name, folder, cls, factory), full)
    if configure:
        configure(item)
    required(LIB.save_loaded_asset(item, False), full)
    return item


def import_folder(folder, extensions):
    tasks = []
    for src in sorted((BASE / "Sources" / folder).glob("*")):
        if src.suffix.lower() not in extensions or LIB.does_asset_exist(ROOT + folder + "/" + src.stem):
            continue
        task = u.AssetImportTask()
        for prop, value in dict(filename=str(src), destination_path=ROOT + folder, automated=True,
                                replace_existing=False, save=True).items():
            task.set_editor_property(prop, value)
        tasks.append(task)
    if tasks:
        ASSETS.import_asset_tasks(tasks)
    for task in tasks:
        required(list(task.get_editor_property("imported_object_paths")), task.get_editor_property("filename"))
    if folder == "Textures":
        for task in tasks:
            for path in task.get_editor_property("imported_object_paths"):
                tex = LIB.load_asset(path)
                if tex and tex.get_name().endswith(("_ORM", "_N")):
                    compression = (u.TextureCompressionSettings.TC_MASKS if tex.get_name().endswith("_ORM")
                                   else u.TextureCompressionSettings.TC_NORMALMAP)
                    tex.set_editor_property("compression_settings", compression)
                    tex.set_editor_property("srgb", False)
                    required(LIB.save_loaded_asset(tex, False), path)
    if folder == "Audio":
        for name in ("Crowd", "Goal", "Post", "Kick", "Hover", "Click"):
            sound = required(LIB.load_asset(ROOT + "Audio/S_" + name), name)
            if not isinstance(sound, u.SoundWave):
                raise TypeError(name)
            if name == "Crowd" and not sound.get_editor_property("looping"):
                sound.set_editor_property("looping", True)
                required(LIB.save_loaded_asset(sound, False), name)


def roster():
    path = BASE.parent / "Data" / "DT_Roster.csv"
    with path.open(encoding="utf-8-sig", newline="") as f:
        rows = list(csv.DictReader(f))
    if len(rows) != 12 or len({r["Name"] for r in rows}) != 12:
        raise ValueError("Expected 12 unique roster entries")
    factory = u.DataTableFactory()
    row_struct = required(u.load_object(None, "/Script/fut4fun.FutRosterRow"), "FutRosterRow")
    factory.set_editor_property("struct", row_struct)

    def fill(table):
        required(u.DataTableFunctionLibrary.fill_data_table_from_csv_file(table, str(path), row_struct), path)
    dt = asset("Data/DT_Roster", u.DataTable, factory, fill)
    if len(u.DataTableFunctionLibrary.get_data_table_row_names(dt)) != len(rows):
        raise ValueError("DT_Roster row count mismatch")


BINDINGS = {
    "Shoot": "LeftMouseButton Gamepad_RightTrigger",
    "CancelFocus": "Escape Gamepad_FaceButton_Right",
    "Forward": "W", "Back": "S", "Left": "A", "Right": "D",
    "Jump": "SpaceBar Gamepad_FaceButton_Bottom", "Slide": "RightMouseButton Gamepad_FaceButton_Left",
    "Lob": "LeftControl RightControl Gamepad_LeftTrigger", "Sprint": "LeftShift Gamepad_LeftShoulder",
    "Camera": "Q", "Lock": "F2", "Mute": "M", "Restart": "R", "Leave": "F1",
    "P2Forward": "Up", "P2Back": "Down", "P2Left": "Left", "P2Right": "Right",
    "P2Shoot": "Enter", "P2Jump": "NumPadOne", "P2Sprint": "NumPadZero", "P2Slide": "Decimal"
}


def data_factory(cls):
    # Both Enhanced Input asset classes derive from UDataAsset.
    factory = u.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return factory


def inputs():
    actions = {}
    for name in BINDINGS:
        actions[name] = asset("Input/IA_" + name, u.InputAction, data_factory(u.InputAction),
                              lambda a: a.set_editor_property("value_type", u.InputActionValueType.BOOLEAN))

    def bind(context):
        for name, keys in BINDINGS.items():
            for code in keys.split():
                key = u.Key()
                key.set_editor_property("key_name", code)
                context.map_key(actions[name], key)
    asset("Input/IMC_Fut", u.InputMappingContext, data_factory(u.InputMappingContext), bind)


def blueprint(parent, prefix):
    native = required(u.load_class(None, "/Script/fut4fun." + parent), parent)
    if prefix == "ABP":
        factory, cls = u.AnimBlueprintFactory(), u.AnimBlueprint
        factory.set_editor_property("target_skeleton", required(
            LIB.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin"), "SK_Mannequin"))
    elif prefix == "WBP":
        factory, cls = u.WidgetBlueprintFactory(), u.WidgetBlueprint
    else:
        factory, cls = u.BlueprintFactory(), u.Blueprint
    factory.set_editor_property("parent_class", native)
    asset("Blueprints/" + prefix + "_" + parent, cls, factory)


def master(material, profile=None):
    material.set_editor_property('used_with_skeletal_mesh', True)
    if profile:
        material.set_editor_property("shading_model", u.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
        material.set_editor_property("subsurface_profile", profile)

    def node(cls, x, y, **props):
        obj = required(MAT.create_material_expression(material, cls, x, y), cls)
        for key, value in props.items():
            obj.set_editor_property(key, value)
        return obj

    def output(obj, pin, channel=""):
        required(MAT.connect_material_property(obj, channel, getattr(u.MaterialProperty, "MP_" + pin)), pin)

    def mult(first, second, y, channel=""):
        product = node(u.MaterialExpressionMultiply, -350, y)
        required(MAT.connect_material_expressions(first, channel, product, "A"), "Multiply A")
        required(MAT.connect_material_expressions(second, "", product, "B"), "Multiply B")
        return product

    def scalar(name, default, y):
        return node(u.MaterialExpressionScalarParameter, -820, y, parameter_name=name, default_value=default)

    def texture(name, path, sampler, y):
        return node(u.MaterialExpressionTextureSampleParameter2D, -1250, y, parameter_name=name,
                    texture=required(LIB.load_asset(path), path), sampler_type=sampler)

    white = "/Engine/EngineResources/WhiteSquareTexture"
    base = texture("Albedo", white, u.MaterialSamplerType.SAMPLERTYPE_COLOR, -900)
    tint = node(u.MaterialExpressionVectorParameter, -820, -850, parameter_name="Tint",
                default_value=u.LinearColor(1, 1, 1, 1))
    color = mult(base, tint, -750)
    output(color, "BASE_COLOR")
    output(mult(color, scalar("Glow", 0., -500), -500), "EMISSIVE_COLOR")
    orm = texture("ORM", ROOT + "Textures/T_Neutral_ORM", u.MaterialSamplerType.SAMPLERTYPE_MASKS, -250)
    output(orm, "AMBIENT_OCCLUSION", "R")
    output(mult(orm, scalar("Roughness", .55, -220), -220, "G"), "ROUGHNESS")
    if not profile:
        output(mult(orm, scalar("Metallic", 0., 0), 0, "B"), "METALLIC")
        output(scalar("Anisotropy", 0., 220), "ANISOTROPY")
    else:
        output(scalar("SSSMask", 1., 0), "OPACITY")
    output(scalar("Specular", .45, 440), "SPECULAR")
    output(texture("Normal", ROOT + "Textures/T_Neutral_N",
                   u.MaterialSamplerType.SAMPLERTYPE_NORMAL, 470), "NORMAL")
    MAT.recompile_material(material)


def materials():
    surface = asset("Materials/M_FutSurface", u.Material, u.MaterialFactoryNew(), master)
    # Upgrade surfaces generated by the first migration as well.
    if not surface.get_editor_property("used_with_instanced_static_meshes"):
        surface.set_editor_property("used_with_instanced_static_meshes", True)
        MAT.recompile_material(surface)
        required(LIB.save_loaded_asset(surface, False), "Instanced turf")
    for name, rgb, roughness, spec, anisotropy, glow in (
            ("Blue", "2086ff", .64, .37, .32, 0.), ("Coral", "ff4938", .64, .37, .32, 0.),
            ("Ball", "f6f4eb", .46, .42, .1, 0.), ("Grass", "287144", .82, .22, 0., 0.),
            ("Hair", "291e16", .36, .48, .75, 0.), ("Eye", "684b35", .15, .52, .03, 0.),
            ("Neon", "22d8ff", .24, .4, 0., 2.)):
        instance(name, surface, rgb, roughness, spec, anisotropy, glow)


def skin():
    profile = asset("Materials/SSP_FutSkin", u.SubsurfaceProfile, u.SubsurfaceProfileFactory())
    parent = asset("Materials/M_FutSkin", u.Material, u.MaterialFactoryNew(), lambda m: master(m, profile))
    instance("Skin", parent, "b67856", .49, .35, None, 0.)


def instance(name, parent, rgb, roughness, spec, anisotropy, glow):
    def configure(mi):
        MAT.set_material_instance_parent(mi, parent)
        channels = [c / 255. for c in bytes.fromhex(rgb)]
        tint = u.LinearColor(*[(c/12.92 if c <= .04045 else ((c+.055)/1.055)**2.4) for c in channels], 1.)
        required(MAT.set_material_instance_vector_parameter_value(mi, "Tint", tint), name)
        for prop, value in [("Roughness", roughness), ("Specular", spec), ("Anisotropy", anisotropy), ("Glow", glow)]:
            if value is not None:
                required(MAT.set_material_instance_scalar_parameter_value(mi, prop, value), prop)
        MAT.update_material_instance(mi)
    asset("Materials/MI_" + name, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew(), configure)


for folder, extensions in {"Audio": {".wav"}, "Meshes": {".fbx", ".obj"},
                           "Textures": {".png", ".tga", ".exr"}}.items():
    run(folder, import_folder, folder, extensions)
run("Roster", roster)
run("Enhanced Input", inputs)
run("PBR", materials)
run("SSS", skin)
for parent in ("FutCharacter", "FutBall", "FutArena", "FutMatch", "OrbitalFocusCameraRig",
               "FutPlayerController", "FutHUD", "FutGameMode", "FutAnimInstance", "FutMatchWidget"):
    run(parent, blueprint, parent, "WBP" if parent.endswith("Widget") else "ABP" if parent.endswith("Instance") else "BP")
if FAILED:
    raise RuntimeError("Fut4Fun failed: " + ", ".join(FAILED))
u.log("Fut4Fun migration OK")




