"""
Infernium CS2 Map Geometry Converter
Converts Source 2 Viewer exported physics files (.txt / .vphys) into high-performance .opt binary files.
Extracts both:
  1) m_meshes (terrain, ground, displacements)
  2) m_hulls (all boxes, crates, walls, pillars, obstacles)
"""

import os
import sys
import glob
import struct
import re

def parse_meshes(filepath):
    triangles_raw = []
    vertices_raw = []
    with open(filepath, 'r', encoding='utf-8', errors='ignore') as f:
        in_mesh = False
        for line in f:
            if 'm_meshes' in line:
                in_mesh = True
            if not in_mesh:
                continue

            if 'm_Triangles' in line or 'm_Vertices' in line:
                is_tri = 'm_Triangles' in line
                hex_content = ''
                bracket_pos = line.find('#[')
                if bracket_pos != -1:
                    after_bracket = line[bracket_pos + 2:]
                    end_pos = after_bracket.find(']')
                    if end_pos != -1:
                        hex_content = after_bracket[:end_pos]
                    else:
                        hex_content = after_bracket
                        for inner in f:
                            end_pos = inner.find(']')
                            if end_pos != -1:
                                hex_content += inner[:end_pos]
                                break
                            else:
                                hex_content += inner
                else:
                    for inner in f:
                        bracket_pos = inner.find('#[')
                        if bracket_pos != -1:
                            after_bracket = inner[bracket_pos + 2:]
                            end_pos = after_bracket.find(']')
                            if end_pos != -1:
                                hex_content = after_bracket[:end_pos]
                            else:
                                hex_content = after_bracket
                                for inner2 in f:
                                    end_pos = inner2.find(']')
                                    if end_pos != -1:
                                        hex_content += inner2[:end_pos]
                                        break
                                    else:
                                        hex_content += inner2
                            break
                        elif inner.strip() != '':
                            break
                clean_hex = ''.join(hex_content.split())
                raw_bytes = bytes.fromhex(clean_hex) if clean_hex else b''
                if is_tri:
                    triangles_raw.append(raw_bytes)
                else:
                    vertices_raw.append(raw_bytes)

    combined_meshes = []
    total_mesh_tris = 0
    for tri_bytes, vert_bytes in zip(triangles_raw, vertices_raw):
        if not tri_bytes or not vert_bytes:
            continue
        num_indices = len(tri_bytes) // 4
        indices = struct.unpack(f'<{num_indices}I', tri_bytes)
        num_floats = len(vert_bytes) // 4
        floats = struct.unpack(f'<{num_floats}f', vert_bytes)
        verts = [floats[i:i + 3] for i in range(0, num_floats, 3)]

        mesh_tris = []
        for i in range(0, len(indices), 3):
            a, b, c = indices[i], indices[i + 1], indices[i + 2]
            if a < len(verts) and b < len(verts) and c < len(verts):
                mesh_tris.append((verts[a], verts[b], verts[c]))
        combined_meshes.append(mesh_tris)
        total_mesh_tris += len(mesh_tris)

    return combined_meshes, total_mesh_tris

def parse_hulls(filepath):
    hull_tris = []
    with open(filepath, 'r', encoding='utf-8', errors='ignore') as f:
        min_b = None
        max_b = None
        in_bounds = False
        for line in f:
            if 'm_meshes' in line:
                break
            if 'm_Bounds' in line:
                in_bounds = True
            if in_bounds:
                if 'm_vMinBounds' in line:
                    m = re.findall(r'[-+]?(?:\d*\.\d+|\d+)', line)
                    if len(m) >= 3:
                        min_b = [float(m[0]), float(m[1]), float(m[2])]
                elif 'm_vMaxBounds' in line:
                    m = re.findall(r'[-+]?(?:\d*\.\d+|\d+)', line)
                    if len(m) >= 3:
                        max_b = [float(m[0]), float(m[1]), float(m[2])]
                if min_b and max_b:
                    in_bounds = False
                    x0, y0, z0 = min_b
                    x1, y1, z1 = max_b
                    min_b, max_b = None, None
                    c0 = (x0, y0, z0); c1 = (x1, y0, z0); c2 = (x1, y1, z0); c3 = (x0, y1, z0)
                    c4 = (x0, y0, z1); c5 = (x1, y0, z1); c6 = (x1, y1, z1); c7 = (x0, y1, z1)
                    hull_tris.append((c0, c2, c1)); hull_tris.append((c0, c3, c2))
                    hull_tris.append((c4, c5, c6)); hull_tris.append((c4, c6, c7))
                    hull_tris.append((c0, c1, c5)); hull_tris.append((c0, c5, c4))
                    hull_tris.append((c3, c6, c2)); hull_tris.append((c3, c7, c6))
                    hull_tris.append((c0, c4, c7)); hull_tris.append((c0, c7, c3))
                    hull_tris.append((c1, c2, c6)); hull_tris.append((c1, c6, c5))
    return hull_tris

def convert_file(input_path, map_name):
    print(f"\n[+] Converting '{input_path}' as '{map_name}'...")
    meshes, mesh_count = parse_meshes(input_path)
    hulls = parse_hulls(input_path)
    if hulls:
        meshes.append(hulls)

    total_tris = mesh_count + len(hulls)
    print(f"    - Mesh triangles: {mesh_count}")
    print(f"    - Hull triangles: {len(hulls)} (from {len(hulls)//12} collision objects)")
    print(f"    - Total triangles: {total_tris}")

    if total_tris == 0:
        print(f"[-] No geometry found in '{input_path}'!")
        return

    # Write .opt file
    script_dir = os.path.dirname(os.path.abspath(__file__))
    output_dirs = [
        script_dir,
        os.path.normpath(os.path.join(script_dir, "..", "x64", "Debug", "maps"))
    ]

    # Handle aliases (e.g. de_mirage and mirage)
    aliases = [map_name]
    if map_name.startswith("de_"):
        aliases.append(map_name[3:])
    else:
        aliases.append("de_" + map_name)

    for out_dir in output_dirs:
        os.makedirs(out_dir, exist_ok=True)
        for alias in aliases:
            out_file = os.path.join(out_dir, f"{alias}.opt")
            with open(out_file, 'wb') as f:
                f.write(struct.pack('<Q', len(meshes)))
                for mesh in meshes:
                    f.write(struct.pack('<Q', len(mesh)))
                    for v0, v1, v2 in mesh:
                        f.write(struct.pack('<3f3f3f', *v0, *v1, *v2))
            print(f"    -> Saved: {out_file}")

if __name__ == "__main__":
    if len(sys.argv) > 1:
        file_path = sys.argv[1]
        map_name = sys.argv[2] if len(sys.argv) > 2 else os.path.splitext(os.path.basename(file_path))[0]
        convert_file(file_path, map_name)
    else:
        script_dir = os.path.dirname(os.path.abspath(__file__))
        print(f"Infernium Map Converter - scanning {script_dir}...")
        for pattern in ["*.vphys", "*.txt"]:
            for f in glob.glob(os.path.join(script_dir, pattern)):
                base = os.path.splitext(os.path.basename(f))[0]
                if base.lower() in ["readme"]:
                    continue
                map_name = "de_mirage" if base.upper() == "PHYS" else base
                convert_file(f, map_name)
