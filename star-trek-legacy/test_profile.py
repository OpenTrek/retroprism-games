"""Disc-free tests for media handling and import lookup."""
import io
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from unittest.mock import patch

import prepare
from src.link import host_name


def cabinet():
    payload = b'complete'
    encoder = zlib.compressobj(wbits=-15)
    packed = b'CK' + encoder.compress(payload) + encoder.flush()
    block = struct.pack('<IHH', 0, len(packed), len(payload)) + packed
    files = b''.join(struct.pack('<IIH6x', len(payload), offset, 0) + key + b'\0'
                     for key, offset in [(b'one', 0), (b'two', len(payload))])
    header = bytearray(44)
    header[:4] = b'MSCF'
    struct.pack_into('<I', header, 8, 44 + len(files) + len(block)*2)
    struct.pack_into('<I', header, 16, 44)
    struct.pack_into('<HH', header, 26, 1, 2)
    struct.pack_into('<IHH', header, 36, 44 + len(files), 2, 1)
    return header + files + block*2


class LegacyTests(unittest.TestCase):
    def test_truncated_cab(self):
        data = cabinet()
        with tempfile.TemporaryDirectory() as tmp:
            dest = Path(tmp)
            (dest / 'unidentified').mkdir()
            rows = prepare.recover(io.BytesIO(data[:-2]), 0, len(data), dest, False)
            self.assertEqual((dest / rows[0][2]).read_bytes(), b'complete')
            self.assertFalse((dest / rows[1][2]).exists())
            self.assertEqual(rows[1][-1], 'missing')

    def test_msi_names(self):
        self.assertEqual(prepare.component('MAINME~1.XML|MainMenu.xml'), 'mainmenu.xml')
        self.assertEqual(prepare.component('UI:Source'), 'ui')
        for value in ('..', '/etc', 'a/b', r'a\b'):
            with self.assertRaises(ValueError):
                prepare.component(value)

    def test_unknown_image_leaves_no_installation(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(prepare, 'HOME', Path(tmp)/'local'):
            disc = Path(tmp) / 'my disc.iso'
            disc.write_bytes(b'invalid')
            with self.assertRaises(ValueError):
                prepare.inspect(disc)
            with self.assertRaises(ValueError):
                prepare.prepare(disc, ({}, 7))
            self.assertFalse(prepare.HOME.exists())

    def test_mission_trace_requires_all_milestones(self):
        trace = '\n'.join(('Initializing stl12s.dsl', 'Initializing stl12r.drl',
                          'Mission 30700000 ScriptInit', r'Open objectives\stl12_objectives.xml',
                          r'MMIO sounds\voiceover\test.wav', 'Verified objectives',
                          'Verified flight', 'Verified tactical', 'Audio pico 120',
                          'Clean renderer shutdown'))
        prepare.verify_mission(trace)
        for line in trace.splitlines():
            with self.subTest(line=line), self.assertRaises(ValueError):
                prepare.verify_mission(trace.replace(line, 'Audio pico 0'))
        with self.assertRaises(ValueError):
            prepare.verify_mission(trace + '\nShader 1000: compilation failed')

    def test_mission_pairs(self):
        manifest = Path(__file__).with_name('src') / 'missions.sha256'
        files = dict(line.split()[::-1] for line in manifest.read_text().splitlines())
        scripts = {name[:-5] for name in files if name.endswith('s.dsl')}
        rules = {name[:-5] for name in files if name.endswith('r.drl')}
        self.assertEqual(scripts, rules)
        self.assertEqual(len(scripts), 19)
        for digest in files.values():
            self.assertRegex(digest, r'^[0-9a-f]{64}$')

    def test_launcher_has_no_viewer(self):
        here = Path(__file__).resolve().parent
        engine = Path(os.environ.get('RETROPRISM_ENGINE') or here.parents[1] / 'retroprism')
        with tempfile.TemporaryDirectory() as tmp:
            answer = subprocess.run([sys.executable, '-B', engine / 'runtime/cli.py', 'view', '--game', 'star-trek-legacy'],
                                    env={**os.environ, 'RETROPRISM_GAMES': str(here), 'RETROPRISM_HOME': tmp}, capture_output=True)
        self.assertEqual(answer.returncode, 4)

    def test_ordinal_namespaces(self):
        self.assertNotEqual(host_name('ws2_32.dll', 'ordinal_1'), host_name('dsound.dll', 'ordinal_1'))
        self.assertEqual(host_name('binkw32.dll', '_BinkOpen@8'), '_BinkOpen')


if __name__ == '__main__':
    unittest.main()
