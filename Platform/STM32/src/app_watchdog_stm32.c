/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_watchdog_stm32.c
 * ZH: 独立看门狗配置。寄存器就绪等待有上限；启动和正常运行预算不同，LSI偏差需实测。
 * EN: Independent watchdog configuration.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_platform.h" /* 取得app_platform_fault及三个看门狗平台接口的声明；本文件实现硬件细节，上层只调用平台接口。 */
#include "stm32f4xx.h" /* 取得STM32寄存器结构体和IWDG基地址。IWDG->KR访问的是外设寄存器，不是普通RAM变量。 */
/* Software start only: no option-byte writes or device protection.
 * LSI tolerance changes wall time; validate measured startup on the real board. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 独立看门狗配置中的辅助函数 configure；具体数据流见下面的调用和返回分支。
 * EN: Helper configure in Independent watchdog configuration; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t reload
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_fault
 */
static void configure(uint32_t reload) /* 本文件私有配置入口，reload决定新的重装值。void没有成功/失败返回码，失败走fault复位；调用者无法据返回值补救。 */
{
    uint32_t budget = 2000000U; /* 给SR轮询设200万次迭代上限，避免CPU无限循环。但这不是200万微秒，真实时间取决于时钟/编译；它不能保证先于IWDG超时。 */
    IWDG->KR = 0xCCCCU; /* 向密钥寄存器写启动码，IWDG开始计数且不能用普通软件停掉。若从Bootloader继承了运行中的IWDG，不能假设这一步给了全新的时间预算。 */
    IWDG->KR = 0x5555U; /* 写解锁码使后面的预分频/重装寄存器可写；它不是喂狗，也不会停止刚启动的递减计数。 */
    IWDG->PR = 6U; /* 预分频编码6对应/256，减慢IWDG计数。修改在低速时钟域同步，不能只看到赋值执行就认定立即完成。 */
    IWDG->RLR = reload; /* 把调用者给的12位范围重装值写入RLR；当前调用为4095或999。这里没有独立范围检查，依赖两个内部调用点的固定合法值。 */
    while (IWDG->SR != 0U && budget) /* 只要状态寄存器非零且预算非零就继续等。两个条件是&&，budget耗尽后退出；硬件计数同时仍可能在走。代码检查整个SR而非只PVU/RVU位。 */
        --budget; /* 每次轮询减一次预算，直到零就不再进入循环。此处不喂狗，因此硬件可以打断卡住的配置；也可能使下一行故障记录来不及执行。 */
    if (!budget) /* 预算等于零就视为配置超时；即使状态刚在最后一次清零，也会采取保守的失败路径，不尝试继续运行。 */
    {
        app_platform_fault(0x1002U); /* 记录0x1002并请求系统复位，用来区别配置等待失败与任务健康失败。它只有在CPU实际执行到这里时才能留下软件故障码。 */
        return; /* 防御性返回，避免fault若意外返回后继续重装计数。当前fault实现会复位或永久循环，正常不会到此。 */
    }
    IWDG->KR = 0xAAAAU; /* 配置等待成功后写喂狗码，把RLR装入递减计数器，新的超时时间从重装开始计算。不能把写RLR本身当作这次重装。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 独立看门狗配置中的辅助函数 app_platform_watchdog_boot；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_watchdog_boot in Independent watchdog configuration; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: configure
 */
void app_platform_watchdog_boot(void) /* 早期启动入口，让时钟/外设/调度器初始化阶段也受到看门狗约束；不依赖某个业务任务已开始。 */
{
    /* Nominal 32.8s at 32kHz: covers CubeMX clocks/peripheral init/scheduler start. */
    configure(4095U); /* 最大RLR=4095，按32kHz与/256计算约32.768秒；真实时间随LSI变化。该数字是配置成功后的名义值，非第一条启动指令后所有阶段的保证。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 独立看门狗配置：启动/初始化（app_platform_watchdog_start）。
 * EN: Independent watchdog configuration: start/initialize (app_platform_watchdog_start).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: configure
 */
void app_platform_watchdog_start(void) /* 监督任务在确认业务健康后调用，把启动宽限切换为较短运行期保护；名字start不代表硬件此时才第一次启动。 */
{
    /* Only the healthy supervisor switches to nominal 8s and subsequently feeds. */
    configure(999U); /* RLR改999，按32kHz与/256计算约8秒。重配置前硬件可能仍在旧预算内运行，需要纳入超时风险分析。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 独立看门狗配置：刷新状态（app_platform_watchdog_refresh）。
 * EN: Independent watchdog configuration: refresh state (app_platform_watchdog_refresh).
 * 返回类型 / Return type: void
 */
void app_platform_watchdog_refresh(void) /* 只提供一次喂狗动作；是否允许喂由监督任务决定，不能把本函数放到任何周期中断里无条件调用。 */
{
    IWDG->KR = 0xAAAAU; /* 重装计数但不判断业务是否健康；调用位置就是安全契约的一部分。此行不修改分频和重装配置。 */
}
