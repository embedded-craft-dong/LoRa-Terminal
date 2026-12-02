/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_update_key.h
 * ZH: update_key 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for update_key.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
/* Test-only public key, generated from a deterministic fixture seed at runtime.
 * Never included by a target build. No production private keys are required. */
#include <stdint.h>
extern uint8_t update_public_key[32];
