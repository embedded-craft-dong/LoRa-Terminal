"""Compile production C with host peripheral substitutes; never access connected boards."""
from pathlib import Path
import subprocess,json,os,sys
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'Diagnostics/LoRaBringup_20261106/Virtual';OUT.mkdir(parents=True,exist_ok=True)
CC=Path('C:/MinGW/bin/gcc.exe');os.environ['PATH']=str(CC.parent)+';'+os.environ['PATH']
INC=['Receiver_F407/Core/Inc','Shared/LoRa','Application/Domain/include','Application/Contracts/include','Application/Services/src','Shared','Tests/stubs/storage']
cases={
 'config':['Receiver_F407/Tests/test_config.c','Shared/LoRa/e32_config.c'],
 'protocol':['Receiver_F407/Tests/test_protocol.c','Receiver_F407/Core/Src/rx_file.c','Application/Services/src/app_file_radio_service.c','Application/Domain/src/app_radio.c'],
 'ui':['Receiver_F407/Tests/test_ui.c','Receiver_F407/Core/Src/rx_ui.c'],
 'player':['Receiver_F407/Tests/test_player.c','Receiver_F407/Core/Src/rx_player.c','Application/Domain/src/app_wav.c'],
 'store':['Receiver_F407/Tests/test_store.c','Receiver_F407/Core/Src/rx_store.c','Receiver_F407/Core/Src/rx_ram.c','Receiver_F407/Middlewares/Third_Party/FatFs/src/ff.c','Application/Domain/src/app_radio.c'],
}
report=[]
for name,sources in cases.items():
 extra=['Receiver_F407/Tests/stubs','Receiver_F407/Middlewares/Third_Party/FatFs/src','Receiver_F407/FATFS/Target'] if name=='store' else []
 cmd=[str(CC),'-std=c99','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation',*['-I'+str(ROOT/p) for p in extra+INC],*[str(ROOT/p) for p in sources],'-o',str(OUT/(name+'.exe'))]
 if name=='store':cmd.insert(1,'-U_WIN32') # Use FatFS embedded integer typedefs, not Windows TCHAR aliases.
 r=subprocess.run(cmd,capture_output=True,text=True);(OUT/(name+'_compile.txt')).write_text(r.stdout+r.stderr,encoding='utf-8')
 if r.returncode:print(r.stdout,r.stderr);raise SystemExit(r.returncode)
 args=[str(OUT/(name+'.exe'))]+([str(OUT/'receiver_ui.rgb565')] if name=='ui' else [])
 r=subprocess.run(args,capture_output=True,text=True,timeout=60);(OUT/(name+'_result.txt')).write_text(r.stdout+r.stderr,encoding='utf-8');print(r.stdout,r.stderr,end='');r.check_returncode();report.append({'case':name,'result':'PASS','sources':sources,'output':r.stdout})
(OUT/'report.json').write_text(json.dumps({'hardware_tested':False,'tests':report},ensure_ascii=False,indent=2),encoding='utf-8')
