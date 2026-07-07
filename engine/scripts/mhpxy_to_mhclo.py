"""
Convert MakeHuman .mhpxy/.npz proxy clothes/hair to MPFB .mhclo/.obj format.

Usage (standalone):
    python mhpxy_to_mhclo.py <mh_data_dir> <output_dir>

Where mh_data_dir is a MakeHuman clothes/hair directory containing:
    male_casualsuit02.mhpxy, male_casualsuit02.npz, male_casualsuit02.mhmat, *_diffuse.png, etc.

Usage (Blender Python):
    from mhpxy_to_mhclo import convert_mh_asset
    mhclo_path = convert_mh_asset("path/to/mh/clothes", "path/to/output")
    HumanService.add_mhclo_asset(mhclo_path, basemesh)
"""

import os
import sys
import zipfile
import struct
import shutil

try:
    import numpy as np
except ImportError:
    np = None


def _require_numpy():
    if np is None:
        raise ImportError(
            "numpy is required for mhpxy conversion. "
            "Install it with: pip install numpy"
        )


def _read_npy_from_zip(zf, name):
    """Read a .npy file from a zip archive and return the numpy array."""
    with zf.open(name) as f:
        return np.lib.format.read_array(f)


def _read_mhpxy_metadata(proxy_zip):
    """Read metadata from .mhpxy (zip of .npy files)."""
    zf = zipfile.ZipFile(proxy_zip)
    meta = {}
    for name in zf.namelist():
        key = name.replace(".npy", "")
        data = _read_npy_from_zip(zf, name)
        meta[key] = data
    zf.close()
    return meta


def _decode_npy_bytes(arr):
    """Decode a numpy bytes array to a UTF-8 string."""
    if arr is None or arr.size == 0:
        return ""
    raw = arr.tobytes()
    # Strip null bytes
    raw = raw.split(b"\x00")[0]
    return raw.decode("utf-8", errors="replace")


def _write_obj(path, coord, texco, fvert, fuvs, nfaces, vface):
    """
    Write a Wavefront OBJ file from MakeHuman numpy mesh data.
    
    coord:   (N, 3) float32 - vertex positions
    texco:   (T, 2) float32 - UV coordinates
    fvert:   (M, 4) uint32  - face-vertex indices (0-based)
    fuvs:    (M, 4) uint32  - face-UV indices (0-based)
    nfaces:  (N,) uint8     - number of verts per face in vface
    vface:   (N, 5) uint32  - face definitions (max 5 verts per face)
    """
    with open(path, "w", encoding="utf-8") as f:
        f.write("# Converted from MakeHuman .mhpxy/.npz\n")
        f.write(f"# Vertices: {len(coord)}, UVs: {len(texco)}, Faces: {len(fvert)}\n")
        f.write("o Mesh\n")
        
        # Write vertices
        for v in coord:
            f.write(f"v {v[0]:.6f} {v[1]:.6f} {v[2]:.6f}\n")
        
        # Write UVs
        for uv in texco:
            f.write(f"vt {uv[0]:.6f} {1.0 - uv[1]:.6f}\n")
        
        # Write faces using fvert/fuvs (quads)
        for i in range(len(fvert)):
            vi = fvert[i]  # 4 vertex indices
            ti = fuvs[i]   # 4 UV indices (may be 0 if no UV)
            
            # OBJ indices are 1-based
            if ti[0] != 0 or ti[1] != 0 or ti[2] != 0 or ti[3] != 0:
                f.write(f"f {vi[0]+1}/{ti[0]+1} {vi[1]+1}/{ti[1]+1} {vi[2]+1}/{ti[2]+1} {vi[3]+1}/{ti[3]+1}\n")
            else:
                f.write(f"f {vi[0]+1} {vi[1]+1} {vi[2]+1} {vi[3]+1}\n")


def _write_mhclo(path, name, obj_rel_path, material_rel_path, uuid,
                 ref_vIdxs, weights, offsets, deleteVerts, z_depth,
                 basemesh_name="hm08"):
    """
    Write an MPFB .mhclo file from MakeHuman proxy data.
    
    ref_vIdxs:  (N, 3) uint32  - reference basemesh vertex indices
    weights:    (N, 3) float32 - blend weights for each ref vertex
    offsets:    (N, 3) float32 - offset from interpolated basemesh position
    deleteVerts: (B,) bool     - which proxy verts to delete (body-intersecting)
    """
    # Determine tag from basemesh name
    if basemesh_name == "hm08":
        tag = "female, base, mesh, human, adult"
    else:
        tag = "male, base, mesh, human, adult"
    
    with open(path, "w", encoding="utf-8") as f:
        f.write("# mhclo file generated from MakeHuman .mhpxy/.npz\n")
        f.write("# author MakeHuman Community\n")
        f.write("# license CC0\n")
        f.write(f"name {name}\n")
        f.write(f"tag {tag}\n")
        f.write(f"obj_file {obj_rel_path}\n")
        f.write(f"material {material_rel_path}\n")
        f.write(f"uuid {uuid}\n")
        
        # Scale (from MakeHuman, typically identity for game engine)
        f.write(f"x_scale 0 1 1.0\n")
        f.write(f"y_scale 0 1 1.0\n")
        f.write(f"z_scale 0 1 1.0\n")
        
        f.write(f"z_depth {int(z_depth)}\n")
        
        # Vertex mapping
        num_verts = len(ref_vIdxs)
        f.write(f"verts 0\n")
        for i in range(num_verts):
            v0, v1, v2 = ref_vIdxs[i]
            w0, w1, w2 = weights[i]
            d0, d1, d2 = offsets[i]
            f.write(f"{v0} {v1} {v2} {w0:.6f} {w1:.6f} {w2:.6f} "
                    f"{d0:.6f} {d1:.6f} {d2:.6f}\n")
        
        # Delete vertices (body-intersecting vertices)
        if deleteVerts is not None and np.any(deleteVerts):
            f.write("delete_verts\n")
            indices = np.where(deleteVerts)[0]
            # Write as a compact list
            line = ""
            for idx in indices:
                line += f"{idx} "
                if len(line) > 200:
                    f.write(line.strip() + "\n")
                    line = ""
            if line.strip():
                f.write(line.strip() + "\n")
        
        f.write("vertexboneweights .mhw\n")


def _write_mhmat(path, name, tex_diffuse, tex_normal, tex_ao):
    """Write a simple MPFB-compatible .mhmat material file."""
    with open(path, "w", encoding="utf-8") as f:
        f.write(f"name {name}\n")
        f.write("tag mpfb\n")
        f.write("ambientColor 1.0 1.0 1.0\n")
        f.write("diffuseColor 1.0 1.0 1.0\n")
        f.write("specularColor 0.0 0.0 0.0\n")
        f.write("shininess 0.0\n")
        f.write("emissiveColor 0.0 0.0 0.0\n")
        f.write("opacity 1.0\n")
        f.write("translucency 0.0\n")
        f.write("shadeless False\n")
        f.write("wireframe False\n")
        f.write("transparent False\n")
        f.write("alphaToCoverage True\n")
        f.write("backfaceCull True\n")
        f.write("castShadows True\n")
        f.write("receiveShadows True\n")
        if tex_diffuse:
            f.write(f"diffuseTexture {tex_diffuse}\n")
        if tex_normal:
            f.write(f"normalmapTexture {tex_normal}\n")
        if tex_ao:
            f.write(f"aomapTexture {tex_ao}\n")


def _strip_extension(path):
    """Remove .mhpxy or .npz extension from a filename."""
    for ext in [".mhpxy", ".npz", ".mhmat"]:
        if path.endswith(ext):
            return path[: -len(ext)]
    return path


def convert_mh_asset(mh_dir, output_dir):
    """
    Convert a MakeHuman clothing/hair directory to MPFB .mhclo/.obj format.
    
    Args:
        mh_dir: Path to MakeHuman asset directory (e.g., 
                ".../data/clothes/male_casualsuit02/")
        output_dir: Path to output directory; a subfolder with the asset name
                    will be created.
    
    Returns:
        Path to the generated .mhclo file.
    """
    _require_numpy()
    
    # Find files
    mhpxy_path = None
    npz_path = None
    mhmat_path = None
    tex_paths = {}
    
    asset_name = os.path.basename(mh_dir.rstrip("/\\"))
    
    for fname in os.listdir(mh_dir):
        fpath = os.path.join(mh_dir, fname)
        if fname.endswith(".mhpxy"):
            mhpxy_path = fpath
        elif fname.endswith(".npz"):
            npz_path = fpath
        elif fname.endswith(".mhmat"):
            mhmat_path = fpath
        elif fname.endswith((".png", ".jpg", ".jpeg", ".tga", ".bmp")):
            tex_paths[fname] = fpath
    
    if not mhpxy_path:
        raise FileNotFoundError(f"No .mhpxy file found in {mh_dir}")
    if not npz_path:
        raise FileNotFoundError(f"No .npz file found in {mh_dir}")
    
    # Read metadata from .mhpxy
    meta = _read_mhpxy_metadata(mhpxy_path)
    
    name = ""
    if "name" in meta:
        name = _decode_npy_bytes(meta["name"])
    if not name:
        name = asset_name
    
    uuid = ""
    if "uuid" in meta:
        uuid = _decode_npy_bytes(meta["uuid"])
    if not uuid:
        uuid = "00000000-0000-0000-0000-000000000000"
    
    basemesh = "hm08"
    if "basemesh" in meta:
        basemesh = _decode_npy_bytes(meta["basemesh"])
    
    z_depth = 50
    if "z_depth" in meta:
        z_depth = int(meta["z_depth"])
    
    # Read geometry from .npz
    geo = np.load(npz_path)
    coord = geo["coord"]       # (N, 3) vertices
    texco = geo["texco"]       # (T, 2) UVs
    nfaces = geo["nfaces"]     # (N,) face sizes
    vface = geo["vface"]       # (N, 5) face vert indices
    fvert = geo["fvert"]       # (M, 4) face-vert indices
    fuvs = geo["fuvs"]         # (M, 4) face-UV indices
    
    # Read vertex mapping from .mhpxy
    ref_vIdxs = meta.get("ref_vIdxs", None)
    weights = meta.get("weights", None)
    offsets = meta.get("offsets", None)
    deleteVerts = meta.get("deleteVerts", None)
    
    if ref_vIdxs is None:
        raise ValueError("mhpxy missing ref_vIdxs array")
    if weights is None:
        raise ValueError("mhpxy missing weights array")
    if offsets is None:
        raise ValueError("mhpxy missing offsets array")
    
    # Create output directory
    out_subdir = os.path.join(output_dir, asset_name)
    os.makedirs(out_subdir, exist_ok=True)
    
    # Write OBJ
    obj_path = os.path.join(out_subdir, f"{asset_name}.obj")
    _write_obj(obj_path, coord, texco, fvert, fuvs, nfaces, vface)
    
    # Copy/convert material file
    mhmat_out = os.path.join(out_subdir, f"{asset_name}.mhmat")
    tex_diffuse = None
    tex_normal = None
    tex_ao = None
    
    # Copy texture files
    for tex_name, tex_path in tex_paths.items():
        dst = os.path.join(out_subdir, tex_name)
        shutil.copy2(tex_path, dst)
        # Identify texture type
        lower = tex_name.lower()
        if "_diffuse" in lower or "_dif" in lower:
            tex_diffuse = tex_name
        elif "_normal" in lower or "_nrm" in lower:
            tex_normal = tex_name
        elif "_ao" in lower or "_ambientocclusion" in lower:
            tex_ao = tex_name
    
    _write_mhmat(mhmat_out, name, tex_diffuse, tex_normal, tex_ao)
    
    # Write .mhclo
    mhclo_path = os.path.join(out_subdir, f"{asset_name}.mhclo")
    _write_mhclo(
        mhclo_path, name,
        f"{asset_name}.obj",
        f"{asset_name}.mhmat",
        uuid,
        ref_vIdxs, weights, offsets,
        deleteVerts, z_depth,
        basemesh
    )
    
    print(f"Converted {asset_name}: {mhclo_path}")
    return mhclo_path


def convert_hair_asset(mh_dir, output_dir):
    """
    Convert a MakeHuman hair directory to MPFB format.
    Hair uses .mhclo similarly but with asset_type="Hair".
    Same conversion as clothes but returned path can be used with add_mhclo_asset.
    """
    return convert_mh_asset(mh_dir, output_dir)


def convert_all_system_assets(mh_data_dir, output_dir, asset_types=None):
    """
    Convert all MakeHuman system clothes/hair to MPFB format.
    
    Args:
        mh_data_dir: MakeHuman data directory (e.g., 
                     "C:/Program Files/makehuman-community/makehuman/data")
        output_dir: Output directory for converted assets
        asset_types: List of subdirs to process (default: ["clothes", "hair"])
    
    Returns:
        Dict mapping asset name to .mhclo path
    """
    if asset_types is None:
        asset_types = ["clothes", "hair"]
    
    results = {}
    for subdir in asset_types:
        src = os.path.join(mh_data_dir, subdir)
        if not os.path.isdir(src):
            print(f"Warning: {src} not found, skipping")
            continue
        for entry in os.listdir(src):
            entry_path = os.path.join(src, entry)
            if os.path.isdir(entry_path):
                try:
                    mhclo = convert_mh_asset(entry_path, output_dir)
                    results[entry] = mhclo
                except Exception as e:
                    print(f"Warning: Failed to convert {entry}: {e}")
    
    return results


if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Usage: python mhpxy_to_mhclo.py <mh_data_dir> <output_dir>")
        print("       python mhpxy_to_mhclo.py --all <mh_data_dir> <output_dir>")
        sys.exit(1)
    
    if sys.argv[1] == "--all":
        mh_data = sys.argv[2]
        out_dir = sys.argv[3]
        print(f"Converting all system assets from {mh_data} to {out_dir}")
        results = convert_all_system_assets(mh_data, out_dir)
        print(f"\nDone. Converted {len(results)} assets:")
        for name, path in results.items():
            print(f"  {name}: {path}")
    else:
        mh_dir = sys.argv[1]
        out_dir = sys.argv[2]
        result = convert_mh_asset(mh_dir, out_dir)
        print(f"\nOutput: {result}")
