"""Import generated tile label PNGs into /Game/UI/TileLabels and clone M_Board_CenterEmblem.

Run headless via UnrealEditor-Cmd.exe (under subst Q:):
  UnrealEditor-Cmd.exe Q:/CityGames.uproject -run=pythonscript -script=Q:/Scripts/ImportTileLabels.py -unattended -nop4 -nosplash
"""

import glob
import os
import tempfile
import unreal

SRC_DIR = os.path.join(tempfile.gettempdir(), "citygames_tile_labels")
DEST_PATH = "/Game/UI/TileLabels"
TEMPLATE_MAT = "/Game/Art/BoardProps/M_Board_CenterEmblem"

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_png(png_path: str, asset_name: str):
    task = unreal.AssetImportTask()
    task.filename = png_path
    task.destination_path = DEST_PATH
    task.destination_name = asset_name
    task.automated = True
    task.replace_existing = True
    task.save = True
    asset_tools.import_asset_tasks([task])
    tex_path = f"{DEST_PATH}/{asset_name}"
    tex = eal.load_asset(tex_path)
    if not tex:
        raise RuntimeError(f"Failed to import texture: {tex_path}")
    tex.set_editor_property("srgb", True)
    try:
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SHARPEN4)
    except Exception:
        pass
    try:
        tex.set_editor_property("lod_bias", -1)
    except Exception:
        pass
    eal.save_asset(tex_path, only_if_is_dirty=False)
    return tex


def create_masked_label_material(mat_name: str, tex):
    mat_path = f"{DEST_PATH}/{mat_name}"
    if eal.does_asset_exist(mat_path):
        eal.delete_asset(mat_path)
    mat = eal.duplicate_asset(TEMPLATE_MAT, mat_path)
    if not mat:
        raise RuntimeError(f"Failed to duplicate {TEMPLATE_MAT} -> {mat_path}")
    swapped = False
    for prop in (unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialProperty.MP_OPACITY_MASK):
        node = mel.get_material_property_input_node(mat, prop)
        if node and isinstance(node, unreal.MaterialExpressionTextureSample):
            node.set_editor_property("texture", tex)
            swapped = True
    if not swapped:
        raise RuntimeError(f"No TextureSample node found wired on BaseColor/OpacityMask: {mat_path}")
    mel.recompile_material(mat)
    eal.save_asset(mat_path, only_if_is_dirty=False)
    return mat


def main():
    pngs = sorted(glob.glob(os.path.join(SRC_DIR, "T_Label_*.png")))
    if len(pngs) != 62:
        raise RuntimeError(f"Expected 62 PNGs in {SRC_DIR}, found {len(pngs)}")
    if not eal.does_directory_exist(DEST_PATH):
        eal.make_directory(DEST_PATH)
    if not eal.does_asset_exist(TEMPLATE_MAT):
        raise RuntimeError(f"Template material missing: {TEMPLATE_MAT}")

    imported = 0
    for png_path in pngs:
        stem = os.path.splitext(os.path.basename(png_path))[0]  # T_Label_WT_1
        mat_name = stem.replace("T_Label_", "M_Label_", 1)
        tex = import_png(png_path, stem)
        create_masked_label_material(mat_name, tex)
        imported += 1
    unreal.log(f"[ImportTileLabels] Imported and built {imported} textures + {imported} materials in {DEST_PATH}")


if __name__ == "__main__":
    main()
