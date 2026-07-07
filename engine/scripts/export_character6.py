"""Export a naked black female MakeHuman character as GLB."""
import bpy, os, sys

OUTPUT_DIR = r"C:\Users\ionco\build\character6\Release"
CHAR_NAME  = "Character6"
MH_DATA    = r"C:\Program Files\makehuman-community\makehuman\data"

_MPFB_INITIALIZED = False

def _ensure_mpfb():
    global _MPFB_INITIALIZED
    if _MPFB_INITIALIZED: return
    import bpy
    _orig = bpy.utils.extension_path_user
    def _patched(package, *a, **kw):
        try: return _orig(package, *a, **kw)
        except ValueError: return os.path.join(bpy.utils.resource_path('USER'), "data", "extensions", str(package))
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

def _make_principled_material(name, diffuse_path=None):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    tree = mat.node_tree
    tree.nodes.clear()
    principled = tree.nodes.new('ShaderNodeBsdfPrincipled')
    output = tree.nodes.new('ShaderNodeOutputMaterial')
    tree.links.new(principled.outputs['BSDF'], output.inputs['Surface'])
    if diffuse_path and os.path.isfile(diffuse_path):
        tex_img = tree.nodes.new('ShaderNodeTexImage')
        tex_img.image = bpy.data.images.load(diffuse_path)
        tree.links.new(tex_img.outputs['Color'], principled.inputs['Base Color'])
    return mat

def main():
    output_path = os.path.join(OUTPUT_DIR, f"{CHAR_NAME}.glb")
    os.makedirs(OUTPUT_DIR, exist_ok=True)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.engine = 'BLENDER_EEVEE'

    _ensure_mpfb()
    from mpfb.services.humanservice import HumanService
    from mpfb.services.targetservice import TargetService
    from mpfb.entities.objectproperties import HumanObjectProperties

    print("Creating MPFB human (black female)...")
    # African female — use macro_detail_dict for race
    macro = TargetService.get_default_macro_info_dict()
    macro["race"]["african"] = 1.0
    macro["race"]["asian"] = 0.0
    macro["race"]["caucasian"] = 0.0
    macro["gender"] = 1.0   # female
    macro["age"] = 0.5
    macro["muscle"] = 0.5
    macro["weight"] = 0.5
    macro["height"] = 0.5
    macro["proportions"] = 0.6
    macro["cupsize"] = 0.5
    macro["firmness"] = 0.5

    basemesh = HumanService.create_human(macro_detail_dict=macro)
    if basemesh is None:
        raise RuntimeError("HumanService.create_human() returned None")
    basemesh.name = CHAR_NAME
    bpy.context.view_layer.update()

    # These still need to be set manually for macro storage
    HumanObjectProperties.set_value("gender", macro["gender"], entity_reference=basemesh)
    HumanObjectProperties.set_value("age", macro["age"], entity_reference=basemesh)
    HumanObjectProperties.set_value("muscle", macro["muscle"], entity_reference=basemesh)
    HumanObjectProperties.set_value("weight", macro["weight"], entity_reference=basemesh)
    HumanObjectProperties.set_value("height", macro["height"], entity_reference=basemesh)
    HumanObjectProperties.set_value("proportions", macro["proportions"], entity_reference=basemesh)
    HumanObjectProperties.set_value("cupsize", macro["cupsize"], entity_reference=basemesh)
    HumanObjectProperties.set_value("firmness", macro["firmness"], entity_reference=basemesh)

    TargetService.reapply_macro_details(basemesh, remove_zero_weight_targets=True)
    bpy.context.view_layer.update()

    print("Adding rig: game_engine")
    HumanService.add_builtin_rig(basemesh, "game_engine", import_weights=True)
    bpy.context.view_layer.update()

    armature = None
    for mod in basemesh.modifiers:
        if mod.type == 'ARMATURE' and mod.object:
            armature = mod.object
            armature.name = f"{CHAR_NAME}.rig"
    if not armature:
        print("Error: no armature found")
        sys.exit(1)
    print(f"Armature: {armature.name}, bones: {len(armature.data.bones)}")

    basemesh.name = f"{CHAR_NAME}.body"

    # Load skin texture — prefer dark-skinned female
    user_skin_dir = r"C:\Users\ionco\Desktop\Makehuman\textures"
    mh_skin_dir = os.path.join(MH_DATA, "skins", "textures")
    skin_path = None
    for d in [user_skin_dir, mh_skin_dir]:
        if not os.path.isdir(d): continue
        for f in sorted(os.listdir(d)):
            low = f.lower()
            if low.endswith(('.png','.jpg')) and 'diffuse' in low and 'female' in low and 'dark' in low:
                skin_path = os.path.join(d, f); break
        if skin_path: break
    if not skin_path:
        for d in [user_skin_dir, mh_skin_dir]:
            if not os.path.isdir(d): continue
            for f in sorted(os.listdir(d)):
                if f.endswith(('.png','.jpg')) and 'diffuse' in f.lower():
                    skin_path = os.path.join(d, f); break
            if skin_path: break
    if skin_path:
        print(f"Skin: {skin_path}")

    mat = _make_principled_material(f"{CHAR_NAME}Skin", diffuse_path=skin_path)
    basemesh.data.materials.clear()
    basemesh.data.materials.append(mat)

    for img in bpy.data.images:
        if img.source == 'FILE' and not img.packed_file:
            try: img.pack()
            except: pass

    # Rest pose
    bpy.context.view_layer.objects.active = armature
    bpy.ops.object.mode_set(mode='POSE')
    bpy.ops.pose.select_all(action='SELECT')
    bpy.ops.pose.rot_clear()
    bpy.ops.pose.loc_clear()
    bpy.ops.pose.scale_clear()
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.context.view_layer.update()

    print(f"\nExporting to: {output_path}")
    for mod in basemesh.modifiers:
        print(f"  Modifier: {mod.name} ({mod.type})")

    bpy.ops.object.select_all(action='DESELECT')
    armature.select_set(True)
    basemesh.select_set(True)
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
        export_animations=False,
        export_apply=True,
    )
    size_mb = os.path.getsize(output_path) / (1024*1024)
    print(f"\nDone! {size_mb:.1f} MB → {output_path}")
    for o in bpy.data.objects:
        if o.type == 'MESH':
            mats = [s.material.name if s.material else "None" for s in o.material_slots]
            print(f"  MESH {o.name}: {len(o.data.vertices)} verts, mats={mats}")
    print(f"  ARMATURE {armature.name}: {len(armature.data.bones)} bones")

if __name__ == "__main__":
    main()
