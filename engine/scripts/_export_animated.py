"""
Build: MPFB character + MH clothes + animation from run_speed.glb → single animated GLB.
"""
import bpy, os, sys

# ── Config ────────────────────────────────────────────────────────────────
MH_DATA = r"C:\Program Files\makehuman-community\makehuman\data"
RUN_SPEED = r"C:\Users\ionco\character\run_speed.glb"
OUTPUT = r"C:\Users\ionco\character\final_character.glb"

# ── MPFB init ─────────────────────────────────────────────────────────────
def ensure_mpfb():
    global _MPFB
    try: return _MPFB
    except NameError: pass
    _orig = bpy.utils.extension_path_user
    def _patched(pkg, *a, **kw):
        try: return _orig(pkg, *a, **kw)
        except ValueError:
            return os.path.join(bpy.utils.resource_path('USER'), "data", "extensions", str(pkg))
    bpy.utils.extension_path_user = _patched
    if "mpfb" not in bpy.context.preferences.addons:
        bpy.ops.preferences.addon_enable(module="mpfb")
    from mpfb.services.locationservice import LocationService
    LocationService._mh_user_data = MH_DATA
    LocationService._mh_auto_user_data = False
    import mpfb as _m
    if _m.MPFB_CONTEXTUAL_INFORMATION is None:
        _m.register()
    _MPFB = True

# ── Converter: .mhpxy → .mhclo ────────────────────────────────────────────
import zipfile, shutil

def _rnz(zf, name):
    import numpy as np
    with zf.open(name) as f: return np.lib.format.read_array(f)

def _dna(arr):
    if arr is None or arr.size == 0: return ""
    return arr.tobytes().split(b"\x00")[0].decode("utf-8", errors="replace")

def convert_and_load(asset_name, asset_type, basemesh, temp_dir):
    adir = os.path.join(MH_DATA, asset_type, asset_name)
    if not os.path.isdir(adir): return None
    mhpxy = npz = None
    texs = {}
    for f in os.listdir(adir):
        fp = os.path.join(adir, f)
        if f.endswith(".mhpxy"): mhpxy = fp
        elif f.endswith(".npz"): npz = fp
        elif f.endswith((".png",".jpg",".jpeg")): texs[f] = fp
    if not mhpxy or not npz: return None

    import numpy as np
    zf = zipfile.ZipFile(mhpxy)
    meta = {}
    for n in zf.namelist():
        meta[n.replace(".npy","")] = _rnz(zf, n)
    zf.close()
    name = _dna(meta.get("name")) or asset_name
    uuid = _dna(meta.get("uuid")) or "0000"
    zdepth = int(meta.get("z_depth", 50))
    geo = np.load(npz)
    coord, texco, fvert, fuvs = geo["coord"], geo["texco"], geo["fvert"], geo["fuvs"]
    rv, w, o = meta["ref_vIdxs"], meta["weights"], meta["offsets"]
    dv = meta.get("deleteVerts")

    out = os.path.join(temp_dir, asset_name)
    os.makedirs(out, exist_ok=True)
    obj_p = os.path.join(out, f"{asset_name}.obj")
    with open(obj_p, "w") as f:
        f.write(f"o {asset_name}\n")
        for v in coord: f.write(f"v {v[0]:.6f} {v[1]:.6f} {v[2]:.6f}\n")
        for uv in texco: f.write(f"vt {uv[0]:.6f} {1-uv[1]:.6f}\n")
        for i in range(len(fvert)):
            vi, ti = fvert[i], fuvs[i]
            if max(ti) > 0:
                f.write(f"f {vi[0]+1}/{ti[0]+1} {vi[1]+1}/{ti[1]+1} {vi[2]+1}/{ti[2]+1} {vi[3]+1}/{ti[3]+1}\n")
            else:
                f.write(f"f {vi[0]+1} {vi[1]+1} {vi[2]+1} {vi[3]+1}\n")

    mhclo_p = os.path.join(out, f"{asset_name}.mhclo")
    with open(mhclo_p, "w") as f:
        f.write(f"name {name}\nobj_file {asset_name}.obj\nmaterial {asset_name}.mhmat\n")
        f.write(f"uuid {uuid}\nz_depth {zdepth}\nx_scale 0 1 1\n"
                f"y_scale 0 1 1\nz_scale 0 1 1\nverts 0\n")
        for i in range(len(rv)):
            f.write(f"{rv[i,0]} {rv[i,1]} {rv[i,2]} {w[i,0]:.6f} {w[i,1]:.6f} {w[i,2]:.6f} "
                    f"{o[i,0]:.6f} {o[i,1]:.6f} {o[i,2]:.6f}\n")
        if dv is not None and np.any(dv):
            f.write("delete_verts\n")
            for idx in np.where(dv)[0]: f.write(f"{idx}\n")
        f.write("vertexboneweights .mhw\n")

    tex_diffuse = tex_normal = None
    for tn, tp in texs.items():
        shutil.copy2(tp, os.path.join(out, tn))
        if "_diffuse" in tn.lower(): tex_diffuse = tn
        elif "_normal" in tn.lower(): tex_normal = tn
    with open(os.path.join(out, f"{asset_name}.mhmat"), "w") as f:
        f.write(f"name {name}\ndiffuseTexture {tex_diffuse or ''}\n"
                f"normalmapTexture {tex_normal or ''}\n")
    from mpfb.services.humanservice import HumanService
    path = HumanService.add_mhclo_asset(mhclo_p, basemesh, asset_type=asset_type,
            subdiv_levels=0, material_type="MAKESKIN", set_up_rigging=True,
            interpolate_weights=True, import_subrig=True, import_weights=True)
    return path

# ── Main ──────────────────────────────────────────────────────────────────
def main():
    from mpfb.services.targetservice import TargetService
    from mpfb.entities.objectproperties import HumanObjectProperties

    ensure_mpfb()
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)

    # Create body
    basemesh = HumanService.create_human()
    basemesh.name = "Character"
    HumanObjectProperties.set_value("gender", 0.5, entity_reference=basemesh)
    HumanObjectProperties.set_value("age", 0.5, entity_reference=basemesh)
    HumanObjectProperties.set_value("muscle", 0.5, entity_reference=basemesh)
    HumanObjectProperties.set_value("weight", 0.5, entity_reference=basemesh)
    HumanObjectProperties.set_value("height", 0.5, entity_reference=basemesh)
    TargetService.reapply_macro_details(basemesh, remove_zero_weight_targets=True)
    bpy.context.view_layer.update()

    HumanService.add_builtin_rig(basemesh, "game_engine", import_weights=True)
    bpy.context.view_layer.update()

    # Find armature
    arm = None
    for m in basemesh.modifiers:
        if m.type == 'ARMATURE' and m.object: arm = m.object; break

    # Load clothes + hair
    temp = os.path.join(os.path.dirname(OUTPUT), "_conv")
    for item, atype in [("male_casualsuit02", "Clothes"), ("bob02", "Hair")]:
        convert_and_load(item, atype, basemesh, temp)
        bpy.context.view_layer.update()

    # Import run_speed.glb animation
    bpy.ops.import_scene.gltf(filepath=RUN_SPEED)
    bpy.context.view_layer.update()

    # Find the imported armature from run_speed
    src_arm = None
    for o in bpy.data.objects:
        if o.type == 'ARMATURE' and o != arm and 'rig' not in o.name.lower():
            if o.animation_data and o.animation_data.action:
                src_arm = o
                break

    if src_arm and src_arm.animation_data and src_arm.animation_data.action:
        action = src_arm.animation_data.action
        print(f"Found animation: {action.name} ({action.frame_range[0]:.0f}-{action.frame_range[1]:.0f})")
        # Copy action to our armature
        arm.animation_data_create()
        arm.animation_data.action = action
        bpy.context.scene.frame_start = int(action.frame_range[0])
        bpy.context.scene.frame_end = int(action.frame_range[1])
        print(f"Animation copied to {arm.name}")
    else:
        print("No animation found in run_speed.glb")

    # Delete source armature
    if src_arm:
        bpy.data.objects.remove(src_arm, do_unlink=True)

    # Export combined GLB with all meshes + single armature
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    basemesh.select_set(True)
    for o in bpy.data.objects:
        if o.type == 'MESH' and o != basemesh and o.parent == arm:
            o.select_set(True)

    bpy.ops.export_scene.gltf(
        filepath=OUTPUT,
        use_selection=True,
        export_format='GLB',
        export_texcoords=True,
        export_normals=True,
        export_materials='EXPORT',
        export_animations=True,
        export_skins=True,
        export_image_format='AUTO',
        export_force_sampling=True,
    )
    size = os.path.getsize(OUTPUT)
    print(f"\nExported: {OUTPUT} ({size/1024/1024:.1f} MB)")

main()
