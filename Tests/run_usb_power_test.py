"""Compile the production USB policy with hardware-only stubs; no device access."""
from pathlib import Path
import subprocess
root = Path(__file__).resolve().parents[1]
out = root / 'Tests/out'
out.mkdir(exist_ok=True)
exe = out / 'test_usb_power.exe'
subprocess.run(['C:/MinGW/bin/gcc.exe', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror',
    '-I' + str(root / 'Platform/STM32/include'), '-I' + str(root / 'Tests/stubs/usb_power'),
    str(root / 'Tests/test_usb_power.c'), '-o', str(exe)], check=True)
result = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
print(result.stdout, end='')
(out / 'usb_power_result.txt').write_text(result.stdout, encoding='utf8')
