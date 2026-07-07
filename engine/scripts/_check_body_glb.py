import json, struct, os

path = r'C:\Users\ionco\Desktop\clothed_test\body.glb'
size = os.path.getsize(path)
print(f'body.glb: {size} bytes')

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
                    print(f'    Primitive[{pi}]: material={mat}')
            print('Materials:', len(d.get('materials', [])))
            print('Textures:', len(d.get('textures', [])))
            print('Images:', len(d.get('images', [])))
            
            # Check each mesh primitive for attributes
            for mi, m in enumerate(d.get('meshes', [])):
                for pi, p in enumerate(m.get('primitives', [])):
                    attrs = p.get('attributes', {})
                    print(f'  Mesh[{mi}] Prim[{pi}] attributes: {list(attrs.keys())}')
