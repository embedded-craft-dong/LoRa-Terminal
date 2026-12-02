LoRa SD 升级工作台 — 2026-11-01

推荐入口：Build/UpgradeStudio/LoRa_Upgrade_Studio.exe，双击即可打开中文图形界面。
便携包：Build/UpgradeStudio/LoRa_Upgrade_Studio_Portable.zip，解压后也可放进SD根目录。
完整说明：Build/UpgradeStudio/使用说明.html；EXE的“设置与帮助”中也可打开。

操作步骤
1. 在Keil保存并Rebuild本工程，选择新生成的MDK-ARM/Lora_terminal/Lora_terminal.hex。
2. 填写板子更新页的当前版本、当前分区；USB已连接时也可点击“读取主板”。
3. 点击“制作升级包”。无需连接板子，也无需单独安装Python。
4. 成功后进入“校验与写入”；插入SD卡/将SD交给电脑，刷新并选择正确FAT32盘，写入并读回校验。
5. Windows安全弹出后，在板子更新页检查、安装；保持供电并重新启动。

程序内置运行环境，但HEX制包仍依赖本机完整工程、Keil ARMCC、GCC与原有签名私钥。
只校验已有LTU不依赖编译环境。不能把普通HEX改扩展名当升级包，也不能搬移机器码代替重链接。
签名私钥留在电脑，EXE和便携包只包含公开校验密钥。
旧包备份和完整日志保存在电脑Build/SdUpgrades；其他SD文件不改。
新版不自动安装、不复位、不操作ST-Link或选项字节。

旧版兼容
MAKE_UPDATE.cmd、UpgradeTools/Prepare-Update.ps1继续保留；若同目录有新版EXE，CMD优先打开图形界面。
旧命令行脚本仍使用UpgradeTools/config.json里的Python路径。2026-10-30旧说明已备份到Diagnostics/SdUpgradeStudio_20261101/originals。

本轮板子与SD未连接，没有向实体SD复制新版工具或安装固件。便携ZIP已准备好，接回后自行复制即可。
