# LoRa Terminal

基于 STM32F427 的手持终端与 STM32F407 的 LoRa 配套站。两块板通过 E32 模块交换消息和 WAV 文件。主终端包含 LVGL 界面、SD 卡、USB 调试和签名 A/B 固件更新。

- 主终端 Keil 工程位于 `MDK-ARM/Lora_terminal.uvprojx`。
- 普中板 Keil 工程位于 `Receiver_F407/MDK-ARM/LoRa_Receiver_F407.uvprojx`。
- [构建与实板验证说明](Docs/BUILD.md)包含工具链、接线和验证状态。
- [工程笔记](Docs/ENGINEERING.md)记录了无线和电源排查的可复用结论。

公开版使用通用界面素材。测试文件和设备标识由使用者自行配置。板上 OTA 验签依赖已部署的公钥及对应的签名管理流程。
