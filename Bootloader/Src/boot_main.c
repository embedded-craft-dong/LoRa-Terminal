/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Bootloader/Src/boot_main.c
 * ZH: 复位后的引导程序。在应用任务启动之前选择有效槽并跳转；此时不是FreeRTOS任务上下文。
 * EN: Reset-time bootloader.
 * 上下文 / Context: 复位后的引导上下文，尚未进入应用RTOS任务。 / Reset-time context, before application RTOS tasks.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "stm32f4xx_hal.h" /* 启动器使用STM32 HAL初始化、Flash写以及CMSIS寄存器访问。 */
#include "update_format.h" /* 引入镜像格式、槽地址和小端向量读取。 */
#include "boot_ab.h" /* 引入与应用共用的A/B启动选择算法。 */
#include "product_watchdog.h" /* 引入独立的启动期看门狗函数，保护验签和跳转过程。 */
#include <string.h> /* 标准字符串头；此文件当前无直接字符串调用，属于可审查冗余依赖。 */
#include "boot_board.h"

static unsigned active_slot; /* 保存已经选择的槽位，只有select成功后才设置并跳转；static限制文件可见。 */
void Update_BootProgress(uint32_t base, uint32_t done, uint32_t total)
{
    IWDG->KR = 0xAAAAU; /* 只由有界镜像摘要块完成路径调用，不在ISR或独立循环喂狗。 */
    Boot_BoardProgress(base, done, total);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复位后的引导程序中的辅助函数 SysTick_Handler；具体数据流见下面的调用和返回分支。
 * EN: Helper SysTick_Handler in Reset-time bootloader; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: HAL_IncTick
 */
void SysTick_Handler(void) /* 启动器自己的SysTick中断入口，不是应用的TIM6滴答实现。 */
{
    HAL_IncTick(); /* 推进HAL毫秒计数，供启动器HAL超时使用。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复位后的引导程序：写入（write_word）。
 * EN: Reset-time bootloader: write (write_word).
 * 参数 / Parameters: uint32_t address, uint32_t value
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: HAL_FLASH_Program
 */
static int write_word(uint32_t address, uint32_t value) /* 适配A/B算法要求的单字Flash写函数。 */
{
    return HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, address, value) == HAL_OK; /* 用HAL按32位字编程，HAL_OK转为非0成功；解锁/锁定由调用者select_slot统一控制。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复位后的引导程序中的辅助函数 cache_reset；具体数据流见下面的调用和返回分支。
 * EN: Helper cache_reset in Reset-time bootloader; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __HAL_FLASH_DATA_CACHE_DISABLE, __HAL_FLASH_INSTRUCTION_CACHE_DISABLE, __HAL_FLASH_DATA_CACHE_RESET, __HAL_FLASH_INSTRUCTION_CACHE_RESET, __HAL_FLASH_INSTRUCTION_CACHE_ENABLE, __HAL_FLASH_DATA_CACHE_ENABLE
 */
static void cache_reset(void) /* Flash写后重建Flash加速缓存视图，读回尝试次数需看到新值。 */
{
    __HAL_FLASH_DATA_CACHE_DISABLE(); /* 先关闭数据缓存，才能执行对应复位操作。 */
    __HAL_FLASH_INSTRUCTION_CACHE_DISABLE(); /* 同样关闭指令缓存。 */
    __HAL_FLASH_DATA_CACHE_RESET(); /* 清Flash数据缓存，避免元数据旧读值。 */
    __HAL_FLASH_INSTRUCTION_CACHE_RESET(); /* 清Flash指令缓存；这里是F4 Flash接口缓存，不是通用Cortex-M7 D-cache维护。 */
    __HAL_FLASH_INSTRUCTION_CACHE_ENABLE(); /* 恢复指令缓存使能。 */
    __HAL_FLASH_DATA_CACHE_ENABLE(); /* 恢复数据缓存使能，保持后续正常访问性能。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复位后的引导程序中的辅助函数 select_slot；具体数据流见下面的调用和返回分支。
 * EN: Helper select_slot in Reset-time bootloader; see calls and return branches for its data flow.
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: HAL_FLASH_Unlock, BootAB_Select, HAL_FLASH_Lock
 */
static int select_slot(void) /* 把实际Flash映射和HAL回调装配给可测试的A/B算法。 */
{
    BootAB s; /* 局部接口对象s在select返回前有效，算法不应保留其地址到函数外。 */
    int result; /* result能容纳−1失败，不能用unsigned丢失这个约定。 */
    s.record[0] = (const uint8_t *)UPDATE_RECORD_BASE; /* A记录直接映射到其Flash地址，不复制文件。 */
    s.record[1] = (const uint8_t *)UPDATE_RECORD_B_BASE; /* B记录映射到B元数据区。 */
    s.image[0] = (const uint8_t *)UPDATE_APP_BASE; /* A镜像映射到A应用起点。 */
    s.image[1] = (const uint8_t *)UPDATE_APP_B_BASE; /* B镜像映射到B应用起点。 */
    s.word = write_word; /* 将本文件write_word函数地址赋给回调，不是此时执行烧写。 */
    s.refresh = cache_reset; /* 将缓存刷新函数赋给回调。 */
    HAL_FLASH_Unlock(); /* 先解锁Flash供记录尝试次数；此处当前未检查解锁返回码，不能说有完整错误检查。 */
    result = BootAB_Select(&s); /* 算法会验槽、择版本，必要时先写试运行计数再返回槽。 */
    HAL_FLASH_Lock(); /* 重新锁Flash；这不是RDP读保护，不会把用户芯片锁死。此返回值当前也未检查。 */
    return result; /* 把槽号或−1交给main处理。 */
}
/* 必须在汇编中设置 MSP 后直接分支，避免 C 函数在新栈上执行旧栈帧的 epilogue。 */
// clang-format off
__asm /** @learning 双语阅读注释 / Bilingual reading notes 【ARM编译器的汇编函数标记，是工具链相关语法，换GCC需对应实现，不能只复制此关键字。】
 * ZH: 复位后的引导程序中的辅助函数 boot_branch；具体数据流见下面的调用和返回分支。
 * EN: Helper boot_branch in Reset-time bootloader; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t sp, uint32_t reset
 * 返回类型 / Return type: void
 */
void boot_branch(uint32_t sp, uint32_t reset) /* 两个参数按ABI放r0和r1，分别是新栈顶和复位入口；切换栈后不能再按普通C函数返回旧调用者。 */
{
    MSR MSP, r0 /* 将应用初始栈值r0写入MSP，从此主栈属于应用。 */
    MOVS r2, #0 /* 准备CONTROL要写的0值。 */
    MSR CONTROL, r2 /* 切为特权线程模式、使用MSP；消除启动器可能留下的控制状态差异。 */
    ISB /* 执行指令同步屏障使CONTROL变化对后续执行生效。 */
    CPSIE i /* 恢复可屏蔽中断；此前已禁用NVIC外设源并清待处理中断，应用初始化会重新配置。 */
    BX r1 /* 跳转到r1给出的复位入口，利用最低Thumb位；不是普通调用后再返回。 */
}
// clang-format on
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复位后的引导程序中的辅助函数 jump；具体数据流见下面的调用和返回分支。
 * EN: Helper jump in Reset-time bootloader; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: BootAB_Base, Update_Read32, __disable_irq, __DSB, __ISB, boot_branch
 */
static void jump(void) /* 真正清理启动器中断状态并跳到已选应用。 */
{
    unsigned i; /* i用于清NVIC的各组使能/挂起位。 */
    const uint8_t *application = (const uint8_t *)BootAB_Base(active_slot); /* 按active_slot取得应用首地址，用字节指针访问向量。 */
    uint32_t sp = Update_Read32(application), reset = Update_Read32(application + 4); /* 前4字节读初始SP，后4字节读复位入口；选择流程已做有效性验证。 */
    Boot_BoardLeave(); /* 先降负载、断开引导USB并恢复HSI16，PE9保持不变。 */
    __disable_irq(); /* 临界跳转阶段先屏蔽普通中断，防旧中断在换向量和栈的中途抢占。 */
    SysTick->CTRL = 0; /* 关闭SysTick及其中断，避免启动器滴答继续进入应用。 */
    SysTick->LOAD = 0; /* 清SysTick重装值。 */
    SysTick->VAL = 0; /* 清当前计数和计数标志状态。 */
    for (i = 0; i < 8; i++) /* 遍历NVIC八组寄存器，覆盖系统定义的外部中断控制窗口。 */
    {
        NVIC->ICER[i] = 0xFFFFFFFFU; /* 写全1清各组外部中断使能，注意ICER是写1清除。 */
        NVIC->ICPR[i] = 0xFFFFFFFFU; /* 写全1清各组挂起状态，不把旧外设事件带到新程序。 */
    }
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk; /* 清系统的SysTick和PendSV挂起位，它们不在NVIC外部中断数组中。 */
    SCB->VTOR = BootAB_Base(active_slot); /* 把向量表基址设成应用起点，之后中断取应用处理函数。 */
    __DSB(); /* 等待系统寄存器写操作完成。 */
    __ISB(); /* 同步后续指令执行环境。 */
    boot_branch(sp, reset); /* 进入不能正常返回的汇编跳板；该函数声明未显式noreturn，是当前接口表达的限制。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复位后的引导程序：程序/测试入口（main）。
 * EN: Reset-time bootloader: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: HAL_Init, __HAL_RCC_GPIOE_CLK_ENABLE, HAL_GPIO_WritePin, HAL_GPIO_Init, ProductWatchdog_Start, select_slot, jump, __WFI
 */
int main(void) /* 启动器C入口，与应用main分属不同镜像。 */
{
    GPIO_InitTypeDef g = {0}; /* 局部GPIO配置清零，用来先拉住电源。 */
    HAL_Init(); /* 初始化HAL及其基础滴答，尚未采用应用完整时钟/外设初始化。 */
    __HAL_RCC_GPIOE_CLK_ENABLE(); /* 电源保持在GPIOE，所以打开该端口时钟；这是当前硬编码板级绑定。 */
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_9, GPIO_PIN_SET); /* 先把PE9输出寄存器预置高。 */
    g.Pin = GPIO_PIN_9; /* 选PE9为保持脚，须与硬件及应用宏保持一致。 */
    g.Mode = GPIO_MODE_OUTPUT_PP; /* 设成推挽输出供驱动电源保持电路。 */
    g.Speed = GPIO_SPEED_FREQ_LOW; /* 保持信号用低速输出足够。 */
    HAL_GPIO_Init(GPIOE, &g); /* 执行GPIO模式初始化，供电保持正式由输出驱动。 */
    ProductWatchdog_Start(); /* Cover verification and application startup. */ /* 验签前启动独立看门狗，后续不能无限停在启动流程。 */
    Boot_BoardStart(); /* 先取得供电许可，再点亮屏幕和提高校验频率。 */
    /* 完整验证两槽，元数据提交和试启动计数均先落盘，不修改option bytes。 */
    {
        int slot = select_slot(); /* 选择可用槽，可能写试运行次数；局部int保留失败−1。 */
        Boot_BoardFinish(slot); /* 校验和选择都成功后，才显示100%。 */
        if (slot >= 0) /* 非负才是合法选中结果，失败不进入跳转。 */
        {
            active_slot = (unsigned)slot; /* 保存已校验的槽号到静态变量供jump使用。 */
            ProductWatchdog_Start(); /* Confirmed images need protection too. */ /* 跳转前再次配置/重装启动狗；狗已在运行，不能理解成先停掉再启动。 */
            jump(); /* 转交应用执行，正常不应返回。 */
        }
    }
    for (;;) /* 没有可用槽或异常返回就进入永久等待。 */
        __WFI(); /* WFI等中断以减空转，但没有喂狗，硬件看门狗最终可触发复位；此路径未实现交互式USB恢复界面。 */
}
