# Build and test

[中文](BUILD.md) · English · [Back to README](../README.en.md)

## Prerequisites

The firmware uses Keil MDK, ARMCC5, and `fromelf` on Windows. Several build scripts look for Keil under `D:/Keil_v5`. Adjust those paths for your installation. The bootloader script accepts `--toolchain <ARMCC/bin>` to select the compiler directory.

Host tests use Python 3 and GCC. Make sure `gcc` is on PATH. Serial tools require `pyserial`. On a machine with multiple units, set `LORA_BOARD_SERIAL` to select the intended device by serial number.

## Build targets

Run these commands from the repository root or open the corresponding project in Keil.

| Target | Command | Output purpose |
| --- | --- | --- |
| STM32F427 development image | `python Tools/build_firmware.py --rebuild` | Development and debug image linked at `0x08000000` |
| STM32F407 companion | `python Receiver_F407/Tools/build.py` | Companion firmware with HEX, BIN, and vector checks |
| STM32F427 bootloader | `python Tools/build_bootloader.py` | A/B boot flow for the configured signing trust |
| STM32F427 A/B applications | `python Tools/build_slots.py` | Unsigned images linked separately for each slot |

The companion writes build outputs under `Receiver_F407/MDK-ARM/Output/`. The A/B applications are under `Build/Slots/`. Flashing the development HEX onto a handheld with an A/B bootloader will overwrite its boot region. Use the [update guide](OTA.en.md) to prepare a signed package for the correct slot on an existing unit.

## Host tests

```powershell
python Tools/test_host.py
python Tools/test_ui.py
python Receiver_F407/Tools/test_virtual.py
```

The handheld tests cover service logic and LVGL interactions. The companion suite covers E32 configuration, radio frames, retries and duplicate chunks, FatFS, playback, and touch interaction. After a successful build or host test, use the [hardware workflow](USAGE.en.md) to verify the actual interface, signal levels, radio link, and audio.

## SD card and desktop tools

- Run `python Tools/prepare_sd.py` to stage the font directory. Copy the generated `fonts/` to the root of the SD card.
- The SD update helper includes a [sample configuration](../Tools/SdCardUpgrade/UpgradeTools/config.example.json). Copy it to `config.json` in the same directory and set the local project and Python paths.
- The USB screen tool starts at [remote_panel.py](../Tools/RemotePanel/remote_panel.py). Use `--help` for serial port, capture, and command options.
