import unreal


MAP = "/Game/Maps/CityBoardMap"
MATERIALS = "/Game/Art/Materials"


def create_material(name, color, roughness, metallic):
    path = f"{MATERIALS}/{name}"
    material = unreal.EditorAssetLibrary.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if material is None:
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        material = tools.create_asset(name, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    graph = unreal.MaterialEditingLibrary
    graph.delete_all_material_expressions(material)
    tint = graph.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -380, -70)
    tint.set_editor_property("parameter_name", "Color")
    tint.set_editor_property("default_value", unreal.LinearColor(*color, 1.0))
    graph.connect_material_property(tint, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    for index, (label, value, output) in enumerate((
        ("Roughness", roughness, unreal.MaterialProperty.MP_ROUGHNESS),
        ("Metallic", metallic, unreal.MaterialProperty.MP_METALLIC),
    )):
        node = graph.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -380, 90 + 145 * index)
        node.set_editor_property("parameter_name", label)
        node.set_editor_property("default_value", value)
        graph.connect_material_property(node, "", output)
    graph.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_loaded_asset(material, False):
        raise RuntimeError(f"Could not save {path}")


def configure_scene():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not levels.load_level(MAP):
        raise RuntimeError(f"Could not open {MAP}")
    existing = actors.get_all_level_actors()
    lights = [actor for actor in existing if isinstance(actor, unreal.DirectionalLight)]
    key = next((actor for actor in lights if actor.get_actor_label() == "Board Studio Key"), None)
    if key is None:
        key = next((actor for actor in lights if actor.get_actor_label() != "Board Studio Rim"), None)
    if key is None:
        key = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(), unreal.Rotator())
    key.set_actor_label("Board Studio Key")
    key.set_actor_rotation(unreal.Rotator(pitch=-54, yaw=-38), False)
    component = key.get_component_by_class(unreal.DirectionalLightComponent)
    component.set_mobility(unreal.ComponentMobility.MOVABLE)
    component.set_intensity(6.0)
    component.set_editor_property("forward_shading_priority", 1)
    component.set_light_color(unreal.LinearColor(1.0, 0.89, 0.74, 1.0))
    component.set_editor_property("light_source_angle", 2.3)
    component.set_editor_property("shadow_bias", 0.45)
    component.set_editor_property("dynamic_shadow_distance_movable_light", 18000.0)

    rim = next((actor for actor in lights if actor.get_actor_label() == "Board Studio Rim"), None)
    if rim is None:
        rim = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(), unreal.Rotator())
    rim.set_actor_label("Board Studio Rim")
    rim.set_actor_rotation(unreal.Rotator(pitch=-27, yaw=144), False)
    component = rim.get_component_by_class(unreal.DirectionalLightComponent)
    component.set_mobility(unreal.ComponentMobility.MOVABLE)
    component.set_intensity(0.6)
    component.set_light_color(unreal.LinearColor(0.68, 0.82, 1.0, 1.0))
    component.set_editor_property("cast_shadows", False)

    sky = next((actor for actor in existing if isinstance(actor, unreal.SkyLight)), None)
    if sky is None:
        sky = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(), unreal.Rotator())
    sky.set_actor_label("Board Studio Sky")
    component = sky.get_component_by_class(unreal.SkyLightComponent)
    component.set_mobility(unreal.ComponentMobility.MOVABLE)
    component.set_intensity(0.75)
    component.set_light_color(unreal.LinearColor(0.76, 0.87, 1.0, 1.0))
    cubemap = unreal.load_asset("/Engine/MapTemplates/Sky/DaylightAmbientCubemap")
    if isinstance(cubemap, unreal.TextureCube):
        component.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        component.set_cubemap(cubemap)
    else:
        unreal.log_warning("Studio cubemap unavailable; using sky capture")
        component.recapture_sky()

    volume = next((actor for actor in existing if isinstance(actor, unreal.PostProcessVolume)), None)
    if volume is None:
        volume = actors.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(), unreal.Rotator())
    volume.set_actor_label("Board Studio Post Process")
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    for name, value in (
        ("auto_exposure_min_brightness", 1.0),
        ("auto_exposure_max_brightness", 1.0),
        ("auto_exposure_bias", 1.5),
        ("ambient_occlusion_intensity", 0.35),
        ("ambient_occlusion_radius", 85.0),
        ("bloom_intensity", 0.18),
    ):
        settings.set_editor_property(f"override_{name}", True)
        settings.set_editor_property(name, value)
    volume.set_editor_property("settings", settings)
    if not levels.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")


for suffix, color, roughness, metallic in (
    ("Rim", (0.24, 0.095, 0.043), 0.33, 0.0),
    ("Base", (0.16, 0.24, 0.21), 0.77, 0.0),
    ("TileNormal", (0.78, 0.73, 0.60), 0.54, 0.0),
    ("TileCorner", (0.71, 0.67, 0.54), 0.55, 0.0),
    ("TileStart", (0.58, 0.74, 0.59), 0.48, 0.0),
    ("StudioFloor", (0.28, 0.22, 0.16), 0.69, 0.0),
    ("Die", (0.87, 0.83, 0.70), 0.23, 0.0),
    ("Pawn", (0.62, 0.25, 0.11), 0.27, 0.36),
):
    create_material(f"M_Board_{suffix}", color, roughness, metallic)
configure_scene()
