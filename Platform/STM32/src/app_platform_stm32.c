/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_platform_stm32.c
 * ZH: 板级外设入口与故障记录。GPIO和HAL细节集中在平台层，业务代码通过接口请求动作。
 * EN: Board-level entry points and fault recording.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_platform.h" /* 实现上层依赖的平台契约，业务通过这里使用STM32能力。 */
#include "app_startup_stm32.h" /* 早期与故障路径使用同一套物理安全电平。 / Share physical safe levels across boot and faults. */
#include "app_usb_power_stm32.h" /* 背光启用前复查供电许可。 / Recheck power permission before enabling backlight. */
#include "app_display_profile.h" /* 将已通过供电门控的请求映射为本构建的实际亮度，不改持久化设置。 / Map the power-gated request to this build profile without changing saved settings. */
#include "app_board_config.h" /* 把编码器/背光等外设句柄集中映射到板级配置，不让业务遍布htim名字。 */
#include "cmsis_os2.h" /* 引入CMSIS RTOS接口头；当前本文件可执行代码未直接使用RTOS对象，不能把包含头本身解释成创建了任务。 */
#include "rtc.h" /* 取得RTC/HAL相关声明，备份寄存器用于跨复位故障记录。 */
#include <stddef.h> /* 提供标准stddef定义；当前代码没有明显使用其中标识，是可审查的冗余依赖。 */
extern const uint32_t __Vectors; /* 声明启动文件导出的向量表符号；这里只声明存在，不在C里再分配一张表。 */
static uint32_t s_reset_flags, s_reset_fault; /* 静态缓存本次启动读到的复位标志和上次故障码，零初始化，仅本文件直接访问。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录：初始化（app_platform_vector_init）。
 * EN: Board-level entry points and fault recording: initialize (app_platform_vector_init).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __DSB, __ISB
 */
void app_platform_vector_init(void) /* 在启动早期把中断向量切到当前链接镜像。 */
{
    /* SystemInit uses CubeMX's default flash base. The linker owns the actual
     * vector location for development and both independently linked A/B slots. */
    SCB->VTOR = (uint32_t)&__Vectors; /* 取__Vectors的地址而非它的第一个字值，写到VTOR；链接器决定A/B镜像实际位置。 */
    __DSB(); /* 数据同步屏障确保前面的寄存器写完成，再继续依赖它执行。 */
    __ISB(); /* 指令同步屏障让后续执行按新系统状态取指；和普通C内存赋值不是同一层次。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_early_hold；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_early_hold in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __HAL_RCC_GPIOE_CLK_ENABLE, HAL_GPIO_WritePin, HAL_GPIO_Init, __HAL_RCC_PWR_CLK_ENABLE, HAL_PWR_EnableBkUpAccess, __HAL_RCC_CLEAR_RESET_FLAGS, app_platform_watchdog_boot
 */
void app_platform_early_hold(void) /* 开机尽早拉住供电并采集复位原因，避免长初始化导致松开按钮后断电。 */
{
    GPIO_InitTypeDef gpio = {0}; /* GPIO配置结构全部清零，后面只填所需字段，避免未初始化字段影响HAL。 */
    /* 电源自锁先于其他GPIO，随后才确保大负载关闭，避免等晶振时掉电。
     * Assert power hold first, then disable loads before waiting for oscillators. */
    __HAL_RCC_GPIOE_CLK_ENABLE(); /* 直接启用GPIOE时钟；虽然引脚宏可换，改到别的端口时这里也必须改，这是当前移植性限制。 */
    HAL_GPIO_WritePin(POWER_HOLD_GPIO_Port, POWER_HOLD_Pin, GPIO_PIN_SET); /* 先写输出数据为高，再设输出模式，减少切换模式瞬间的低电平毛刺；假定高电平维持电源。 */
    gpio.Pin = POWER_HOLD_Pin; /* 指定板级电源保持引脚。 */
    gpio.Mode = GPIO_MODE_OUTPUT_PP; /* 选推挽输出，让MCU主动驱动高低。 */
    gpio.Pull = GPIO_NOPULL; /* 不加内部上下拉，正常状态由输出驱动。 */
    gpio.Speed = GPIO_SPEED_FREQ_LOW; /* 低速输出足够保持电源，避免无意义的高速边沿设置。 */
    HAL_GPIO_Init(POWER_HOLD_GPIO_Port, &gpio); /* 把配置应用到保持端口；它不是批量初始化全部GPIO。 */
    app_startup_stm32_safe_gpio(); /* 保持脚不动；背光、共享5V、Wi-Fi、功放和马达先关闭。 / Preserve the latch and force loads off. */
    s_reset_flags = RCC->CSR; /* 保存RCC当前复位来源位图，必须在清标志前读取。 */
    __HAL_RCC_PWR_CLK_ENABLE(); /* 使能电源控制模块时钟，为备份域写权限做准备。 */
    HAL_PWR_EnableBkUpAccess(); /* 开启备份域访问，允许读后清除故障标记。 */
    if (RTC->BKP4R == 0x4641554CU) /* 只有BKP4R等于FAUL魔数才把BKP2R当有效故障码，防未初始化值被误报。 */
        s_reset_fault = RTC->BKP2R; /* 将上次故障原因复制到本次RAM快照，之后清备份也不丢查询结果。 */
    RTC->BKP2R = 0; /* 清备份故障码，避免下次正常复位重复报旧故障。 */
    RTC->BKP4R = 0; /* 再清有效标记；跨这些写入掉电/复位的极端情况不能当作原子事务。 */
    __HAL_RCC_CLEAR_RESET_FLAGS(); /* 复位来源已经保存，清硬件粘滞标志为下一次复位做准备。 */
    app_platform_watchdog_boot(); /* 启动阶段配置看门狗保护，后面由运行时接管健康喂狗；具体启动时序见watchdog平台文件。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_reset_info；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_reset_info in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t *flags, uint32_t *fault
 * 返回类型 / Return type: void
 */
void app_platform_reset_info(uint32_t *flags, uint32_t *fault) /* 向调用者返回启动时缓存，不重新读取已清除的RCC/RTC寄存器。 */
{
    if (flags) /* flags可选，为NULL就跳过此输出。 */
        *flags = s_reset_flags; /* 复制缓存的原始复位来源位图，调用者需要按RCC位定义解释。 */
    if (fault) /* fault输出同样可省略。 */
        *fault = s_reset_fault; /* 返回已验证魔数的历史故障码，无历史则静态初值0。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: HAL_GetTick
 */
uint32_t app_platform_time_ms(void) /* 统一毫秒接口，使业务不用到处直接调用HAL。 */
{
    return HAL_GetTick(); /* 当前实现使用HAL滴答，不是FreeRTOS tick；STOP时的连续性要结合平台低功耗处理，不可仅由函数名假定。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录：启动/初始化（app_platform_input_start）。
 * EN: Board-level entry points and fault recording: start/initialize (app_platform_input_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: HAL_TIM_Encoder_Start
 */
bool app_platform_input_start(void) /* 启动编码器定时器硬件计数，是一次初始化动作。 */
{
    return HAL_TIM_Encoder_Start(&APP_BOARD_ENCODER_TIMER, TIM_CHANNEL_ALL) == HAL_OK; /* 启用配置指定的定时器所有编码器通道，HAL_OK才返回true；未配置对应模式不会被本函数自动纠正。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_key_pressed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_key_pressed in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned key
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: HAL_GPIO_ReadPin
 */
bool app_platform_key_pressed(unsigned key) /* 按逻辑键编号读取原始电平，不进行去抖或长按识别。 */
{
    if (key == 0U) /* 编号0映射电源键。 */
        return HAL_GPIO_ReadPin(POWER_KEY_GPIO_Port, POWER_KEY_Pin) == GPIO_PIN_RESET; /* 电源键低有效，读到RESET转换成pressed=true，上层不用关心电平极性。 */
    if (key == 1U) /* 编号1映射旋钮按压开关。 */
        return HAL_GPIO_ReadPin(ENC_PUSH_GPIO_Port, ENC_PUSH_Pin) == GPIO_PIN_RESET; /* 旋钮开关同样低有效。 */
    return false; /* 其他编号当未按下；没有错误码区分“无此键”和“松开”。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_encoder_count；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_encoder_count in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: __HAL_TIM_GET_COUNTER
 */
uint32_t app_platform_encoder_count(void) /* 提供编码器当前计数给输入算法计算增量。 */
{
    return __HAL_TIM_GET_COUNTER(&APP_BOARD_ENCODER_TIMER); /* 直接读板级定时器CNT；计数宽度/回绕由配置与上层差分处理，不是返回旋转方向事件。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_external_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_external_power in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: HAL_GPIO_ReadPin
 */
bool app_platform_external_power(void) /* 查询外部供电有效信号，不判断电池百分比。 */
{
    return HAL_GPIO_ReadPin(MCU_CHG_PGOOD_N_GPIO_Port, MCU_CHG_PGOOD_N_Pin) == GPIO_PIN_RESET; /* PGOOD_N低有效，因此低电平返回true；这也依赖硬件拉电平和接线正确。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_sd_present；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_sd_present in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: HAL_GPIO_ReadPin
 */
bool app_platform_sd_present(void) /* 读取卡座检测开关，不等于SD协议初始化成功。 */
{
    return HAL_GPIO_ReadPin(SD_DETECT_GPIO_Port, SD_DETECT_Pin) == GPIO_PIN_RESET; /* SD_DETECT低表示插卡；卡损坏、FAT格式不支持仍可能true，后续必须检查挂载。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_backlight；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_backlight in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t percent
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __HAL_TIM_GET_AUTORELOAD, __HAL_TIM_SET_COMPARE
 */
void app_platform_backlight(uint8_t percent) /* 按百分比改背光PWM比较值，本函数不负责启动定时器。 */
{
    uint32_t period = __HAL_TIM_GET_AUTORELOAD(&APP_BOARD_BACKLIGHT_TIMER) + 1U; /* PWM周期计数是ARR+1，先读取一次作为本轮计算基准；极端ARR=FFFFFFFF会溢出，不是任意32位ARR都适用。 */
    if (percent && !app_usb_power_ready_to_run())
        percent = 0U; /* 无供电许可只允许熄灭；运行中撤权由专用模块不返回地关机。 / Missing permission permits only off. */
    percent = app_display_profile_backlight(percent); /* 先许可检查，再选档位；策略始终保留0作为关灯。 / Apply the profile only after permission gating; zero always stays off. */
    __HAL_TIM_SET_COMPARE(&APP_BOARD_BACKLIGHT_TIMER, APP_BOARD_BACKLIGHT_CHANNEL, /* 写入板级背光通道的CCR，依赖已配置PWM模式与极性。 */
                          period * percent / 100U); /* 周期×百分比÷100得到比较值，整数除法有量化；100%是否电气上全亮取决于PWM配置，不能仅凭算式保证。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_safe_outputs；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_safe_outputs in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: HAL_GPIO_WritePin
 */
void app_platform_safe_outputs(void) /* 关闭可产生动作的输出，为服务错误/休眠提供安静状态；不是切掉所有外设。 */
{
    HAL_GPIO_WritePin(MOTOR_EN_GPIO_Port, MOTOR_EN_Pin, GPIO_PIN_RESET); /* 将马达使能拉低停止振动驱动。 */
    HAL_GPIO_WritePin(AMP_EN_GPIO_Port, AMP_EN_Pin, GPIO_PIN_RESET); /* 将功放使能拉低关扬声器功放，耳机/音频芯片其他状态并未在此处理。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_fault；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_fault in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t reason
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __disable_irq, __HAL_RCC_PWR_CLK_ENABLE, HAL_PWR_EnableBkUpAccess, __DSB, NVIC_SystemReset
 */
void app_platform_fault(uint32_t reason) /* 统一不可恢复故障入口，写备份原因后请求系统复位。 */
{
    __disable_irq(); /* 关闭可屏蔽中断，防其他任务/中断继续修改系统；NMI和Fault并不会全被这一句屏蔽。 */
    app_startup_stm32_safe_gpio(); /* 先物理关负载，再记录并复位；不复位共享DMA2控制器。 / Disable loads before recording/resetting; leave shared DMA2 ownership intact. */
    __HAL_RCC_PWR_CLK_ENABLE(); /* 保证备份访问需要的PWR时钟打开，故障可能来自早期初始化阶段。 */
    HAL_PWR_EnableBkUpAccess(); /* 请求备份域写权限。 */
    /* DR3 belongs to the RTC validity marker. DR2/DR4 hold fault code/magic. */
    RTC->BKP2R = reason; /* 先存原因，再存有效标记，避免标记有效但原因还没写的通常顺序问题。 */
    RTC->BKP4R = 0x4641554CU; //magic number /* 写FAUL魔数，下一次启动才认BKP2R内容为故障记录。 */
    __DSB(); /* 数据同步屏障，尽量保证记录写完成后再触发复位；若供电消失/硬件已失控仍不能保证保留。 */
    NVIC_SystemReset(); /* 请求系统复位；这不是给上层返回一个错误值。 */
    for (;;) /* 兜底死循环，假如复位调用意外返回也不能继续故障路径后的正常业务。 */
    {
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_charging；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_charging in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: HAL_GPIO_ReadPin
 */
bool app_platform_charging(void) /* 读取当前充电状态脚，尚未做电量算法的稳定窗口处理。 */
{
    return HAL_GPIO_ReadPin(MCU_CHG_STAT_N_GPIO_Port, MCU_CHG_STAT_N_Pin) == GPIO_PIN_RESET; /* STAT_N低转换为正在充电；如果硬件以闪烁表达异常，不能用这一瞬时bool完整解码。 */
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_motor；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_motor in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 参数 / Parameters: bool enabled
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: HAL_GPIO_WritePin
 */
void app_platform_motor(bool enabled) /* 控制马达使能，仅实现开关，不在这里提供振动节奏。 */
{
    HAL_GPIO_WritePin(MOTOR_EN_GPIO_Port, MOTOR_EN_Pin, enabled ? GPIO_PIN_SET : GPIO_PIN_RESET); /* enabled真拉高，假拉低；高有效是当前电路约定，换驱动极性应在此适配。 */
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_device_id；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_device_id in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: HAL_GetUIDw0
 */
uint32_t app_platform_device_id(void) /* 给业务一个设备标识数值。 */
{
    return HAL_GetUIDw0(); /* 只取芯片UID的第一个32位字，不是完整96位UID；不能据此承诺跨所有芯片绝不碰撞。 */
}
