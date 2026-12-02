/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_hid.h
 * ZH: USB鼠标键盘报告。按下和释放需要保持顺序；USB发送完成前不能改写报告缓冲。
 * EN: USB mouse/keyboard reports.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_HID_H
#define APP_HID_H
#include <stdint.h>
/* UI任务独占报告生产；失败表示断线/队列忙。按键接口原子入队按下和释放。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_ready；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_ready in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int app_hid_ready(void);
/* 主机LED回报：bit0 Num、bit1 Caps、bit2 Scroll；未收到或断线返回-1，不能猜测电脑状态。 */
int app_hid_leds(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告：轮询推进（app_hid_poll）。
 * EN: USB mouse/keyboard reports: poll/advance (app_hid_poll).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_hid_poll(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_release；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_release in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_hid_release(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_mouse；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_mouse in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int app_hid_mouse(uint8_t buttons, int x, int y, int wheel);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_key；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_key in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int app_hid_key(uint8_t usage);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_chord；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_chord in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int app_hid_chord(uint8_t modifiers, uint8_t usage);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_consumer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_consumer in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int app_hid_consumer(uint16_t usage);
#endif
