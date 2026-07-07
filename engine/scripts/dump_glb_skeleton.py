"""Dump bone names from a GLB file."""
import bpy
import sys

glb_path = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else ""

bpy.ops.import_scene.gltf(filepath=glb_path)
for obj in bpy.data.objects:
    if obj.type == 'ARMATURE':
        print(f"Armature: {obj.name} ({len(obj.data.bones)} bones)")
        for b in obj.data.bones:
            p = b.parent.name if b.parent else "none"
            print(f"  {b.name} (parent: {p})")
