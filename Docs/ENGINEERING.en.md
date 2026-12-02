# Engineering notes and troubleshooting

[中文](ENGINEERING.md) · English · [Back to README](../README.en.md)

## E32 local configuration timeout

The handheld issued a parameter query and received no reply. The companion could read its own **E32** parameters. After the modules were swapped, the failure stayed on the handheld. Correcting the reversed pin order between handheld J3 and the E32 restored configuration on both boards.

Check **M0, M1, AUX, TX, RX, VCC, and GND** against the [wiring table](USAGE.en.md). An internal weak pull-up can make a floating AUX input read high. Compare against a known-good connection or observe the signal itself. Once local configuration is ready, use short messages and acknowledgements to verify the radio link.

## File transfer, CRC, and playback

Use a short WAV to check packet exchange, CRC, SD commit, and playback. Then read a longer file back from the receiving SD card and compare it with the source. One direction was tested with a 4,044-byte file with matching CRC and successful SD commit. The reverse test delivered a 54,752-byte file byte for byte in about 409 seconds.

After a successful transfer, check that the file format can play on the board. If the received stereo WAV cannot play directly, keep the received original and use a mono PCM16 copy for the onboard playback test. Record firmware playback status and audible output separately.

## Handheld failed to start after speaker playback

After a speaker playback attempt, the screen went black and the handheld USB serial device disappeared. The board still failed to start with peripherals disconnected. The Type-C input stayed close to 5 V, and internal VSYS fell sharply when the power button was held. With power disconnected, C23 and C24 on `VSYS_SW` both measured close to the resistance of the shorted meter leads. The 3.3 V, peripheral 5 V, and motor 3.0 V outputs did not show the same low resistance on the selected range.

This narrowed the investigation to the shared rail downstream of Q1. The failed component remains unconfirmed. Leave the unit unpowered before isolating branches. The peripheral 5 V header is a supply output and the debug header is on the 3.3 V rail. Follow the [power topology](ARCHITECTURE.en.md) when isolating and retesting the affected branch.
