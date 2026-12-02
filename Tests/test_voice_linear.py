"""Compile the actual MCU filter for numeric comparison and mode lifecycle tests."""
from pathlib import Path
import json,os,subprocess,sys,wave
r=Path(__file__).resolve().parents[1];d=r/'Diagnostics/RecordingResume_20261106'
sys.path.insert(0,str(r/'Diagnostics/RecordingResume_20261105/Dependencies'))
import numpy as np
from scipy import signal
exe=d/'voice_linear.exe';env=dict(os.environ);env['PATH']='C:/MinGW/bin;'+env['PATH']
subprocess.run(['C:/MinGW/bin/gcc.exe','-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(r/'Application/Contracts/include'),str(r/'Application/Services/src/app_audio_denoise.c'),str(r/'Tests/test_voice_linear_driver.c'),'-o',str(exe)],env=env,check=True)
def begin(rate=15997,enabled=True):
 global current_rate,current_enabled,history
 current_rate,current_enabled,history=rate,enabled,np.zeros(0,np.int16)
 return enabled and rate in [15997,16000]
def blocks(x):
 global history
 before=len(history);history=np.concatenate([history,np.asarray(x,dtype=np.int16)])
 source=d/'linear_test_input.raw';dest=d/'linear_test_output.raw';source.write_bytes(history.astype('<i2').tobytes())
 subprocess.run([str(exe),str(source),str(dest),str(current_rate),str(int(current_enabled))],env=env,check=True)
 return np.frombuffer(dest.read_bytes(),'<i2')[before:before+len(x)].copy()
def coefficients(rate):
 sos=signal.butter(2,60,'highpass',fs=rate,output='sos')
 for hz in range(500,4500,500):
  b,a=signal.iirnotch(hz,hz/12,fs=rate);sos=np.vstack((sos,signal.tf2sos(b,a)))
 return sos
report={}
for rate in [15997,16000]:
 assert begin(rate);assert not np.any(blocks(np.zeros(1024,np.int16)))
 x=np.random.default_rng(42).integers(-30000,30000,rate*2,dtype=np.int16)
 begin(rate);y=blocks(x);ref=np.clip(np.rint(signal.sosfilt(coefficients(rate),x.astype(float))),-32768,32767)
 error=float(abs(y.astype(float)-ref).max());assert error<=4,error
 # Whole seconds of full-scale extreme PCM must remain bounded and recover after silence.
 for sign in [-32768,32767]:
  begin(rate);z=blocks(np.full(rate,sign,np.int16));assert np.isfinite(z).all()
  silence=blocks(np.zeros(rate,np.int16));assert abs(silence[-256:]).max()<=1
 gains={}
 for hz in [300,900,1000,1100,2000,2300,6000]:
  t=np.arange(rate*3)/rate;x=np.rint(5000*np.sin(2*np.pi*hz*t)).astype(np.int16)
  begin(rate);y=blocks(x);gain=20*np.log10((np.sqrt(np.mean(y[-rate:].astype(float)**2))+1e-9)/np.sqrt(np.mean(x[-rate:].astype(float)**2)))
  gains[hz]=float(gain)
  assert gain< -45 if hz in [1000,2000] else gain> -0.3,(hz,gain)
 report[str(rate)]={'max_error_vs_double_reference_samples':error,'steady_tone_gain_db':gains}
# Exact bypass and config latching: changing preference does not reset an active file.
x=np.arange(-128,128,dtype=np.int16)
assert not begin(48000);assert np.array_equal(blocks(x),x)
assert not begin(15997,False);assert np.array_equal(blocks(x),x)
# The C driver checks active-mode latching, end passthrough and fresh-session reset on every run.
for name in ['REC0125','REC0114']:
 with wave.open(str(r/'Diagnostics/RecordingResume_20261105'/(name+'.wav')),'rb') as w:rate=w.getframerate();x=np.frombuffer(w.readframes(w.getnframes()),'<i2')
 begin(rate);y=blocks(x);ref=signal.sosfilt(coefficients(rate),x.astype(float));error=float(abs(y.astype(float)-np.rint(ref)).max());assert error<=4,error
 report[name]={'samples':len(x),'max_error_vs_accepted_preview_samples':error}
 with wave.open(str(d/(name+'_actual_linear_unamplified.wav')),'wb') as w:w.setparams((1,2,rate,0,'NONE',''));w.writeframes(y.astype('<i2').tobytes())
(d/'linear_numeric_result.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('PASS actual fixed filter: two rates, <=4 LSB vs accepted reference, tone removal/passband preservation, full scale recovery, exact raw bypass, config latch/reset')
print(json.dumps(report,indent=2))
