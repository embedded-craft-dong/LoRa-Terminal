/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/i2c/i2c.h
 * ZH: i2c 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for i2c.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "stm32f4xx_hal.h"
extern I2C_HandleTypeDef hi2c1,hi2c2;
