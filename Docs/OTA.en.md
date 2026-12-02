# SD updates and LoRa OTA

[中文](OTA.md) · English · [Back to README](../README.en.md)

## Target and image layout

This OTA path updates the **STM32F427 handheld**. In the LoRa workflow the Puzhong STM32F407 reads the package from its own SD card and sends it.

| Handheld region | Application entry |
| --- | --- |
| Development and standalone debug image | `0x08000000` |
| Slot A application | `0x08020000` |
| Slot B application | `0x08120000` |

The applications are linked separately for the two slots. A signed package carries metadata including target board, version, and slot. The installer verifies target compatibility, image integrity, and signature before writing the inactive slot. After restart, check the running version, slot, and confirmation status. The older slot is retained for rollback.

## Build and inspect a package

1. Record the running version, active slot, and confirmation status on the handheld update page or with `UPDATE STATUS`.
2. Build with the matching source and toolchain. The `prepare` command in [prepare_sd_update.py](../Tools/prepare_sd_update.py) verifies the development HEX, relinks for the inactive slot, and signs the result. Inspect options and package metadata with:
   ```text
   python Tools/prepare_sd_update.py prepare --help
   python Tools/release_tool.py inspect path/to/update.ltu
   ```
3. For an existing unit, use the signing key that corresponds to the bootloader's trusted public key. Configure signing materials locally. The metadata inspection helps detect an incorrect version or slot. The final decision comes from the hardware's validation result.

## Update from SD

Place the checked package at the root of the handheld SD card as `update.ltu`. If you copied it over USB, return the SD card to the firmware. In **Updates**, check the package and install it once verification succeeds. Restart normally, confirm the version and slot, and smoke-test the main features.

## Transfer a package over LoRa

1. Put the package at the root of the **Puzhong board's** SD card as `UPDATE.LTU`.
2. On the handheld, open **Updates** and arm **LoRa update reception (5 minutes)**.
3. Send `SENDOTA` through the companion UART1 console. Keep both boards powered and monitor send and receive progress.
4. When the handheld has the complete package, check its verification result and follow the install prompt. Restart normally and check the version, slot, and `CONFIRMED` in `UPDATE STATUS`.

The five-minute window applies while waiting for the transfer to start. Signature verification, installation, and confirmed boot still require an end-to-end hardware run over LoRa. A companion-to-handheld WAV test yielded approximately **134 B/s** of effective payload. An 896 KB package would take about **112 minutes** to transfer at that rate. Radio conditions and retries affect the actual duration.
