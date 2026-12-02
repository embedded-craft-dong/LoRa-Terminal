# 构建与测试

中文 · [English](BUILD.en.md) · [返回 README](../README.md)

## 环境

固件使用 Windows 上的 Keil MDK、ARMCC5 和 `fromelf`。多处脚本默认从 `D:/Keil_v5` 调用 Keil。安装位置不同时，调整相应脚本中的路径。Bootloader 脚本可通过 `--toolchain <ARMCC/bin>` 指定编译器目录。

主机测试使用 Python 3 和 GCC，运行前确认 `gcc` 可从 PATH 找到。串口脚本需要 `pyserial`。有多台设备时可设置 `LORA_BOARD_SERIAL`，工具会按该序列号筛选。

## 选择构建目标

从仓库根目录运行以下命令。也可以在 Keil 中直接打开对应工程。

| 目标 | 命令 | 用途 |
| --- | --- | --- |
| STM32F427 开发镜像 | `python Tools/build_firmware.py --rebuild` | 开发调试，链接至 `0x08000000` |
| STM32F407 普中板 | `python Receiver_F407/Tools/build.py` | 配套站固件，脚本对比 HEX、BIN 和向量表 |
| STM32F427 Bootloader | `python Tools/build_bootloader.py` | 面向已有签名信任配置的 A/B 启动流程 |
| STM32F427 A/B 应用 | `python Tools/build_slots.py` | 按两个地址分别链接的未签名镜像 |

普中板输出在 `Receiver_F407/MDK-ARM/Output/`，A/B 应用输出在 `Build/Slots/`。开发 HEX 只适用于开发镜像布局，直接烧到已有 A/B Bootloader 的主终端会覆盖启动区。升级现有设备请按[更新指南](OTA.md)制作对应槽位的签名包。

## 主机测试

```powershell
python Tools/test_host.py
python Tools/test_ui.py
python Receiver_F407/Tools/test_virtual.py
```

主终端测试覆盖服务逻辑与 LVGL 交互。普中板虚拟测试覆盖 E32 配置、无线帧、重发与重复块、FatFS、播放器和触摸界面。编译或主机测试通过后，按[实板流程](USAGE.md)确认接口、电平、无线收发和音频。

## SD 卡和电脑工具

- `python Tools/prepare_sd.py` 生成 SD 字库目录。将生成的 `fonts/` 复制到卡根目录。
- SD 升级辅助脚本的示例配置为 [config.example.json](../Tools/SdCardUpgrade/UpgradeTools/config.example.json)。在本机复制为同目录下的 `config.json`，再填写工程和 Python 路径。
- USB 屏幕工具入口为 [remote_panel.py](../Tools/RemotePanel/remote_panel.py)，可用 `--help` 查看串口、截图和命令选项。
