"""Synthetic M3D surfaces and the Blender export. No game installation needed."""
from pathlib import Path
import struct
import os
import tempfile
import unittest

import numpy as np
from PIL import Image
from import_fleet import BLENDER_MODELS, atlas_for, blender_model, hull, material_table, surface


def string(s):
    return struct.pack("<H", len(s))+s


def triangle(maps=(b"metal", b"normal", b"spec", b"", b"lights")):
    header = struct.pack("<H", 1)+string(b"outer")
    for name in maps:
        header += string(name)+bytes(4)
    header += string(b"default")+bytes(2)
    return header+struct.pack("<3HI9H", 0, 1, 2, 3, 0, 0, 2, 1, 0, 0, 2, 0, 1)


class ImportTest(unittest.TestCase):
    arrays = np.eye(3), np.array([[0, 0, 1]]), np.array([[.1, .2], [.3, .4], [.5, .6]])

    def test_sabre_export(self):
        self.check_blender_export(55)

    def test_achilles_export(self):
        self.check_blender_export(31)

    def test_galor_export(self):
        self.check_blender_export(39)

    def test_hideki_export(self):
        self.check_blender_export(40)

    def test_freighter_export(self):
        self.check_blender_export(64)

    def test_strike_export(self):
        self.check_blender_export(49)

    def test_warship_export(self):
        self.check_blender_export(44)

    def test_fighter_export(self):
        self.check_blender_export(45)

    def test_steamrunner_export(self):
        self.check_blender_export(48)

    def check_blender_export(self, group):
        with np.load(BLENDER_MODELS[group], allow_pickle=False) as model:
            for shell in ('outer', 'inner'):
                v, idx = model[shell], model[shell+'_indices']
                self.assertEqual((v.dtype, v.shape[1], idx.dtype), ('<f4', 9, '<u4'))
                self.assertTrue(len(idx) and len(idx)%3 == 0 and idx.max() < len(v))
                self.assertTrue(np.isfinite(v).all() and np.all(v[:, 8] == 0))
                self.assertLessEqual(np.abs(v[:, :3]).max(), 1.001)
                np.testing.assert_allclose(np.linalg.norm(v[:, 3:6], axis=1), 1, atol=1e-5)
                # Insetting across a tight bevel must not invert the triangles.
                a, b, c = v[idx.reshape(-1, 3).T]
                n = np.cross(b[:, :3]-a[:, :3], c[:, :3]-a[:, :3])
                self.assertTrue(((n*a[:, 3:6]).sum(axis=1) > 0).all())
            with tempfile.TemporaryDirectory() as root:
                folder = Path(root)
                (folder/'interiors').mkdir()
                info = blender_model(folder, np.zeros((4, 4, 4), dtype='u1'), group)
                self.assertEqual(info['interior']['triangles']*3, len(model['inner_indices']))
                atlas = np.memmap(folder/f'{group}.rpl', 'u1', 'r', shape=(4096, 4096, 4),
                                  offset=16+model['outer'].nbytes+model['outer_indices'].nbytes)
                for i, key in enumerate(info['maps'][0]):
                    x, y = i%2*2048, i//2*2048
                    tile = atlas[y:y+1024, x:x+1024]
                    self.assertGreater(np.ptp(tile[:, :, 2]), 0)
                    np.testing.assert_array_equal(tile, model[key][:, :, [2, 1, 0, 3]])
                self.assertEqual(np.ptp(atlas[:1024, :1024, 3]), 255)

    def test_material_and_emitter(self):
        record = struct.pack("<10fII", 0, 0, 0, 1, 1, 1, .25, .5, 1, 10, 0, 0)
        data = bytes(14)+struct.pack("<H", 2)+string(b"first")+record+string(b"OUTER")+record
        properties = {}
        tri = triangle()
        _, _, maps, _ = surface(tri, 0, len(tri), self.arrays, (material_table(data), properties))
        with tempfile.TemporaryDirectory() as root:
            directory = Path(root)/"textures/dds"
            directory.mkdir(parents=True)
            for name in maps:
                Image.new("RGBA", (4, 4), (9, 20, 51, 77)).save(directory/(name+".dds"))
            atlas = atlas_for(Path(root), [maps], 2, properties)
        self.assertEqual(atlas.shape, (4096, 4096, 4))
        np.testing.assert_array_equal(atlas[0, 0], [51, 20, 9, 77])
        np.testing.assert_array_equal(atlas[1024, 1026], [255, 128, 64, 10])

    def test_index_order(self):
        data = triangle()
        v, indices, maps, end = surface(data, 0, len(data), self.arrays)
        np.testing.assert_array_equal(indices, [0, 1, 2])
        np.testing.assert_array_equal(v[:, 6:], self.arrays[2][[2, 0, 1]])
        self.assertEqual(maps, ("metal", "normal", "spec", "lights"))
        self.assertEqual(end, len(data))

    def test_interior_keeps_exterior_frame(self):
        def node(name, flags, height, material):
            matrix = (1, 0, 0, 0, 1, 0, 0, 0, 1, 3, 0, height)
            header = struct.pack("<IHI12fI5H", flags, 1, 2, *matrix, flags, 0, 3, 1, 3, 1)
            positions = struct.pack("<9f", -1, -1, 0, 1, -1, 0, 0, 1, 0)
            return string(name)+header+positions+struct.pack("<3f", 0, 0, 1)+bytes(24)+material

        interior = triangle((b"damageinterior", b"", b"", b"", b"damageinterior_glow"))
        data = b"Mad3D_SW\0\0\x33\x33\x03\x40"+node(b"outer", 18, 1, triangle())
        data += node(b"in_outer", 16, .75, interior)+node(b"logo", 16, 3, triangle())
        (v, _, _), (inner, faces) = hull(data)
        np.testing.assert_array_equal(faces, [0, 1, 2])
        np.testing.assert_allclose(inner[:, :2], v[:, :2])
        np.testing.assert_allclose(inner[:, 2], -.25/np.sqrt(2))
        logo = triangle((b"registry", b"", b"", b"", b""))
        data += node(b"stlogo", 16, 1.01, logo)
        (w, idx, maps), _ = hull(data, None, (b"stlogo",))
        np.testing.assert_array_equal(w[:3], v)
        np.testing.assert_array_equal(idx, range(6))
        np.testing.assert_allclose(w[3:, 2], .01/np.sqrt(2), atol=1e-6)
        self.assertEqual((w[3:, 8].tolist(), maps[1]), ([1, 1, 1], ("registry", "", "", "")))

    def test_decal_marker(self):
        maps = [("metal", "normal", "spec", "lights"), ("registry", "", "", "")]
        with tempfile.TemporaryDirectory() as root:
            directory = Path(root)/"textures/dds"
            directory.mkdir(parents=True)
            for name in (*maps[0], "registry"):
                Image.new("RGBA", (4, 4), (0, 0, 0, 77)).save(directory/(name+".dds"))
            atlas = atlas_for(Path(root), maps, 2, {"metal": ((0, 0, 0), (1, 1, 1), (.5, .5, .5), 10)})
        self.assertEqual(atlas[1024, [1024, 1027], 3].tolist(), [0, 255])
        self.assertEqual(atlas[5, 1030, 3], 77)

    def test_fourth_material(self):
        maps = [(f"m{i}", "normal", "spec", "") for i in range(4)]
        with tempfile.TemporaryDirectory() as root:
            directory = Path(root)/"textures/dds"
            directory.mkdir(parents=True)
            for name in ("m0", "m1", "m2", "m3", "normal", "spec"):
                Image.new("RGBA", (4, 4), (90, 90, 90, 255)).save(directory/(name+".dds"))
            values = {m[0]: ((0, 0, 0), (1, 1, 1), (.5, .5, .5), 10+i) for i, m in enumerate(maps)}
            atlas = atlas_for(Path(root), maps, 2, values)
        # No slot looks like a decal, and the fourth color map stays in place.
        self.assertEqual(atlas[1024, 1024:1036, 3].tolist(), [0, 0, 10, 0, 0, 11, 0, 0, 12, 0, 0, 13])
        self.assertEqual(atlas[1025, 1024].tolist(), [90, 90, 90, 255])

    def test_truncation(self):
        data = triangle()[:-1]
        with self.assertRaises(ValueError):
            surface(data, 0, len(data), self.arrays)
        with self.assertRaises(ValueError):
            hull(bytes(64))

    @unittest.skipUnless("ARM_ENGINE" in os.environ, "set ARM_ENGINE for parity")
    def test_engine_sources(self):
        engine = Path(os.environ["ARM_ENGINE"])/"modules/scene3d/src"
        for name in ("legacy.glsl", "legacy-gl.hpp", "legacy-pack.hpp", "legacy.inc.in"):
            self.assertEqual((engine/name).read_bytes(), Path(__file__).with_name(name).read_bytes())


if __name__ == "__main__":
    unittest.main()
