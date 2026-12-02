# @learning ZH: verify_project 工程工具，在电脑运行。
# EN: Project tool: verify_project, executed on the host.
"""One-command reproducible verification. Never implies hardware or full migration completion."""
from pathlib import Path
import subprocess,sys,json,hashlib,datetime,re,time
ROOT=Path(__file__).resolve().parents[1]
REPORT=ROOT/'Tests/verification_summary.json'
# ZH: 函数 stamp；所属工具 verify_project。
# EN: stamp
def stamp():return datetime.datetime.now(datetime.timezone.utc).isoformat()
from source_fingerprint import fingerprint

# ZH: 函数 save；所属工具 verify_project。
# EN: save
def save():REPORT.write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
report={'started_utc':stamp(),'verification_state':'running','complete_migration':False,
        'hardware_tested':False,'full_system_simulated':False,'flashed':False,'steps':[]}
save()
try:
 for script in ['test_integration.py','test_host.py','test_retained.py','test_boot.py','test_release.py','test_companion.py','test_ui.py','build_firmware.py','check_memory.py','render_ui_png.py','build_bootloader.py','build_slots.py']:
  report['running_step']=script;save();start=time.monotonic()
  subprocess.run([sys.executable,str(ROOT/'Tools'/script)],cwd=ROOT,check=True)
  report['steps'].append({'script':script,'passed':True,'seconds':round(time.monotonic()-start,2)})
  if script=='test_integration.py':baseline=fingerprint()
  save()
 if fingerprint()!=baseline:raise RuntimeError('Sources changed during verification; rerun on a stable tree')
 log=(ROOT/'Tests/build_firmware.log').read_text(errors='replace')
 m=re.search(r'(\d+) Error\(s\), (\d+) Warning\(s\)',log)
 if not m or int(m[1]):raise RuntimeError('Target build result missing or failed')
 firmware=ROOT/'MDK-ARM/Lora_terminal/Lora_terminal.hex'
 report.update(verification_state='passed',finished_utc=stamp(),source_sha256=baseline,
   build_errors=int(m[1]),build_warnings=int(m[2]),firmware_sha256=hashlib.sha256(firmware.read_bytes()).hexdigest(),
   firmware_kind='development_at_0x08000000_not_OTA',
   active_tasks=['ui','input','storage','sensors','audio','links','supervisor'],
   memory=json.loads((ROOT/'Tests/out/memory_result.json').read_text()),
   host_test_logs=[str(p.relative_to(ROOT)).replace('\\','/') for p in sorted((ROOT/'Tests/out').glob('*_result.txt'))])
 report['artifact_hashes']={str(p.relative_to(ROOT)).replace('\\','/'):hashlib.sha256(p.read_bytes()).hexdigest() for p in [ROOT/'Bootloader/Output/boot.bin',ROOT/'Build/Slots/A/application_A.bin',ROOT/'Build/Slots/B/application_B.bin',firmware]}
 report.pop('running_step',None);save()
 print('PASS project verification. Hardware and remaining migration are NOT marked complete.')
except BaseException as error:
 report.update(verification_state='failed_or_interrupted',finished_utc=stamp(),error=str(error));save();raise
