# @learning ZH: test_integration 工程工具，在电脑运行。
# EN: Project tool: test_integration, executed on the host.
from pathlib import Path
import hashlib,subprocess,sys
root=Path(__file__).resolve().parents[1]
paths=[root/'MDK-ARM/Lora_terminal.uvprojx']
for folder in ['Core','FATFS','USB_DEVICE']:
 paths.extend(f for f in (root/folder).rglob('*') if f.is_file())
# ZH: 函数 hashes；所属工具 test_integration。
# EN: hashes
def hashes():return {str(f.relative_to(root)):hashlib.sha256(f.read_bytes()).hexdigest() for f in paths}
before=hashes()
subprocess.run([sys.executable,str(root/'Tools/integrate_cubemx.py')],check=True)
after=hashes()
assert before==after, 'Integration is not idempotent: '+str([k for k in before if before[k]!=after[k]])
print('PASS: CubeMX integration is content-idempotent')
