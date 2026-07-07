"""
Generate a simple walk cycle animation for the game_engine skeleton.
"""
import bpy, os, math, json, struct, sys

ANIM_NAME = "walk_cycle"
NUM_FRAMES = 30  # 30 frames = 1 second at 30fps = one full walk cycle
FPS = 30

def _ensure_mpfb():
    import bpy
    _orig = bpy.utils.extension_path_user
    def _patched(package, *a, **kw):
        try:
            return _orig(package, *a, **kw)
        except ValueError:
            return os.path.join(bpy.utils.resource_path('USER'), "data", "extensions", str(package))
    bpy.utils.extension_path_user = _patched
    if "mpfb" not in bpy.context.preferences.addons:
        bpy.ops.preferences.addon_enable(module="mpfb")
    from mpfb.services.locationservice import LocationService
    MH_DATA = r"C:\Program Files\makehuman-community\makehuman\data"
    if os.path.isdir(MH_DATA):
        LocationService._mh_user_data = MH_DATA
        LocationService._mh_auto_user_data = False
    import mpfb as _m
    if _m.MPFB_CONTEXTUAL_INFORMATION is None:
        _m.register()

def main():
    output_path = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "C:\\Users\\ionco\\build\\character\\Release\\walk_cycle.glb"

    for attr in ['objects', 'meshes', 'armatures', 'materials', 'images', 'actions', 'lights']:
        coll = getattr(bpy.data, attr, None)
        if coll:
            for item in list(coll):
                coll.remove(item, do_unlink=True)

    _ensure_mpfb()
    from mpfb.services.humanservice import HumanService
    from mpfb.services.targetservice import TargetService
    from mpfb.entities.objectproperties import HumanObjectProperties

    basemesh = HumanService.create_human()
    basemesh.name = "WalkCycle"
    HumanObjectProperties.set_value("gender", 0.5, entity_reference=basemesh)
    HumanObjectProperties.set_value("age", 0.5, entity_reference=basemesh)
    TargetService.reapply_macro_details(basemesh, remove_zero_weight_targets=True)
    bpy.context.view_layer.update()

    HumanService.add_builtin_rig(basemesh, "game_engine", import_weights=True)
    bpy.context.view_layer.update()

    armature = None
    for mod in basemesh.modifiers:
        if mod.type == 'ARMATURE' and mod.object:
            armature = mod.object
            break

    # Clean vertex groups
    bone_names = set(b.name for b in armature.data.bones)
    for vg in list(basemesh.vertex_groups):
        if vg.name not in bone_names:
            basemesh.vertex_groups.remove(vg)

    # Set up scene
    bpy.context.scene.render.fps = FPS
    bpy.context.scene.frame_start = 0
    bpy.context.scene.frame_end = NUM_FRAMES

    # Create animation
    bpy.context.view_layer.objects.active = armature
    bpy.ops.object.mode_set(mode='POSE')

    actions = bpy.data.actions.new(ANIM_NAME)
    armature.animation_data_create()
    armature.animation_data.action = actions

    # Helper to find bone by name
    pose_bones = {b.name: b for b in armature.pose.bones}

    # Run cycle parameters (natural)
    # Thigh: -30° extension to +30° flexion = 60° total swing
    # Knee: 0° at full extension, -65° at max flexion (never positive)
    # Ankle: plantarflex -30° to dorsiflex +10°
    # Arms: opposite swing, elbows ~90°
    # Root: bounce + slight forward lean from spine

    bone_groups = {
        'thigh_l': {'axis': 'X', 'amp': math.radians(30), 'phase': 0},
        'calf_l': {'axis': 'X', 'amp': math.radians(27), 'phase': 0, 'offset': math.radians(-40)},
        'foot_l': {'axis': 'X', 'amp': math.radians(15), 'phase': 0, 'offset': math.radians(-5)},
        'thigh_r': {'axis': 'X', 'amp': math.radians(30), 'phase': math.pi},
        'calf_r': {'axis': 'X', 'amp': math.radians(27), 'phase': math.pi, 'offset': math.radians(-40)},
        'foot_r': {'axis': 'X', 'amp': math.radians(15), 'phase': math.pi, 'offset': math.radians(-5)},
        'upperarm_l': {'axis': 'X', 'amp': math.radians(30), 'phase': math.pi},
        'lowerarm_l': {'axis': 'X', 'amp': math.radians(10), 'phase': math.pi, 'offset': math.radians(-50)},
        'upperarm_r': {'axis': 'X', 'amp': math.radians(30), 'phase': 0},
        'lowerarm_r': {'axis': 'X', 'amp': math.radians(10), 'phase': 0, 'offset': math.radians(-50)},
        'Root': {'axis': 'Z', 'amp': 0.05, 'phase': math.pi, 'is_translate': True},
        'spine_01': {'axis': 'X', 'amp': math.radians(3), 'phase': math.pi, 'offset': math.radians(-3)},
        'spine_02': {'axis': 'X', 'amp': math.radians(2), 'phase': math.pi, 'offset': math.radians(-3)},
        'spine_03': {'axis': 'X', 'amp': math.radians(1), 'phase': math.pi, 'offset': math.radians(-3)},
    }

    # Set keyframes for each frame
    for frame in range(NUM_FRAMES + 1):
        bpy.context.scene.frame_set(frame)
        t = frame / NUM_FRAMES  # 0 to 1
        angle = 2 * math.pi * t  # full cycle

        for bone_name, params in bone_groups.items():
            if bone_name not in pose_bones:
                continue
            pbone = pose_bones[bone_name]
            val = params['amp'] * math.sin(angle + params['phase'])
            if 'offset' in params:
                val += params['offset']
            if params.get('is_translate'):
                axis_idx = {'X': 0, 'Y': 1, 'Z': 2}[params['axis']]
                loc = list(pbone.location)
                loc[axis_idx] = val
                pbone.location = loc
                pbone.keyframe_insert(data_path="location", index=axis_idx)
            else:
                axis_idx = {'X': 0, 'Y': 1, 'Z': 2}[params['axis']]
                euler = list(pbone.rotation_euler)
                euler[axis_idx] = val
                pbone.rotation_euler = euler
                pbone.keyframe_insert(data_path="rotation_euler", index=axis_idx)

    bpy.ops.object.mode_set(mode='OBJECT')

    # Add simple material
    mat = bpy.data.materials.new("Skin")
    mat.use_nodes = True
    basemesh.data.materials.clear()
    basemesh.data.materials.append(mat)

    # Export
    bpy.ops.object.select_all(action='DESELECT')
    armature.select_set(True)
    basemesh.select_set(True)
    bpy.ops.export_scene.gltf(
        filepath=output_path, use_selection=True,
        export_format='GLB', export_skins=True,
        export_all_influences=False,
        export_animations=True, export_force_sampling=True,
        export_image_format='NONE')
    print(f"\nDone! Exported animated GLB to {output_path}")

if __name__ == "__main__":
    main()
