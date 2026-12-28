"""Convert local Legacy 2.3 hulls to portable, indexed Legacy material packs."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import tempfile

import numpy as np
from PIL import Image

FLEET = {32: "f_defiant", 34: "f_akira", 36: "f_galaxy", 38: "f_ds9",
         41: "k_brel", 43: "k_vorcha", 50: "k_ktinga", 52: "k_neghvar",
         53: "r_dderidex", 62: "f_oberth"}
# Legacy's K'Vort is a Bird-of-Prey and its shipyards and starbases have other
# layouts, so groups 51 and 65 to 70 keep the archive hull.
# Registry overlays: a separate alpha-tested node with a color map only.
DECALS = {32: (b"stlogo",), 62: (b"stlogo", b"r_logo", b"l_logo")}
# Two small Oberth dishes reuse the hull texture with a brighter highlight.
# The atlas holds one set of coefficients per texture, so use the hull's.
SHARED = {62: {"sensor_array": "f_oberth_a"}}
BLENDER_MODELS = {31: Path(__file__).with_name("achilles")/"Achilles.npz",
                  39: Path(__file__).with_name("galor")/"Galor.npz",
                  40: Path(__file__).with_name("hideki")/"Hideki.npz",
                  44: Path(__file__).with_name("warship")/"Warship.npz",
                  45: Path(__file__).with_name("fighter")/"Fighter.npz",
                  48: Path(__file__).with_name("steamrunner")/"Steamrunner.npz",
                  49: Path(__file__).with_name("strike")/"Strike.npz",
                  64: Path(__file__).with_name("cargo")/"Freighter.npz",
                  55: Path(__file__).with_name("sabre")/"Sabre.npz"}
# Node identifiers are sparse. Some intervening records are lights and animation
# tracks of variable length. Match the length-prefixed names and check each header.
NODE = re.compile(rb"(?=([\x01-\x40])\0([ -~]{1,64}?)[\x01-\xff][\x00-\x05]\0\0[\0-\4]\0.[\0-\5]\0\0)", re.S)
MATERIAL = re.compile(rb"(?=..([\x01-\x40])\0([ -~]{1,64}?)[\x01-\x40]\0[a-zA-Z0-9_]+?\0\0\0\0)", re.S)


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def material_table(data):
    count, = struct.unpack_from("<H", data, 14)
    table = {}
    offset = 16
    for _ in range(count):
        length, = struct.unpack_from("<H", data, offset)
        offset += 2
        name = data[offset:offset+length].decode("ascii").lower()
        offset += length
        values = struct.unpack_from("<10f", data, offset)
        table[name] = (values[:3], values[3:6], values[6:9], values[9])
        offset += 48  # ten floats and two material flags
    return table


def surface(data, start, end, arrays, properties=None):
    pos, normal, uv = arrays
    cursor = start

    def word():
        nonlocal cursor
        value, = struct.unpack_from("<H", data, cursor)
        cursor += 2
        return value

    def string():
        nonlocal cursor
        length = word()
        cursor += length
        require(length <= 128 and cursor <= end, "invalid material string")
        return data[cursor-length:cursor].decode("ascii").lower()

    faces = word()
    name = string()
    maps = []
    for _ in range(5):
        texture = string()
        require(re.fullmatch(r"[a-z0-9_ -]*", texture), "invalid DDS name")
        maps.append(texture)
        cursor += 4
    require(string() in ("default", "alpha") and word() == 0, name)
    if properties is not None:
        table, by_texture = properties
        value = table[name]
        require(by_texture.setdefault(maps[0], value) == value, "ambiguous material")
    indices = np.frombuffer(data, "<u2", faces * 3, cursor).astype("<u4")
    cursor += faces * 6
    # A 32-bit count precedes the position, normal and UV index triplets.
    count, = struct.unpack_from("<I", data, cursor)
    cursor += 4
    require(faces and indices.max() < count and cursor+6*count <= end, "bad indices")
    p, n, t = np.frombuffer(data, "<u2", count*3, cursor).reshape(-1, 3).T
    return np.column_stack((pos[p], normal[n], uv[t])), indices, tuple(maps[i] for i in (0, 1, 2, 4)), cursor+6*count


def geometry(data, interior, properties=None, decal=None):
    require(data.startswith(b"Mad3D_SW\0\0\x33\x33\x03\x40"), "expected Mad3D_SW 2.3")
    nodes = [(m.end()+2+len(m[2]), m[2]) for m in NODE.finditer(data) if len(m[2]) == m[1][0]]
    vertices, indices, materials = [], [], []
    base = 0
    for (p, node), (end, _) in zip(nodes, nodes[1:]+[(len(data), None)]):
        _, kind, _, *transform = struct.unpack_from("<IHI12f", data, p)
        if kind != 1:
            continue
        flags, _, npos, nn, nuv, parts = struct.unpack_from("<I5H", data, p+58)
        is_interior = flags == 16 and node.startswith(b"in_")
        if not (node in decal if decal else is_interior if interior else flags == 18):
            continue
        rotation = np.array(transform[:9]).reshape(3, 3)
        offset = p+72
        pos = np.frombuffer(data, "<f4", 3*npos, offset).reshape(-1, 3)
        offset += npos*12
        normal = np.frombuffer(data, "<f4", 3*nn, offset).reshape(-1, 3)
        offset += nn*12
        uv = np.frombuffer(data, "<f4", 2*nuv, offset).reshape(-1, 2)
        offset += nuv*8
        arrays = pos @ rotation + transform[9:], normal @ rotation, uv
        for part in range(parts):
            if part:
                # Tangent frames and spatial indices separate submaterials.
                offset = next((m.start() for m in MATERIAL.finditer(data, offset, end)
                               if len(m[2]) == m[1][0]), end)
            v, idx, maps, offset = surface(data, offset, end, arrays, properties)
            if maps not in materials:
                materials.append(maps)
            vertices.append(np.column_stack((v, np.full(len(v), materials.index(maps)))))
            indices.append(idx+base)
            base += len(v)
    v = np.concatenate(vertices).astype("<f4")
    require(np.isfinite(v).all() and 0 < len(materials) <= 4, "invalid hull")
    return v, np.concatenate(indices), materials


def hull(data, properties=None, decal=None):
    v, idx, materials = geometry(data, False, properties)
    xyz = v[:, :3]
    center = (xyz.min(axis=0)+xyz.max(axis=0))/2
    xyz -= center
    radius = np.linalg.norm(xyz, axis=1).max()
    require(radius > 0, "empty geometry")
    xyz /= radius
    normals = v[:, 3:6]
    lengths = np.linalg.norm(normals, axis=1)
    require(lengths.min() > 0, "empty normal")
    normals /= lengths[:, None]
    # Share the exterior transform so the recessed shell stays in register.
    inner, faces, maps = geometry(data, True)
    inner[:, :3] = (inner[:, :3]-center)/radius
    # Some hulls name no glow map. The shared damage atlas supplies it.
    require(len(maps) == 1 and maps[0][:3] == ("damageinterior", "", "") and
            maps[0][3] in ("", "damageinterior_glow"), "unexpected interior")
    require(np.abs(inner[:, :3]).max() <= 1.001, "interior outside hull bounds")
    inner[:, 3:6] /= np.linalg.norm(inner[:, 3:6], axis=1, keepdims=True)
    require(np.isfinite(inner).all(), "invalid interior normals")
    if decal:
        # Keep the overlay last so the renderer can draw it after the hull.
        ink, more, logo = geometry(data, False, None, decal)
        require(len(logo) == 1 and len(materials) < 3, "unexpected decal")
        ink[:, :3] = (ink[:, :3]-center)/radius
        ink[:, 3:6] /= np.linalg.norm(ink[:, 3:6], axis=1, keepdims=True)
        ink[:, 8] = len(materials)
        idx = np.concatenate((idx, more+len(v)))
        v = np.concatenate((v, ink)).astype("<f4")
        materials.append(logo[0])
    return (v, idx, materials), (inner, faces)


def atlas_for(game, materials, grid, properties=None):
    tile = 1024 if properties is not None else 512
    side = tile*2*grid
    atlas = np.zeros((side, side, 4), dtype="u1")
    for slot, maps in enumerate(materials):
        decal = properties is not None and maps[0] and not any(maps[1:])
        require(all(maps[:3]) or decal, "incomplete hull material")
        for layer, texture in enumerate(maps):
            if not texture:
                continue
            x = ((layer % 2)*grid+slot % grid)*tile
            y = ((layer // 2)*grid+slot // grid)*tile
            with Image.open(game/"textures/dds"/(texture+".dds")) as image:
                require(image.format == "DDS", "expected DDS")
                # DDS alpha stores material data. Filtering it as opacity erases opaque hulls.
                rgba = image.convert("RGB").resize((tile, tile), Image.Resampling.LANCZOS).convert("RGBA")
                if (properties is not None and layer == 0) or texture in ("damagescorch", "damagemelt"):
                    rgba.putalpha(image.convert("RGBA").getchannel("A").resize((tile, tile), Image.Resampling.LANCZOS))
                atlas[y:y+tile, x:x+tile] = np.asarray(rgba)[:, :, [2, 1, 0, 3]]
    if properties is not None:
        material_pixels(atlas, materials, properties)
    return atlas


def material_pixels(atlas, materials, properties):
    # RPL1 stores the coefficients in the first texels of the fourth diffuse
    # tile. A fourth material loses only that corner of its color map.
    require(len(materials) <= 4, "no space for material table")
    tile = len(atlas)//4
    for slot, maps in enumerate(materials):
        if not any(maps[1:]):
            # An opaque first coefficient marks a decal. Hull slots leave it clear.
            atlas[tile, tile+slot*3] = 0, 0, 0, 255
            continue
        ambient, diffuse, specular, exponent = properties[maps[0]]
        values = np.array([ambient, diffuse, specular])
        require(np.all((0 <= values) & (values <= 1)) and 0 < exponent <= 255, "material range")
        x = tile + slot*3
        atlas[tile, x:x+2, 3] = 0
        atlas[tile, x:x+3, :3] = np.rint(values[:, ::-1]*255)
        atlas[tile, x+2, 3] = round(exponent)


def blender_model(output, damage_atlas, group):
    """Combine a Blender export with the local Legacy damage maps."""
    path = BLENDER_MODELS[group]
    maps = [('Color', 'Normal', 'Specular', 'Glow')]
    properties = {'Color': ((0, 0, 0), (1, 1, 1), (.5, .5, .5), 12)}
    atlas = np.zeros((4096, 4096, 4), dtype='u1')
    with np.load(path, allow_pickle=False) as model:
        for i, key in enumerate(maps[0]):
            x, y = (i%2)*2048, (i//2)*2048
            pixels = model[key]
            require(pixels.shape == (1024, 1024, 4) and pixels.dtype == 'u1', key)
            atlas[y:y+1024, x:x+1024] = pixels[:, :, [2, 1, 0, 3]]
        material_pixels(atlas, maps, properties)
        info = write_pack(output/f'{group}.rpl', model['outer'], model['outer_indices'], atlas)
        inner = write_pack(output/f'interiors/{group}.rpl', model['inner'], model['inner_indices'], damage_atlas)
    info.update(model=path.with_suffix('.blend').name, maps=maps, materials=properties, tile=1024, interior=inner)
    return info


def write_pack(output, v, idx, atlas):
    side = len(atlas)
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as f:
        f.write(struct.pack("<4sIII", b"RPL1", len(v), len(idx), side))
        v.tofile(f)
        idx.tofile(f)
        atlas.tofile(f)
    Path(f.name).replace(output)
    return {"triangles": len(idx)//3,
            "sha256": hashlib.sha256(output.read_bytes()).hexdigest()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    effects = {}
    folder = args.output/"effects"
    folder.mkdir(exist_ok=True)
    for source in ("diffusebumpspecular.fx", "diffusebump.fxh", "effect_common.fxh",
                   "selfillumination.fx", "damaged.fx", "shadows.fxh", "glow.fx",
                   "postprocess/colorbrightpass.fx", "postprocess/colorbloomh.fx",
                   "postprocess/colorbloomv.fx", "postprocess/colorglowh.fx",
                   "postprocess/colorglowv.fx", "postprocess/postprocess.fxh"):
        (folder/source).parent.mkdir(exist_ok=True)
        raw = (args.game/"shaders"/source).read_bytes()
        effects[source] = hashlib.sha256(raw).hexdigest()
        (folder/source).write_bytes(raw)
    models = {}
    interiors = args.output/"interiors"
    interiors.mkdir(exist_ok=True)
    damage_maps = ("damageinterior", "damageinterior_glow", "damagescorch", "damagemelt")
    damage_atlas = atlas_for(args.game, [damage_maps], 1)
    for group, name in FLEET.items():
        data = (args.game/"m3d"/(name+".m3d")).read_bytes()
        properties = {}
        table = material_table(data)
        for source, target in SHARED.get(group, {}).items():
            table[source] = table[target]
        (v, idx, maps), (inner, faces) = hull(data, (table, properties), DECALS.get(group))
        models[group] = write_pack(args.output/f"{group}.rpl", v, idx, atlas_for(args.game, maps, 2, properties))
        models[group].update(model=name, maps=maps, materials=properties, tile=1024,
                             interior=write_pack(interiors/f"{group}.rpl", inner, faces, damage_atlas))
        print(f"{group} {name}: {models[group]['triangles']} triangles")
    for group in BLENDER_MODELS:
        models[group] = blender_model(args.output, damage_atlas, group)
        print(f"{group} {models[group]['model']}: {models[group]['triangles']} triangles")
    manifest = json.dumps({"effects": effects, "damage_maps": damage_maps, "models": models}, indent=2)
    (args.output/"manifest.json").write_text(manifest+"\n")


if __name__ == "__main__":
    main()
