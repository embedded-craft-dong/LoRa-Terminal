"""Portable upgrade UI/backend failure paths. Uses signed fixtures, no device I/O."""
from pathlib import Path
import json
import os
import sys
import tempfile
import threading
import time
import ctypes
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'Tools/SdCardUpgrade'))
import studio_core as c


class UpgradeStudioTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='studio_test_', dir=ROOT / 'Diagnostics/SdUpgradeStudio_20261101')
        self.root = Path(self.temp.name)
        self.sd = self.root / '中文 SD 空格'; self.sd.mkdir()
        self.archive = self.root / 'archive'
        item = json.loads((ROOT / 'Diagnostics/LogicAnalyzer_20261101/latest_candidate.json').read_text(encoding='utf-8'))
        self.original = Path(item['package'])
        self.pkg = self.root / '测试 固件.ltu'
        self.pkg.write_bytes(self.original.read_bytes())
        self.info = c.inspect_package(self.pkg)
        self.old = self.sd / 'update.ltu'; self.old.write_bytes(b'old signed package placeholder')
        (self.sd / 'music.mp3').write_bytes(b'preserve music')
        self.identity = {'id': 'stable-volume', 'disk_id': 'stable-disk'}

    def tearDown(self):
        self.temp.cleanup()

    def publish(self, **kwargs):
        return c.copy_package(self.info, self.sd, 35, 'B', self.archive,
                              snapshot=kwargs.pop('snapshot', lambda root: dict(self.identity)), **kwargs)

    def test_real_package_and_inactive_slot(self):
        self.assertTrue(self.info['signature_verified'])
        self.assertEqual((self.info['version'], self.info['slot']), (36, 'A'))
        c.compatible(self.info, 35, 'B')
        for version, slot in [(36, 'B'), (37, 'B'), (35, 'A'), (0, 'B')]:
            with self.assertRaises(ValueError):
                c.compatible(self.info, version, slot)

    def test_version_bounds(self):
        self.assertEqual(c.plan('36', 'A'), (37, 'B'))
        for ver, slot in [('', 'A'), ('no', 'A'), ('-1', 'A'), (0xFFFFFFFF, 'A'), (36, '请选择')]:
            with self.assertRaises(ValueError): c.plan(ver, slot)

    def test_metadata_signature_and_payload_tampering(self):
        data = self.pkg.read_bytes()
        for pos in [0, 8, 12, 16, 20, 24, 28, 32, 95, 96, 159, 160, 255, 256, len(data)-1]:
            with self.subTest(pos=pos):
                bad = bytearray(data); bad[pos] ^= 1; self.pkg.write_bytes(bad)
                with self.assertRaises(ValueError): c.inspect_package(self.pkg)

    def test_truncation_and_oversize(self):
        data = self.pkg.read_bytes()
        for value in [b'', data[:263], data[:-1], data + b'x', bytes(c.MAX_IMAGE + 257)]:
            self.pkg.write_bytes(value)
            with self.assertRaises(ValueError): c.inspect_package(self.pkg)

    def test_backup_atomic_publish_and_readback(self):
        result = self.publish()
        self.assertEqual(self.old.read_bytes(), self.original.read_bytes())
        self.assertEqual(Path(result['previous_package_backup']).read_bytes(), b'old signed package placeholder')
        self.assertEqual((self.sd / 'music.mp3').read_bytes(), b'preserve music')
        self.assertTrue(result['readback_verified'])
        self.assertFalse(result['installed_on_board'])
        self.assertEqual(list(self.sd.glob('*.tmp')), [])

    def test_selected_volume_replaced_before_click(self):
        with self.assertRaisesRegex(ValueError, '不是同一介质'):
            self.publish(expected_identity={'id': 'old-volume'})
        self.assertEqual(self.old.read_bytes(), b'old signed package placeholder')

    def test_changed_volume_before_write(self):
        calls = [self.identity, {'id': 'different'}]
        with self.assertRaisesRegex(ValueError, '介质已经变化'):
            self.publish(snapshot=lambda root: calls.pop(0))
        self.assertEqual(self.old.read_bytes(), b'old signed package placeholder')

    def test_replace_failure_preserves_existing_files(self):
        (self.sd / 'unrelated.tmp').write_bytes(b'keep')
        with patch.object(c.os, 'replace', side_effect=OSError('injected replace failure')):
            with self.assertRaises(OSError): self.publish()
        self.assertEqual(self.old.read_bytes(), b'old signed package placeholder')
        self.assertEqual((self.sd / 'unrelated.tmp').read_bytes(), b'keep')
        self.assertEqual([p.name for p in self.sd.glob('*.tmp')], ['unrelated.tmp'])

    def test_full_media(self):
        usage = type('Usage', (), {'free': 0})()
        with patch.object(c.shutil, 'disk_usage', return_value=usage):
            with self.assertRaisesRegex(ValueError, '空间不足'): self.publish()
        self.assertEqual(self.old.read_bytes(), b'old signed package placeholder')

    def test_changed_package_cannot_publish(self):
        data = bytearray(self.pkg.read_bytes()); data[-1] ^= 1; self.pkg.write_bytes(data)
        with self.assertRaises(ValueError): self.publish()
        self.assertEqual(self.old.read_bytes(), b'old signed package placeholder')

    def test_missing_project(self):
        with self.assertRaisesRegex(ValueError, '制作环境'):
            c.project_check(self.root)

    def test_directory_is_not_sd_root(self):
        with self.assertRaisesRegex(ValueError, '根目录'):
            c.destination_snapshot(self.sd)

    def test_system_and_nonfat_media_rejected(self):
        drive = Path(ROOT.anchor)
        base = dict(root=str(drive), fs='FAT32', bus='USB', system=False, id='v', disk_id='d')
        for changed in [dict(system=True), dict(bus='NVMe'), dict(fs='NTFS'), dict(id='')]:
            with patch.object(c, 'volumes', return_value=[{**base, **changed}]):
                with self.assertRaises(ValueError): c.destination_snapshot(drive)

    @unittest.skipUnless(os.name == 'nt', 'Windows process-tree cancellation')
    def test_cancel_stops_only_owned_worker_tree(self):
        project = self.root / 'fake project'
        (project / 'Tools').mkdir(parents=True)
        script = project / 'Tools/prepare_sd_update.py'
        child = project / 'Tools/child.py'
        child.write_text('import time\ntime.sleep(120)\n', encoding='utf-8')
        script.write_text('import subprocess,sys,time\nfrom pathlib import Path\n'
                          'p=subprocess.Popen([sys.executable,str(Path(__file__).with_name("child.py"))])\n'
                          'Path("owned_child.pid").write_text(str(p.pid))\n'
                          'time.sleep(120)\n', encoding='utf-8')
        source = project / 'test.hex'; source.write_text('test', encoding='ascii')
        cancel = threading.Event()
        def trigger():
            deadline = time.monotonic() + 15
            while not (project/'owned_child.pid').exists() and time.monotonic() < deadline:
                time.sleep(.05)
            cancel.set()
        watcher = threading.Thread(target=trigger); watcher.start()
        with patch.object(c, 'project_check', return_value=project):
            with self.assertRaisesRegex(RuntimeError, '取消'):
                c.build_package(project, source, 36, 'A', lambda message: None, cancel)
        watcher.join()
        pid = int((project/'owned_child.pid').read_text())
        kernel = ctypes.WinDLL('kernel32', use_last_error=True)
        kernel.OpenProcess.restype = ctypes.c_void_p
        handle = kernel.OpenProcess(0x100000, False, pid)
        if handle:
            kernel.WaitForSingleObject.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
            kernel.CloseHandle.argtypes = [ctypes.c_void_p]
            try:
                self.assertEqual(kernel.WaitForSingleObject(handle, 3000), 0)
            finally:
                kernel.CloseHandle(handle)


if __name__ == '__main__':
    unittest.main(verbosity=2)
