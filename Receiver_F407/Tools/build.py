"""Keil build + HEX/BIN/vector/memory checks. Does not flash or enumerate probes."""
from pathlib import Path
import sys,subprocess,re,json,hashlib
ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'Receiver_F407';OUT=HERE/'MDK-ARM/Output';OUT.mkdir(exist_ok=True)
def read_hex(p):
 memory={};upper=0;ended=False
 for line in p.read_text(encoding='ascii').splitlines():
  if not line.strip():continue
  assert not ended and line.startswith(':');r=bytes.fromhex(line[1:]);assert len(r)==r[0]+5 and not sum(r)%256
  count,kind,addr=r[0],r[3],int.from_bytes(r[1:3],'big');data=r[4:-1]
  if kind==0:
   assert addr+count<=65536
   for i,v in enumerate(data):
    a=upper+addr+i;assert 0x08000000<=a<0x08100000 and a not in memory;memory[a]=v
  elif kind in (2,4):assert count==2 and not addr;upper=int.from_bytes(data,'big')<<(4 if kind==2 else 16)
  elif kind in (3,5):assert count==4 and not addr
  elif kind==1:assert not count and not addr;ended=True
  else:raise ValueError('Unknown HEX record')
 assert ended and memory;return memory
def fingerprint():
 h=hashlib.sha256()
 files=[p for p in HERE.rglob('*') if p.is_file() and p.suffix.lower() in ('.c','.h','.s','.sct','.uvprojx') and 'Output' not in p.parts and 'Tests' not in p.parts]
 files+=[ROOT/p for p in ['Shared/LoRa/e32_config.c','Shared/LoRa/e32_config.h','Application/Domain/src/app_radio.c','Application/Domain/include/app_radio.h','Application/Domain/src/app_wav.c','Application/Domain/include/app_wav.h']]
 for p in sorted(files):h.update(p.relative_to(ROOT).as_posix().encode());h.update(p.read_bytes())
 return h.hexdigest()
before=fingerprint();log=ROOT/'Diagnostics/LoRaBringup_20261106/receiver_build.log';log.parent.mkdir(parents=True,exist_ok=True)
p=subprocess.run(['D:/Keil_v5/UV4/UV4.exe','-r',str(HERE/'MDK-ARM/LoRa_Receiver_F407.uvprojx'),'-j0','-o',str(log)],cwd=HERE/'MDK-ARM',capture_output=True,timeout=240)
text=log.read_text(errors='replace');summary=re.findall(r'(\d+) Error\(s\),\s*(\d+) Warning\(s\)',text)
if p.returncode not in (0,1) or len(summary)!=1 or int(summary[0][0]):raise RuntimeError(text[-4000:])
assert fingerprint()==before,'Sources changed during build'
axf=OUT/'LoRa_Receiver_F407.axf';assert axf.exists(),list(OUT.glob('*.axf'))
binary=axf.with_suffix('.bin');subprocess.run(['D:/Keil_v5/ARM/ARMCC/bin/fromelf.exe','--bin','--output',str(binary),str(axf)],check=True)
b=binary.read_bytes();memory=read_hex(axf.with_suffix('.hex'));assert memory=={0x08000000+i:v for i,v in enumerate(b)},'HEX/BIN mismatch'
stack=int.from_bytes(b[:4],'little');reset=int.from_bytes(b[4:8],'little');assert 0x20000000<stack<=0x20020000 and reset&1 and 0x08000000<=reset<0x08100000
m=axf.with_suffix('.map').read_text(errors='replace');regions={}
for name,base,size,limit in re.findall(r'Execution Region (\w+) \(Exec base: (0x[\da-f]+), Load base: 0x[\da-f]+, Size: (0x[\da-f]+), Max: (0x[\da-f]+)',m,re.I):
 regions[name]={'base':base,'bytes':int(size,16),'capacity':int(limit,16)};assert int(size,16)<=int(limit,16)
assert regions['RW_CCM']['bytes']==61440 and int(regions['RW_SRAM']['base'],16)==0x20000000
assert re.search(r'pcm\s+0x200[\da-f]+\s+Data\s+32768\s+rx_player.o',m,re.I), 'Audio DMA buffer outside SRAM or wrong size'
report={'target':'Puzhong STM32F407ZGT6/HX8357/WM8978','base':'0x08000000','bytes':len(b),'vector_sp':hex(stack),'vector_reset':hex(reset),'errors':0,'warnings':int(summary[0][1]),'source_sha256':before,'hardware_tested':False,'memory':regions,'files':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in (binary,axf.with_suffix('.hex'),axf)}}
(ROOT/'Diagnostics/LoRaBringup_20261106/receiver_build.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,indent=2))
