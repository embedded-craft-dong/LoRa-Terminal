/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_r565.h
 * ZH: RGB565图片头校验与等比例适配。尺寸与实际文件长度必须一致，防止损坏图片导致越界读取。
 * EN: RGB565 header validation and aspect fitting.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_R565_H /* R565图片解析头的重复包含保护。 */
#define APP_R565_H /* 设置保护宏。 */
#include <stdbool.h> /* 头验证以bool表达成功或失败。 */
#include <stdint.h> /* 像素尺寸使用uint16、文件长度用uint32，头是字节数组。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: RGB565图片头校验与等比例适配中的辅助函数 app_r565_header；具体数据流见下面的调用和返回分支。
 * EN: Helper app_r565_header in RGB565 header validation and aspect fitting; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_r565_header(const uint8_t header[12], uint32_t bytes, uint16_t *width, uint16_t *height); /* 读取至少12字节R565头并结合总文件bytes校验，成功写出原图width/height；不解压也不读取像素区。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: RGB565图片头校验与等比例适配中的辅助函数 app_r565_fit；具体数据流见下面的调用和返回分支。
 * EN: Helper app_r565_fit in RGB565 header validation and aspect fitting; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_r565_fit(uint16_t source_width, uint16_t source_height, uint16_t max_width, /* 输入原图尺寸和目标框宽度，计算保持比例的显示尺寸。 */
                  uint16_t max_height, uint16_t *width, uint16_t *height); /* max_height是框高上限，后两个指针接收结果；本函数只计算尺寸，不做图像缩放采样。 */
#endif /* 结束头保护。 */
