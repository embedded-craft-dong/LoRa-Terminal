# @learning ZH: test_host 工程工具，在电脑运行。
# EN: Project tool: test_host, executed on the host.
from pathlib import Path
import subprocess, shutil
root=Path(__file__).resolve().parents[1]
out=root/'Tests/out';out.mkdir(exist_ok=True)
compiler=shutil.which('gcc')
subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror','-Wno-misleading-indentation',
 '-I'+str(root/'Application/Contracts/include'),'-I'+str(root/'Application/Domain/include'),
 str(root/'Tests/test_life.c'),str(root/'Application/Services/src/app_life_service.c'),
 str(root/'Application/Domain/src/life_core.c'),'-o',str(out/'test_life.exe')],check=True)
r=subprocess.run([str(out/'test_life.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'life_result.txt').write_text(r.stdout,encoding='utf8')
if not compiler:raise SystemExit('Host GCC is required')
subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror','-Wno-misleading-indentation',
 '-I'+str(root/'Application/Domain/include'),str(root/'Tests/test_lrc.c'),
 str(root/'Application/Domain/src/app_lrc.c'),'-o',str(out/'test_lrc.exe')],check=True)
lrc_result=subprocess.run([str(out/'test_lrc.exe')],check=True,capture_output=True,text=True)
print(lrc_result.stdout,end='');(out/'lrc_result.txt').write_text(lrc_result.stdout,encoding='utf8')
subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror','-Wno-misleading-indentation',
 '-I'+str(root/'Application/Domain/include'),str(root/'Tests/test_tilt_game.c'),
 str(root/'Application/Domain/src/tilt_game.c'),'-o',str(out/'test_tilt_game.exe')],check=True)
game_result=subprocess.run([str(out/'test_tilt_game.exe')],check=True,capture_output=True,text=True)
print(game_result.stdout,end='');(out/'game_result.txt').write_text(game_result.stdout,encoding='utf8')
args=[compiler,'-std=c99','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'Application/Domain/include'),
str(root/'Tests/test_domain.c'),str(root/'Application/Domain/src/app_input.c'),str(root/'Application/Domain/src/app_health.c'),str(root/'Application/Domain/src/app_battery.c'),str(root/'Application/Domain/src/app_orientation.c'),'-o',str(out/'test_domain.exe')]
subprocess.run(args,check=True)
result=subprocess.run([str(out/'test_domain.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'domain_result.txt').write_text(result.stdout,encoding='utf8')
# 层依赖门禁：Domain 不得引用 RTOS/HAL/LVGL，Application 不得访问芯片寄存器。
for f in (root/'Application').rglob('*'):
 if f.suffix not in ('.c','.h'):continue
 text=f.read_text(encoding='utf8')
 for forbidden in ['HAL_', 'GPIO_PIN_', '->CR1', 'IWDG->']:
  if forbidden in text:raise AssertionError(f'{f}: platform leak {forbidden}')
 if 'Domain' in f.parts:
  for forbidden in ['#include "cmsis','#include "FreeRTOS','#include "lvgl','#include "stm32']:
   if forbidden in text:raise AssertionError(f'{f}: domain dependency {forbidden}')
print('PASS: architecture boundary checks')

stubs=root/'Tests/stubs/i2c'
subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(stubs),'-I'+str(root/'Application/Contracts/include'),'-I'+str(root/'Platform/STM32/include'),str(root/'Tests/test_i2c.c'),str(root/'Platform/STM32/src/app_i2c_stm32.c'),'-o',str(out/'test_i2c.exe')],check=True)
i2c_result=subprocess.run([str(out/'test_i2c.exe')],check=True,capture_output=True,text=True)
print(i2c_result.stdout,end='');(out/'i2c_result.txt').write_text(i2c_result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Tests/stubs/storage'),'-I'+str(root/'Application/Contracts/include'),str(root/'Tests/test_storage.c'),str(root/'Tests/stubs/power_stub.c'),str(root/'Application/Services/src/app_storage_service.c'),'-o',str(out/'test_storage.exe')],check=True)
result=subprocess.run([str(out/'test_storage.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'storage_result.txt').write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Tests/stubs/storage'),'-I'+str(root/'Application/Contracts/include'),str(root/'Tests/test_audio.c'),str(root/'Tests/stubs/power_stub.c'),str(root/'Application/Services/src/app_audio_service.c'),str(root/'Application/Domain/src/audio_insight.c'),str(root/'Application/Services/src/app_audio_playback.c'),str(root/'Application/Domain/src/app_wav.c'),'-I'+str(root/'Application/Domain/include'),'-o',str(out/'test_audio.exe')],check=True)
result=subprocess.run([str(out/'test_audio.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'audio_result.txt').write_text(result.stdout,encoding='utf8')

# Real WAV service with a known overlap delay checks source immutability and tail handling.
subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Application/Contracts/include','Application/Domain/include','Application/Services/src']],
 *[str(root/p) for p in ['Tests/test_voice_playback.c','Application/Services/src/app_audio_playback.c','Application/Domain/src/app_wav.c']],
 '-o',str(out/'test_voice_playback.exe')],check=True)
result=subprocess.run([str(out/'test_voice_playback.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'voice_playback_result.txt').write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Tests/stubs/storage'),'-I'+str(root/'Application/Contracts/include'),str(root/'Tests/test_storage_backend.c'),str(root/'Platform/STM32/src/app_storage_fatfs.c'),'-o',str(out/'test_storage_backend.exe')],check=True)
result=subprocess.run([str(out/'test_storage_backend.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'storage_backend_result.txt').write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Application/Domain/include'),str(root/'Tests/test_links.c'),str(root/'Application/Domain/src/app_radio.c'),str(root/'Application/Domain/src/app_wifi.c'),str(root/'Application/Domain/src/app_datetime.c'),'-o',str(out/'test_links.exe')],check=True)
result=subprocess.run([str(out/'test_links.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'links_result.txt').write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Tests/stubs/serial'),'-I'+str(root/'Application/Contracts/include'),str(root/'Tests/test_serial.c'),str(root/'Platform/STM32/src/app_serial_stm32.c'),'-o',str(out/'test_serial.exe')],check=True)
result=subprocess.run([str(out/'test_serial.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'serial_result.txt').write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Application/Domain/include'),str(root/'Tests/test_http_at.c'),str(root/'Application/Domain/src/app_http_at.c'),str(root/'Application/Domain/src/http_stream.c'),'-o',str(out/'test_http_at.exe')],check=True)
result=subprocess.run([str(out/'test_http_at.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'http_at_result.txt').write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Tests/stubs/storage'),'-I'+str(root/'Application/Contracts/include'),'-I'+str(root/'Application/Services/src'),'-I'+str(root/'Shared'),'-I'+str(root/'Application/Domain/include'),str(root/'Tests/test_cloud.c'),str(root/'Application/Domain/src/app_weather.c'),str(root/'Application/Services/src/app_cloud_service.c'),str(root/'Application/Services/src/app_upload_source.c'),str(root/'Application/Domain/src/app_web_text.c'),str(root/'Application/Domain/src/app_wav.c'),str(root/'Application/Domain/src/app_http_at.c'),str(root/'Application/Domain/src/http_stream.c'),str(root/'Application/Domain/src/mini_json.c'),str(root/'Application/Domain/src/app_preferences.c'),'-o',str(out/'test_cloud.exe')],check=True)
result=subprocess.run([str(out/'test_cloud.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'cloud_result.txt').write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Tests/stubs/hid'),'-I'+str(root/'Application/Contracts/include'),'-I'+str(root/'Platform/STM32/include'),str(root/'Tests/test_hid.c'),str(root/'Platform/STM32/src/app_hid_stm32.c'),'-o',str(out/'test_hid.exe')],check=True)
result=subprocess.run([str(out/'test_hid.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'hid_result.txt').write_text(result.stdout,encoding='utf8')

for name,sources in [('power',['Application/Services/src/app_power_service.c']),('settings',['Application/Services/src/app_settings_service.c','Application/Domain/src/app_preferences.c']),('media',['Application/Services/src/app_media_service.c','Application/Domain/src/app_r565.c'])]:
 subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Tests/stubs/storage'),'-I'+str(root/'Application/Contracts/include'),'-I'+str(root/'Application/Domain/include'),str(root/('Tests/test_'+name+'.c'))]+[str(root/p) for p in sources]+['-o',str(out/('test_'+name+'.exe'))],check=True)
 result=subprocess.run([str(out/('test_'+name+'.exe'))],check=True,capture_output=True,text=True)
 print(result.stdout,end='');(out/(name+'_result.txt')).write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Tests/stubs/logic'),'-I'+str(root/'Tests/stubs/storage'),'-I'+str(root/'Application/Contracts/include'),'-I'+str(root/'Application/Domain/include'),'-I'+str(root/'Platform/STM32/include'),str(root/'Tests/test_logic.c'),str(root/'Application/Domain/src/app_measure.c'),'-o',str(out/'test_logic.exe')],check=True)
result=subprocess.run([str(out/'test_logic.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'logic_result.txt').write_text(result.stdout,encoding='utf8')
subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror',
 '-I'+str(root/'Application/Contracts/include'),'-I'+str(root/'Application/Domain/include'),
 str(root/'Tests/test_sensor_meter.c'),str(root/'Application/Domain/src/app_measure.c'),
 '-o',str(out/'test_sensor_meter.exe')],check=True)
result=subprocess.run([str(out/'test_sensor_meter.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'sensor_meter_result.txt').write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Application/Domain/include'),str(root/'Tests/test_text_page.c'),str(root/'Application/Domain/src/app_text_page.c'),'-o',str(out/'test_text_page.exe')],check=True)
result=subprocess.run([str(out/'test_text_page.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'text_page_result.txt').write_text(result.stdout,encoding='utf8')

for name, sources, stubs in [('console',['Application/Services/src/app_console_service.c'],'Tests/stubs/storage'),('console_port',['Platform/STM32/src/app_console_stm32.c'],'Tests/stubs/console'),('watchdog',['Platform/STM32/src/app_watchdog_stm32.c'],'Tests/stubs/watchdog'),('wifi_session',['Application/Domain/src/app_wifi_session.c'],'Tests/stubs/storage')]:
 subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/stubs),'-I'+str(root/'Application/Contracts/include'),'-I'+str(root/'Application/Domain/include'),'-I'+str(root/'Platform/STM32/include'),str(root/('Tests/test_'+name+'.c'))]+[str(root/p) for p in sources]+['-o',str(out/('test_'+name+'.exe'))],check=True)
 result=subprocess.run([str(out/('test_'+name+'.exe'))],check=True,capture_output=True,text=True)
 print(result.stdout,end='');(out/(name+'_result.txt')).write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Tests/stubs/storage'),'-I'+str(root/'Application/Contracts/include'),'-I'+str(root/'Application/Domain/include'),'-I'+str(root/'Application/Services/src'),'-I'+str(root/'Shared'),str(root/'Tests/test_links_service.c')]+[str(root/p) for p in ['Application/Services/src/app_links_service.c','Shared/LoRa/e32_config.c','Application/Domain/src/app_wifi_session.c','Application/Domain/src/app_wifi.c','Application/Domain/src/app_radio.c','Application/Domain/src/app_datetime.c']]+['-o',str(out/'test_links_service.exe')],check=True)
result=subprocess.run([str(out/'test_links_service.exe')],check=True,capture_output=True,text=True)
print(result.stdout,end='');(out/'links_service_result.txt').write_text(result.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Tests/stubs/storage','Application/Contracts/include','Application/Services/src','Application/Domain/include','Shared']],
 *[str(root/p) for p in ['Tests/test_file_radio.c','Application/Services/src/app_file_radio_service.c','Application/Domain/src/app_radio.c']],'-o',str(out/'test_file_radio.exe')],check=True)
r=subprocess.run([str(out/'test_file_radio.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'file_radio_result.txt').write_text(r.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Application/Contracts/include','Application/Services/src','Application/Domain/include']],
 str(root/'Tests/test_journal.c'),str(root/'Application/Services/src/app_journal.c'),'-o',str(out/'test_journal.exe')],check=True)
r=subprocess.run([str(out/'test_journal.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'journal_result.txt').write_text(r.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Application/Contracts/include','Application/Services/src','Application/Domain/include']],
 *[str(root/p) for p in ['Tests/test_personal.c','Application/Services/src/app_companion_service.c','Application/Services/src/app_personal_service.c','Application/Services/src/app_journal.c','Application/Domain/src/shortcut_config.c','Application/Domain/src/life_core.c']],'-o',str(out/'test_personal.exe')],check=True)
r=subprocess.run([str(out/'test_personal.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'personal_result.txt').write_text(r.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Tests/stubs/storage','Application/Contracts/include','Application/Services/src','Application/Domain/include']],
 *[str(root/p) for p in ['Tests/test_mail.c','Application/Services/src/app_mail_service.c','Application/Domain/src/app_radio.c']],'-o',str(out/'test_mail.exe')],check=True)
r=subprocess.run([str(out/'test_mail.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'mail_result.txt').write_text(r.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Application/Contracts/include','Application/Services/src','Application/Domain/include']],
 *[str(root/p) for p in ['Tests/test_console_files.c','Application/Services/src/app_console_files.c']],'-o',str(out/'test_console_files.exe')],check=True)
r=subprocess.run([str(out/'test_console_files.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'console_files_result.txt').write_text(r.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Tests/stubs/storage','Application/Contracts/include']],
 *[str(root/p) for p in ['Tests/test_feedback.c','Application/Services/src/app_feedback_service.c']],'-o',str(out/'test_feedback.exe')],check=True)
r=subprocess.run([str(out/'test_feedback.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'feedback_result.txt').write_text(r.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Application/Contracts/include','Application/Domain/include']],
 str(root/'Tests/test_note_export.c'),str(root/'Application/Services/src/app_note_export_service.c'),'-o',str(out/'test_note_export.exe')],check=True)
r=subprocess.run([str(out/'test_note_export.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'note_export_result.txt').write_text(r.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Application/Contracts/include','Application/Domain/include']],
 str(root/'Tests/test_log.c'),str(root/'Application/Services/src/app_log_service.c'),'-o',str(out/'test_log.exe')],check=True)
r=subprocess.run([str(out/'test_log.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'log_result.txt').write_text(r.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(root/'Application/Domain/include'),
 str(root/'Tests/test_weather.c'),str(root/'Application/Domain/src/app_weather.c'),str(root/'Application/Domain/src/mini_json.c'),'-o',str(out/'test_weather.exe')],check=True)
r=subprocess.run([str(out/'test_weather.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'weather_result.txt').write_text(r.stdout,encoding='utf8')

subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror',
 *['-I'+str(root/p) for p in ['Application/Contracts/include','Application/Services/src','Application/Domain/include']],
 *[str(root/p) for p in ['Tests/test_weather_cache.c','Application/Services/src/app_journal.c','Application/Domain/src/life_core.c']],'-o',str(out/'test_weather_cache.exe')],check=True)
r=subprocess.run([str(out/'test_weather_cache.exe')],capture_output=True,text=True)
print(r.stdout,r.stderr);r.check_returncode();(out/'weather_cache_result.txt').write_text(r.stdout,encoding='utf8')

for name, source in [('measure_zero','app_measure'), ('i2c_trace','app_i2c_trace')]:
 subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I'+str(root/'Application/Domain/include'),str(root/('Tests/test_'+name+'.c')),str(root/('Application/Domain/src/'+source+'.c')),'-o',str(out/('test_'+name+'.exe'))],check=True)
 result=subprocess.run([str(out/('test_'+name+'.exe'))],check=True,capture_output=True,text=True)
 print(result.stdout,end='');(out/(name+'_result.txt')).write_text(result.stdout,encoding='utf8')
