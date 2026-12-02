# @learning ZH: build_firmware 工程工具，在电脑运行。
# EN: Project tool: build_firmware, executed on the host.
from pathlib import Path
import subprocess, argparse
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--rebuild',action='store_true');args=parser.parse_args()
log=root/'Tests/build_firmware.log'
result=subprocess.run(['D:/Keil_v5/UV4/UV4.exe','-r' if args.rebuild else '-b',str(root/'MDK-ARM/Lora_terminal.uvprojx'),'-j0','-o',str(log)],timeout=240)
text=log.read_text(errors='replace') if log.exists() else ''
print('\n'.join(text.splitlines()[-20:]))
if result.returncode not in (0,1) or '0 Error(s)' not in text or 'Target not created' in text:raise SystemExit(1)
