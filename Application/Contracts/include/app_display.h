/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_display.h
 * ZH: 显示刷新适配。DMA完成前像素缓冲仍属于显示传输，不能提前复用。
 * EN: Display-flush adaptation.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_DISPLAY_H
#define APP_DISPLAY_H
#include <stdbool.h>
#include <stdint.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配中的辅助函数 void；具体数据流见下面的调用和返回分支。
 * EN: Helper void in Display-flush adaptation; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
typedef void (*app_display_done_fn)(bool success, void *context);
/** 像素借用到 done 回调；回调在 UI 任务执行。提交失败不会回调。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配中的辅助函数 app_display_flush；具体数据流见下面的调用和返回分支。
 * EN: Helper app_display_flush in Display-flush adaptation; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_display_flush(uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                       const uint16_t *pixels, app_display_done_fn done, void *context);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配中的辅助函数 app_display_process；具体数据流见下面的调用和返回分支。
 * EN: Helper app_display_process in Display-flush adaptation; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_display_process(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配中的辅助函数 app_display_wait；具体数据流见下面的调用和返回分支。
 * EN: Helper app_display_wait in Display-flush adaptation; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_display_wait(void);
bool app_display_read_row(uint16_t y, uint16_t *pixels, uint16_t width);
bool app_display_read_span(uint16_t x,uint16_t y,uint16_t *pixels,uint16_t count);
#endif
