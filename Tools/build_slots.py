# @learning ZH: build_slots 工程工具，在电脑运行。
# EN: Project tool: build_slots, executed on the host.
"""Build independently linked A/B images, without changing the CubeMX project.
These are unsigned candidate images, NOT a factory flashing bundle.
"""
from pathlib import Path
import subprocess,xml.etree.ElementTree as ET,json,hashlib
root=Path(__file__).resolve().parents[1]
mdk=root/'MDK-ARM'
results=[]
for slot,base in [('A',0x08020000),('B',0x08120000)]:
    out=root/'Build/Slots'/slot;out.mkdir(parents=True,exist_ok=True)
    scatter=root/'Build/Linker'/('slot_'+slot+'.sct')
    text=(root/'Build/Linker/development.sct').read_text(encoding='utf8')
    text=text.replace('; Development image only: no bootloader/OTA slot assumptions and no option bytes.',
        '; A/B candidate image. Requires signed metadata and the matching bootloader.')
    text=text.replace('0x08000000',f'0x{base:08X}').replace('0x00200000','0x000DFF00')
    scatter.write_text(text,encoding='utf8')
    tree=ET.parse(mdk/'Lora_terminal.uvprojx')
    targets=tree.findall('./Targets/Target')
    if len(targets)!=1:raise RuntimeError('Expected one CubeMX target')
    target=targets[0];target.find('TargetName').text='Lora_terminal_slot_'+slot
    common=target.find('./TargetOption/TargetCommonOption')
    common.find('OutputDirectory').text='..\\Build\\Slots\\'+slot+'\\'
    common.find('ListingPath').text='..\\Build\\Slots\\'+slot+'\\'
    common.find('OutputName').text='application_'+slot
    target.find('./TargetOption/TargetArmAds/LDads/ScatterFile').text='../Build/Linker/'+scatter.name
    project=mdk/('generated_slot_'+slot+'.uvprojx')
    ET.indent(tree,space='  ');tree.write(project,encoding='utf8',xml_declaration=True)
    log=out/'build.log'
    result=subprocess.run(['D:/Keil_v5/UV4/UV4.exe','-b',str(project),'-j0','-o',str(log)],timeout=240)
    report=log.read_text(errors='replace') if log.exists() else ''
    if result.returncode not in (0,1) or '0 Error(s)' not in report:raise RuntimeError(report[-6000:])
    binary=out/('application_'+slot+'.bin')
    subprocess.run(['D:/Keil_v5/ARM/ARMCC/bin/fromelf.exe','--bin','--output',str(binary),str(out/('application_'+slot+'.axf'))],check=True)
    data=binary.read_bytes()
    sp=int.from_bytes(data[:4],'little');pc=int.from_bytes(data[4:8],'little')
    assert 8<=len(data)<=0xDFF00 and sp%8==0 and 0x20000000<sp<=0x20030000
    assert pc&1 and base<=(pc&~1)<base+len(data)
    results.append(dict(slot=slot,base=f'0x{base:08X}',bytes=len(data),sha256=hashlib.sha256(data).hexdigest(),signed=False))
    print('PASS slot',slot,'vectors and capacity:',len(data),'bytes')
(root/'Build/Slots/manifest.json').write_text(json.dumps({'factory_ready':False,'images':results},indent=2)+'\n',encoding='utf8')
