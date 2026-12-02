# @learning ZH: package_delivery 工程工具，在电脑运行。
# EN: Project tool: package_delivery, executed on the host.
"""Build a public, allow-listed handoff after verified signing. Never bundles .private."""
from pathlib import Path
import hashlib,json,re,zipfile,posixpath,xml.etree.ElementTree as ET
from source_fingerprint import fingerprint
import release_tool
ROOT=Path(__file__).resolve().parents[1]
# ZH: 函数 sha；所属工具 package_delivery。
# EN: sha
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
# ZH: 函数 main；所属工具 package_delivery。
# EN: main
def main():
 report=json.loads((ROOT/'Tests/verification_summary.json').read_text(encoding='utf8'))
 if report.get('verification_state')!='passed' or report.get('source_sha256')!=fingerprint():
  raise RuntimeError('Verify the current project before packaging')
 version=int(re.search(r'#define PRODUCT_VERSION (\d+)U',(ROOT/'Shared/update_format.h').read_text())[1])
 release=ROOT/'Build/Release';manifest=json.loads((release/'manifest.json').read_text())
 if manifest['version']!=version:raise RuntimeError('Stale release version')
 for item in manifest['packages']:
  path=release/item['file']; info=release_tool.inspect(path.read_bytes())
  if sha(path)!=item['sha256'] or info['version']!=version:raise RuntimeError('Stale signed package')
 a=(release/f'update_target_A_v{version}.ltu').read_bytes()
 expected=release_tool.factory((ROOT/'Bootloader/Output/boot.bin').read_bytes(),a)
 if (release/'factory_stlink.hex').read_text()!=expected:raise RuntimeError('Factory image mismatch')
 if sha(release/'development_stlink.hex')!=report['firmware_sha256']:raise RuntimeError('Development image mismatch')
 out=ROOT/f'Build/Delivery_v{version}';out.mkdir(parents=True,exist_ok=True)
 # Source tree is explicitly selected; build outputs, caches, old key, and local secrets excluded.
 sources=[]
 for base in ['Application','Platform','Core','Drivers','FATFS','USB_DEVICE','Middlewares','KPS','Shared','ThirdParty','Assets','Docs','ESP32']:
  for p in (ROOT/base).rglob('*'):
   if p.is_file() and '__pycache__' not in p.parts and p.suffix.lower() not in ['.o','.obj','.pyc','.bak']:
    sources.append(p)
 for base in ['Bootloader/Src','Bootloader/Inc','Build/Linker','Tests/stubs','MDK-ARM/LVGL','Tools/Learning']:
  sources.extend(p for p in (ROOT/base).rglob('*') if p.is_file() and '__pycache__' not in p.parts)
 sources.extend(p for p in (ROOT/'Tests').iterdir() if p.suffix in ['.c','.h','.bin','.json','.txt'])
 sources.extend(p for p in (ROOT/'Tools').iterdir() if p.suffix in ['.py','.c'])
 sources.extend(ROOT/p for p in ['Lora_terminal.ioc','.clang-format','.gitignore','MDK-ARM/Lora_terminal.uvprojx','Bootloader/boot.sct','MDK-ARM/startup_stm32f427xx.s','Build/integration_state.json','Migration/cubemx_before_refactor.zip','Migration/feature_status.json'])
 archive_names={p.relative_to(ROOT).as_posix() for p in sources}
 for x in ET.parse(ROOT/'MDK-ARM/Lora_terminal.uvprojx').findall('.//FilePath'):
  name=posixpath.normpath('MDK-ARM/'+x.text.replace('\\','/'))
  if name not in archive_names:raise RuntimeError('Missing Keil source in archive: '+name)
 firmware=[release/'factory_stlink.hex',release/'development_stlink.hex',release/'manifest.json',release/f'update_target_A_v{version}.ltu',release/f'update_target_B_v{version}.ltu']
 firmware += [p for base in ['Build/SD_Card','Docs','ESP32'] for p in (ROOT/base).rglob('*') if p.is_file()]
 firmware += [ROOT/'Tests/verification_summary.json',ROOT/'Tests/build_firmware.log',ROOT/'Migration/feature_status.json']
 firmware += list((ROOT/'Tests/out').glob('*_result.txt'))+list((ROOT/'Tests/out').glob('ui_*.png'))+[ROOT/'Tests/out/memory_result.json']
 for name,files in [('source',sources),('firmware',firmware)]:
  files=sorted(set(files)); records={}
  with zipfile.ZipFile(out/f'Lora_terminal_v{version}_{name}.zip','w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
   for p in files:
    rel=p.relative_to(ROOT).as_posix()
    if '.private' in p.parts or 'ota_seed' in rel.lower() or p.is_symlink():raise RuntimeError('Private/indirect file rejected: '+rel)
    z.write(p,rel);records[rel]=sha(p)
   z.writestr('FILE_SHA256.json',json.dumps(records,ensure_ascii=False,indent=2)+'\n')
  with zipfile.ZipFile(out/f'Lora_terminal_v{version}_{name}.zip') as z:
   if z.testzip():raise RuntimeError('Corrupt ZIP')
   for rel,digest in records.items():
    if hashlib.sha256(z.read(rel)).hexdigest()!=digest:raise RuntimeError('ZIP entry changed')
   if name=='source':
    from pathlib import PurePosixPath
    h=hashlib.sha256();names=set(z.namelist())
    for folder in ['Application','Platform','Core','Drivers','FATFS','USB_DEVICE','Middlewares','KPS','Build/Linker','Shared','ThirdParty','Bootloader/Src','Bootloader/Inc','MDK-ARM/LVGL']:
     for entry in sorted(n for n in names if n.startswith(folder+'/') and PurePosixPath(n).suffix.lower() in ('.c','.h','.inc','.s','.sct')):
      h.update(entry.encode());h.update(z.read(entry))
    for entry in sorted(n for n in names if '/' not in n and n.endswith('.ioc')):h.update(entry.encode());h.update(z.read(entry))
    for entry in ['MDK-ARM/Lora_terminal.uvprojx','Bootloader/boot.sct','MDK-ARM/startup_stm32f427xx.s']:h.update(entry.encode());h.update(z.read(entry))
    if h.hexdigest()!=report['source_sha256']:raise RuntimeError('Archived sources differ from verified build')
  print(name,len(files),'files; hashes and ZIP CRC verified')
 readme='''Lora Terminal vVERSION 软件包

1. firmware.zip是装机候选包；尚未完成新PCB实板验收，不是已验证的成品承诺。
2. 解压后Build/Release/factory_stlink.hex用于含A/B启动的ST-LINK首次烧录。
   完整擦除主Flash后烧录HEX；不修改option bytes，不设置读写保护。
3. development_stlink.hex为独立开发镜像；两种HEX只选一种，不能叠加。
4. Build/SD_Card内目录复制到SD根目录。ESP32配套固件及说明在ESP32。
5. 更新包使用签名校验，不是加密。A/B包目标必须为非活动槽且版本更高。
   初装vVERSION后，同版本升级被拒绝是预期行为。
6. source.zip是源码/测试/构建工具，未包含签名私钥。私钥另在原工程.private单独备份。
7. 使用说明Docs/FEATURE_USAGE.txt；架构Docs/ARCHITECTURE.txt；配套电脑Docs/COMPANION.txt。
8. 测试证据Tests/verification_summary.json；功能及硬件待验收项Migration/feature_status.json。
9. 文件清单FILE_SHA256.json随各ZIP保存；外层SHA256SUMS.txt验证ZIP本体。
'''.replace('VERSION',str(version))
 (out/'先读我.txt').write_text(readme,encoding='utf8')
 (out/'SHA256SUMS.txt').write_text(''.join(f'{sha(p)}  {p.name}\n' for p in sorted(out.iterdir()) if p.suffix=='.zip'),encoding='ascii')
 print(out)
if __name__=='__main__':main()
