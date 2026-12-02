"""Host-side failure tests for HEX identity and non-destructive SD publication."""
from pathlib import Path
import json
import shutil
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'Tools'))
import prepare_sd_update as tool


class HexUpdateTests(unittest.TestCase):
    def setUp(self):
        (ROOT / 'Build/SdUpgrades').mkdir(exist_ok=True, parents=True)
        self.temp = tempfile.TemporaryDirectory(prefix='wrapper_test_', dir=ROOT / 'Build/SdUpgrades')
        self.root = Path(self.temp.name)
        self.hex = self.root / 'input with spaces.hex'
        self.blob = struct.pack('<II', 0x20010000, 0x08000009) + b'12345678'
        self.hex.write_text(tool.build.release_tool.hex_data([(0x08000000, self.blob)]), encoding='ascii')

    def tearDown(self):
        self.temp.cleanup()

    def test_hex_identity_ignores_format_not_bytes(self):
        original = tool.read_hex(self.hex)
        tool.check_development(original)
        self.hex.write_text(self.hex.read_text().lower().replace('\n', '\n\n'), encoding='ascii')
        tool.same_program(original, tool.read_hex(self.hex))
        changed = dict(original)
        changed[0x0800000A] ^= 1
        with self.assertRaisesRegex(ValueError, 'first difference 0x0800000a'):
            tool.same_program(original, changed)
        del changed[0x0800000A]
        with self.assertRaises(ValueError):
            tool.same_program(original, changed)

    def test_bad_checksum_truncation_overlap_and_option_bytes(self):
        good = self.hex.read_text()
        invalid = [good[:-13], good.replace('3132', '3133', 1),
                   good.replace(':00000001FF', good.splitlines()[1] + '\n:00000001FF'),
                   tool.build.release_tool.record(0, 4, b'\x1F\xFF') + '\n' +
                   tool.build.release_tool.record(0, 0, b'\x00') + '\n:00000001FF\n',
                   good + ':00000001FF\n']
        for text in invalid:
            with self.subTest(text=text):
                self.hex.write_text(text, encoding='ascii')
                with self.assertRaises(ValueError):
                    tool.read_hex(self.hex)

    def test_factory_and_slot_images_rejected(self):
        direct = tool.read_hex(self.hex)
        for memory in ({k + 0x20000: v for k, v in direct.items()},
                       {**direct, 0x08110000: 0xFF}, {**direct, 0x08000000: 1}):
            with self.assertRaises(ValueError):
                tool.check_development(memory)

    def test_version_and_inactive_slot(self):
        self.assertEqual(tool.next_release(16, 'A'), (17, 'B'))
        self.assertEqual(tool.next_release(17, 'B'), (18, 'A'))
        for version, slot in [(0, 'A'), (0xFFFFFFFF, 'A'), (16, 'direct')]:
            with self.assertRaises(ValueError):
                tool.next_release(version, slot)

    def make_manifest(self):
        # Use an independently signed production package; never read the signing key here.
        index = json.loads((ROOT / 'Diagnostics/SdUpdate_20261030/latest_verified_sd_update.json').read_text(encoding='utf8'))
        pkg = next(x for x in index['packages'] if x['version'] == 16)
        local = self.root / 'update.ltu'
        shutil.copyfile(pkg['path'], local)
        manifest = self.root / 'manifest.json'
        tool.build.save(manifest, {'current_version': 15, 'current_slot': 'B', 'package': str(local),
                                  'sha256': tool.build.sha(local)})
        sd = self.root / 'sd'
        sd.mkdir()
        (sd / 'update.ltu').write_bytes(b'previous package')
        (sd / 'music.mp3').write_bytes(b'preserve me')
        return manifest, sd, local

    def test_publish_preserves_files_and_reads_back(self):
        manifest, sd, source = self.make_manifest()
        result = tool.publish(manifest, sd)
        self.assertEqual((sd / 'update.ltu').read_bytes(), source.read_bytes())
        self.assertEqual(Path(result['previous_package_backup']).read_bytes(), b'previous package')
        self.assertEqual((sd / 'music.mp3').read_bytes(), b'preserve me')
        self.assertTrue(result['readback_verified'])
        self.assertFalse(result['installed_on_board'])
        self.assertEqual(list(sd.glob('*.tmp')), [])

    def test_modified_package_cannot_replace_previous(self):
        manifest, sd, source = self.make_manifest()
        damaged = bytearray(source.read_bytes())
        damaged[-1] ^= 1
        source.write_bytes(damaged)
        with self.assertRaises(ValueError):
            tool.publish(manifest, sd)
        data = json.loads(manifest.read_text(encoding='utf8'))
        data['sha256'] = tool.build.sha(source)
        tool.build.save(manifest, data)
        with self.assertRaises(ValueError):
            tool.publish(manifest, sd)  # Rebasing an outer hash must not bypass the signed digest.
        self.assertEqual((sd / 'update.ltu').read_bytes(), b'previous package')

    def test_wrong_target_or_version_manifest_cannot_publish(self):
        manifest, sd, source = self.make_manifest()
        original = json.loads(manifest.read_text(encoding='utf8'))
        for changed in ({**original, 'current_slot': 'A'}, {**original, 'current_version': 16}):
            tool.build.save(manifest, changed)
            with self.assertRaises(ValueError):
                tool.publish(manifest, sd)
            self.assertEqual((sd / 'update.ltu').read_bytes(), b'previous package')

    def test_replace_failure_preserves_previous_and_cleans_only_temp(self):
        manifest, sd, source = self.make_manifest()
        (sd / 'unrelated.tmp').write_bytes(b'do not touch')
        with patch.object(tool.os, 'replace', side_effect=OSError('injected media failure')):
            with self.assertRaises(OSError):
                tool.publish(manifest, sd)
        self.assertEqual((sd / 'update.ltu').read_bytes(), b'previous package')
        self.assertEqual((sd / 'unrelated.tmp').read_bytes(), b'do not touch')
        self.assertEqual(len(list(sd.glob('*.tmp'))), 1)


if __name__ == '__main__':
    unittest.main(verbosity=2)
