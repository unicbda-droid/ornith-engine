import os, json
rig_path = r'C:\Users\ionco\AppData\Roaming\Blender Foundation\Blender\5.1\scripts\addons\mpfb\data\rigs\game_engine_fk'
print('Contents:')
for f in os.listdir(rig_path):
    print('  ' + f)
rig_json = os.path.join(rig_path, 'game_engine_fk.json')
if os.path.exists(rig_json):
    with open(rig_json) as fp:
        data = json.load(fp)
    print('Rig keys: ' + str(list(data.keys())))
    if 'bones' in data:
        print('Bone count: ' + str(len(data['bones'])))
        for b in data['bones']:
            print('  ' + b)
