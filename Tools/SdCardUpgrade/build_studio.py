"""Reproducible portable EXE build. Explicit allowlist: no private data bundled."""
from pathlib import Path
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
DIAG = ROOT / 'Diagnostics/SdUpgradeStudio_20261101'
DEPS = DIAG / 'deps'
DIST = ROOT / 'Build/UpgradeStudio'
ASSETS = HERE / 'assets'


def call(args, name):
    with (DIAG / name).open('w', encoding='utf-8') as log:
        subprocess.run([str(a) for a in args], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)


def main():
    sources_before = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in HERE.glob('*.py')}
    ASSETS.mkdir(parents=True, exist_ok=True)
    DIST.mkdir(parents=True, exist_ok=True)
    text = (ROOT / 'Shared/update_public_key.h').read_text(encoding='utf-8')
    public = bytes(int(v, 16) for v in re.findall(r'0x([0-9a-fA-F]{2})\b', text))
    assert len(public) == 32
    (ASSETS / 'public_key.bin').write_bytes(public)
    call(['C:/MinGW/bin/gcc.exe', '-O2', '-I' + str(ROOT / 'ThirdParty/Monocypher'),
          ROOT / 'ThirdParty/Monocypher/monocypher.c', ROOT / 'ThirdParty/Monocypher/monocypher-ed25519.c',
          ROOT / 'Tools/signing_helper.c', '-o', ASSETS / 'verify_helper.exe'], 'helper_build.log')
    from PySide6.QtWidgets import QApplication
    from upgrade_studio import icon
    from PIL import Image
    app = QApplication.instance() or QApplication([])
    icon('chip', '#86ddc2', 256).pixmap(256, 256).save(str(ASSETS / 'icon.png'))
    Image.open(ASSETS / 'icon.png').save(ASSETS / 'icon.ico', sizes=[(16,16),(32,32),(48,48),(64,64),(128,128),(256,256)])
    common = [sys.executable, '-m', 'PyInstaller', '--noconfirm', '--clean', '--onefile', '--noupx',
              '--paths', str(DEPS), '--specpath', str(DIAG), '--workpath', str(DIAG / 'work')]
    if '--gui-only' not in sys.argv:
        call(common + ['--console', '--name', 'upgrade_worker', '--distpath', str(ASSETS),
                       '--exclude-module', 'PySide6', '--exclude-module', 'PIL', HERE / 'studio_worker.py'], 'worker_build.log')
    selected = ['icon.ico', 'icon.png', '使用说明.html', 'public_key.bin', 'verify_helper.exe', 'upgrade_worker.exe']
    data_args = [arg for name in selected for arg in ('--add-data', str(ASSETS / name) + ';assets')]
    call(common + ['--windowed', '--name', 'LoRa_Upgrade_Studio', '--distpath', str(DIST),
                   '--icon', str(ASSETS / 'icon.ico'), *data_args,
                   '--exclude-module', 'numpy', '--exclude-module', 'tkinter', '--exclude-module', 'PySide6.QtQml',
                   '--exclude-module', 'PySide6.QtQuick', HERE / 'upgrade_studio.py'], 'gui_build.log')
    exe = DIST / 'LoRa_Upgrade_Studio.exe'
    shutil.copy2(ASSETS / '使用说明.html', DIST / '使用说明.html')
    shutil.copy2(HERE / 'requirements-build.txt', DIST / '构建依赖.txt')
    # License files are public metadata; local signing material is never selected.
    license_dir = DIST / 'ThirdPartyLicenses'
    license_dir.mkdir(exist_ok=True)
    for folder in DEPS.glob('*.dist-info'):
        for p in folder.rglob('*'):
            if p.is_file() and ('license' in p.name.lower() or 'copying' in p.name.lower()):
                target = license_dir / folder.name / p.relative_to(folder)
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(p, target)
    for p in (ROOT / 'ThirdParty/Monocypher').glob('LICEN*'):
        shutil.copy2(p, license_dir / p.name)
    assert sources_before == {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in HERE.glob('*.py')}, 'Sources changed during EXE build'
    manifest = {'application': 'LoRa 升级工作台', 'version': '1.0.0',
                'exe': str(exe), 'sha256': hashlib.sha256(exe.read_bytes()).hexdigest(),
                'bytes': exe.stat().st_size, 'python_bundled': True, 'private_key_included': False,
                'hardware_tested': False, 'authenticode_signed': False,
                'source_files': sources_before,
                'bundled_worker_sha256': hashlib.sha256((ASSETS/'upgrade_worker.exe').read_bytes()).hexdigest()}
    (DIST / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
    archive = DIST / 'LoRa_Upgrade_Studio_Portable.zip'
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
        for p in [exe, DIST / '使用说明.html', DIST / '构建依赖.txt', DIST / 'manifest.json', *license_dir.rglob('*')]:
            if p.is_file():
                z.write(p, p.relative_to(DIST).as_posix())
    print(json.dumps(manifest, ensure_ascii=False, indent=2))


if __name__ == '__main__':
    main()
