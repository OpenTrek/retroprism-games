"""Export the current Blender scene to a portable, game-independent ship asset.

blender -b --disable-autoexec Sabre.blend --python-exit-code 1 -P export.py
"""
from pathlib import Path
import tempfile

import bpy
import numpy as np


def array(elements, field, width, dtype=np.float32):
    values = np.empty(len(elements)*width, dtype=dtype)
    elements.foreach_get(field, values)
    return values.reshape(-1, width)


def recessed(pos, indices, normals, thickness):
    # Narrow bevels need less inset or the shell folds back on itself.
    triangles = indices.reshape(-1, 3)
    def areas(points):
        a, b, c = points[triangles.T]
        return np.cross(b-a, c-a)
    outer = areas(pos)
    offset = thickness * normals
    for _ in range(16):
        inner = pos - offset
        folded = (outer*areas(inner)).sum(axis=1) <= 0
        if not folded.any():
            return inner
        offset[np.unique(triangles[folded])] *= .5
    raise ValueError("Cannot inset armour. Check for degenerate faces.")


def geometry(scene):
    """Read evaluated triangles, preserving UV seams and sharp corner normals."""
    graph = bpy.context.evaluated_depsgraph_get()
    shells = [[], []]
    # Blender +Y bow, +Z up to the Legacy +Z bow, +Y up frame.
    basis = np.array([[-1, 0, 0], [0, 0, 1], [0, 1, 0]])
    for source in scene.objects:
        if source.type != 'MESH' or source.hide_render:
            continue
        obj = source.evaluated_get(graph)
        mesh = obj.to_mesh()
        try:
            if not mesh.uv_layers.active:
                raise ValueError(f"{source.name} has no UVs")
            mesh.calc_loop_triangles()
            if hasattr(mesh, 'calc_normals_split'):
                mesh.calc_normals_split()
            loops = array(mesh.loop_triangles, 'loops', 3, np.int32)
            transform = basis @ np.asarray(obj.matrix_world)[:3, :]
            linear = transform[:, :3]
            if np.linalg.det(linear) < 0:
                loops = loops[:, ::-1]
            loops = loops.ravel()
            indices = array(mesh.loops, 'vertex_index', 1, np.int32)[loops, 0]
            pos = array(mesh.vertices, 'co', 3) @ linear.T + transform[:, 3]
            uv = array(mesh.uv_layers.active.data, 'uv', 2)[loops]

            def normals(vectors):
                v = vectors @ np.linalg.inv(linear)
                lengths = np.linalg.norm(v, axis=1, keepdims=True)
                if np.any(lengths < 1e-8):
                    raise ValueError(f"Invalid normals in {source.name}")
                return v/lengths

            n = normals(array(mesh.corner_normals, 'vector', 3)[loops])
            shells[0].append(np.column_stack((pos[indices], n, uv)))
            # Only structural components carry a recessed inner skin. Offset
            # shared vertices once so sharp edges stay joined after a hit.
            thickness = source.get('armadura_m', 0)
            if thickness > 0:
                inner = recessed(pos, indices, normals(array(mesh.vertices, 'normal', 3)), thickness)
                # Tile the interior independently of the exterior's palette.
                shells[1].append(np.column_stack((inner[indices], n, uv*6)))
        finally:
            obj.to_mesh_clear()
    skin, inside = (np.vstack(parts) for parts in shells)
    xyz = skin[:, :3]
    center = (xyz.min(axis=0)+xyz.max(axis=0))*.5
    radius = np.linalg.norm(xyz-center, axis=1).max()
    for name, vertices in [('outer', skin), ('inner', inside)]:
        vertices[:, :3] = (vertices[:, :3]-center)/radius
        if not np.all(np.isfinite(vertices)) or np.abs(vertices[:, :3]).max() > 1.001:
            raise ValueError(f"Invalid {name} geometry")
        packed = np.column_stack((vertices, np.zeros(len(vertices)))).astype('<f4')
        v, idx = np.unique(packed, axis=0, return_inverse=True)
        yield name, v
        yield name+'_indices', idx.ravel().astype('<u4')


def image(name):
    data = bpy.data.images[bpy.context.scene.get('atlas', 'Sabre')+'.'+name]
    if tuple(data.size) != (1024, 1024):
        raise ValueError(f"Expected a 1024x1024 image for {data.name}")
    values = np.empty(1024*1024*4, np.float32)
    data.pixels.foreach_get(values)
    return np.rint(np.clip(values, 0, 1)*255).astype('u1').reshape(1024, 1024, 4)


def export():
    dest = Path(bpy.data.filepath).with_suffix('.npz')
    arrays = dict(geometry(bpy.context.scene))
    for name in ('Color', 'Normal', 'Specular', 'Glow'):
        arrays[name] = image(name)
    with tempfile.NamedTemporaryFile(dir=dest.parent, delete=False) as f:
        np.savez_compressed(f, **arrays)
    Path(f.name).replace(dest)
    print(f"{dest}: {len(arrays['outer_indices'])//3} hull triangles, "
          f"{len(arrays['inner_indices'])//3} interior triangles")


if __name__ == '__main__':
    export()
