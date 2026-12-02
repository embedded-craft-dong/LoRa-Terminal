/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_power_stm32.c
 * ZH: 活动、AOD、STOP和关机协调。用epoch和确认位图等待资源拥有者停稳；外接电源不自动休眠。
 * EN: Active, AOD, STOP and shutdown coordination.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_power_port.h"
#include "app_platform.h"
#include "main.h"
#include "rtc.h"
#include "ili9341_dma.h"
#include "app_display.h"
#include "usb_device.h"
#include "usbd_core.h"
#include "FreeRTOS.h"
#include "task.h"
extern USBD_HandleTypeDef hUsbDeviceFS;     //USB 设备对象
static volatile bool s_user_wake;           //记录是否发生了用户唤醒事件
static bool s_usb_stopped;                  //记录 USB 是否已经被本模块成功停止
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 HAL_GPIO_EXTI_Callback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_GPIO_EXTI_Callback in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t pin
 * 返回类型 / Return type: void
 */
void HAL_GPIO_EXTI_Callback(uint16_t pin)   //只记下唤醒事件
{
    if (pin == POWER_KEY_Pin || pin == TOUCH_INT_Pin)   //如果中断来自 电源键 | 触摸中断引脚
        s_user_wake = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_port_radio_sleep；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_radio_sleep in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 参数 / Parameters: bool sleep
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: HAL_GPIO_WritePin
 */
void app_power_port_radio_sleep(bool sleep) //控制无线模块的模式引脚
{
    HAL_GPIO_WritePin(LORA_M0_GPIO_Port, LORA_M0_Pin, sleep ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LORA_M1_GPIO_Port, LORA_M1_Pin, sleep ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_port_usb；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_usb in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 参数 / Parameters: bool enabled
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: USBD_Stop, USBD_Start, app_platform_fault
 */
void app_power_port_usb(bool enabled)   //停止和恢复 USB
{
    /* 插电时只是关屏待机：USB枚举也是500mA供电许可，不能主动撤销。 */
    if (!enabled && app_platform_external_power())
    {
        s_user_wake = false; /* 每次开始待机时丢弃上一次按键/触摸边沿。 */
        return;
    }
    if (!enabled && !s_usb_stopped)     //如果要求关闭，并且还没成功关闭：
        s_usb_stopped = USBD_Stop(&hUsbDeviceFS) == USBD_OK;        //先调用停止函数，再比较返回值。
    else if (enabled && s_usb_stopped)  //如果要求开启，而且之前确实停过：
    {
        if (USBD_Start(&hUsbDeviceFS) != USBD_OK)   //启动失败则进入故障处理。
            app_platform_fault(0x7001U);
        s_usb_stopped = false;  //避免重复对一个已经工作的 USB 执行恢复操作。
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_port_display；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_display in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 参数 / Parameters: bool sleep
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_display_wait, LCD_SetSleep
 */
bool app_power_port_display(bool sleep)     //让屏幕进入或退出睡眠
{
    app_display_wait(); //先等待显示传输完成。
    return LCD_SetSleep(sleep ? 1U : 0U) == HAL_OK; //把布尔值转换成驱动需要的参数，再把驱动执行结果转换成成功或失败。
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调：判断空闲状态（app_power_port_idle）。
 * EN: Active, AOD, STOP and shutdown coordination: check idle state (app_power_port_idle).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __DSB, __WFI
 */
void app_power_port_idle(void)  //普通空闲时让 CPU 等待中断
{
    __DSB();    //第一条是数据同步屏障，让之前需要完成的显式内存访问完成，再执行后续操作。
    __WFI();    //等待中断 不用一直空转执行无意义的指令。
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调：判断空闲状态（vApplicationIdleHook）。
 * EN: Active, AOD, STOP and shutdown coordination: check idle state (vApplicationIdleHook).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_power_port_idle
 */
//接着，FreeRTOS 的空闲钩子调用这个接口： 普通空闲时让 CPU 等待中断
void vApplicationIdleHook(void)
{
    app_power_port_idle();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 rtc_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper rtc_ms in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: HAL_RTC_GetTime, HAL_RTC_GetDate
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
//为什么要自己读取 RTC 毫秒数？休眠时，平时使用的系统节拍会暂停 所以需要一个在 STOP 期间还能计时的来源，来回答刚刚睡了多久
static uint32_t rtc_ms(void)
{
    RTC_TimeTypeDef t;
    RTC_DateTypeDef d;
    //准备接收时间和日期
    (void)HAL_RTC_GetTime(&hrtc, &t, RTC_FORMAT_BIN);
    (void)HAL_RTC_GetDate(&hrtc, &d, RTC_FORMAT_BIN);//HAL RTC 驱动说明明确说明：读取时间后还要读取日期，以解锁日历影子寄存器，保证后续读取一致性。
    return ((uint32_t)t.Hours * 3600U + t.Minutes * 60U + t.Seconds) * 1000U +  /*小时换成秒+ 分钟换成秒+ 当前秒数 最后整体换成毫秒*/
           ((t.SecondFraction - t.SubSeconds) * 1000U) / (t.SecondFraction + 1U);//再加上不足一秒的部分：
           //RTC 的子秒计数是倒着数的，所以要用“上限减去当前值”来得到已过去的部分。
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 restore_clocks；具体数据流见下面的调用和返回分支。
 * EN: Helper restore_clocks in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t enabled, uint32_t source
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_fault
 */
/*CPU 重新开始执行，不代表原来使用的高速时钟配置已经完整恢复。
所以这里要把原来开启的振荡器和 PLL 重新启动，并切回原来的系统时钟源。*/
static void restore_clocks(uint32_t enabled, uint32_t source)   //参数：保存睡前时钟控制寄存器的值，用来知道哪些时钟原来开着  保存睡前系统时钟源选择。
{
    uint32_t limit;     
    /* HAL timeouts cannot run while ticks are suspended. All waits are bounded. */
    if (enabled & RCC_CR_HSEON) //恢复外部高速时钟
    {
        RCC->CR |= RCC_CR_HSEON;        //检查睡前记录中，HSE 开启这一位是不是 1 把开启 HSE 的位设为 1，同时保留其他位。
        limit = 3000000U;           //准备最多等待的循环次数。
        while (!(RCC->CR & RCC_CR_HSERDY) && --limit)       //HSE 还没准备好。  剩余次数还没用尽。
        {
        }
        if (!limit)
            app_platform_fault(0x7002U);        //次数用完，报告启动时钟失败
    }
    if (enabled & RCC_CR_PLLON)     //恢复主 PLL
    {   //后面的主 PLL 分支做同样的四件事：检查睡前是否开启 重新开启  等待开启完成  次数用尽则报告启动时钟失败 
        RCC->CR |= RCC_CR_PLLON;
        limit = 3000000U;
        while (!(RCC->CR & RCC_CR_PLLRDY) && --limit)
        {
        }
        if (!limit)
            app_platform_fault(0x7003U);
    }
    //切回原系统时钟源：保留其他设置  清掉“系统时钟选择”对应的几个位  填入睡前保存的选择值
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | source;
    limit = 3000000U;
    while ((RCC->CFGR & RCC_CFGR_SWS) != (source << 2U) && --limit)//检查硬件报告的“当前实际时钟源”，是否已经切换到目标来源
    {           //把睡前开启的辅助 PLL 恢复开启，然后等待对应就绪标志。
    }
    if (!limit)
        app_platform_fault(0x7004U);
    RCC->CR |= enabled & (RCC_CR_PLLI2SON | RCC_CR_PLLSAION);
    limit = 3000000U;
    while ((((enabled & RCC_CR_PLLI2SON) && !(RCC->CR & RCC_CR_PLLI2SRDY)) ||
            ((enabled & RCC_CR_PLLSAION) && !(RCC->CR & RCC_CR_PLLSAIRDY))) &&
           --limit)
    {
    }
    if (!limit)
        app_platform_fault(0x7005U);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调：请求停止（app_power_port_stop）。
 * EN: Active, AOD, STOP and shutdown coordination: request stop (app_power_port_stop).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_platform_external_power, app_platform_key_pressed, HAL_GPIO_ReadPin, rtc_ms, vTaskSuspendAll, __get_PRIMASK, __disable_irq, HAL_SuspendTick, HAL_PWR_EnterSTOPMode, restore_clocks ...
 */
bool app_power_port_stop(void)  // 真正进入 STOP 的完整过程
{   //准备变量，检查是否已经有唤醒条件
    /*变量	                用途
    before	            睡前 RTC 时间
    after	            醒后 RTC 时间
    elapsed	            经过的毫秒数
    mask	            原来的中断屏蔽状态
    tick_ctrl	        原来的 SysTick 控制值
    enabled	            睡前时钟开启状态
    source	            睡前系统时钟源*/
    uint32_t before, after, elapsed, mask, tick_ctrl, enabled, source;
    bool external = app_platform_external_power(), wake; //记录进入前有没有外接电源，后面用来比较是否发生变化。
    /* USB需要连续48MHz时钟；插电待机保持调度，由监督任务正常延时。
     * SW1边沿锁存可保留短按，电池供电才进入下面的真正STOP。 */
    if (external)
        return s_user_wake || app_platform_key_pressed(0U);
    if (app_platform_key_pressed(0U) || //如果电源键已经按着，或者触摸中断引脚已经处于有效低电平 不再进入 STOP，直接告诉上层应该恢复 ACTIVE
        HAL_GPIO_ReadPin(TOUCH_INT_GPIO_Port, TOUCH_INT_Pin) == GPIO_PIN_RESET)
        return true;    //所以此函数返回 true，不是“已经成功睡了一次
    //保存睡前信息 清除旧的用户唤醒标志。记录睡前时间 保存时钟控制状态 保存系统时钟选择
    s_user_wake = false;
    before = rtc_ms();
    enabled = RCC->CR;
    source = RCC->CFGR & RCC_CFGR_SW;
    /* RTC wake remains at one second, below the running IWDG timeout. Each return
     * lets every parked task report progress before the supervisor feeds it. */
    vTaskSuspendAll();      //暂停调度，屏蔽中断处理，暂停节拍  暂停调度，不等于关闭中断。
    mask = __get_PRIMASK();     //先保存原来的中断屏蔽状态，再屏蔽可屏蔽中断。这不包括 NMI 等不可屏蔽异常。
    __disable_irq();
    //接着保存并暂停 SysTick：
    tick_ctrl = SysTick->CTRL;
    SysTick->CTRL = 0U;
    HAL_SuspendTick();  //然后暂停 HAL 的节拍： 操作系统节拍和 HAL 时间基准需要分别处理，不能只关一个就认为所有时间计数都停了。
    if (!s_user_wake && !app_platform_key_pressed(0U))  //执行 STOP   再确认没有用户唤醒标志，而且电源键没按下，然后配置并进入 STOP。
        HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);//STOP 中使用低功耗调压器模式  使用 WFI 指令进入等待
    /*屏蔽中断处理和硬件唤醒条件不是一回事。符合条件的中断事件可以让内核退出等待，但中断服务程序会等到解除屏蔽后再执行。*///这里的目的就是：先恢复时钟，再允许普通中断处理继续。
    //醒来后先恢复时钟：
    restore_clocks(enabled, source);        //恢复硬件时钟
    SystemCoreClockUpdate();                //更新软件中保存的核心时钟频率信息
    after = rtc_ms();                       //计算刚才经过的时间
    elapsed = after >= before ? after - before : 86400000U - before + after;    //没有跨午夜，直接相减。如果跨过午夜，当前“当天毫秒数”会比之前小，所以要加上一天的长度。
    if (elapsed > 2000U)    //这里限制的是单次这段 STOP 过程经过的时间，不是说设备总共只能休眠两秒。
        app_platform_fault(0x7006U);    //项目的 RTC 配置使用周期唤醒；代码设计预期大约每秒返回一次，以配合任务健康检查和看门狗。如果超过两秒，说明有问题，报告故障。
    uwTick += elapsed;          //补回暂停期间的时间
    //给 HAL 毫秒计数补上暂停期间经过的时间：
    SysTick->VAL = 0U;          //清理 SysTick 当前计数，再恢复原控制配置。
    SysTick->CTRL = tick_ctrl;
    HAL_ResumeTick();       //恢复 HAL 节拍
    __set_PRIMASK(mask);    //恢复进入前的中断屏蔽状态，而不是无条件把所有中断打开。
    (void)xTaskResumeAll();//恢复任务调度。
    if (elapsed)        //如果确实经过了一段时间，就把这段毫秒数换成操作系统 tick，补回 FreeRTOS 的时间进度。
        (void)xTaskCatchUpTicks(pdMS_TO_TICKS(elapsed));
    //决定要不要恢复正常业务  三个条件任意成立，就要求上层恢复 ACTIVE：发生用户唤醒事件 电源键处于按下状态 外接电源状态与进入前不同
    wake = s_user_wake || app_platform_key_pressed(0U) || app_platform_external_power() != external;
    return wake;
    //单纯 RTC 周期唤醒，没有直接列在这里。
    /*RTC 让 CPU 暂时醒来
        ↓
    执行恢复和维护工作
        ↓
    没有用户操作、没有电源变化
        ↓
    返回 false
        ↓
    逻辑模式仍然是 STOP
        ↓
    后续再次进入 STOP*/
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_port_latch；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_latch in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 参数 / Parameters: bool enabled
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: HAL_GPIO_WritePin
 */
void app_power_port_latch(bool enabled)     //控制供电保持引脚  开启：拉高供电保持引脚。
{
    HAL_GPIO_WritePin(POWER_HOLD_GPIO_Port, POWER_HOLD_Pin,
                      enabled ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
/*实际运行过程是：
电源监督逻辑发现满足自动休眠条件。
发布 STOP 请求，增加轮次编号，清空确认记录。
各任务读取到请求，完成各自的收尾，然后提交本轮确认。
确认位凑齐为 111111。
监督逻辑持锁复查状态，调用平台 STOP 接口。
平台保存状态、暂停调度和节拍、进入 STOP。
RTC 周期唤醒时，恢复时钟、补时间，但不一定恢复 ACTIVE。
用户按键或触摸后，平台报告应恢复正常工作。
服务改回 ACTIVE，各任务再恢复自己的业务。

模式改变，是发布请求，不代表硬件已经完成动作。
确认位记录“谁准备好了”，轮次编号保证确认没有过期。
服务层协调各任务，平台层执行硬件动作。
CPU 被周期唤醒，不一定意味着整机退出休眠。
*/
