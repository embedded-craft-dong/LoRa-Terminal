/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Shared/product_watchdog.h
 * ZH: 启动和应用共享看门狗约定。复位前后的喂狗责任和预算必须一致。
 * EN: Shared boot/application watchdog contract.
 * 上下文 / Context: Bootloader和应用共用的数据/算法，不能依赖UI对象。 / Bootloader/application shared data and algorithms must not depend on UI objects.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef PRODUCT_WATCHDOG_H /* 防止一个编译单元重复定义这个静态启动函数。 */
#define PRODUCT_WATCHDOG_H /* 设置本头保护宏。 */

/* Include the STM32 HAL before this header. Software-start only: no option bytes.
 * LSI runs through STOP. PR=256/RLR=4095 gives 32.8 s at 32 kHz; it is not
 * an accurate timer. RTC maintenance wake is 10 s. Never feed from an ISR,
 * idle hook or independent task: the complete application loop owns health.
 * Header-only so bootloader and application use exactly the same startup.
 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 启动和应用共享看门狗约定：启动/初始化（ProductWatchdog_Start）。
 * EN: Shared boot/application watchdog contract: start/initialize (ProductWatchdog_Start).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: NVIC_SystemReset
 */
static void ProductWatchdog_Start(void) /* 本头定义static启动函数，每个包含它的编译单元各有内部可见实现；依赖包含者事先提供STM32寄存器类型和宏。 */
{
    volatile uint32_t budget = 1000000U; /* volatile使等待预算的读写保留，初值一百万次；次数不等于毫秒，也不保证一定先于硬件狗超时。 */
    IWDG->KR = 0xCCCCU; /* Start before waiting; even broken init cannot hang. */ /* 写CCCC启动独立看门狗，之后计数持续运行；后面的初始化不能假定硬件还没开始倒计时。 */
    IWDG->KR = 0x5555U; /* 写5555开放预分频与重装寄存器的修改权限，不能停掉已运行看门狗。 */
    IWDG->PR = 6U; /* PR编码6选择预分频256；不是把分频设成6。 */
    IWDG->RLR = 4095U; /* 最大12位重装值4095，理论周期取决于LSI实际频率和预分频，不能当精确秒表。 */
    while (IWDG->SR != 0U && budget != 0U) /* 只要同步状态未清且预算未用完就继续等；两个条件都满足才循环。 */
        --budget; /* 每轮减少一次预算，防软件无限卡在等待循环；仍可能在预算用完前已硬件复位。 */
    if (IWDG->SR != 0U) /* 离开循环后检查同步状态，区分完成与预算耗尽。 */
        NVIC_SystemReset(); /* 同步仍未完成就请求系统复位，不带着未知看门狗配置继续启动。 */
    IWDG->KR = 0xAAAAU; /* 同步完成后写AAAA重装计数器，建立正常超时窗口。 */
    /* A halted debugger must remain usable. This bit does not stop the IWDG
     * during ordinary execution or STOP and does not protect/lock the chip. */
    DBGMCU->APB1FZ |= DBGMCU_APB1_FZ_DBG_IWDG_STOP; /* 调试暂停CPU时冻结IWDG，便于单步；因此连接调试器暂停时的表现不能代表脱机看门狗行为。 */
}
#endif /* 结束头文件保护。 */
