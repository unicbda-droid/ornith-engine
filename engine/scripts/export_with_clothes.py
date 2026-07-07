"""
Full pipeline: Create MPFB character + convert MH clothes/hair → separate GLBs.

Usage:
  blender --background --python export_with_clothes.py -- \\
    --name "Character" --gender 0.5 --age 0.5 --rig game_engine \\
    --output "C:/path/to/output_dir"

This creates:
  output_dir/body.glb          # Body mesh with game_engine skeleton (69 bones)
  output_dir/male_casualsuit02.glb  # Clothing (if --clothes specified)
  output_dir/bob02.glb              # Hair (if --hair specified)
"""

import argparse, os, sys, zipfile, shutil

_MPFB_INITIALIZED = False
MH_DATA = r"C:\Program Files\makehuman-community\makehuman\data"


def _ensure_mpfb():
    global _MPFB_INITIALIZED
    if _MPFB_INITIALIZED:
        return
    import bpy
    _orig = bpy.utils.extension_path_user
    def _patched(package, *a, **kw):
        try:
            return _orig(package, *a, **kw)
        except ValueError:
            return os.path.join(
                bpy.utils.resource_path('USER'), "data", "extensions", str(package)
            )
    bpy.utils.extension_path_user = _patched

    if "mpfb" not in bpy.context.preferences.addons:
        bpy.ops.preferences.addon_enable(module="mpfb")

    from mpfb.services.locationservice import LocationService
    if os.path.isdir(MH_DATA):
        LocationService._mh_user_data = MH_DATA
        LocationService._mh_auto_user_data = False

    import mpfb as _m
    if _m.MPFB_CONTEXTUAL_INFORMATION is None:
        _m.register()
    _MPFB_INITIALIZED = True


# ── Converter: .mhpxy → .mhclo + .obj ──────────────────────────────────────

def _read_npy_from_zip(zf, name):
    import numpy as np
    with zf.open(name) as f:
        return np.lib.format.read_array(f)


def _decode_npy_bytes(arr):
    if arr is None or arr.size == 0:
        return ""
    raw = arr.tobytes().split(b"\x00")[0]
    return raw.decode("utf-8", errors="replace")


def convert_mh_asset(asset_name, asset_type, output_dir):
    """
    Convert a MakeHuman asset (clothes/hair) to MPFB .mhclo/.obj format.
    asset_type is 'clothes' or 'hair'.
    Returns path to .mhclo file, or None if not found.
    """
    import numpy as np

    asset_dir = os.path.join(MH_DATA, asset_type, asset_name)
    if not os.path.isdir(asset_dir):
        print(f"  {asset_type} '{asset_name}' not found at {asset_dir}")
        return None

    mhpxy_path = npz_path = None
    tex_paths = {}
    for fname in os.listdir(asset_dir):
        fpath = os.path.join(asset_dir, fname)
        if fname.endswith(".mhpxy"):
            mhpxy_path = fpath
        elif fname.endswith(".npz"):
            npz_path = fpath
        elif fname.endswith((".png", ".jpg", ".jpeg", ".tga", ".bmp")):
            tex_paths[fname] = fpath

    if not mhpxy_path or not npz_path:
        print(f"  Missing .mhpxy or .npz in {asset_dir}")
        return None

    # Read metadata from .mhpxy
    zf = zipfile.ZipFile(mhpxy_path)
    meta = {}
    for name in zf.namelist():
        meta[name.replace(".npy", "")] = _read_npy_from_zip(zf, name)
    zf.close()

    name = _decode_npy_bytes(meta.get("name")) or asset_name
    uuid = _decode_npy_bytes(meta.get("uuid")) or "00000000-0000-0000-0000-000000000000"
    z_depth = int(meta.get("z_depth", 50))

    # Read geometry
    geo = np.load(npz_path)
    coord = geo["coord"]
    texco = geo["texco"]
    fvert = geo["fvert"]
    fuvs = geo["fuvs"]

    ref_vIdxs = meta.get("ref_vIdxs")
    weights = meta.get("weights")
    offsets = meta.get("offsets")
    deleteVerts = meta.get("deleteVerts")
    if ref_vIdxs is None:
        print(f"  Warning: {asset_name} has no ref_vIdxs, skipping")
        return None

    # Create output subdir
    out_subdir = os.path.join(output_dir, asset_name)
    os.makedirs(out_subdir, exist_ok=True)

    # Write OBJ
    obj_path = os.path.join(out_subdir, f"{asset_name}.obj")
    with open(obj_path, "w", encoding="utf-8") as f:
        f.write(f"# Converted from {asset_name}.npz\n")
        f.write(f"o {asset_name}\n")
        for v in coord:
            f.write(f"v {v[0]:.6f} {v[1]:.6f} {v[2]:.6f}\n")
        for uv in texco:
            f.write(f"vt {uv[0]:.6f} {1.0 - uv[1]:.6f}\n")
        for i in range(len(fvert)):
            vi = fvert[i]
            ti = fuvs[i]
            if ti[0] != 0 or ti[1] != 0 or ti[2] != 0 or ti[3] != 0:
                f.write(f"f {vi[0]+1}/{ti[0]+1} {vi[1]+1}/{ti[1]+1} {vi[2]+1}/{ti[2]+1} {vi[3]+1}/{ti[3]+1}\n")
            else:
                f.write(f"f {vi[0]+1} {vi[1]+1} {vi[2]+1} {vi[3]+1}\n")

    # Write .mhclo
    mhclo_path = os.path.join(out_subdir, f"{asset_name}.mhclo")
    with open(mhclo_path, "w", encoding="utf-8") as f:
        f.write("# Converted from MakeHuman .mhpxy/.npz\n")
        f.write("# author MakeHuman Community\n")
        f.write("# license CC0\n")
        f.write(f"name {name}\n")
        f.write(f"tag female, base, mesh, human, adult\n")
        f.write(f"obj_file {asset_name}.obj\n")
        f.write(f"material {asset_name}.mhmat\n")
        f.write(f"uuid {uuid}\n")
        f.write(f"x_scale 0 1 1.0\n")
        f.write(f"y_scale 0 1 1.0\n")
        f.write(f"z_scale 0 1 1.0\n")
        f.write(f"z_depth {z_depth}\n")
        f.write(f"verts 0\n")
        for i in range(len(ref_vIdxs)):
            v0, v1, v2 = ref_vIdxs[i]
            w0, w1, w2 = weights[i]
            d0, d1, d2 = offsets[i]
            f.write(f"{v0} {v1} {v2} {w0:.6f} {w1:.6f} {w2:.6f} {d0:.6f} {d1:.6f} {d2:.6f}\n")
        if deleteVerts is not None and np.any(deleteVerts):
            f.write("delete_verts\n")
            indices = np.where(deleteVerts)[0]
            line = ""
            for idx in indices:
                line += f"{idx} "
                if len(line) > 200:
                    f.write(line.strip() + "\n")
                    line = ""
            if line.strip():
                f.write(line.strip() + "\n")
        f.write("vertexboneweights .mhw\n")

    # Copy textures and write minimal .mhmat
    tex_diffuse = tex_normal = tex_ao = None
    for tex_name, tex_path in tex_paths.items():
        dst = os.path.join(out_subdir, tex_name)
        shutil.copy2(tex_path, dst)
        lower = tex_name.lower()
        if "_diffuse" in lower or "_dif" in lower:
            tex_diffuse = tex_name
        elif "_normal" in lower or "_nrm" in lower:
            tex_normal = tex_name
        elif "_ao" in lower:
            tex_ao = tex_name

    mhmat_path = os.path.join(out_subdir, f"{asset_name}.mhmat")
    with open(mhmat_path, "w", encoding="utf-8") as f:
        f.write(f"name {name}\n")
        f.write("tag mpfb\n")
        f.write("ambientColor 1.0 1.0 1.0\n")
        f.write("diffuseColor 1.0 1.0 1.0\n")
        f.write("specularColor 0.0 0.0 0.0\n")
        f.write("shininess 0.0\n")
        f.write("emissiveColor 0.0 0.0 0.0\n")
        f.write("opacity 1.0\n")
        f.write("translucency 0.0\n")
        f.write("shadeless False\n")
        f.write("wireframe False\n")
        f.write("transparent False\n")
        f.write("alphaToCoverage True\n")
        f.write("backfaceCull True\n")
        f.write("castShadows True\n")
        f.write("receiveShadows True\n")
        if tex_diffuse:
            f.write(f"diffuseTexture {tex_diffuse}\n")
        if tex_normal:
            f.write(f"normalmapTexture {tex_normal}\n")
        if tex_ao:
            f.write(f"aomapTexture {tex_ao}\n")

    print(f"  Converted: {mhclo_path}")
    return mhclo_path


# ── MPFB character creation ────────────────────────────────────────────────

def load_mhclo_asset(mhclo_path, basemesh, asset_type):
    from mpfb.services.humanservice import HumanService
    print(f"  Loading {asset_type}: {mhclo_path}")
    obj = HumanService.add_mhclo_asset(
        mhclo_path, basemesh,
        asset_type=asset_type, subdiv_levels=0,
        material_type="MAKESKIN", set_up_rigging=True,
        interpolate_weights=True, import_subrig=True, import_weights=True
    )
    return obj


def export_glb(filepath, objects_to_export, armature):
    import bpy
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects_to_export:
        obj.select_set(True)
    if armature:
        armature.select_set(True)

    bpy.ops.export_scene.gltf(
        filepath=filepath,
        use_selection=True,
        export_format='GLB',
        export_texcoords=True,
        export_normals=True,
        export_materials='EXPORT',
        export_animations=False,
        export_skins=True,
        export_all_influences=False,
        export_image_format='AUTO',
    )
    print(f"  Exported: {filepath}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--name", default="Character")
    parser.add_argument("--age", type=float, default=0.5)
    parser.add_argument("--gender", type=float, default=0.5)
    parser.add_argument("--muscle", type=float, default=0.5)
    parser.add_argument("--weight", type=float, default=0.5)
    parser.add_argument("--height", type=float, default=0.5)
    parser.add_argument("--rig", default="game_engine")
    parser.add_argument("--clothes", nargs="*", default=[],
                        help="Clothing items to convert & load (e.g., male_casualsuit02 male_casualsuit03)")
    parser.add_argument("--hair", nargs="*", default=[],
                        help="Hair items to convert & load (e.g., bob02 long01)")
    parser.add_argument("--output", required=True)
    parser.add_argument("--temp-dir", default="",
                        help="Temp directory for converted .mhclo files (default: <output>/_conv)")

    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    args = parser.parse_args(argv)

    import bpy

    out_dir = os.path.abspath(args.output)
    os.makedirs(out_dir, exist_ok=True)
    temp_dir = args.temp_dir or os.path.join(out_dir, "_conv")
    os.makedirs(temp_dir, exist_ok=True)

    # 1. Create MPFB character
    _ensure_mpfb()

    from mpfb.services.humanservice import HumanService
    from mpfb.services.targetservice import TargetService
    from mpfb.entities.objectproperties import HumanObjectProperties

    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)

    basemesh = HumanService.create_human()
    if basemesh is None:
        raise RuntimeError("HumanService.create_human() returned None")
    basemesh.name = args.name
    bpy.context.view_layer.update()

    HumanObjectProperties.set_value("gender", max(0.0, min(1.0, args.gender)), entity_reference=basemesh)
    HumanObjectProperties.set_value("age", max(0.0, min(1.0, args.age)), entity_reference=basemesh)
    HumanObjectProperties.set_value("muscle", max(0.0, min(1.0, args.muscle)), entity_reference=basemesh)
    HumanObjectProperties.set_value("weight", max(0.0, min(1.0, args.weight)), entity_reference=basemesh)
    HumanObjectProperties.set_value("height", max(0.0, min(1.0, args.height)), entity_reference=basemesh)
    HumanObjectProperties.set_value("proportions", 0.5, entity_reference=basemesh)
    HumanObjectProperties.set_value("cupsize", 0.3 if args.gender < 0.7 else 0.0, entity_reference=basemesh)
    HumanObjectProperties.set_value("firmness", 0.5, entity_reference=basemesh)

    TargetService.reapply_macro_details(basemesh, remove_zero_weight_targets=True)
    bpy.context.view_layer.update()

    print(f"Adding rig: {args.rig}")
    HumanService.add_builtin_rig(basemesh, args.rig, import_weights=True)
    bpy.context.view_layer.update()

    # Find armature
    armature = None
    for mod in basemesh.modifiers:
        if mod.type == 'ARMATURE' and mod.object:
            armature = mod.object
            break
    if not armature:
        raise RuntimeError("No armature found after rigging")

    # 2. Convert and load clothes
    loaded_assets = []
    for item in args.clothes:
        mhclo = convert_mh_asset(item, "clothes", temp_dir)
        if mhclo:
            obj = load_mhclo_asset(mhclo, basemesh, "Clothes")
            if obj:
                loaded_assets.append(("clothes", item, obj))
        bpy.context.view_layer.update()

    for item in args.hair:
        mhclo = convert_mh_asset(item, "hair", temp_dir)
        if mhclo:
            obj = load_mhclo_asset(mhclo, basemesh, "Hair")
            if obj:
                loaded_assets.append(("hair", item, obj))
        bpy.context.view_layer.update()

    # 3. Export body as GLB
    body_path = os.path.join(out_dir, "body.glb")
    export_glb(body_path, [basemesh], armature)

    # 4. Export each clothing/hair item as separate GLB
    for asset_type, item_name, mesh_obj in loaded_assets:
        glb_path = os.path.join(out_dir, f"{item_name}.glb")
        export_glb(glb_path, [mesh_obj], armature)

    print(f"\nDone! Exported to {out_dir}")
    for f in os.listdir(out_dir):
        if f.endswith(".glb"):
            fpath = os.path.join(out_dir, f)
            size = os.path.getsize(fpath)
            print(f"  {f}: {size / 1024:.1f} KB")


main()
