"""Real LVGL photo-cache and storage ownership regression tests (host only)."""
from pathlib import Path
import subprocess, shutil
root = Path(__file__).resolve().parents[1]
out = root / 'Tests/out'
out.mkdir(exist_ok=True)
gcc = shutil.which('gcc')
if not gcc:
    raise SystemExit('Host GCC is required')
base = ['-std=c99', '-O0', '-Wall', '-Wextra', '-Werror']
includes = ['Tests/stubs/storage', 'Application/Contracts/include', 'Application/Domain/include']
for name, sources in [
    ('storage', ['Tests/stubs/power_stub.c', 'Application/Services/src/app_storage_service.c']),
    ('storage_backend', ['Platform/STM32/src/app_storage_fatfs.c']),
    ('storage_dma', []),
    ('media', ['Application/Services/src/app_media_service.c', 'Application/Domain/src/app_r565.c']),
]:
    exe = out / ('test_' + name + '.exe')
    subprocess.run([gcc, *base, *['-I' + p for p in includes], 'Tests/test_' + name + '.c', *sources, '-o', str(exe)], cwd=root, check=True)
    result = subprocess.run([str(exe)], capture_output=True, text=True)
    (out / (name + '_result.txt')).write_text(result.stdout + result.stderr, encoding='utf8')
    print(result.stdout + result.stderr, end='')
    result.check_returncode()
sources = list((root / 'KPS/ThirdParty/LVGL/src').rglob('*.c'))
sources += [root / p for p in ['Tests/test_photo.c', 'Application/Services/src/app_media_service.c', 'Application/Domain/src/app_r565.c']]
args = ['-std=c99', '-O0', '-DLV_CONF_INCLUDE_SIMPLE', '-DLV_LVGL_H_INCLUDE_SIMPLE']
args += ['-I' + p for p in ['Tests/stubs/ui', *includes, 'KPS/ThirdParty/LVGL']]
args += [str(p.relative_to(root)).replace('\\', '/') for p in sources]
args += ['-lm', '-o', 'Tests/out/test_photo.exe']
rsp = out / 'photo_build.rsp'
rsp.write_text('\n'.join('"' + a + '"' for a in args), encoding='utf8')
with (out / 'photo_build.log').open('w') as log:
    result = subprocess.run([gcc, '@' + str(rsp)], cwd=root, stdout=log, stderr=log, timeout=180)
if result.returncode:
    print((out / 'photo_build.log').read_text(errors='replace')[-6000:])
    result.check_returncode()
result = subprocess.run([str(out / 'test_photo.exe')], cwd=out, capture_output=True, text=True, timeout=45)
(out / 'photo_result.txt').write_text(result.stdout + result.stderr, encoding='utf8')
print(result.stdout + result.stderr, end='')
result.check_returncode()
