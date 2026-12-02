# @learning ZH: test_boot 工程工具，在电脑运行。
# EN: Project tool: test_boot, executed on the host.
"""Real crypto and simulated NOR faults; never accesses hardware or production secrets."""
from pathlib import Path
import subprocess, shutil
root=Path(__file__).resolve().parents[1]
out=root/'Tests/out';out.mkdir(exist_ok=True)
crypto=root/'ThirdParty/Monocypher'
exe=out/'test_boot_ab.exe'
subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',
 '-DUPDATE_PUBLIC_KEY_HEADER="test_update_key.h"',
 *['-I'+str(root/p) for p in ['Shared','Tests','ThirdParty/Monocypher']],
 *[str(root/p) for p in ['Tests/test_boot_ab.c','Shared/boot_ab.c','Shared/update_format.c']],
 str(crypto/'monocypher.c'),str(crypto/'monocypher-ed25519.c'),'-o',str(exe)],check=True)
r=subprocess.run([str(exe)],capture_output=True,text=True,check=True)
print(r.stdout,end='');(out/'boot_ab_result.txt').write_text(r.stdout,encoding='utf8')
exe=out/'test_boot_progress.exe'
subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',
 '-DUPDATE_BOOT_PROGRESS=1','-DUPDATE_PUBLIC_KEY_HEADER="test_update_key.h"',
 *['-I'+str(root/p) for p in ['Shared','Tests','ThirdParty/Monocypher']],
 *[str(root/p) for p in ['Tests/test_boot_progress.c','Shared/boot_ab.c','Shared/update_format.c']],
 str(crypto/'monocypher.c'),str(crypto/'monocypher-ed25519.c'),'-o',str(exe)],check=True)
r=subprocess.run([str(exe)],capture_output=True,text=True,check=True)
print(r.stdout,end='');(out/'boot_progress_result.txt').write_text(r.stdout,encoding='utf8')
exe=out/'test_boot_health.exe'
subprocess.run([shutil.which('gcc'),'-std=c99','-Wall','-Wextra','-Werror',
 '-I'+str(root/'Application/Domain/include'),str(root/'Tests/test_boot_health.c'),
 str(root/'Application/Domain/src/app_boot_health.c'),'-o',str(exe)],check=True)
r=subprocess.run([str(exe)],capture_output=True,text=True,check=True)
print(r.stdout,end='');(out/'boot_health_result.txt').write_text(r.stdout,encoding='utf8')
exe=out/'test_firmware_flow.exe'
subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',
 '-DUPDATE_PUBLIC_KEY_HEADER="test_update_key.h"',
 *['-I'+str(root/p) for p in ['Shared','Tests','Tests/stubs/storage','Application/Contracts/include','Application/Services/src','ThirdParty/Monocypher']],
 *[str(root/p) for p in ['Tests/test_update_service.c','Application/Services/src/app_update_service.c','Shared/boot_ab.c','Shared/update_format.c']],
 str(crypto/'monocypher.c'),str(crypto/'monocypher-ed25519.c'),'-o',str(exe)],check=True)
r=subprocess.run([str(exe)],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode()
(out/'update_service_result.txt').write_text(r.stdout,encoding='utf8')
exe=out/'test_transfer.exe'
subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Shared','Tests/stubs/storage','Application/Contracts/include','Application/Domain/include','Application/Services/src']],
 *[str(root/p) for p in ['Tests/test_transfer.c','Application/Services/src/app_transfer_service.c','Application/Domain/src/app_radio.c']],'-o',str(exe)],check=True)
r=subprocess.run([str(exe)],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode()
(out/'transfer_result.txt').write_text(r.stdout,encoding='utf8')

