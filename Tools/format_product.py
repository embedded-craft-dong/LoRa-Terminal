# @learning ZH: format_product 工程工具，在电脑运行。
# EN: Project tool: format_product, executed on the host.
from pathlib import Path
import subprocess
root = Path(__file__).resolve().parents[1]
formatter = root / 'Tools/vendor/clang_format_runtime/clang_format/data/bin/clang-format.exe'
if not formatter.exists():
    raise SystemExit('Install: python -m pip install --target Tools/vendor/clang_format_runtime clang-format==18.1.8')
files = [p for base in ('Application', 'Platform/STM32') for p in (root/base).rglob('app_*') if p.suffix in ('.c', '.h')]
files += list((root/'Tests').glob('test_*.c'))
subprocess.run([str(formatter), '-i', *map(str, files)], check=True)
print(f'Formatted {len(files)} product/test sources; generated CubeMX and legacy modules excluded.')
