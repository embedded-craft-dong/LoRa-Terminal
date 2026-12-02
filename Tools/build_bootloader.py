# @learning ZH: build_bootloader 工程工具，在电脑运行。
# EN: Project tool: build_bootloader, executed on the host.
"""使用本机 Keil ARMCC5 编译独立 Bootloader，不依赖 GUI、不改 option bytes。"""
import argparse
import re
import subprocess
from boot_build_inputs import extend
from pathlib import Path

p = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--toolchain', type=Path, default=Path('D:/Keil_v5/ARM/ARMCC/bin'))
args = parser.parse_args()
out = p/'Bootloader/Output'; out.mkdir(parents=True, exist_ok=True)
includes = [p/'Bootloader/Inc', p/'Shared', p/'ThirdParty/Monocypher',
            p/'Drivers/STM32F4xx_HAL_Driver/Inc', p/'Drivers/CMSIS/Include',
            p/'Drivers/CMSIS/Device/ST/STM32F4xx/Include']
sources = [p/'Bootloader/Src/boot_main.c', p/'Core/Src/system_stm32f4xx.c',
           p/'Shared/update_format.c', p/'Shared/boot_ab.c', p/'ThirdParty/Monocypher/monocypher.c',
           p/'ThirdParty/Monocypher/monocypher-ed25519.c']
sources += [p/'Drivers/STM32F4xx_HAL_Driver/Src'/('stm32f4xx_hal'+s+'.c')
            for s in ['', '_rcc','_rcc_ex','_flash','_flash_ex','_pwr','_pwr_ex','_cortex','_gpio']]
startup = p/'Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/arm/startup_stm32f427xx.s'
extend(p, includes, sources)
text = startup.read_text(encoding="utf8")
text = re.sub(r'(Stack_Size\s+EQU\s+)0x[0-9A-Fa-f]+',r'\g<1>0x00003000',text)
text = re.sub(r'(Heap_Size\s+EQU\s+)0x[0-9A-Fa-f]+',r'\g<1>0x00000000',text)
marker = '                LDR     R0, =SystemInit'
assert text.count(marker) == 1, 'Unexpected startup template; do not omit early power hold'
text = text.replace(marker, (p/'Bootloader/Src/early_power_hold.inc').read_text(encoding='utf8')+'\n'+marker)
(out/'startup.s').write_text(text)
with (out/'build.log').open('w', encoding='utf-8') as log:
    # ZH: 函数 run；所属工具 build_bootloader。
    # EN: run
    def run(cmd):
        print('Building:',Path(cmd[-1]).name)
        subprocess.run([str(x) for x in cmd], stdout=log, stderr=log, check=True)
    objects=[]
    for src in sources:
        obj=out/(src.stem+'.o'); objects.append(obj)
        run([args.toolchain/'armcc.exe','--cpu=Cortex-M4.fp.sp','--c99','-O2','--split_sections',
             '-DSTM32F427xx','-DUSE_HAL_DRIVER','-D__MICROLIB','-DUPDATE_BOOT_PROGRESS=1']+
            ['-I'+str(x) for x in includes]+['-c',src,'-o',obj])
    obj=out/'startup.o';objects.append(obj)
    run([args.toolchain/'armasm.exe','--cpu=Cortex-M4.fp.sp','--pd','__MICROLIB SETA 1',out/'startup.s','-o',obj])
    run([args.toolchain/'armlink.exe','--scatter',p/'Bootloader/boot.sct','--entry=Reset_Handler',
         '--library_type=microlib','--map','--symbols','--list',out/'boot.map',
         '--info=sizes','--output',out/'boot.axf']+objects)
    run([args.toolchain/'fromelf.exe','--bin','--output',out/'boot.bin',out/'boot.axf'])
    run([args.toolchain/'fromelf.exe','--i32combined','--output',out/'boot.hex',out/'boot.axf'])
print('Bootloader ready:', out/'boot.bin')
