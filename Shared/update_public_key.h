/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Shared/update_public_key.h
 * ZH: 升级签名公钥。这里是可公开的验证密钥，私有签名种子不进入源码分享包。
 * EN: Public update-verification key.
 * 上下文 / Context: Bootloader和应用共用的数据/算法，不能依赖UI对象。 / Bootloader/application shared data and algorithms must not depend on UI objects.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef UPDATE_PUBLIC_KEY_H
#define UPDATE_PUBLIC_KEY_H
#include <stdint.h>
/* Public verification key only. Private seed is excluded from delivery. */
static const uint8_t update_public_key[32] = {0x4C,0xDC,0x2F,0x61,0x7E,0x5D,0xE6,0xD0,0xE3,0xC6,0x5E,0xEC,0x36,0x7B,0xF0,0xF5,0x6B,0xFE,0xAE,0xB5,0x08,0x4E,0xFE,0x22,0x1F,0x48,0x25,0x9D,0x9A,0x71,0x42,0x83};
#endif
