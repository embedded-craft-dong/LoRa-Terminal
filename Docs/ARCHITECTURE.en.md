# Architecture

[中文](ARCHITECTURE.md) · English · [Back to README](../README.en.md)

## Board roles

```text
STM32F427 handheld                          STM32F407 companion
LVGL / USB CDC / local apps                  LCD / touch / UART1 console
         │                                             │
Link task + SD storage service               Main loop + SD file state machine
         │                                             │
USART3 PD8 / PD9 ── E32  ··· radio ···  E32 ── USART3 PB10 / PB11
```

The handheld uses FreeRTOS. The UI submits requests, the link task owns the radio state and frames, the storage service owns file access, and the audio task coordinates recording, WAV playback, and music. While the computer owns the SD card through USB, local file operations wait until the card is returned to the firmware.

The companion main loop advances radio configuration, file transfer, playback, and UI updates. An interrupt buffers UART input. The main loop drains the buffer and validates incoming frames. If SD storage is unavailable, the companion can receive a short file in RAM. The buffer limits its size, and the file is lost when power is removed.

## Radio protocol

Both ends use the [E32 configuration state machine](../Shared/LoRa/e32_config.c) to enter configuration mode, read parameters, write temporary settings, read them back, and return to transparent mode. The project uses UART 9600 8N1, a 19.2 kbps air rate, and channel `0x17`. Both modules need matching link settings.

| Purpose | Frame types | Data and acknowledgement |
| --- | --- | --- |
| Short text | `0x01`, `0x02` | Message and ACK through the common frame parser |
| WAV file | `0x10`–`0x13` | Metadata, data, end, and ACK |
| Firmware package | `0x20`–`0x23` | Separate frame types handled by the handheld update receiver |

Each file chunk carries up to 40 bytes. The sequence number, session ID, and offset associate an ACK with a chunk. On timeout, the sender retries the same chunk. The receiver handles duplicates by offset and checks the completed file's CRC32. CRC32 detects transfer errors. A [signature check](OTA.en.md) authenticates the firmware. File transfer is half duplex, so start one direction at a time during acceptance.

## Handheld power

```text
Type-C 5 V / battery → BQ24074 → VSYS → Q1 → VSYS_SW
                                                ├─ U3 → 3.3 V → STM32, SD, ESP32
                                                ├─ U4 → peripheral 5 V → LCD, E32, amplifier
                                                └─ U10 → 3.0 V motor supply
```

Pressing SW1 turns Q1 on. After startup, PE9 holds system power and PE15 enables the peripheral 5 V boost. The 3.3 V pin on SWD header J1 and the peripheral 5 V pin on LoRa header J3 are separate rails.

## Source map

| Directory | Responsibility |
| --- | --- |
| [Application/Presentation](../Application/Presentation) | LVGL views and user actions |
| [Application/Services](../Application/Services) | Audio, storage, radio link, and updates |
| [Application/Domain](../Application/Domain) | Shared radio framing, WAV parsing, and host-testable logic |
| [Platform/STM32](../Platform/STM32) | Peripheral adapters, DMA, USB, and power |
| [Receiver_F407](../Receiver_F407) | Companion firmware and host validation |
| [Bootloader](../Bootloader), [Build/Linker](../Build/Linker) | Startup, power hold, and A/B layout |
