"""
Full pipeline: MPFB character + clothes/hair + animation + embedded textures → single GLB.

Usage:
  blender --background --python export_complete_character.py -- \\
    --name "Character" --gender 0.5 --age 0.5 --rig game_engine \\
    --clothes male_casualsuit02 --hair bob02 \\
    --animation "C:/path/to/run_speed.glb" \\
    --output "C:/path/to/character.glb"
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


# ── Material helpers: create clean Principled BSDF materials ───────────────

def _load_image_once(path):
    """Load an image, avoiding .001 duplicates."""
    import bpy
    basename = os.path.basename(path)
    name_no_ext = os.path.splitext(basename)[0]
    for name in (basename, name_no_ext):
        existing = bpy.data.images.get(name)
        if existing:
            return existing
    return bpy.data.images.load(path)

def _make_principled_material(mat_name, diffuse_path=None, normal_path=None):
    """Create a new material with Principled BSDF + optional textures."""
    import bpy
    existing = bpy.data.materials.get(mat_name)
    if existing:
        bpy.data.materials.remove(existing)
    mat = bpy.data.materials.new(mat_name)
    mat.use_nodes = True
    tree = mat.node_tree
    tree.nodes.clear()

    principled = tree.nodes.new('ShaderNodeBsdfPrincipled')
    principled.location = (0, 0)
    output = tree.nodes.new('ShaderNodeOutputMaterial')
    output.location = (400, 0)
    tree.links.new(principled.outputs['BSDF'], output.inputs['Surface'])

    if diffuse_path and os.path.isfile(diffuse_path):
        img = _load_image_once(diffuse_path)
        tex = tree.nodes.new('ShaderNodeTexImage')
        tex.image = img
        tex.location = (-400, 0)
        tree.links.new(tex.outputs['Color'], principled.inputs['Base Color'])

    if normal_path and os.path.isfile(normal_path):
        img = _load_image_once(normal_path)
        tex = tree.nodes.new('ShaderNodeTexImage')
        tex.image = img
        tex.location = (-400, -300)
        nm = tree.nodes.new('ShaderNodeNormalMap')
        nm.location = (-200, -300)
        tree.links.new(tex.outputs['Color'], nm.inputs['Color'])
        tree.links.new(nm.outputs['Normal'], principled.inputs['Normal'])

    return mat


def get_skin_path(gender=0.5, age=0.5):
    """Choose best skin texture based on gender/age."""
    prefix = "young"
    if age > 0.7: prefix = "old"
    elif age > 0.3: prefix = "middleage"
    gender_str = "male" if gender >= 0.5 else "female"
    candidates = [
        f"{prefix}_lightskinned_{gender_str}_diffuse2.png",
        f"{prefix}_lightskinned_{gender_str}_diffuse.png",
        "young_lightskinned_male_diffuse2.png",
    ]
    for c in candidates:
        p = os.path.join(MH_DATA, "skins", "textures", c)
        if os.path.isfile(p): return p
    return None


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

    zf = zipfile.ZipFile(mhpxy_path)
    meta = {}
    for name in zf.namelist():
        meta[name.replace(".npy", "")] = _read_npy_from_zip(zf, name)
    zf.close()

    name = _decode_npy_bytes(meta.get("name")) or asset_name
    uuid = _decode_npy_bytes(meta.get("uuid")) or "00000000-0000-0000-0000-000000000000"
    z_depth = int(meta.get("z_depth", 50))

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

    out_subdir = os.path.join(output_dir, asset_name)
    os.makedirs(out_subdir, exist_ok=True)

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

    mhclo_path = os.path.join(out_subdir, f"{asset_name}.mhclo")
    with open(mhclo_path, "w", encoding="utf-8") as f:
        f.write("# Converted from MakeHuman .mhpxy/.npz\n")
        f.write("name {}\n".format(name))
        f.write("tag female, base, mesh, human, adult\n")
        f.write("obj_file {}.obj\n".format(asset_name))
        f.write("material {}.mhmat\n".format(asset_name))
        f.write("uuid {}\n".format(uuid))
        f.write("x_scale 0 1 1.0\n")
        f.write("y_scale 0 1 1.0\n")
        f.write("z_scale 0 1 1.0\n")
        f.write("z_depth {}\n".format(z_depth))
        f.write("verts 0\n")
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

    tex_diffuse = tex_normal = None
    for tex_name, tex_path in tex_paths.items():
        dst = os.path.join(out_subdir, tex_name)
        shutil.copy2(tex_path, dst)
        lower = tex_name.lower()
        if "_diffuse" in lower or "_dif" in lower:
            tex_diffuse = tex_name
        elif "_normal" in lower or "_nrm" in lower:
            tex_normal = tex_name

    with open(os.path.join(out_subdir, f"{asset_name}.mhmat"), "w", encoding="utf-8") as f:
        f.write("name {}\n".format(name))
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
            f.write("diffuseTexture {}\n".format(tex_diffuse))
        if tex_normal:
            f.write("normalmapTexture {}\n".format(tex_normal))

    print(f"  Converted: {mhclo_path}")
    return mhclo_path


# ── Main ────────────────────────────────────────────────────────────────────

def main():
    parser = argparse.ArgumentParser(description="Export complete character as GLB")
    parser.add_argument("--name", default="Character")
    parser.add_argument("--age", type=float, default=0.5)
    parser.add_argument("--gender", type=float, default=0.5)
    parser.add_argument("--muscle", type=float, default=0.5)
    parser.add_argument("--weight", type=float, default=0.5)
    parser.add_argument("--height", type=float, default=0.5)
    parser.add_argument("--rig", default="game_engine")
    parser.add_argument("--clothes", nargs="*", default=[])
    parser.add_argument("--hair", nargs="*", default=[])
    parser.add_argument("--animation", default="",
                        help="Path to .glb with animation to transfer (e.g. run_speed.glb)")
    parser.add_argument("--output", required=True)
    parser.add_argument("--temp-dir", default="",
                        help="Temp directory for converted .mhclo files")

    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    args = parser.parse_args(argv)

    import bpy

    output_path = os.path.abspath(args.output)
    os.makedirs(os.path.dirname(output_path), exist_ok=True)
    temp_dir = args.temp_dir or os.path.join(os.path.dirname(output_path), "_conv")
    os.makedirs(temp_dir, exist_ok=True)

    # ── 1. Clear scene ─────────────────────────────────────────────────
    for attr in ['objects', 'meshes', 'armatures', 'materials', 'images', 'actions', 'lights']:
        coll = getattr(bpy.data, attr, None)
        if coll:
            for item in list(coll):
                coll.remove(item, do_unlink=True)

    # ── 2. Create MPFB character ────────────────────────────────────────
    _ensure_mpfb()
    from mpfb.services.humanservice import HumanService
    from mpfb.services.targetservice import TargetService
    from mpfb.entities.objectproperties import HumanObjectProperties

    print("Creating MPFB human...")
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
    print(f"Armature: {armature.name}, bones: {len(armature.data.bones)}")

    # Clean vertex groups: remove non-bone groups from ALL meshes
    bone_names = set(b.name for b in armature.data.bones)
    all_meshes = [basemesh]
    for o in bpy.data.objects:
        if o.type == 'MESH' and o != basemesh and o.parent == armature:
            all_meshes.append(o)
    for m in all_meshes:
        n_removed = 0
        for vg in list(m.vertex_groups):
            if vg.name not in bone_names:
                m.vertex_groups.remove(vg)
                n_removed += 1
        print(f"  Cleaned '{m.name}': removed {n_removed} non-bone groups, kept {len(m.vertex_groups)}")

    # Remove vertices with zero bone weight (from JointCube/HelperGeometry groups)
    import bmesh
    for m in all_meshes:
        bm = bmesh.new()
        bm.from_mesh(m.data)
        bm.verts.ensure_lookup_table()
        # Build deform layer
        deform = bm.verts.layers.deform.active
        if deform is None:
            continue
        verts_to_remove = [v for v in bm.verts if v[deform] is None or len(v[deform]) == 0]
        if verts_to_remove:
            print(f"  Removing {len(verts_to_remove)} zero-weight vertices from '{m.name}'")
            bmesh.ops.delete(bm, geom=verts_to_remove, context='VERTS')
            bm.to_mesh(m.data)
            m.data.update()
        bm.free()

    # ── 3. Replace body material with clean Principled BSDF ────────────
    print("\nReplacing body material...")
    # Remove any existing material slots
    basemesh.data.materials.clear()
    skin_path = get_skin_path(args.gender, args.age)
    mat = _make_principled_material(f"{args.name}Skin", diffuse_path=skin_path)
    basemesh.data.materials.append(mat)
    if skin_path:
        print(f"  Body material created with skin: {skin_path}")
    else:
        print(f"  Body material created (no skin texture found)")

    # ── 4. Convert and load clothes/hair ───────────────────────────────
    loaded_objs = []
    for item in args.clothes:
        mhclo = convert_mh_asset(item, "clothes", temp_dir)
        if mhclo:
            print(f"  Loading clothes: {item}")
            import bpy
            obj = HumanService.add_mhclo_asset(
                mhclo, basemesh,
                asset_type="Clothes", subdiv_levels=0,
                material_type="MAKESKIN", set_up_rigging=True,
                interpolate_weights=True, import_subrig=True, import_weights=True
            )
            if obj:
                loaded_objs.append(("clothes", item, obj))
            bpy.context.view_layer.update()

    for item in args.hair:
        mhclo = convert_mh_asset(item, "hair", temp_dir)
        if mhclo:
            print(f"  Loading hair: {item}")
            import bpy
            obj = HumanService.add_mhclo_asset(
                mhclo, basemesh,
                asset_type="Hair", subdiv_levels=0,
                material_type="MAKESKIN", set_up_rigging=True,
                interpolate_weights=True, import_subrig=True, import_weights=True
            )
            if obj:
                loaded_objs.append(("hair", item, obj))
            bpy.context.view_layer.update()

    # Clean vertex groups on clothes/hair meshes too
    bone_names = set(b.name for b in armature.data.bones)
    child_meshes = []
    for o in bpy.data.objects:
        if o.type == 'MESH' and o != basemesh and o.parent == armature:
            child_meshes.append(o)
            n_removed = 0
            for vg in list(o.vertex_groups):
                if vg.name not in bone_names:
                    o.vertex_groups.remove(vg)
                    n_removed += 1
            if n_removed:
                print(f"  Cleaned '{o.name}': removed {n_removed} non-bone groups, kept {len(o.vertex_groups)}")
    for o in child_meshes:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bm.verts.ensure_lookup_table()
        deform = bm.verts.layers.deform.active
        if deform is None:
            bm.free()
            continue
        verts_to_remove = [v for v in bm.verts if v[deform] is None or len(v[deform]) == 0]
        if verts_to_remove:
            print(f"  Removing {len(verts_to_remove)} zero-weight vertices from '{o.name}'")
            bmesh.ops.delete(bm, geom=verts_to_remove, context='VERTS')
            bm.to_mesh(o.data)
            o.data.update()
        bm.free()

    # Apply location/rotation/scale on clothes/hair so they're not offset from body
    for o in child_meshes:
        if any(o.location) or any(o.rotation_euler) or o.scale != (1,1,1):
            bpy.context.view_layer.objects.active = o
            bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
            print(f"  Applied transform on '{o.name}'")

    # ── 5. Replace clothes/hair materials with clean Principled BSDF ───
    print("\nReplacing clothes/hair materials...")
    for typ, item_name, mesh_obj in loaded_objs:
        mesh_obj.data.materials.clear()
        # Find texture files in the temp conversion output
        conv_dir = os.path.join(temp_dir, item_name)
        diffuse_path = normal_path = None
        if os.path.isdir(conv_dir):
            for f in os.listdir(conv_dir):
                if f.endswith(('.png', '.jpg')):
                    fp = os.path.join(conv_dir, f)
                    if '_diffuse' in f.lower() or '_dif' in f.lower() or 'diffuse' in f.lower():
                        diffuse_path = fp
                    elif '_normal' in f.lower() or '_nrm' in f.lower() or 'normal' in f.lower():
                        normal_path = fp
            # If only one texture found, use it as diffuse
            if not diffuse_path:
                for f in os.listdir(conv_dir):
                    if f.endswith(('.png', '.jpg')):
                        diffuse_path = os.path.join(conv_dir, f)
                        break
        mat_name = f"{args.name}.{item_name}"
        mat = _make_principled_material(mat_name,
            diffuse_path=diffuse_path, normal_path=normal_path)
        # Hair: use texture alpha for transparency
        if typ == "hair":
            tree = mat.node_tree
            principled = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
            # Connect texture alpha to Principled Alpha input
            tex_node = next((n for n in tree.nodes if n.type == 'TEX_IMAGE'), None)
            if tex_node and tex_node.outputs.get('Alpha'):
                tree.links.new(tex_node.outputs['Alpha'], principled.inputs['Alpha'])
            mat.blend_method = 'BLEND'
        mesh_obj.data.materials.append(mat)
        print(f"  {item_name}: {os.path.basename(diffuse_path) if diffuse_path else 'no texture'}")

    # ── 6. Pack all images into blend file ─────────────────────────────
    print("\nPacking images...")
    for img in bpy.data.images:
        if img.source == 'FILE' and not img.packed_file:
            try:
                img.pack()
                print(f"  Packed: {img.name}")
            except Exception as e:
                print(f"  Failed to pack {img.name}: {e}")

    # ── 7. Import animation (optional) ─────────────────────────────────
    has_anim = False
    if args.animation and os.path.isfile(args.animation):
        print(f"\nImporting animation from: {args.animation}")
        bpy.ops.import_scene.gltf(filepath=args.animation)
        bpy.context.view_layer.update()

        action = None
        for o in bpy.data.objects:
            if o.type == 'ARMATURE' and o != armature:
                if o.animation_data and o.animation_data.action:
                    action = o.animation_data.action
                    bpy.data.objects.remove(o, do_unlink=True)
                    break

        if not action:
            for a in bpy.data.actions:
                if a.frame_range[1] > a.frame_range[0]:
                    action = a
                    break

        if action:
            armature.animation_data_create()
            armature.animation_data.action = action
            bpy.context.scene.frame_start = int(action.frame_range[0])
            bpy.context.scene.frame_end = int(action.frame_range[1])
            print(f"  Animation '{action.name}' copied ({int(action.frame_range[0])}-{int(action.frame_range[1])})")
            has_anim = True
        else:
            print("  No animation found in imported GLB")

    # ── 8. Ensure armature in rest pose before export ─────────────────
    print("\nResetting armature to rest pose...")
    bpy.context.view_layer.objects.active = armature
    bpy.ops.object.mode_set(mode='POSE')
    bpy.ops.pose.select_all(action='SELECT')
    bpy.ops.pose.rot_clear()
    bpy.ops.pose.loc_clear()
    bpy.ops.pose.scale_clear()
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.context.view_layer.update()

    # ── 9. Export combined GLB ─────────────────────────────────────────
    print(f"\nExporting to: {output_path}")
    bpy.ops.object.select_all(action='DESELECT')
    armature.select_set(True)
    basemesh.select_set(True)
    for o in bpy.data.objects:
        if o.type == 'MESH' and o != basemesh and o.parent == armature:
            o.select_set(True)

    bpy.ops.export_scene.gltf(
        filepath=output_path,
        use_selection=True,
        export_format='GLB',
        export_texcoords=True,
        export_normals=True,
        export_materials='EXPORT',
        export_skins=True,
        export_all_influences=False,
        export_image_format='AUTO',
        export_texture_dir='',
        export_animations=bool(args.animation and os.path.isfile(args.animation)),
        export_force_sampling=True,
    )

    size_mb = os.path.getsize(output_path) / (1024 * 1024)
    print(f"\nDone! {size_mb:.1f} MB → {output_path}")

    # List meshes in output
    import bpy
    print("\nObjects in scene:")
    for o in bpy.data.objects:
        if o.type == 'MESH':
            mats = [s.material.name if s.material else "None" for s in o.material_slots]
            print(f"  MESH {o.name}: {len(o.data.vertices)} verts, {len(o.data.uv_layers)} UV, materials={mats}")
    print(f"  ARMATURE {armature.name}: {len(armature.data.bones)} bones")


if __name__ == "__main__":
    main()
