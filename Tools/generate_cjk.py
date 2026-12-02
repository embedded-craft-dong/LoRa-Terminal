# @learning ZH: generate_cjk 工程工具，在电脑运行。
# EN: Project tool: generate_cjk, executed on the host.
from pathlib import Path
root=Path(__file__).resolve().parents[1]
data=(root/'Assets/Fonts/cjk16.bin').read_bytes()
assert len(data)==681488 and data[:8]==b'LT16CJK1'
output=root/'Application/Presentation/src/app_cjk_bits.inc'
output.write_text('/* Generated from Assets/Fonts/cjk16.bin; see Assets/Fonts/OFL.txt. */\n'+''.join(','.join(f'0x{x:02X}' for x in data[i:i+32])+',\n' for i in range(16,len(data),32)),encoding='ascii')
print('CJK glyph bytes:',len(data)-16)
