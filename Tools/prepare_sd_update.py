"""Reproduce a development HEX, relink the inactive slot, and sign an SD update.

Never relocates machine code, programs the board, or changes the project version.
The Windows SD launcher supplies the current confirmed version and target slot.
"""
from pathlib import Path
import argparse
import datetime
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import uuid

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'Diagnostics/SdUpdate_20261030'))
import build_release as build


def read_hex(path):
    """Validate checksums, address modes, EOF and nonoverlapping flash data."""
    memory, upper, ended = {}, 0, False
    for number, line in enumerate(Path(path).read_text(encoding='ascii').splitlines(), 1):
        if not line.strip():
            continue
        if ended or not line.startswith(':'):
            raise ValueError(f'Invalid HEX record position at line {number}')
        raw = bytes.fromhex(line[1:])
        if len(raw) < 5 or len(raw) != raw[0] + 5 or sum(raw) & 255:
            raise ValueError(f'HEX checksum/length rejected at line {number}')
        count, address, kind = raw[0], int.from_bytes(raw[1:3], 'big'), raw[3]
        payload = raw[4:-1]
        if kind == 0:
            if address + count > 65536:
                raise ValueError('HEX data crosses a record address boundary')
            for offset, value in enumerate(payload):
                absolute = upper + address + offset
                if not 0x08000000 <= absolute < 0x08200000 or absolute in memory:
                    raise ValueError('HEX contains overlapping/out-of-flash data')
                memory[absolute] = value
        elif kind in (2, 4):
            if count != 2 or address:
                raise ValueError('Malformed HEX extended address')
            upper = int.from_bytes(payload, 'big') << (4 if kind == 2 else 16)
        elif kind in (3, 5):
            if count != 4 or address:
                raise ValueError('Malformed HEX entry record')
        elif kind == 1:
            if count or address:
                raise ValueError('Malformed HEX EOF')
            ended = True
        else:
            raise ValueError('Unsupported HEX record type')
    if not ended or not memory:
        raise ValueError('HEX missing data or EOF')
    return memory


def check_development(memory):
    """Accept a complete direct application only; reject factory/boot/slot HEX."""
    base = 0x08000000
    if min(memory) != base or max(memory) >= base + build.release_tool.MAX:
        raise ValueError('Use the normal MDK-ARM development HEX, not factory/Boot/A/B HEX')
    try:
        vectors = bytes(memory[base + n] for n in range(8))
    except KeyError as exc:
        raise ValueError('Incomplete development vectors') from exc
    sp, pc = struct.unpack('<II', vectors)
    if sp % 8 or not 0x20000000 < sp <= 0x20030000 or not pc & 1 or (pc & ~1) not in memory:
        raise ValueError('Invalid development reset vectors')


def same_program(supplied, rebuilt):
    if supplied != rebuilt:
        changed = next(address for address in sorted(supplied.keys() | rebuilt.keys())
                       if supplied.get(address) != rebuilt.get(address))
        raise ValueError(f'HEX does not match this project (first difference {changed:#010x}). '
                         'Rebuild MDK-ARM/Lora_terminal.uvprojx and select its newly generated HEX.')


def next_release(current_version, current_slot):
    if current_slot not in ('A', 'B') or not 0 < current_version < 0xFFFFFFFF:
        raise ValueError('Invalid current version/slot or version counter exhausted')
    return current_version + 1, 'B' if current_slot == 'A' else 'A'


def tool_inputs():
    record = build.inputs()
    record['converter'] = build.sha(__file__)
    record['checks'] = {name: build.sha(ROOT / 'Tools' / name)
                        for name in ('test_boot.py', 'test_release.py', 'test_ui.py')}
    return record


def prepare(source, current_version, current_slot):
    source = Path(source).resolve(strict=True)
    if source.suffix.lower() != '.hex':
        raise ValueError('Select one .hex file')
    memory = read_hex(source)
    check_development(memory)
    version, slot = next_release(current_version, current_slot)
    stamp = datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%S_%fZ')
    run = ROOT / 'Build/SdUpgrades' / f'HEX_to_{slot}_v{version}_{stamp}'
    run.mkdir(parents=True, exist_ok=False)
    before = tool_inputs()
    supplied_hash = build.sha(source)
    build.save(run / 'source_inputs.json', before)
    build.save(run / 'request.json', {'hex': str(source), 'hex_sha256': supplied_hash,
                                    'current_version': current_version, 'current_slot': current_slot})
    print('[1/4] Rebuilding the direct image to verify your HEX...', flush=True)
    direct = build.build_slot(run, 'DIRECT', None)
    same_program(memory, read_hex(Path(direct['image']).with_suffix('.hex')))
    print('[2/4] Checking boot/update, signatures and UI...', flush=True)
    for name in ('test_boot.py', 'test_release.py', 'test_ui.py'):
        log = run / (name + '.log')
        with log.open('w', encoding='utf8') as stream:
            result = subprocess.run([sys.executable, str(ROOT / 'Tools' / name)], cwd=ROOT,
                                    stdout=stream, stderr=stream, timeout=300)
        if result.returncode:
            raise RuntimeError(f'Check failed; no package published. See {log}')
    print(f'[3/4] Relinking slot {slot}, compiled version {version}...', flush=True)
    image = build.build_slot(run, slot, version)
    if tool_inputs() != before or build.sha(source) != supplied_hash:
        raise RuntimeError('Source/input HEX changed during build; repeat after saving and rebuilding')
    blob = Path(image['image']).read_bytes()
    # The generated HEX and binary must describe precisely the same linked bytes.
    linked = read_hex(Path(image['image']).with_suffix('.hex'))
    expected = {int(image['base'], 16) + i: value for i, value in enumerate(blob)}
    same_program(linked, expected)
    print('[4/4] Signing with the existing local key and verifying...', flush=True)
    seed = (ROOT / '.private/ota_seed.bin').read_bytes()
    package = build.release_tool.package(blob, version, int(image['base'], 16), seed)
    del seed
    info = build.release_tool.inspect(package)
    dest = run / 'update.ltu'
    dest.write_bytes(package)
    manifest = {'format': 1, 'current_version': current_version, 'current_slot': current_slot,
                'version': version, 'target_slot': slot, 'source_hex': str(source),
                'source_hex_sha256': supplied_hash, 'direct_image_reproduced': True,
                'source_inputs': before, 'package': str(dest), 'sha256': build.sha(dest),
                'inspection': info, 'image': image, 'hardware_tested': False,
                'private_key_included': False}
    build.save(run / 'manifest.json', manifest)
    return run / 'manifest.json'


def publish(manifest_path, sd_root):
    """Validate again, preserve the old package, then replace it with a flushed file."""
    manifest_path = Path(manifest_path).resolve(strict=True)
    manifest = json.loads(manifest_path.read_text(encoding='utf8'))
    package_path = Path(manifest['package']).resolve(strict=True)
    if package_path.parent != manifest_path.parent or not package_path.is_relative_to(ROOT / 'Build/SdUpgrades'):
        raise ValueError('Package must belong to this local verified build')
    payload = package_path.read_bytes()
    digest = hashlib.sha256(payload).hexdigest()
    if digest != manifest['sha256']:
        raise ValueError('Package changed after verification')
    info = build.release_tool.inspect(payload)
    version, target = next_release(manifest['current_version'], manifest['current_slot'])
    if (info['version'], int(info['base'], 16)) != (version, build.release_tool.A if target == 'A' else build.release_tool.B):
        raise ValueError('Manifest/package slot or version mismatch')
    root = Path(sd_root).resolve(strict=True)
    if not root.is_dir():
        raise ValueError('SD destination is not a directory')
    dest = root / 'update.ltu'
    if dest.is_symlink():
        raise ValueError('Refusing a symlink destination')
    # Backups stay on the PC, never exposing key material or accumulating card clutter.
    backup = None
    if dest.exists():
        backup = manifest_path.parent / ('previous_update_' + uuid.uuid4().hex + '.ltu')
        shutil.copyfile(dest, backup)
        if build.sha(backup) != build.sha(dest):
            raise IOError('Previous package backup mismatch')
    temp = root / ('update_' + uuid.uuid4().hex + '.tmp')
    try:
        with temp.open('xb') as stream:
            stream.write(payload)
            stream.flush()
            os.fsync(stream.fileno())
        if build.sha(temp) != digest:
            raise IOError('SD temporary file readback mismatch')
        os.replace(temp, dest)
        if build.sha(dest) != digest:
            raise IOError('SD final file readback mismatch')
    finally:
        if temp.exists():
            temp.unlink()  # Only this invocation's UUID temp file is eligible for cleanup.
    record = {'destination': str(dest), 'sha256': digest, 'version': version, 'target_slot': target,
              'previous_package_backup': str(backup) if backup else None, 'readback_verified': True,
              'installed_on_board': False}
    build.save(manifest_path.parent / 'sd_copy.json', record)
    return record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest='action', required=True)
    make = actions.add_parser('prepare')
    make.add_argument('--hex', type=Path, required=True)
    make.add_argument('--current-version', type=int, required=True)
    make.add_argument('--current-slot', choices=['A', 'B'], required=True)
    make.add_argument('--result', type=Path, required=True)
    copy = actions.add_parser('publish')
    copy.add_argument('--manifest', type=Path, required=True)
    copy.add_argument('--sd-root', type=Path, required=True)
    args = parser.parse_args()
    # Resolve the installed host compiler without requiring a system PATH change.
    if not shutil.which('gcc') and Path('C:/MinGW/bin/gcc.exe').is_file():
        os.environ['PATH'] = 'C:/MinGW/bin;' + os.environ.get('PATH', '')
    if args.action == 'prepare':
        manifest = prepare(args.hex, args.current_version, args.current_slot)
        build.save(args.result, {'manifest': str(manifest)})
        print('Verified package:', manifest.parent)
    else:
        print(json.dumps(publish(args.manifest, args.sd_root), ensure_ascii=False, indent=2))


if __name__ == '__main__':
    try:
        main()
    except Exception as error:
        print('FAILED: ' + str(error), file=sys.stderr)
        sys.exit(1)
