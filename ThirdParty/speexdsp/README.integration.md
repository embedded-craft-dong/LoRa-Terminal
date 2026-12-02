# SpeexDSP voice playback integration

Historical v57 integration: v58 removes these sources from the firmware build.
A new user recording sounded muffled/intermittent after Speex while its original
was natural. The milder Speex preview was also rejected. Sources and license remain
here to reproduce the v57 investigation; current playback uses the fixed linear
filter in `Application/Services/src/app_audio_denoise.c` with a raw bypass button.
The production settings below describe v57, not v58.

Source: Xiph SpeexDSP tag `SpeexDSP-1.2.1`:
https://github.com/xiph/speexdsp/tree/SpeexDSP-1.2.1

The selected preprocessing / smallft files and public headers were fetched from
that tag on 2026-11-06. `COPYING` retains the upstream BSD license. This is a subset,
not the complete upstream build. `speexdsp_config_types.h` and `config.h` are local
configuration headers for the STM32 build.

Local changes:

- `os_support_custom.h`: fixed aligned arena supplied by the exclusive audio owner;
  no heap allocation or per-object free. Fatal/unexpected-control diagnostics use
  the MCU fault handler, not desktop stderr/exit and their SRAM FILE buffers.
- `preprocess.c`: appended `app_speex_rewind` clears only overlap input/output
  samples before replay; learned noise remains. This prevents the learning pass
  tail leaking into the first audible block.
- Application wrappers compile upstream sources separately. ARMCC warning 1035 is
  suppressed only in preprocess/filterbank translation units: upstream float to
  double math conversions are retained, not changed globally.

Production settings: 128-sample hop, 16 kHz mono PCM16, denoise enabled,
noise suppression -18 dB, AGC and dereverb disabled. Two hops per 256-sample block.
Only `voice/` WAV playback uses it; 48 kHz legacy WAV, MP3 and pet WAV bypass it.
Playback first learns from at most 2 seconds of the same file, seeks back, clears
overlap and processes a RAM copy. It does not assume the prefix is silence.
One zero block drains the 128-sample algorithm delay at EOF. Original SD files are
never overwritten. Shared CCM is returned before recording or MP3 starts.

Tests: `Tests/test_voice_playback.c` covers the actual service lifecycle with a
known delay model; `Diagnostics/RecordingResume_20261106/test_denoise.py` builds
the actual algorithm and checks arena guards, silence, reset and bypass behavior.
Hardware timing, listening results and limitations are recorded separately; a
host preview does not establish board sound quality.
