"""Generate original two-tone MP3 fixtures, then verify actual decoder output."""
from pathlib import Path
import hashlib, json, os, shutil, subprocess, sys
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'Diagnostics/MainlineMusicUI_20261029/HostTests'
FIXTURES = OUT / 'fixtures'
FIXTURES.mkdir(parents=True, exist_ok=True)
sys.path.insert(0, str(OUT.parent / 'Dependencies'))
try:
    import lameenc
except ImportError as error:
    raise SystemExit('Install lameenc into Diagnostics/MainlineMusicUI_20261029/Dependencies to regenerate synthetic fixtures.') from error

def run(args):
    return subprocess.run([str(a) for a in args], cwd=ROOT, check=True, capture_output=True, text=True).stdout.strip()

exe = OUT / 'test_mp3_decoder.exe'
compiler = shutil.which('gcc') or r'C:\MinGW\bin\gcc.exe'
run([compiler, '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-fstack-usage',
     '-IApplication/Contracts/include', 'Tests/test_mp3_decoder.c', '-lm', '-o', exe])
stack_file = ROOT / 'test_mp3_decoder.su'
if stack_file.exists(): shutil.move(str(stack_file), str(OUT / stack_file.name))
results = {'malformed': run([exe]), 'fixtures': []}
cases = [(rate, channels, False) for rate, channels in [(8000, 1), (11025, 1), (12000, 2), (16000, 1), (22050, 1), (24000, 2), (32000, 2), (44100, 2), (48000, 2)]]
for rate, channels, vbr in cases + [(44100, 2, True), (48000, 2, True)]:
    t = np.arange(int(rate * 0.45), dtype=np.float64) / rate
    tones = [np.sin(2 * np.pi * 440 * t) * 9000]
    if channels == 2: tones.append(np.sin(2 * np.pi * 1100 * t) * 7000)
    original = np.stack(tones, axis=1).astype('<i2')
    encoder = lameenc.Encoder()
    encoder.set_in_sample_rate(rate); encoder.set_out_sample_rate(rate); encoder.set_channels(channels)
    encoder.set_bit_rate(128 if rate >= 32000 else 64); encoder.set_quality(2)
    if vbr: encoder.set_vbr(lameenc.VBR_MTRH); encoder.set_vbr_quality(3)
    encoded = bytes(encoder.encode(original.tobytes())) + bytes(encoder.flush())
    mp3 = FIXTURES / (f'tone_{rate}_{channels}ch' + ('_vbr' if vbr else '') + '.mp3')
    mp3.write_bytes(encoded)
    pcm = mp3.with_suffix('.pcm')
    info = json.loads(run([exe, mp3, pcm]))
    assert info['rate'] == rate and info['channels'] == channels and info['samples'] >= len(t)
    if vbr: assert info['min_kbps'] != info['max_kbps']
    decoded = np.frombuffer(pcm.read_bytes(), dtype='<i2').reshape(-1, channels)
    peaks = []
    for channel, expected in enumerate([440, 1100][:channels]):
        spectrum = np.abs(np.fft.rfft(decoded[:, channel].astype(np.float64)))
        peak = float(np.fft.rfftfreq(len(decoded), 1 / rate)[np.argmax(spectrum)])
        assert abs(peak - expected) < 6, (rate, channel, peak)
        assert np.sqrt(np.mean(decoded[:, channel].astype(float) ** 2)) > 3000
        peaks.append(round(peak, 2))
    first_hash = hashlib.sha256(pcm.read_bytes()).hexdigest()
    assert json.loads(run([exe, mp3, pcm])) == info
    assert hashlib.sha256(pcm.read_bytes()).hexdigest() == first_hash
    # Every tail cut must terminate safely without inventing extra samples.
    for tail in [1, 7, 97, 417]:
        cut = FIXTURES / 'truncated.mp3'; cut.write_bytes(encoded[:-tail])
        truncated = json.loads(run([exe, cut, FIXTURES / 'truncated.pcm']))
        assert truncated['samples'] <= info['samples']
    results['fixtures'].append(dict(info, mode='VBR' if vbr else 'CBR', peaks_hz=peaks, mp3_sha256=hashlib.sha256(encoded).hexdigest(), pcm_sha256=first_hash))
results['status'] = 'passed'
results['limits'] = 'Host functional checks only; no hardware deadline or analogue audio measurements.'
(OUT / 'decoder_result.json').write_text(json.dumps(results, indent=2), encoding='utf-8')
print(json.dumps(results, indent=2))
