"""SD Upgrade Studio: offline package verification and guarded file publication.

The GUI never writes MCU flash. Only the existing project builder handles signing;
the portable application contains the public verification key, never the seed.
"""
from pathlib import Path
import ctypes
import datetime
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import uuid

APP_VERSION = '1.0.0'
DEFAULT_PROJECT = 'D:/STM32_Test_Idel/Lora_terminal'
A, B, MAX_IMAGE, BOARD = 0x08020000, 0x08120000, 0xDFF00, 0x427D0001
NO_WINDOW = 0x08000000 if os.name == 'nt' else 0
RESOURCES = Path(getattr(sys, '_MEIPASS', Path(__file__).parent)) / 'assets'


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def save_json(path, value):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = path.with_name(path.name + '.' + uuid.uuid4().hex + '.tmp')
    try:
        with temp.open('x', encoding='utf-8') as stream:
            json.dump(value, stream, ensure_ascii=False, indent=2)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temp, path)
    finally:
        temp.unlink(missing_ok=True)


def plan(version, slot):
    try:
        version = int(version)
    except (ValueError, TypeError):
        raise ValueError('请填写板子“更新”页的当前版本号。')
    if not 0 < version < 0xFFFFFFFF or slot not in ('A', 'B'):
        raise ValueError('当前版本应为 1～4294967294，分区应为 A 或 B。')
    return version + 1, 'B' if slot == 'A' else 'A'


def inspect_package(path, resources=RESOURCES):
    """Verify metadata, Ed25519 signature, SHA-512 and vectors independently."""
    path = Path(path).resolve(strict=True)
    if not 264 <= path.stat().st_size <= MAX_IMAGE + 256:
        raise ValueError('升级包长度无效，或超过本板分区容量。')
    data = path.read_bytes()
    if data[:8] != b'LTOYUPD1':
        raise ValueError('这不是 LoRa 终端的 .ltu 升级包。')
    fmt, board, version, size, base, reserved = struct.unpack_from('<6I', data, 8)
    if (fmt, board, reserved) != (1, BOARD, 0) or base not in (A, B) or not version:
        raise ValueError('升级包的板型、版本或目标分区无效。')
    if not 8 <= size <= MAX_IMAGE or len(data) != size + 256 or any(data[160:256]):
        raise ValueError('升级包头或文件长度不完整。')
    public = (resources / 'public_key.bin').read_bytes()
    if len(public) != 32:
        raise ValueError('程序内的公开校验密钥损坏，请重新取得完整 EXE。')
    result = subprocess.run([str(resources / 'verify_helper.exe'), 'verify'],
                            input=public + data[96:160] + data[:96],
                            capture_output=True, creationflags=NO_WINDOW, timeout=15)
    if result.returncode:
        raise ValueError('数字签名校验失败：文件损坏或不属于这块板的签名体系。')
    if hashlib.sha512(data[256:]).digest() != data[32:96]:
        raise ValueError('固件内容校验失败：文件可能损坏或被改动。')
    sp, pc = struct.unpack_from('<II', data, 256)
    if sp % 8 or not 0x20000000 < sp <= 0x20030000 or not pc & 1 or not base <= (pc & ~1) < base + size:
        raise ValueError('固件入口与目标分区不一致。')
    return {'path': str(path), 'version': version, 'slot': 'A' if base == A else 'B',
            'base': hex(base), 'image_bytes': size, 'sha256': hashlib.sha256(data).hexdigest(),
            'signature_verified': True, 'installed_on_board': False}


def compatible(info, current_version, current_slot):
    _, target = plan(current_version, current_slot)
    if info['slot'] != target:
        raise ValueError(f'分区不匹配：当前 {current_slot}，应使用目标 {target} 的升级包。')
    if info['version'] <= int(current_version):
        raise ValueError('升级包版本必须高于板子当前版本。')


def project_check(project):
    root = Path(project).resolve(strict=True)
    required = ['Tools/prepare_sd_update.py', 'Tools/release_tool.py',
                'Diagnostics/SdUpdate_20261030/build_release.py',
                'Diagnostics/Gestures_20261030/candidate_support.py',
                'Shared/update_public_key.h', 'MDK-ARM/Lora_terminal.uvprojx',
                '.private/ota_seed.bin']
    missing = [p for p in required if not (root / p).is_file()]
    # Only test existence/size here. Private bytes are consumed inside the builder.
    for p in ['D:/Keil_v5/UV4/UV4.exe', 'D:/Keil_v5/ARM/ARMCC/bin/armcc.exe',
              'D:/Keil_v5/ARM/ARMCC/bin/fromelf.exe', 'C:/MinGW/bin/gcc.exe']:
        if not Path(p).is_file():
            missing.append(p)
    if missing:
        raise ValueError('制作环境尚未就绪：\n' + '\n'.join(missing) + '\n校验已有升级包不需要编译环境。')
    text = (root / 'Shared/update_public_key.h').read_text(encoding='utf-8')
    public = bytes(int(v, 16) for v in re.findall(r'0x([0-9a-fA-F]{2})\b', text))
    if public != (RESOURCES / 'public_key.bin').read_bytes():
        raise ValueError('所选工程的公开密钥与此工具不同，请使用匹配的工具版本。')
    return root


def build_package(project, source_hex, version, slot, report, cancel):
    root = project_check(project)
    plan(version, slot)
    source = Path(source_hex).resolve(strict=True)
    if source.suffix.lower() != '.hex':
        raise ValueError('请选择刚编译生成的 .hex 文件。')
    run = root / 'Build/SdUpgrades/Studio' / (datetime.datetime.now().strftime('%Y%m%d_%H%M%S_') + uuid.uuid4().hex[:8])
    run.mkdir(parents=True)
    result_path, log_path = run / 'result.json', run / 'build.log'
    if getattr(sys, 'frozen', False):
        command = [str(RESOURCES / 'upgrade_worker.exe')]
    else:
        command = [sys.executable, str(Path(__file__).with_name('studio_worker.py'))]
    command += [str(root / 'Tools/prepare_sd_update.py'), 'prepare', '--hex', str(source),
                '--current-version', str(version), '--current-slot', slot, '--result', str(result_path)]
    env = os.environ.copy()
    env.update(PYTHONIOENCODING='utf-8', PYTHONUTF8='1', PYTHONUNBUFFERED='1')
    env['PATH'] = 'C:/MinGW/bin;' + env.get('PATH', '')
    # The worker is a separate frozen executable, so it must not inherit the
    # outer GUI's PyInstaller extraction directory.
    env['PYINSTALLER_RESET_ENVIRONMENT'] = '1'
    report('开始独立编译与校验，日志：' + str(log_path))
    with log_path.open('w', encoding='utf-8') as log:
        child = subprocess.Popen(command, cwd=root, env=env, stdout=log,
                                 stderr=subprocess.STDOUT, creationflags=NO_WINDOW)
        position, started = 0, time.monotonic()
        try:
            while True:
                if cancel.is_set() or time.monotonic() - started > 1800:
                    if child.poll() is None:
                        subprocess.run(['taskkill.exe', '/PID', str(child.pid), '/T', '/F'],
                                       capture_output=True, creationflags=NO_WINDOW, timeout=15)
                        child.wait(timeout=20)
                    raise RuntimeError('制作已取消，未写入 SD 卡。' if cancel.is_set() else '制作超时；完整日志已保留。')
                with log_path.open(encoding='utf-8', errors='replace') as reader:
                    reader.seek(position)
                    chunk = reader.read()
                    position = reader.tell()
                if chunk:
                    report(chunk.rstrip())
                if child.poll() is not None:
                    break
                time.sleep(0.25)
        finally:
            if child.poll() is None:
                subprocess.run(['taskkill.exe', '/PID', str(child.pid), '/T', '/F'],
                               capture_output=True, creationflags=NO_WINDOW, timeout=15)
                child.wait(timeout=20)
        if child.returncode:
            raise RuntimeError('制作未完成，原升级包未替换。\n请展开日志查看原因：' + str(log_path))
    manifest_path = Path(json.loads(result_path.read_text(encoding='utf-8'))['manifest'])
    manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
    info = inspect_package(manifest['package'])
    compatible(info, version, slot)
    if info['sha256'] != manifest['sha256'] or info['version'] != int(version) + 1:
        raise ValueError('制作结果与清单不一致。')
    info.update(manifest=str(manifest_path), log=str(log_path), current_version=int(version), current_slot=slot)
    return info


def volumes():
    """List filesystem volumes with disk identity. Never mount or format anything."""
    script = r'''$ErrorActionPreference='Stop'; [Console]::OutputEncoding=[Text.UTF8Encoding]::new();
    $result=@(Get-Volume | Where-Object {$_.DriveLetter} | ForEach-Object {
      $v=$_; $p=Get-Partition -DriveLetter $v.DriveLetter -ErrorAction SilentlyContinue;
      if($p){$d=Get-Disk -Number $p.DiskNumber -ErrorAction Stop;
       [pscustomobject]@{root=([string]$v.DriveLetter+':\');label=$v.FileSystemLabel;fs=[string]$v.FileSystem;
       id=[string]$v.UniqueId;disk_id=[string]$d.UniqueId;bus=[string]$d.BusType;size=[long]$v.Size;
       free=[long]$v.SizeRemaining;system=[bool]($d.IsBoot -or $d.IsSystem)}}}); ConvertTo-Json -InputObject $result -Compress'''
    done = subprocess.run(['powershell.exe', '-NoLogo', '-NoProfile', '-NonInteractive', '-Command', script],
                          capture_output=True, creationflags=NO_WINDOW, timeout=25)
    if done.returncode:
        raise ValueError('无法读取磁盘信息，请确认读卡器已插入并在资源管理器中可见。')
    return json.loads(done.stdout.decode('utf-8-sig'))


def destination_snapshot(root):
    path = Path(root).resolve(strict=True)
    if str(path).casefold().rstrip('\\/') != path.anchor.casefold().rstrip('\\/'):
        raise ValueError('请选择 SD 卡根目录，例如 E:\\，不要选择子文件夹。')
    entries = [v for v in volumes() if v['root'].casefold().rstrip('\\/') == str(path).casefold().rstrip('\\/')]
    if len(entries) != 1:
        raise ValueError('SD 卡已移除或盘符发生变化，请重新选择。')
    v = entries[0]
    if v['system'] or v['fs'] != 'FAT32' or v['bus'] not in ('USB', 'SD', 'MMC'):
        raise ValueError('请选择 USB 读卡器或主板提供的 FAT32 SD 卷；系统盘和内部硬盘不可作为目标。')
    if not v['id'] or not v['disk_id']:
        raise ValueError('无法确认该介质的身份，未写入。')
    return {key: v[key] for key in ('root', 'id', 'disk_id', 'fs', 'bus', 'system')}


def copy_package(info, root, version, slot, archive, snapshot=destination_snapshot, expected_identity=None):
    """Reverify signed bytes, guard volume identity, back up and atomically publish."""
    checked = inspect_package(info['path'])
    compatible(checked, version, slot)
    if checked['sha256'] != info['sha256']:
        raise ValueError('升级包在校验后发生变化，请重新校验。')
    identity = snapshot(root)
    if expected_identity is not None and identity != expected_identity:
        raise ValueError('SD 卡与选择时不是同一介质，请刷新后重新选择。')
    root, archive = Path(root).resolve(strict=True), Path(archive)
    archive.mkdir(parents=True, exist_ok=True)
    payload = Path(checked['path']).read_bytes()
    if hashlib.sha256(payload).hexdigest() != checked['sha256']:
        raise ValueError('升级包在读取时发生变化。')
    if shutil.disk_usage(root).free < len(payload) + 4096:
        raise ValueError('SD 卡剩余空间不足。')
    dest = root / 'update.ltu'
    if dest.is_symlink() or (dest.exists() and not dest.is_file()):
        raise ValueError('update.ltu 不是普通文件，已停止写入。')
    token = uuid.uuid4().hex
    backup = None
    if dest.exists():
        backup = archive / ('previous_update_' + token + '.ltu')
        shutil.copyfile(dest, backup)
        if sha(backup) != sha(dest):
            raise IOError('旧升级包备份校验失败。')
    temp = root / ('update_' + token + '.tmp')
    if snapshot(root) != identity:
        raise ValueError('目标介质已经变化，未写入。')
    try:
        with temp.open('xb') as stream:
            stream.write(payload)
            stream.flush()
            os.fsync(stream.fileno())
        if sha(temp) != checked['sha256'] or snapshot(root) != identity:
            raise IOError('SD 写入校验失败或介质发生变化，未替换 update.ltu。')
        os.replace(temp, dest)
        if sha(dest) != checked['sha256']:
            raise IOError('最终文件读回不一致，请勿安装。')
    finally:
        # A different card reusing the drive letter must not receive cleanup.
        try:
            if snapshot(root) == identity:
                temp.unlink(missing_ok=True)
        except (OSError, ValueError, subprocess.SubprocessError):
            pass
    result = {**checked, 'destination': str(dest), 'previous_package_backup': str(backup) if backup else None,
              'readback_verified': True, 'installed_on_board': False,
              'time': datetime.datetime.now().astimezone().isoformat()}
    save_json(archive / ('copy_' + token + '.json'), result)
    return result


def read_board():
    """Explicit user action only. Read UPDATE STATUS with DTR/RTS disabled."""
    import serial
    from serial.tools import list_ports
    expected = os.environ.get('LORA_BOARD_SERIAL')
    ports = [p for p in list_ports.comports()
             if (p.vid, p.pid) == (0x0483, 0x5740)
             and (not expected or p.serial_number == expected)]
    if len(ports) != 1:
        raise ValueError('未发现唯一匹配的主板 USB 串口。可手动填写板子更新页上的版本与分区。')
    port = serial.Serial(port=None, baudrate=115200, timeout=0.15, write_timeout=1)
    port.dtr = port.rts = False
    port.port = ports[0].device
    try:
        port.open()
        port.reset_input_buffer()
        for _ in range(3):
            port.write(b'UPDATE STATUS\n')
            end, data = time.monotonic() + 1, b''
            while time.monotonic() < end:
                data += port.read(1024)
                match = re.search(rb'UPDATE CURRENT=(\d+) SLOT=(-?\d+) CONFIRMED=(\d+) STATE=(\d+) ERROR=(\d+) BUSY=(\d+)', data)
                if match:
                    version, slot, confirmed, state, error, busy = map(int, match.groups())
                    if slot not in (0, 1) or confirmed != 1 or busy or error:
                        raise ValueError('主板版本尚未确认，或更新忙/出错。请先在板子上检查状态。')
                    return {'version': version, 'slot': 'AB'[slot], 'port': port.port}
        raise ValueError('串口未返回更新状态；请关闭占用它的 USB 屏幕窗口后重试。')
    finally:
        port.close()
