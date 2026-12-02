# LoRa Terminal

[中文](README.md) · English

LoRa Terminal pairs an STM32F427 handheld with a Puzhong STM32F407 companion board. Two E32-433T20D modules carry text messages and WAV files. The handheld runs an LVGL interface. The companion reports link status, stores received files on SD, and plays them through its speaker.

| Feature | Workflow | Validation |
| --- | --- | --- |
| Two-way text | Send from the handheld LoRa app or the companion test control and check the receive and ACK counters | Verified on hardware |
| WAV files | Send an SD file or recording. The receiver checks integrity before committing the file | Both directions verified on hardware. Companion-board playback confirmed |
| Handheld apps | Music, recording, photos, reading, notes, calculator, measurement, and USB controls | Validated separately by feature |
| SD updates | Install a signed package to the inactive slot and confirm the version and slot after boot | Verified on hardware |
| LoRa OTA | Send a signed package over the radio and use the handheld update workflow | Full wireless update still pending hardware acceptance |

## Hardware demos

| Handheld interface (about 30 seconds) | Startup sequence (about 14 seconds) |
| --- | --- |
| [![Handheld interface preview](Docs/Media/handheld-ui.jpg)](Docs/Media/handheld-ui.mp4) | [![Handheld startup preview](Docs/Media/handheld-startup.jpg)](Docs/Media/handheld-startup.mp4) |
| [Watch the interface demo](Docs/Media/handheld-ui.mp4) for the app launcher, touchpad, numeric keypad, calculator, mini-game, and update screen. | [Watch the startup demo](Docs/Media/handheld-startup.mp4) for the boot progress and transition to the app launcher. |

Both clips are silent hardware demonstrations. The update screen shows the available controls. See the [update guide](Docs/OTA.en.md) for the LoRa OTA validation status.

## Getting started

1. Use the [build guide](Docs/BUILD.en.md) to select the Keil project for your hardware.
2. Follow the [wiring and usage guide](Docs/USAGE.en.md). Check local module configuration and two-way text before sending a short WAV.
3. Before updating the handheld, read [SD updates and LoRa OTA](Docs/OTA.en.md) and check the version, slot, and signing key relationship.

| Document | Contents |
| --- | --- |
| [Architecture](Docs/ARCHITECTURE.en.md) | Board roles, task and storage ownership, radio protocol, and power |
| [Build and test](Docs/BUILD.en.md) | Toolchain, build entry points, outputs, and host tests |
| [Wiring and usage](Docs/USAGE.en.md) | Pin mapping, serial commands, and two-way acceptance |
| [SD updates and LoRa OTA](Docs/OTA.en.md) | A/B layout, signed packages, installation, and acceptance |
| [Engineering notes](Docs/ENGINEERING.en.md) | Configuration timeouts, transfer checks, playback, and power diagnostics |

The Keil projects are [Lora_terminal.uvprojx](MDK-ARM/Lora_terminal.uvprojx) for the handheld and [LoRa_Receiver_F407.uvprojx](Receiver_F407/MDK-ARM/LoRa_Receiver_F407.uvprojx) for the companion. The public edition uses generic assets and test data. Configure the device serial and tool paths locally.
