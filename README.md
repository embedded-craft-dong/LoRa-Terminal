# LoRa Terminal

中文 · [English](README.en.md)

LoRa Terminal 由一块 STM32F427 手持终端和一块普中 STM32F407 配套站组成。两块板通过 E32-433T20D 交换文本和 WAV 文件。主终端使用 LVGL 界面，配套站提供收发状态、SD 存储和扬声器回放。

| 功能 | 使用方式 | 验证状态 |
| --- | --- | --- |
| 双向文本 | 主终端 LoRa 应用与普中测试消息互发，双方显示接收和确认计数 | 已实测 |
| WAV 文件 | 发送端从 SD 卡或录音记录取文件，接收端完成完整性校验后保存 | 两个方向均已实测。普中板试听已确认 |
| 主终端本地应用 | 音乐、录音、照片、阅读、笔记、计算器、测量、USB 遥控 | 按应用分别验证 |
| SD 更新 | 签名包写入非活动槽，重启后确认运行版本和槽位 | 已实测 |
| LoRa OTA | 无线传输签名包，主终端完成检查和安装 | 完整无线升级尚待实板验收 |

## 实板演示

| 主终端界面（约 30 秒） | 开机流程（约 14 秒） |
| --- | --- |
| [![主终端界面预览](Docs/Media/handheld-ui.jpg)](Docs/Media/handheld-ui.mp4) | [![主终端启动预览](Docs/Media/handheld-startup.jpg)](Docs/Media/handheld-startup.mp4) |
| [观看界面演示](Docs/Media/handheld-ui.mp4)。展示应用列表、触控板、数字键盘、计算器、小游戏和更新页面。 | [观看开机演示](Docs/Media/handheld-startup.mp4)。展示启动进度和进入应用首页。 |

两段均为静音的实板演示。视频中的更新页面展示操作入口，完整 LoRa OTA 的验收状态见[更新指南](Docs/OTA.md)。

## 从哪里开始

1. 查阅[构建指南](Docs/BUILD.md)，选择与你的硬件对应的 Keil 工程。
2. 按[接线和使用指南](Docs/USAGE.md)连接 E32，先验收本地配置和双向消息，再发短 WAV。
3. 需要更新主终端时，先阅读[SD 更新与 LoRa OTA](Docs/OTA.md)，确认版本、槽位和签名信任关系。

| 文档 | 内容 |
| --- | --- |
| [架构](Docs/ARCHITECTURE.md) | 双板分工、任务与存储所有权、无线协议、电源 |
| [构建与测试](Docs/BUILD.md) | 工具链、构建入口、输出文件和主机测试 |
| [接线与使用](Docs/USAGE.md) | 接口针序、串口命令、双向验收 |
| [SD 更新与 LoRa OTA](Docs/OTA.md) | A/B 布局、签名包、安装与验收 |
| [工程笔记](Docs/ENGINEERING.md) | 配置超时、传输验证、回放和供电排障 |

主终端工程为 [Lora_terminal.uvprojx](MDK-ARM/Lora_terminal.uvprojx)，普中板工程为 [LoRa_Receiver_F407.uvprojx](Receiver_F407/MDK-ARM/LoRa_Receiver_F407.uvprojx)。公开版使用通用图像和测试数据，设备序列号与工具路径在本机配置。
