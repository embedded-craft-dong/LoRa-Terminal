# Wiring and usage

[中文](USAGE.md) · English · [Back to README](../README.en.md)

## E32-433T20D wiring

Power off both boards and confirm each signal and pin number. **Handheld J3 pin 1 connects to E32 pin 7.** The pin orders are reversed. Puzhong J3 is a power header separate from the handheld J3 connector. Remove the Puzhong P10 jumpers to isolate its onboard USART3 peripherals. Power the boards separately and connect both antennas before power-up.

| E32 pin | STM32F427 handheld J3 | Puzhong STM32F407 |
| --- | --- | --- |
| 1 M0 | J3-7 | PF3 / P1-14 |
| 2 M1 | J3-6 | PF4 / P1-13 |
| 3 RXD | J3-5 | PB10 / P1-53, MCU TX |
| 4 TXD | J3-4 | PB11 / P2-54, MCU RX |
| 5 AUX | J3-3 | PF5 / P1-16 |
| 6 VCC | J3-2, peripheral 5 V | J3-6, 5 V |
| 7 GND | J3-1 | J3-5, GND |

Handheld J1 is SWD. J1-1 is 3.3 V and J1-3 or J1-6 is GND. Connect the handheld speaker across its two speaker outputs. Leave both speaker leads isolated from ground. On the companion, connect the speaker and SD card as specified for the board variant.

## Two-way acceptance

1. Power up both boards. Wait for the companion's link-ready indicator. On the handheld, `RADIO_DIAG` should report `radio_config=6`.
2. Send a short message from the handheld LoRa app or issue `RADIO PING`. Check the original text on the companion and the ACK counter on the sender.
3. Tap the companion's test-send control or issue `PING` in its console. The handheld should receive `F407 PING ...` and the companion's ACK counter should increase.
4. For handheld-to-companion WAV, arm voice reception on the companion, then send a recording or WAV from the handheld. Play the recording on the companion after the file is saved.
5. For companion-to-handheld WAV, place `SEND.WAV` at the root of the companion SD card. Arm voice reception on the handheld, then issue `SEND` on the companion. Select **Play received voice** in the handheld LoRa menu.

Use a **mono PCM16 WAV** for the first playback test. A stereo file can be transferred intact when testing file integrity. The onboard WAV player requires mono input. To select a file on the handheld directly, use a command such as `RADIO_FILE voice/TEST.WAV`. Keep power and the SD card connected during the transfer.

## Debug interfaces

| Device | Common commands |
| --- | --- |
| Handheld USB CDC | `STATUS`, `RADIO_DIAG`, `RADIO_CONFIG`, `UPDATE STATUS`, `USB SD STATUS` |
| Companion UART1, 115200 8N1 | `STATUS`, `PING`, `ARM`, `PLAY`, `STOP`, `TONE`, `CONFIG`, `VOLUME 50`, `SEND`, `SENDOTA` |

The companion's physical keys can substitute for some touch controls. KEY0 sends a test message, KEY1 arms or cancels reception, KEY2 plays or stops a recording, and WK_UP plays a local test tone. After using USB SD access, return the card to the firmware before trying to transfer or play a file.
