# @learning ZH: check_memory 工程工具，在电脑运行。
# EN: Project tool: check_memory, executed on the host.
from pathlib import Path
import re,json
root=Path(__file__).resolve().parents[1]
text=(root/'MDK-ARM/Lora_terminal/Lora_terminal.map').read_text(errors='replace')
result={}
for name,low,high in [('s_personal_value',0x10000000,0x10010000),('s_personal_copy',0x10000000,0x10010000),('s_logic_samples',0x20000000,0x20030000),('s_serial',0x20000000,0x20030000),('s_audio_rx',0x20000000,0x20030000),('s_audio_tx',0x20000000,0x20030000),('s_pixels',0x20000000,0x20030000),('ucHeap',0x20000000,0x20030000),('work_mem_int',0x10000000,0x10010000),('s_glyphs',0x20000000,0x20030000)]:
 match=re.search(r'^\s+'+name+r'\s+(0x[0-9a-fA-F]+)\s+Data\s+(\d+)',text,re.M)
 if not match:raise AssertionError('Missing memory symbol '+name)
 address,size=int(match[1],16),int(match[2])
 assert low<=address and address+size<=high,(name,hex(address),size)
 result[name]={'address':hex(address),'bytes':size}
for region in ['ER_FLASH','RW_DMA_SRAM','RW_CCM_UI']:
 match=re.search(r'Execution Region '+region+r'.*?Size: (0x\w+), Max: (0x\w+)',text)
 assert match,region
 used,limit=int(match[1],16),int(match[2],16)
 assert used<=limit
 result[region]={'used_bytes':used,'capacity_bytes':limit,'remaining_bytes':limit-used}
(root/'Tests/out/memory_result.json').write_text(json.dumps(result,indent=2),encoding='utf8')
print('PASS memory placement:',json.dumps(result))
