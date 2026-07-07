"""
Blender Pipeline: Import MakeHuman DAE → export body/clothes/hair as separate GLBs.

Workflow:
  1. Export character from MakeHuman GUI as DAE with "game engine" skeleton
  2. Run this script to split into separate GLB files

Usage:
  blender --background --python export_separate_glb.py -- \\
      --dae "path/to/character.dae" \\
      --output "path/to/output_dir"

Ouput:
  output_dir/
    body.glb          # Body mesh with skeleton
    male_casualsuit02.glb  # Each clothing/hair item as separate GLB
    bob02.glb

All GLBs share the same game_engine skeleton. The game engine loads the
skeleton from body.glb and attaches clothing/hair meshes to it.
"""

import bpy, os, sys, argparse


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def import_dae(dae_path):
    print(f"Importing DAE: {dae_path}")
    if not os.path.exists(dae_path):
        raise FileNotFoundError(f"DAE not found: {dae_path}")
    bpy.ops.wm.collada_import(filepath=dae_path)


def find_armature():
    for obj in bpy.data.objects:
        if obj.type == 'ARMATURE':
            return obj
    return None


def get_mesh_objects():
    meshes = []
    for obj in bpy.data.objects:
        if obj.type == 'MESH':
            meshes.append(obj)
    return meshes


def duplicate_mesh_with_armature(src_mesh, armature, name):
    """Duplicate a mesh object and assign it to the armature."""
    bpy.ops.object.select_all(action='DESELECT')
    src_mesh.select_set(True)
    bpy.context.view_layer.objects.active = src_mesh
    bpy.ops.object.duplicate()
    dup = bpy.context.active_object
    dup.name = name

    arm_mod = dup.modifiers.new(name="Armature", type='ARMATURE')
    arm_mod.object = armature
    arm_mod.use_vertex_groups = True

    dup.parent = armature
    return dup


def export_glb(filepath, objects_to_export, armature, animations=True):
    """Export selected objects as GLB."""
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects_to_export:
        obj.select_set(True)
    if armature:
        armature.select_set(True)

    bpy.ops.export_scene.gltf(
        filepath=filepath,
        export_format='GLB',
        export_image_format='AUTO',
        export_skins=True,
        export_animations=animations,
        export_force_sampling=True,
        export_apply=True,
        use_selection=True,
    )
    print(f"Exported: {filepath}")


def classify_mesh(obj, asset_names):
    """Classify a mesh as 'body', 'clothes', 'hair', or 'unknown'."""
    name = obj.name.lower()
    for asset in asset_names.get("clothes", []):
        if asset.lower() in name:
            return "clothes", asset
    for asset in asset_names.get("hair", []):
        if asset.lower() in name:
            return ("hair", asset)
    # Default: first mesh or unnamed mesh is the body
    return ("body", None)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--dae", required=True, help="Path to MakeHuman DAE export")
    parser.add_argument("--output", required=True, help="Output directory for GLB files")
    parser.add_argument("--body-name", default="body", help="Body GLB filename (default: body)")
    parser.add_argument("--clothes", nargs="*", help="Clothing asset names to identify in DAE")
    parser.add_argument("--hair", nargs="*", help="Hair asset names to identify in DAE")
    parser.add_argument("--no-anim", action="store_true", help="Export without animations")
    parser.add_argument("--all-separate", action="store_true",
                        help="Export each mesh object as a separate GLB")

    # Filter out Blender's own args
    argv = sys.argv
    if "--" in argv:
        argv = argv[argv.index("--") + 1:]
    else:
        argv = []

    args = parser.parse_args(argv)

    asset_names = {
        "clothes": args.clothes or [],
        "hair": args.hair or [],
    }

    out_dir = args.output
    os.makedirs(out_dir, exist_ok=True)

    clear_scene()
    import_dae(args.dae)

    arm = find_armature()
    if not arm:
        print("ERROR: No armature found in DAE")
        sys.exit(1)
    print(f"Armature: {arm.name}, bones: {len(arm.data.bones)}")
    for b in arm.data.bones:
        print(f"  bone: {b.name}")

    meshes = get_mesh_objects()
    if not meshes:
        print("ERROR: No mesh objects found in DAE")
        sys.exit(1)

    print(f"\nFound {len(meshes)} mesh objects:")
    for m in meshes:
        verts = len(m.data.vertices)
        mats = len(m.material_slots)
        print(f"  {m.name}: {verts} verts, {mats} materials")

    if args.all_separate:
        # Export each mesh as its own GLB + skeleton
        for i, m in enumerate(meshes):
            glb_name = f"{m.name}.glb"
            glb_path = os.path.join(out_dir, glb_name)
            export_glb(glb_path, [m], arm, animations=not args.no_anim)
    else:
        # Group meshes by classification
        groups = {"body": [], "clothes": {}, "hair": {}, "unknown": []}

        for m in meshes:
            cat, label = classify_mesh(m, asset_names)
            if cat == "body":
                groups["body"].append(m)
            elif cat in ("clothes", "hair"):
                key = label or f"{cat}_{len(groups[cat])}"
                if key not in groups[cat]:
                    groups[cat][key] = []
                groups[cat][key].append(m)
            else:
                groups["unknown"].append(m)

        print(f"\nClassification:")
        print(f"  Body: {[o.name for o in groups['body']]}")
        for name, objs in groups["clothes"].items():
            print(f"  Clothes '{name}': {[o.name for o in objs]}")
        for name, objs in groups["hair"].items():
            print(f"  Hair '{name}': {[o.name for o in objs]}")
        if groups["unknown"]:
            print(f"  Unknown: {[o.name for o in groups['unknown']]}")

        # Export body GLB
        if groups["body"]:
            body_path = os.path.join(out_dir, f"{args.body_name}.glb")
            export_glb(body_path, groups["body"], arm, animations=not args.no_anim)

        # Export each clothing item
        for name, objs in groups["clothes"].items():
            glb_path = os.path.join(out_dir, f"{name}.glb")
            export_glb(glb_path, objs, arm, animations=not args.no_anim)

        # Export each hair item
        for name, objs in groups["hair"].items():
            glb_path = os.path.join(out_dir, f"{name}.glb")
            export_glb(glb_path, objs, arm, animations=not args.no_anim)

        # Export unknown as separate GLBs
        for m in groups["unknown"]:
            glb_path = os.path.join(out_dir, f"{m.name}.glb")
            export_glb(glb_path, [m], arm, animations=not args.no_anim)

    print("\nDone!")


main()
