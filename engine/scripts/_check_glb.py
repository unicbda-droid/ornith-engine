import json, struct, sys

def read_glb(path):
    with open(path, 'rb') as f:
        magic, ver, length = struct.unpack('<3I', f.read(12))
        while f.tell() < length:
            clen, ctype = struct.unpack('<2I', f.read(8))
            data = f.read(clen)
            if ctype == 0x4E4F534A:
                return json.loads(data)
    return None

path = sys.argv[1]
d = read_glb(path)
if not d:
    print('Failed to parse')
    sys.exit(1)

print('Materials:', len(d.get('materials', [])))
for i, m in enumerate(d.get('materials', [])):
    name = m.get('name', '?')
    print(f'  Material[{i}]: {name}')
    if 'pbrMetallicRoughness' in m:
        pmr = m['pbrMetallicRoughness']
        if 'baseColorTexture' in pmr:
            tex_idx = pmr['baseColorTexture']['index']
            print(f'    baseColorTexture: index={tex_idx}')
        if 'baseColorFactor' in pmr:
            print(f'    baseColorFactor: {pmr["baseColorFactor"]}')
    else:
        print('    NO pbrMetallicRoughness')
    if 'extensions' in m:
        print(f'    extensions: {list(m["extensions"].keys())}')

print('Textures:', len(d.get('textures', [])))
for i, t in enumerate(d.get('textures', [])):
    src = t.get('source', -1)
    print(f'  Texture[{i}]: source={src}')

print('Images:', len(d.get('images', [])))
for i, img in enumerate(d.get('images', [])):
    mv = img.get('bufferView', -1)
    mime = img.get('mimeType', '?')
    name = img.get('name', '?')
    uri = img.get('uri', '')
    print(f'  Image[{i}]: name={name}, mime={mime}, bufferView={mv}, uri={uri[:60]}')
