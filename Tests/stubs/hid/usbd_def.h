/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/hid/usbd_def.h
 * ZH: usbd_def 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for usbd_def.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef USB_HOST_STUB
#define USB_HOST_STUB
#include <stdint.h>
#include <stddef.h>
#define USBD_OK 0
#define USBD_FAIL 2
#define USBD_EP_TYPE_INTR 3
#define USBD_STATE_CONFIGURED 3
#define USB_REQ_RECIPIENT_INTERFACE 1
#define USB_REQ_RECIPIENT_ENDPOINT 2
#define USB_REQ_TYPE_MASK 0x60
#define USB_REQ_TYPE_CLASS 0x20
#define USB_REQ_TYPE_STANDARD 0
#define USB_REQ_GET_STATUS 0
#define USB_REQ_GET_DESCRIPTOR 6
#define USB_REQ_GET_INTERFACE 10
#define USB_REQ_SET_INTERFACE 11
#define MIN(a,b) ((a)<(b)?(a):(b))
typedef struct {uint8_t is_used;} Endpoint;
typedef struct {uint8_t *(*GetDeviceDescriptor)(unsigned,uint16_t*);} USBD_DescriptorsTypeDef;
typedef struct {uint8_t dev_state;Endpoint ep_in[4];void *pData;USBD_DescriptorsTypeDef *pDesc;} USBD_HandleTypeDef;
typedef unsigned USBD_StatusTypeDef;
typedef struct {unsigned unused;} PCD_HandleTypeDef;
#define USBD_SPEED_FULL 1U
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_def 主机测试替身/断言：设置（HAL_PCDEx_SetRxFiFo）。
 * EN: Host test fixtures and assertions for usbd_def: set (HAL_PCDEx_SetRxFiFo).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void HAL_PCDEx_SetRxFiFo(PCD_HandleTypeDef*,unsigned);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_def 主机测试替身/断言：设置（HAL_PCDEx_SetTxFiFo）。
 * EN: Host test fixtures and assertions for usbd_def: set (HAL_PCDEx_SetTxFiFo).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void HAL_PCDEx_SetTxFiFo(PCD_HandleTypeDef*,unsigned,unsigned);
typedef struct {uint8_t bmRequest,bRequest;uint16_t wValue,wIndex,wLength;} USBD_SetupReqTypedef;
typedef struct {
 uint8_t (*Init)(USBD_HandleTypeDef*,uint8_t),(*DeInit)(USBD_HandleTypeDef*,uint8_t);
 uint8_t (*Setup)(USBD_HandleTypeDef*,USBD_SetupReqTypedef*);
 uint8_t (*EP0_TxSent)(USBD_HandleTypeDef*),(*EP0_RxReady)(USBD_HandleTypeDef*);
 uint8_t (*DataIn)(USBD_HandleTypeDef*,uint8_t),(*DataOut)(USBD_HandleTypeDef*,uint8_t);
 void *SOF,*IsoINIncomplete,*IsoOUTIncomplete;
 uint8_t *(*GetHSConfigDescriptor)(uint16_t*),*(*GetFSConfigDescriptor)(uint16_t*),*(*GetOtherSpeedConfigDescriptor)(uint16_t*),*(*GetDeviceQualifierDescriptor)(uint16_t*);
} USBD_ClassTypeDef;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_def 主机测试替身/断言：打开（USBD_LL_OpenEP）。
 * EN: Host test fixtures and assertions for usbd_def: open (USBD_LL_OpenEP).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint8_t USBD_LL_OpenEP(USBD_HandleTypeDef*,uint8_t,uint8_t,uint16_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_def 主机测试替身/断言：关闭/释放（USBD_LL_CloseEP）。
 * EN: Host test fixtures and assertions for usbd_def: close/release (USBD_LL_CloseEP).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint8_t USBD_LL_CloseEP(USBD_HandleTypeDef*,uint8_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_def 主机测试替身/断言中的辅助函数 USBD_LL_Transmit；具体数据流见下面的调用和返回分支。
 * EN: Helper USBD_LL_Transmit in Host test fixtures and assertions for usbd_def; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint8_t USBD_LL_Transmit(USBD_HandleTypeDef*,uint8_t,uint8_t*,uint16_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_def 主机测试替身/断言：取得（__get_PRIMASK）。
 * EN: Host test fixtures and assertions for usbd_def: get (__get_PRIMASK).
 * 返回类型 / Return type: inline uint32_t
 */
static inline uint32_t __get_PRIMASK(void){return 0;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_def 主机测试替身/断言中的辅助函数 __disable_irq；具体数据流见下面的调用和返回分支。
 * EN: Helper __disable_irq in Host test fixtures and assertions for usbd_def; see calls and return branches for its data flow.
 * 返回类型 / Return type: inline void
 */
static inline void __disable_irq(void){}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_def 主机测试替身/断言：设置（__set_PRIMASK）。
 * EN: Host test fixtures and assertions for usbd_def: set (__set_PRIMASK).
 * 参数 / Parameters: uint32_t n
 * 返回类型 / Return type: inline void
 */
static inline void __set_PRIMASK(uint32_t n){(void)n;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usbd_def 主机测试替身/断言中的辅助函数 USBD_RegisterClass；具体数据流见下面的调用和返回分支。
 * EN: Helper USBD_RegisterClass in Host test fixtures and assertions for usbd_def; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
USBD_StatusTypeDef USBD_RegisterClass(USBD_HandleTypeDef*,USBD_ClassTypeDef*);
#endif
