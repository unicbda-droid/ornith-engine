"""
Merge two animation GLB files into a single GLB file with both animations.
Uses Blender's native NLA-to-GLB export (ACTIONS mode).
Usage: blender --background --python merge_animations.py -- <output_glb>
"""
import bpy, os, sys

def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    output = argv[0] if argv else "C:\\Users\\ionco\\build\\character\\Release\\combined_anim.glb"
    idle_glb = "C:\\Users\\ionco\\build\\character\\Release\\idle_cycle.glb"
    walk_glb = "C:\\Users\\ionco\\build\\character\\Release\\walk_cycle.glb"

    if not os.path.exists(idle_glb):
        print(f"ERROR: {idle_glb} not found"); return 1
    if not os.path.exists(walk_glb):
        print(f"ERROR: {walk_glb} not found"); return 1

    # Import both GLBs - each brings its own armature + mesh
    print("Importing idle_cycle.glb...")
    bpy.ops.import_scene.gltf(filepath=idle_glb)
    idle_arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
    idle_action = idle_arm.animation_data.action

    print("Importing walk_cycle.glb...")
    bpy.ops.import_scene.gltf(filepath=walk_glb)
    walk_arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE' and o != idle_arm)
    walk_action = walk_arm.animation_data.action

    if not idle_action or not walk_action:
        print("ERROR: missing actions"); return 1

    # Keep idle_arm, add walk as NLA track
    idle_arm.animation_data_create()
    idle_arm.animation_data.action = idle_action

    track = idle_arm.animation_data.nla_tracks.new()
    track.strips.new(walk_action.name, int(walk_action.frame_range[0]), walk_action)
    track.select = True
    print(f"  idle='{idle_action.name}' walk='{walk_action.name}'")

    # Remove extras
    for o in list(bpy.data.objects):
        if o != idle_arm:
            bpy.data.objects.remove(o, do_unlink=True)

    # Export with default ACTIONS mode — should export active action + NLA strip actions
    bpy.ops.object.select_all(action='DESELECT')
    idle_arm.select_set(True)
    bpy.context.view_layer.objects.active = idle_arm

    bpy.ops.export_scene.gltf(
        filepath=output, use_selection=True,
        export_format='GLB', export_skins=True,
        export_all_influences=False,
        export_animations=True, export_force_sampling=True,
        export_image_format='AUTO', export_texture_dir='')

    print(f"\nExported {output}")

    # Check result
    import json, struct
    with open(output, 'rb') as f:
        magic = struct.unpack('<I', f.read(4))[0]
        ver = struct.unpack('<I', f.read(4))[0]
        length = struct.unpack('<I', f.read(4))[0]
        while f.tell() < length:
            cl = struct.unpack('<I', f.read(4))[0]
            ct = struct.unpack('<I', f.read(4))[0]
            cd = f.read(cl)
            if ct == 0x4E4F534A:
                d = json.loads(cd.decode('utf-8'))
                anims = d.get('animations', [])
                print(f"  -> {len(anims)} animations in output")
                for a in anims:
                    print(f"     {a['name']}: {len(a['channels'])} channels")

    for a in list(bpy.data.actions):
        bpy.data.actions.remove(a)
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)

    return 0

if __name__ == "__main__":
    sys.exit(main())
