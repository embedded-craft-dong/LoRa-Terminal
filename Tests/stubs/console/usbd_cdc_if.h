/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/console/usbd_cdc_if.h
 * ZH: usbd_cdc_if 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for usbd_cdc_if.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef CONSOLE_USB_STUB
#define CONSOLE_USB_STUB
#include <stdint.h>
#define USBD_OK 0U
#define USBD_STATE_CONFIGURED 3U
typedef struct {uint32_t TxState;} USBD_CDC_HandleTypeDef;
typedef struct {unsigned dev_state;void *pClassData;} USBD_HandleTypeDef;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_cdc_if 主机测试替身/断言中的辅助函数 CDC_Transmit_FS；具体数据流见下面的调用和返回分支。
 * EN: Helper CDC_Transmit_FS in Host test fixtures and assertions for usbd_cdc_if; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint8_t CDC_Transmit_FS(uint8_t*,uint16_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_cdc_if 主机测试替身/断言：取得（__get_PRIMASK）。
 * EN: Host test fixtures and assertions for usbd_cdc_if: get (__get_PRIMASK).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t __get_PRIMASK(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_cdc_if 主机测试替身/断言中的辅助函数 __disable_irq；具体数据流见下面的调用和返回分支。
 * EN: Helper __disable_irq in Host test fixtures and assertions for usbd_cdc_if; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void __disable_irq(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_cdc_if 主机测试替身/断言：设置（__set_PRIMASK）。
 * EN: Host test fixtures and assertions for usbd_cdc_if: set (__set_PRIMASK).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void __set_PRIMASK(uint32_t);
#define __DMB() ((void)0)
#endif
