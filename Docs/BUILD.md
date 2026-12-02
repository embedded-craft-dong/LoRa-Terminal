# 构建与验证

目标构建使用 Keil MDK 和 ARMCC5。主机验证使用 Python 3 与 GCC。脚本默认路径见各构建文件，移植时按本地环境调整。Keil 中分别打开主终端及普中板工程即可查看对应的源码和链接配置。

- 主终端界面测试运行 `python Tools/test_ui.py`。
- 普中板配置、协议、存储、界面和播放器测试运行 `python Receiver_F407/Tools/test_virtual.py`。
- 普中板构建运行 `python Receiver_F407/Tools/build.py`。该脚本校验 HEX 与 BIN 的一致性。
- 串口脚本依赖 pyserial。多设备环境可设置 `LORA_BOARD_SERIAL` 指定序列号。SD 升级工具通过 `Tools/SdCardUpgrade/UpgradeTools/config.example.json` 配置本机路径。
- `python Tools/prepare_sd.py` 在工程内准备 SD 字库文件。使用前将字库复制到卡上的 `fonts` 目录。

## E32 接线

先断电，按信号和编号接线。接好天线后再上电。表中的 J3 指主终端 LoRa 接口，和普中板电源 J3 是两个不同的接口。

| E32-433T20D | 主终端 J3 | 普中 F407 |
| --- | --- | --- |
| 1 M0 | 7 | PF3，P1-14 |
| 2 M1 | 6 | PF4，P1-13 |
| 3 RXD | 5 | PB10，P1-53 |
| 4 TXD | 4 | PB11，P2-54 |
| 5 AUX | 3 | PF5，P1-16 |
| 6 VCC | 2 | 5 V，普中 J3-6 |
| 7 GND | 1 | GND，普中 J3-5 |

主终端 J3 与 E32 的针序相反。普中板取下 P10 跳线以隔离板载串口外设。两块板分别供电。

普中固件的 UART1 控制台使用 115200 8N1。`SEND` 发送 SD 卡根目录的 `SEND.WAV`，`SENDOTA` 发送根目录的 `UPDATE.LTU`，主终端须先打开相应接收窗口。

实板已验证双向文字和 ACK，以及双向 WAV 文件传输。接收端完成 CRC 与 SD 卡提交后才确认结束。LoRa 语音是收完文件再播放。完整 LoRa OTA 的验签、安装、启动确认仍待实板验证。
