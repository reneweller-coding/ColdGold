"""Exports an assembled MetaHuman from Unreal Engine 5.8 for tools/make_athlete_mh.py: the body and the face skeletal
meshes as FBX (all LODs) and the baked textures as PNG, and a report (LODs, skeleton, bounds) in
G:/Tools/MetaHuman/export/report.txt.

In the editor (project G:/Tools/MetaHuman/CGAthlet, plugin "MetaHuman Creator" on, the MetaHuman assembled WITHOUT the
default outfit, "UE Optimized" / High, then "Save all"): copy this file, set NAME to the assembly's name (the folder
/Game/MetaHumans/NAME) and run it in the console:

    py "G:/Tools/MetaHuman/export_mh_NAME.py"

The files land in G:/Tools/MetaHuman/export: NAME_body.fbx, NAME_face.fbx, textures_NAME/*.png.
"""
import os

import unreal

OUT = "G:/Tools/MetaHuman/export"
NAME = "Athlet_EU"   # the name of the assembled MetaHuman (Athlet_EU: the man, Athletin_EU: the woman)
os.makedirs(OUT, exist_ok=True)
lines = []


def log(s):
    lines.append(s)
    unreal.log("MHEXPORT " + s)


def export_fbx(obj, filename):
    task = unreal.AssetExportTask()
    task.object = obj
    task.filename = filename
    task.automated = True
    task.prompt = False
    task.replace_identical = True
    task.exporter = unreal.SkeletalMeshExporterFBX()
    opt = unreal.FbxExportOption()
    opt.level_of_detail = True
    opt.export_morph_targets = False
    opt.vertex_color = False
    task.options = opt
    return unreal.Exporter.run_asset_export_task(task)


def export_png(tex, filename):
    task = unreal.AssetExportTask()
    task.object = tex
    task.filename = filename
    task.automated = True
    task.prompt = False
    task.replace_identical = True
    task.exporter = unreal.TextureExporterPNG()
    return unreal.Exporter.run_asset_export_task(task)


def find_mesh(folder, suffix):
    """The skeletal mesh of a folder (its file name comes from the asset's own name, not the assembly's)."""
    for a in unreal.EditorAssetLibrary.list_assets(folder, recursive=False, include_folder=False):
        n = a.split("/")[-1].split(".")[0]
        if n.startswith("SKM_") and n.endswith(suffix):
            return a.split(".")[0]
    return folder + "/missing"


meshes = {
    "body": find_mesh("/Game/MetaHumans/%s/Body" % NAME, "BodyMesh"),
    "face": find_mesh("/Game/MetaHumans/%s/Face" % NAME, "FaceMesh"),
}
for key, path in meshes.items():
    sk = unreal.load_asset(path)
    if not sk:
        log("%s: not found %s" % (key, path))
        continue
    try:
        sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        log("%s: LODs %d" % (key, sub.get_lod_count(sk)))
    except Exception as e:  # noqa: BLE001
        log("%s: LOD count failed: %s" % (key, e))
    try:
        skeleton = sk.get_editor_property("skeleton")
        log("%s: skeleton %s" % (key, skeleton.get_path_name() if skeleton else None))
    except Exception as e:  # noqa: BLE001
        log("%s: skeleton failed: %s" % (key, e))
    try:
        bounds = sk.get_bounds()
        log("%s: bounds origin %s extent %s" % (key, bounds.origin, bounds.box_extent))
    except Exception as e:  # noqa: BLE001
        log("%s: bounds failed: %s" % (key, e))
    ok = export_fbx(sk, "%s/%s_%s.fbx" % (OUT, NAME, key))
    log("%s: fbx export %s" % (key, ok))

tex_dirs = ["/Game/MetaHumans/%s/Body/Baked" % NAME, "/Game/MetaHumans/%s/Face/Baked" % NAME,
            "/Game/MetaHumans/%s/Body/Textures" % NAME, "/Game/MetaHumans/%s/Face/Textures" % NAME]
TEX = OUT + "/textures_" + NAME
os.makedirs(TEX, exist_ok=True)
for d in tex_dirs:
    for a in unreal.EditorAssetLibrary.list_assets(d, recursive=True, include_folder=False):
        obj = unreal.load_asset(a)
        if isinstance(obj, unreal.Texture2D):
            name = a.split("/")[-1].split(".")[0]
            try:
                ok = export_png(obj, "%s/%s.png" % (TEX, name))
                log("tex %s: %s (%dx%d)" % (name, ok, obj.blueprint_get_size_x(), obj.blueprint_get_size_y()))
            except Exception as e:  # noqa: BLE001
                log("tex %s failed: %s" % (name, e))

with open(OUT + "/report.txt", "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
unreal.log("MHEXPORT done")
