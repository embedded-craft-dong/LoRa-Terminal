# @learning ZH: source_fingerprint 工程工具，在电脑运行。
# EN: Project tool: source_fingerprint, executed on the host.
from pathlib import Path
import hashlib
# ZH: 函数 fingerprint；所属工具 source_fingerprint。
# EN: fingerprint
def fingerprint(root=None):
 if root is not None:
  base=root
 else:
  base=Path(__file__).resolve().parents[1]
 h=hashlib.sha256()
 for folder in ['Application','Platform','Core','Drivers','FATFS','USB_DEVICE','Middlewares','KPS','Build/Linker','Shared','ThirdParty','Bootloader/Src','Bootloader/Inc','MDK-ARM/LVGL']:
  for p in sorted((base/folder).rglob('*'),key=lambda p:p.relative_to(base).as_posix()):
   if p.suffix.lower() not in ('.c','.h','.inc','.s','.sct'):continue
   h.update(p.relative_to(base).as_posix().encode());h.update(p.read_bytes())
 for p in sorted(base.glob('*.ioc')):h.update(p.name.encode());h.update(p.read_bytes())
 for name in ['MDK-ARM/Lora_terminal.uvprojx','Bootloader/boot.sct','MDK-ARM/startup_stm32f427xx.s']:
  h.update(name.encode());h.update((base/name).read_bytes())
 return h.hexdigest()
