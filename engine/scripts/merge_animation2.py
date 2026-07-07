"""
Merge combined_character.glb with idle_cycle.glb and walk_cycle.glb into one animated GLB.
Usage: blender --background --python merge_animation2.py -- <output> <char_glb> <idle_glb> <walk_glb>
"""
import bpy, os, sys

def import_glb(path):
    bpy.ops.import_scene.gltf(filepath=path)

def find_armature(exclude=None):
    for obj in bpy.data.objects:
        if obj.type == 'ARMATURE' and (exclude is None or obj.name != exclude):
            return obj
    return None

def copy_action(src_armature, dst_armature, action_name):
    if not (src_armature.animation_data and src_armature.animation_data.action):
        return False
    src_action = src_armature.animation_data.action
    print(f"  Found action: '{src_action.name}'")
    dst_armature.animation_data_create()
    dst_action = src_action.copy()
    dst_action.name = f"{action_name}"
    dst_armature.animation_data.action = dst_action
    bpy.context.view_layer.update()
    print(f"  Copied as '{dst_action.name}'")
    return True

def main():
    # Accept args after --; fallback to defaults for character2
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if len(args) >= 4:
        output = args[0]
        char_glb = args[1]
        idle_glb = args[2]
        walk_glb = args[3]
    else:
        output = "C:\\Users\\ionco\\build\\character2\\Release\\animated_character.glb"
        char_glb = "C:\\Users\\ionco\\build\\character2\\Release\\combined_character.glb"
        idle_glb = "C:\\Users\\ionco\\build\\character2\\Release\\idle_cycle.glb"
        walk_glb = "C:\\Users\\ionco\\build\\character2\\Release\\walk_cycle.glb"

    if not os.path.exists(char_glb):
        print(f"ERROR: {char_glb} not found"); return 1
    if not os.path.exists(idle_glb):
        print(f"ERROR: {idle_glb} not found"); return 1
    if not os.path.exists(walk_glb):
        print(f"ERROR: {walk_glb} not found"); return 1

    # Import character
    import_glb(char_glb)
    char_arm = find_armature()
    if not char_arm: print("ERROR: no armature in character GLB"); return 1
    char_name = char_arm.name
    char_meshes = [o for o in bpy.data.objects if o.type == 'MESH' and o.parent == char_arm]
    print(f"Character armature: '{char_name}', {len(char_meshes)} meshes")

    # Import idle cycle
    print("\n--- Merging idle_cycle ---")
    import_glb(idle_glb)
    idle_arm = find_armature(exclude=char_name)
    if not idle_arm: print("ERROR: no armature in idle cycle GLB"); return 1
    copy_action(idle_arm, char_arm, "idle_cycle")

    # Clean up idle armature and its mesh
    for obj in list(bpy.data.objects):
        if obj.type == 'ARMATURE' and obj.name != char_name:
            bpy.data.objects.remove(obj, do_unlink=True)
        elif obj.type == 'MESH' and obj.parent and obj.parent.name != char_name:
            bpy.data.objects.remove(obj, do_unlink=True)

    # Import walk cycle
    print("\n--- Merging walk_cycle ---")
    import_glb(walk_glb)
    walk_arm = find_armature(exclude=char_name)
    if not walk_arm: print("ERROR: no armature in walk cycle GLB"); return 1
    copy_action(walk_arm, char_arm, "walk_cycle")

    # Clean up walk armature and its mesh
    for obj in list(bpy.data.objects):
        if obj.type == 'ARMATURE' and obj.name != char_name:
            bpy.data.objects.remove(obj, do_unlink=True)
        elif obj.type == 'MESH' and obj.parent and obj.parent.name != char_name:
            bpy.data.objects.remove(obj, do_unlink=True)

    # Set walk as active action
    if char_arm.animation_data and "walk_cycle" in bpy.data.actions:
        char_arm.animation_data.action = bpy.data.actions["walk_cycle"]

    # Export
    print(f"\n--- Exporting to {output} ---")
    bpy.ops.object.select_all(action='DESELECT')
    char_arm.select_set(True)
    for m in char_meshes:
        m.select_set(True)
    bpy.context.view_layer.objects.active = char_arm

    bpy.ops.export_scene.gltf(
        filepath=output, use_selection=True,
        export_format='GLB', export_skins=True,
        export_all_influences=False,
        export_animations=True, export_force_sampling=True,
        export_image_format='AUTO', export_texture_dir='')
    print(f"\nExported animated character to {output}")

    # Cleanup
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)
    for mesh in list(bpy.data.meshes):
        bpy.data.meshes.remove(mesh)
    for act in list(bpy.data.actions):
        bpy.data.actions.remove(act)
    for mat in list(bpy.data.materials):
        bpy.data.materials.remove(mat)
    for img in list(bpy.data.images):
        bpy.data.images.remove(img)
    return 0

if __name__ == "__main__":
    sys.exit(main())
