/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/hid/usbd_ctlreq.h
 * ZH: usbd_ctlreq 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for usbd_ctlreq.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "usbd_def.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_ctlreq 主机测试替身/断言：发送/提交（USBD_CtlSendData）。
 * EN: Host test fixtures and assertions for usbd_ctlreq: send/submit (USBD_CtlSendData).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void USBD_CtlSendData(USBD_HandleTypeDef*,uint8_t*,uint16_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_ctlreq 主机测试替身/断言中的辅助函数 USBD_CtlError；具体数据流见下面的调用和返回分支。
 * EN: Helper USBD_CtlError in Host test fixtures and assertions for usbd_ctlreq; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void USBD_CtlError(USBD_HandleTypeDef*,USBD_SetupReqTypedef*);

USBD_StatusTypeDef USBD_CtlPrepareRx(USBD_HandleTypeDef*,uint8_t*,uint16_t);
uint32_t USBD_LL_GetRxDataSize(USBD_HandleTypeDef*,uint8_t);
