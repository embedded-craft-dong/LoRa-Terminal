/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_logic.h
 * ZH: 定时器触发GPIO逻辑采样。临时借用DMA通道后必须在成功和失败路径都恢复原外设绑定。
 * EN: Timer-triggered GPIO logic capture.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_LOGIC_H
#define APP_LOGIC_H
#include <stdbool.h>
#include <stdint.h>
#define APP_LOGIC_SAMPLES 4096U
/* UI owner only, synchronously borrows LCD TX DMA after waiting for its completion.
 * At 100 kSa/s display refresh pauses for ~41 ms; faster rates shorten this burst.
 * No other owner may start an LCD transaction.
 * On every exit the original DMA configuration is restored before returning. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 定时器触发GPIO逻辑采样中的辅助函数 app_logic_capture；具体数据流见下面的调用和返回分支。
 * EN: Helper app_logic_capture in Timer-triggered GPIO logic capture; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_logic_capture(void);
/* 有界单帧采集；支持100k/1M/2M/4M，连续刷新由UI分帧调度，帧间并非无缝。 */
bool app_logic_capture_at(uint32_t samples_per_second);
uint32_t app_logic_sample_hz(void); /* 最近成功帧的实际采样率，不能用新下拉选项解释旧数据。 */
uint32_t app_logic_sequence(void); /* 仅成功获得新帧时递增；用于识别旧缓存。 */
uint8_t app_logic_levels(void); /* 当前四位电平，只读输入，不启动采集或改变引脚模式。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 定时器触发GPIO逻辑采样中的辅助函数 app_logic_count；具体数据流见下面的调用和返回分支。
 * EN: Helper app_logic_count in Timer-triggered GPIO logic capture; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint16_t app_logic_count(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 定时器触发GPIO逻辑采样：复制（app_logic_copy）。
 * EN: Timer-triggered GPIO logic capture: copy (app_logic_copy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_logic_copy(uint16_t offset, uint16_t count, uint8_t *levels);
#endif
