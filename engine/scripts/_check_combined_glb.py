import json, struct, os

path = r'C:\Users\ionco\character\combined_character.glb'
size = os.path.getsize(path)
print(f'combined: {size} bytes')

with open(path, 'rb') as f:
    magic, ver, length = struct.unpack('<3I', f.read(12))
    while f.tell() < length:
        clen, ctype = struct.unpack('<2I', f.read(8))
        data = f.read(clen)
        if ctype == 0x4E4F534A:
            d = json.loads(data)
            print('Meshes:', len(d.get('meshes', [])))
            for i, m in enumerate(d.get('meshes', [])):
                name = m.get('name', '?')
                prims = m.get('primitives', [])
                print(f'  Mesh[{i}]: {name}, primitives={len(prims)}')
                for pi, p in enumerate(prims):
                    mat = p.get('material', -1)
                    attrs = p.get('attributes', {})
                    print(f'    Prim[{pi}]: material={mat}, attrs={list(attrs.keys())}')
            print('Materials:', len(d.get('materials', [])))
            for i, m in enumerate(d.get('materials', [])):
                name = m.get('name', '?')
                pmr = m.get('pbrMetallicRoughness', {})
                bct = pmr.get('baseColorTexture', {})
                tex_idx = bct.get('index', -1)
                bcf = pmr.get('baseColorFactor', [1,1,1,1])
                em = m.get('emissiveFactor', [0,0,0])
                print(f'  Mat[{i}]: {name}, baseColorTex={tex_idx}, factor={bcf}, emissive={em}')

            # Also check scene/node structure to understand which meshes are used
            scenes = d.get('scenes', [])
            nodes = d.get('nodes', [])
            print('\nNodes:', len(nodes))
            for i, n in enumerate(nodes):
                nm = n.get('name', '?')
                mesh = n.get('mesh', -1)
                skin = n.get('skin', -1)
                ch = n.get('children', [])
                print(f'  Node[{i}]: {nm}, mesh={mesh}, skin={skin}, children={ch}')
