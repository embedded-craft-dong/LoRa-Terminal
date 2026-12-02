# 系统架构

中文 · [English](ARCHITECTURE.en.md) · [返回 README](../README.md)

## 两块板的分工

```text
主终端 STM32F427                              普中 STM32F407
LVGL / USB CDC / 本地应用                      LCD / 触摸 / UART1 控制台
         │                                             │
链路任务 + SD 存储服务                         主循环 + SD 文件状态机
         │                                             │
USART3 PD8 / PD9 ── E32  ··· 无线 ···  E32 ── USART3 PB10 / PB11
```

主终端使用 FreeRTOS。UI 提交操作请求，链路任务负责无线状态和数据帧，存储服务负责文件访问，音频任务协调录音、WAV 和音乐。USB 将 SD 卡交给电脑时，板端文件操作暂停，直到卡交还固件。

普中板使用主循环推进无线配置、文件收发、回放和界面。串口接收中断缓冲数据，主循环取出后验证帧并处理。没有可用 SD 卡时，普中接收短文件可退到 RAM，断电会丢失，且文件大小受缓存限制。

## 无线协议

两端通过 [E32 配置状态机](../Shared/LoRa/e32_config.c)切到配置模式、读取参数、临时写入并读回，然后回到透明传输。项目配置为 UART 9600 8N1、空速 19.2 kbps、信道 `0x17`。这些设置同时影响两端互通。

| 用途 | 帧类型 | 算法与确认 |
| --- | --- | --- |
| 短消息 | `0x01`、`0x02` | 数据与 ACK，经公共帧解析器校验 |
| WAV 文件 | `0x10`–`0x13` | 元数据、数据、结束和 ACK |
| 固件包 | `0x20`–`0x23` | 独立帧类型，交给主终端升级接收链路 |

文件每块最多 40 字节。序号、会话 ID 和偏移用于关联回执，超时重发同一块。接收端按偏移处理重复块，最终检查整文件 CRC32。CRC32 用于发现传输错误，固件真实性由[签名校验](OTA.md)确认。无线文件传输是半双工，验收时一次只启动一个方向。

## 主终端电源

```text
Type-C 5 V / 电池 → BQ24074 → VSYS → Q1 → VSYS_SW
                                               ├─ U3 → 3.3 V → STM32、SD、ESP32
                                               ├─ U4 → 外设 5 V → 屏幕、E32、功放
                                               └─ U10 → 马达 3.0 V
```

按下 SW1 时 Q1 接通。STM32 启动后通过 PE9 控制电源保持，PE15 控制外设 5 V 升压。调试接口 J1 的 3.3 V 和 LoRa 接口 J3 的外设 5 V 是不同的电源轨。

## 源码入口

| 目录 | 职责 |
| --- | --- |
| [Application/Presentation](../Application/Presentation) | LVGL 页面与用户操作 |
| [Application/Services](../Application/Services) | 音频、存储、无线链路和更新流程 |
| [Application/Domain](../Application/Domain) | 公共无线帧、WAV 解析及可独立测试的逻辑 |
| [Platform/STM32](../Platform/STM32) | 外设适配、DMA、USB 和电源控制 |
| [Receiver_F407](../Receiver_F407) | 普中板固件与主机验证 |
| [Bootloader](../Bootloader)、[Build/Linker](../Build/Linker) | 启动、自锁保持及 A/B 布局 |
