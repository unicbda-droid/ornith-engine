"""Blender script: Create MPFB character body → export body.glb with game_engine skeleton.

For clothing/hair, use export_separate_glb.py with a MakeHuman DAE export instead.

Usage (body only):
  blender --background --python export_character_glb.py -- \\
    --name "Character" --gender 0.5 --age 0.5 --muscle 0.5 --weight 0.5 \\
    --rig game_engine --output "C:/path/to/body.glb"

Matches the 'game engine' skeleton used by run_speed.glb (69 bones).
"""

import argparse
import os
import sys


_MPFB_INITIALIZED = False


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
                bpy.utils.resource_path('USER'), "data", "extensions",
                str(package)
            )
    bpy.utils.extension_path_user = _patched

    # Set MakeHuman data path BEFORE MPFB registers (LocationService reads it in __init__)
    mh_data_path = r"C:\Program Files\makehuman-community\makehuman\data"
    if os.path.isdir(mh_data_path):
        # We need to register MPFB enough to access preferences, then set it
        # First, add the addon (this calls register, which creates LocationService)
        # But we can directly patch LocationService after
        pass

    if "mpfb" not in bpy.context.preferences.addons:
        bpy.ops.preferences.addon_enable(module="mpfb")

    # Force-set the MakeHuman data path on LocationService singleton
    from mpfb.services.locationservice import LocationService
    if os.path.isdir(mh_data_path):
        LocationService._mh_user_data = mh_data_path
        LocationService._mh_auto_user_data = False
        print(f"MakeHuman data path set to: {mh_data_path}")
    else:
        print(f"WARNING: MakeHuman data not found at {mh_data_path}")

    import mpfb as _m
    if _m.MPFB_CONTEXTUAL_INFORMATION is None:
        _m.register()
    _MPFB_INITIALIZED = True


def create_character(name, age, gender, muscle, weight, height, rig_name, output_path):
    import bpy
    _ensure_mpfb()

    from mpfb.services.humanservice import HumanService
    from mpfb.services.targetservice import TargetService
    from mpfb.entities.objectproperties import HumanObjectProperties
    from mpfb.services.objectservice import ObjectService

    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)

    basemesh = HumanService.create_human()
    if basemesh is None:
        raise RuntimeError("HumanService.create_human() returned None")

    basemesh.name = name
    bpy.context.view_layer.update()

    HumanObjectProperties.set_value("gender", max(0.0, min(1.0, gender)), entity_reference=basemesh)
    HumanObjectProperties.set_value("age", max(0.0, min(1.0, age)), entity_reference=basemesh)
    HumanObjectProperties.set_value("muscle", max(0.0, min(1.0, muscle)), entity_reference=basemesh)
    HumanObjectProperties.set_value("weight", max(0.0, min(1.0, weight)), entity_reference=basemesh)
    HumanObjectProperties.set_value("height", max(0.0, min(1.0, height)), entity_reference=basemesh)
    HumanObjectProperties.set_value("proportions", 0.5, entity_reference=basemesh)
    HumanObjectProperties.set_value("cupsize", 0.3 if gender < 0.7 else 0.0, entity_reference=basemesh)
    HumanObjectProperties.set_value("firmness", 0.5, entity_reference=basemesh)

    TargetService.reapply_macro_details(basemesh, remove_zero_weight_targets=True)
    bpy.context.view_layer.update()

    # Add rig matching run_speed.glb skeleton
    print(f"Adding rig: {rig_name}")
    HumanService.add_builtin_rig(basemesh, rig_name, import_weights=True)
    bpy.context.view_layer.update()

    # Select basemesh + armature for export
    bpy.ops.object.select_all(action="DESELECT")
    basemesh.select_set(True)
    armature = None
    for mod in basemesh.modifiers:
        if mod.type == 'ARMATURE' and mod.object:
            armature = mod.object
            break
    if armature:
        armature.select_set(True)

    bpy.context.view_layer.update()

    # Export as GLB with embedded textures, matching game_engine skeleton
    bpy.ops.export_scene.gltf(
        filepath=output_path,
        use_selection=True,
        export_format='GLB',
        export_texcoords=True,
        export_normals=True,
        export_materials='EXPORT',
        export_animations=False,
        export_skins=True,
        export_all_influences=False,
        export_def_bones=False,
        export_image_format='AUTO',
        export_texture_dir='',
        export_original_specular=False,
    )

    print(f"GLB exported to: {output_path}")
    return output_path


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--name", default="Character")
    parser.add_argument("--age", type=float, default=0.5)
    parser.add_argument("--gender", type=float, default=0.5)
    parser.add_argument("--muscle", type=float, default=0.5)
    parser.add_argument("--weight", type=float, default=0.5)
    parser.add_argument("--height", type=float, default=0.5)
    parser.add_argument("--rig", default="game_engine")
    parser.add_argument("--output", required=True)

    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    args = parser.parse_args(argv)

    out = os.path.abspath(args.output)
    os.makedirs(os.path.dirname(out), exist_ok=True)

    print(f"Creating character '{args.name}' (age={args.age}, gender={args.gender})")
    print(f"  rig={args.rig}")
    result = create_character(
        name=args.name,
        age=args.age,
        gender=args.gender,
        muscle=args.muscle,
        weight=args.weight,
        height=args.height,
        rig_name=args.rig,
        output_path=out,
    )
    print(f"Done: {result}")


if __name__ == "__main__":
    main()
