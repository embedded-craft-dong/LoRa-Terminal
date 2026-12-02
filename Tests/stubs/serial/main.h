/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/serial/main.h
 * ZH: main 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for main.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#define GPIO_PIN_SET 1U
#define GPIO_PIN_RESET 0U
#define LORA_AUX_GPIO_Port 0U
#define LORA_AUX_Pin 0U
#define WIFI_BOOT_GPIO_Port 1U
#define WIFI_BOOT_Pin 1U
#define WIFI_EN_GPIO_Port 1U
#define WIFI_EN_Pin 2U
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: main 主机测试替身/断言：读取（HAL_GPIO_ReadPin）。
 * EN: Host test fixtures and assertions for main: read (HAL_GPIO_ReadPin).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned HAL_GPIO_ReadPin(unsigned port,unsigned pin);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: main 主机测试替身/断言：写入（HAL_GPIO_WritePin）。
 * EN: Host test fixtures and assertions for main: write (HAL_GPIO_WritePin).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void HAL_GPIO_WritePin(unsigned port,unsigned pin,unsigned value);
