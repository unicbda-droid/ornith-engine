"""
Generate an idle breathing animation for the game_engine skeleton.
"""
import bpy, os, math, sys

ANIM_NAME = "idle_cycle"
NUM_FRAMES = 60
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
    output_path = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "C:\\Users\\ionco\\build\\character\\Release\\idle_cycle.glb"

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
    basemesh.name = "IdleCycle"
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

    bone_names = set(b.name for b in armature.data.bones)
    for vg in list(basemesh.vertex_groups):
        if vg.name not in bone_names:
            basemesh.vertex_groups.remove(vg)

    bpy.context.scene.render.fps = FPS
    bpy.context.scene.frame_start = 0
    bpy.context.scene.frame_end = NUM_FRAMES

    bpy.context.view_layer.objects.active = armature
    bpy.ops.object.mode_set(mode='POSE')

    actions = bpy.data.actions.new(ANIM_NAME)
    armature.animation_data_create()
    armature.animation_data.action = actions

    pose_bones = {b.name: b for b in armature.pose.bones}

    # Breathing cycle parameters
    # Breath in (0→0.5), breath out (0.5→1.0)
    # Chest expansion via spine rotation on X axis
    # Subtle body sway, arm swing, head tilt

    bone_groups = {
        # Chest breathing (spine rotation X = forward/backward chest tilt)
        'spine_03':    {'axis': 'X', 'amp': math.radians(2.0),  'phase': 0,         'offset': math.radians(-2)},
        'spine_02':    {'axis': 'X', 'amp': math.radians(1.2),  'phase': 0,         'offset': math.radians(-2)},
        'spine_01':    {'axis': 'X', 'amp': math.radians(0.5),  'phase': 0,         'offset': math.radians(-2)},
        # Root vertical bounce
        'Root':        {'axis': 'Z', 'amp': 0.015,              'phase': 0,         'is_translate': True},
        # Arms subtle pendulum
        'upperarm_l':  {'axis': 'X', 'amp': math.radians(1.5),  'phase': math.pi},
        'lowerarm_l':  {'axis': 'X', 'amp': math.radians(3.0),  'phase': math.pi,   'offset': math.radians(-50)},
        'upperarm_r':  {'axis': 'X', 'amp': math.radians(1.5),  'phase': math.pi},
        'lowerarm_r':  {'axis': 'X', 'amp': math.radians(3.0),  'phase': math.pi,   'offset': math.radians(-50)},
        # Head slight tilt
        'head':        {'axis': 'X', 'amp': math.radians(0.5),  'phase': math.pi},
    }

    for frame in range(NUM_FRAMES + 1):
        bpy.context.scene.frame_set(frame)
        t = frame / NUM_FRAMES
        angle = 2 * math.pi * t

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

    mat = bpy.data.materials.new("Skin")
    mat.use_nodes = True
    basemesh.data.materials.clear()
    basemesh.data.materials.append(mat)

    bpy.ops.object.select_all(action='DESELECT')
    armature.select_set(True)
    basemesh.select_set(True)
    bpy.ops.export_scene.gltf(
        filepath=output_path, use_selection=True,
        export_format='GLB', export_skins=True,
        export_all_influences=False,
        export_animations=True, export_force_sampling=True,
        export_image_format='NONE')
    print(f"\nDone! Exported idle animation GLB to {output_path}")

if __name__ == "__main__":
    main()
