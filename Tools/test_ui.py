# @learning ZH: test_ui 工程工具，在电脑运行。
# EN: Project tool: test_ui, executed on the host.
from pathlib import Path
import argparse,subprocess,shutil
parser=argparse.ArgumentParser(description="Build and run the real LVGL UI tests.")
parser.add_argument('--display-max',action='store_true',help='Exercise the isolated maximum-display profile.')
parser.add_argument('--vector-icons',action='store_true',help='Compare the original vector renderer with flash masks.')
profile=parser.parse_args()
suffix='_display_max' if profile.display_max else ''
if profile.vector_icons:suffix+='_vector'
root=Path(__file__).resolve().parents[1]
out=root/'Tests/out';out.mkdir(exist_ok=True)
sources=list((root/'KPS/ThirdParty/LVGL/src').rglob('*.c'))
sources.append(root/'Application/Presentation/src/app_ui_update.c')
sources.append(root/'Application/Domain/src/app_lrc.c')
sources.append(root/'Application/Domain/src/app_i2c_trace.c')
sources.append(root/'Application/Services/src/app_media_service.c')
sources += [root/p for p in ['Application/Presentation/src/app_ui_life.c','Application/Presentation/src/app_ui_desktop.c','Application/Presentation/src/app_ui_personal.c','Application/Presentation/src/app_ui_monitor.c','Application/Domain/src/tilt_game.c']]
sources += [root/'Application/Domain/src/app_preferences.c',root/'Application/Domain/src/app_orientation.c',root/'Application/Domain/src/app_text_page.c',root/'Application/Presentation/src/app_ui_reader.c']
sources += [root/p for p in ['Application/Presentation/src/app_ui_tools.c','Application/Presentation/src/app_ui_measure.c','Application/Domain/src/key_mapping.c','Application/Domain/src/pocket_tools.c','Application/Domain/src/life_core.c','Application/Domain/src/digit_model.c']]
sources += [root/p for p in ['Tests/test_ui.c','Application/Presentation/src/app_ui_links.c','Application/Presentation/src/app_ui_hid.c','Application/Presentation/src/app_ui_media.c','Application/Presentation/src/app_font.c','Application/Domain/src/touchpad.c','Application/Domain/src/app_r565.c']]
args=['-std=c99','-O0','-DLV_CONF_INCLUDE_SIMPLE','-DLV_LVGL_H_INCLUDE_SIMPLE']
if profile.display_max:args+=['-DAPP_DISPLAY_MAX_TEST=1']
if profile.vector_icons:args+=['-DAPP_UI_VECTOR_ICONS=1']
for folder in ['Tests/stubs/ui','Tests/stubs/storage','Application/Contracts/include','Application/Domain/include','KPS/ThirdParty/LVGL']:args+=['-I'+folder]
args += ['-Wl,--wrap=lv_mem_alloc,--wrap=lv_mem_realloc,--wrap=lv_mem_free']
args += [str(p.relative_to(root)).replace('\\','/') for p in sources]+['-lm','-o',f'Tests/out/test_ui{suffix}.exe']
rsp=out/f'ui{suffix}_build.rsp';rsp.write_text('\n'.join('"'+a+'"' for a in args),encoding='utf-8')
with (out/f'ui{suffix}_build.log').open('w') as log:
 result=subprocess.run([shutil.which('gcc'),'@'+str(rsp)],cwd=root,stdout=log,stderr=log,timeout=180)
if result.returncode:
 print((out/f'ui{suffix}_build.log').read_text(errors='replace')[-6000:]);raise SystemExit(result.returncode)
result=subprocess.run([str(out/f'test_ui{suffix}.exe')],cwd=out,capture_output=True,text=True,timeout=45)
(out/f'ui{suffix}_result.txt').write_text(result.stdout+result.stderr,encoding='utf-8')
print(result.stdout,result.stderr);result.check_returncode()
