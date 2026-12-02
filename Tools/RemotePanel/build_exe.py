"""Build the standalone Windows USB panel, keeping resources relative to __file__."""
from pathlib import Path
import hashlib,json,os,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
WORK=ROOT/'Diagnostics/RemotePanelEXE_20261031'
OUT=HERE/'release';OUT.mkdir(exist_ok=True)
deps=WORK/'build_deps';env=os.environ.copy()
env['PYTHONPATH']=str(deps);env['PYTHONIOENCODING']='utf-8'
args=[sys.executable,'-m','PyInstaller','--noconfirm','--onefile','--windowed','--noupx',
      '--name','LoRa_USB_Screen','--paths',str(HERE/'vendor'),
      '--add-data',str(HERE/'assets')+os.pathsep+'assets',
      '--distpath',str(OUT),'--workpath',str(WORK/'build'),'--specpath',str(WORK),
      '--exclude-module','numpy','--exclude-module','matplotlib','--exclude-module','IPython',
      str(HERE/'remote_panel.py')]
with (WORK/'build.log').open('w',encoding='utf8') as f:subprocess.run(args,env=env,stdout=f,stderr=subprocess.STDOUT,check=True,cwd=ROOT)
exe=OUT/'LoRa_USB_Screen.exe'
manifest={'file':exe.name,'bytes':exe.stat().st_size,'sha256':hashlib.sha256(exe.read_bytes()).hexdigest(),
 'source_sha256':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in [HERE/'remote_panel.py',HERE/'home_scene.py',HERE/'scroll_scene.py']},
 'requires_python_install':False,'windows_architecture':'x64','packager':'PyInstaller 6.16.0',
 'hardware_tested':False}
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8')
print('Built',exe,manifest['bytes'],'bytes',flush=True)
