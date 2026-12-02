/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_display_stm32.c
 * ZH: 显示刷新适配。DMA完成前像素缓冲仍属于显示传输，不能提前复用。
 * EN: Display-flush adaptation.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
//这个文件负责连接这些信息：
/*UI / LVGL
    ↓ 提交矩形区域和像素
当前平台适配层
    ↓ 调用屏幕驱动
ILI9341显示驱动 / FT6336触摸驱动
    ↓
总线、HAL、SPI、I²C、DMA、GPIO
它不是界面绘制算法。
它也不是所有 SPI/DMA 细节的实现。
它是上层应用接口与底层驱动之间的适配层。*/
#include "app_display.h" /* 声明上层异步显示接口和完成回调类型；平台把HAL结果转换成这个契约。 */
#include "app_platform.h" /* 包含触摸/背光等平台函数声明，供启动和采样实现使用。 */
#include "app_usb_power_stm32.h" /* 显示电源只能在供电许可有效时启用。 / Display power requires current supply permission. */
#include "app_board_config.h" /* 句柄、背光定时器和触摸地址统一从板级配置取得，移植优先改这里而不是散改各函数。 */
#include "ili9341_dma.h" /* 底层ILI9341负责SPI DMA状态机，当前文件只做平台绑定和回调转接。 */
#include "ft6336_dma.h" /* 触摸底层FT6336负责I2C寄存器读取；它与显示SPI是不同通信链路。 */
#include "cmsis_os2.h" /* 使用任务延时让出CPU，启动/等待接口不能随意放中断里调用。 */

bool app_display_read_row(uint16_t y, uint16_t *pixels, uint16_t width)
{
    app_display_wait(); /* Never borrow SPI or change its speed during LCD DMA. */
    return LCD_ReadRow(y, pixels, width) == HAL_OK;
}
bool app_display_read_span(uint16_t x,uint16_t y,uint16_t *pixels,uint16_t count)
{
    app_display_wait();
    return LCD_ReadSpan(x,y,pixels,count)==HAL_OK;
}
#include <string.h> /* 触摸读之前清零输出，失败不能留下上一轮按下状态。 */
//当前板级映射包括：
/*用途	        当前绑定
LCD SPI	        SPI1
触摸 I²C	    I²C1
背光 PWM	    TIM4 通道 1
LCD 读取分频	32 分频
触摸地址	    7 位地址 0x38   */
static app_display_done_fn s_done;  //保存上层完成回调 /* 保存当前唯一在途刷新完成函数；这不是每笔请求排一个回调的队列。 */
static void *s_context;         //保存上层附带的信息   void * 是通用对象指针。 这里不需要知道它具体指向什么，只负责保存，并在回调时原样传回。 /* 保存上层回调关联上下文地址；不复制其指向对象，所以对象寿命须覆盖异步传输。 */
static bool s_touch_ready;      //记录触摸初始化是否成功 /* 记录触摸初始化是否成功；显示成功并不自动等于触摸可用。 */
/* 0未开始，1检查许可，2零亮度PWM，3电源稳定，4LCD，5触摸，6就绪，7失败。
 * 0 idle, 1 permission, 2 zero-duty PWM, 3 rail settling, 4 LCD, 5 touch, 6 ready, 7 failed. */
static volatile uint32_t s_start_stage, s_start_error;
static uint32_t s_touch_retry_at, s_touch_retry_delay = 2000U;
static unsigned s_touch_failures;
static osThreadId_t s_display_owner; /* 显示由UI线程独占；中断只唤醒它，不调用LVGL。 */
#define APP_DISPLAY_DMA_FLAG (1UL << 0) /* UI线程专用CMSIS线程标志位。 */

void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *spi)
{
    if (spi == &APP_BOARD_LCD_SPI && s_display_owner && LCD_IsBusy())
        (void)osThreadFlagsSet(s_display_owner, APP_DISPLAY_DMA_FLAG); /* IRQ优先级12允许调用RTOS。 */
}
void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *spi)
{
    if (spi == &APP_BOARD_LCD_SPI && s_display_owner && LCD_IsBusy())
        (void)osThreadFlagsSet(s_display_owner, APP_DISPLAY_DMA_FLAG); /* 错误也须唤醒，由LCD_Task收尾。 */
}

void app_platform_display_diagnostics(uint32_t *stage, uint32_t *error)
{
    if (stage) *stage = s_start_stage;
    if (error) *error = s_start_error;
}

/* 此路径只在初始化失败后调用；LCD同步初始化已归还DMA，不能整体复位DMA2。
 * Initialization failure only: synchronous LCD initialization has released DMA; never reset all DMA2. */
static bool display_start_failed(uint32_t error)
{
    GPIO_InitTypeDef gpio = {0};
    LCD_BL_GPIO_Port->BSRR = (uint32_t)LCD_BL_Pin << 16U;
    gpio.Pin = LCD_BL_Pin;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LCD_BL_GPIO_Port, &gpio); /* 先把背光强低，再停PWM，避免高阻上拉点亮。 / Drive low before stopping PWM. */
    (void)HAL_TIM_PWM_Stop(&APP_BOARD_BACKLIGHT_TIMER, APP_BOARD_BACKLIGHT_CHANNEL);
    HAL_GPIO_WritePin(GPIOD, TOUCH_BUS_EN_Pin | LCD_CS_Pin | LCD_DC_Pin | LCD_RST_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(TOUCH_RST_GPIO_Port, TOUCH_RST_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(SCREEN_SD_CS_GPIO_Port, SCREEN_SD_CS_Pin, GPIO_PIN_RESET);
    GPIOB->BSRR = (uint32_t)(GPIO_PIN_3 | GPIO_PIN_5) << 16U;
    gpio.Pin = GPIO_PIN_3 | GPIO_PIN_5;
    HAL_GPIO_Init(GPIOB, &gpio); /* 屏幕断电前把SCK/MOSI变为低电平GPIO，避免信号反灌。 / Park host outputs before rail removal. */
    HAL_GPIO_WritePin(SCREEN_POWER_EN_GPIO_Port, SCREEN_POWER_EN_Pin, GPIO_PIN_RESET);
    s_touch_ready = false;
    s_display_owner = osThreadGetId(); /* 已在UI任务中启动；句柄在线程整个寿命内有效。 */
    s_start_error = error;
    s_start_stage = 7U;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配：处理完成（app_display_complete）。
 * EN: Display-flush adaptation: handle completion (app_display_complete).
 * 参数 / Parameters: HAL_StatusTypeDef result, void *unused
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: done
 */
/*result：底层传输结果。
unused：底层回调附带的数据，但这里不用。*/
static void app_display_complete(HAL_StatusTypeDef result, void *unused)    //定义底层完成回调 /* 底层完成时调用这个转接函数，HAL状态转为上层bool，unused是底层通用接口参数。 */
{
    app_display_done_fn done = s_done;  //先保存回调函数到局部变量  注意，它复制的是函数地址，不是函数代码。 /* 先复制当前回调到局部，后面要把共享槽清空再调用，允许回调链安全进入新的逻辑。 */
    void *context = s_context;          //同样保存上下文  复制上层附带的指针。 /* 同样先保存上下文，清全局槽不会丢失本次调用参数。 */
    (void)unused;                       //明确不使用底层附带参数 /* 明确不用底层传来的unused参数，本模块使用自己保存的s_context。 */
    s_done = NULL;                      //清掉当前保存的回调 /* 在调用上层前清空回调槽，防止旧指针被误当作仍在途。 */
    s_context = NULL;                   //清掉当前保存的上下文 /* 一起清上下文，避免完成后保留悬空关联。 */
    /*先拿出上一笔业务的通知信息
    → 把上一笔业务的保存位置清空
    → 再通知对方*/      //这样，在调用上层代码前，自己的旧状态已经清理好了。如果上层回调间接提交了下一次请求，也不会在回调返回后再被旧请求的清理操作覆盖。
    if (done)       //有回调才调用 函数指针不为空，就进入下一行。 /* 允许调用者没提供回调，NULL时不能解引用函数指针。 */
        done(result == HAL_OK, context);//转换结果，通知上层 /* 只有HAL_OK转换true，错误也通知完成但成功标志为false；context原样传回，不由此函数释放。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配：启动/初始化（app_platform_display_start）。
 * EN: Display-flush adaptation: start/initialize (app_platform_display_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: HAL_GPIO_WritePin, osDelay, ScreenBus_Bind, LCD_Init, Touch_Init, HAL_TIM_PWM_Start, app_platform_backlight
 */
bool app_platform_display_start(void)       //启动显示和触摸硬件 返回 true 或 false，表示这次显示启动是否成功。 /* 启动屏幕端口、LCD、触摸、背光PWM；返回true不要求触摸初始化一定成功，具体见后面单独标志。 */
{
    ScreenPort port = {0};                   //准备一份硬件连接配置 /* 端口结构清零，未指定成员得到确定默认值而非栈垃圾。 */
    GPIO_InitTypeDef backlight = {0};
    s_start_stage = 1U;
    s_start_error = 0U;
    s_touch_ready = false;
    if (!app_usb_power_ready_to_run())
        return display_start_failed(1U); /* 1=供电许可缺失；不打开共享5V。 / Error 1: no supply permission. */
    port.spi = &APP_BOARD_LCD_SPI;                                  //SPI句柄 /* 绑定CubeMX的LCD SPI句柄，取地址而非复制句柄。 */
    port.i2c = &APP_BOARD_TOUCH_I2C;                                    //I²C句柄 /* 绑定触摸I2C句柄，底层通过它进入总线适配。 */
    port.cs = (ScreenPin){LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_RESET};     //片选引脚 /* CS绑定GPIO且有效电平为低，移植不能只换端口而忘记有效极性。 */
    port.dc = (ScreenPin){LCD_DC_GPIO_Port, LCD_DC_Pin, GPIO_PIN_SET};          //数据/命令引脚 /* DC的有效数据电平为高，用ScreenPin表达控制语义。 */
    port.lcd_reset = (ScreenPin){LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_RESET};        //显示和触摸复位引脚 /* LCD复位有效低，底层根据该描述拉复位。 */
    port.touch_reset = (ScreenPin){TOUCH_RST_GPIO_Port, TOUCH_RST_Pin, GPIO_PIN_RESET};   /* 触摸有独立低有效复位脚，不能与LCD复位概念混淆。 */
    port.write_prescaler = APP_BOARD_LCD_SPI.Init.BaudRatePrescaler;       //读写分频 /* 写频率沿用CubeMX配置的分频，保持用户时钟配置作为起点。 */
#if defined(APP_DISPLAY_MAX_TEST) && APP_DISPLAY_MAX_TEST
    port.write_prescaler = SPI_BAUDRATEPRESCALER_2; /* 84MHz/2=42MHz满载显示试验；初始化仍5.25MHz，超过LCD标称时序需实板确认。 / Maximum bus trial, beyond the LCD rating; keep slow initialization. */
#elif defined(APP_DISPLAY_REFRESH_TEST) && APP_DISPLAY_REFRESH_TEST
    port.write_prescaler = SPI_BAUDRATEPRESCALER_4; /* 84MHz/4=21MHz显示试验；超过ILI9341标称10MHz，须实板验证，初始化仍5.25MHz。 / Trial above the rated serial timing; initialization stays slow. */
#elif defined(APP_POWER_RECOVERY_TEST) && APP_POWER_RECOVERY_TEST
    port.write_prescaler = SPI_BAUDRATEPRESCALER_16; /* 84MHz/16=5.25MHz，仅本次完整程序恢复候选降速。 / Recovery profile only: 5.25 MHz LCD writes. */
#else
    port.write_prescaler = APP_BOARD_LCD_WRITE_DIV; /* 正常主程序保留已反馈成功的42MHz写屏，不启用满亮或恢复测试宏。 / Keep accepted 42 MHz writes in the normal application without trial brightness restrictions. */
#endif
    port.read_prescaler = APP_BOARD_LCD_READ_DIV;                  /* 读频率使用单独较慢分频，LCD读数据时序不能盲目沿用最高写速率。 */
    port.touch_address = APP_BOARD_TOUCH_ADDRESS;                   //触摸地址 /* 触摸使用板级配置中的7位地址，与I2C适配只左移一次的约定一致。 */
    s_start_stage = 2U;
    app_platform_backlight(0U); /* 先把PWM设为0；port.backlight故意不绑定，底层布尔开关不能跳过亮度策略。 / Set zero duty; leave the driver's boolean backlight pin unbound. */
    APP_BOARD_BACKLIGHT_TIMER.Instance->EGR = TIM_EGR_UG;
    if (HAL_TIM_PWM_Start(&APP_BOARD_BACKLIGHT_TIMER, APP_BOARD_BACKLIGHT_CHANNEL) != HAL_OK)
        return display_start_failed(2U); /* 2=PWM启动失败，屏幕电源尚未打开。 / Error 2: PWM failed before rail enable. */
    backlight.Pin = LCD_BL_Pin;
    backlight.Mode = GPIO_MODE_AF_PP;
    backlight.Pull = GPIO_NOPULL;
    backlight.Speed = GPIO_SPEED_FREQ_LOW;
    backlight.Alternate = GPIO_AF2_TIM4;
    HAL_GPIO_Init(LCD_BL_GPIO_Port, &backlight); /* 定时器已输出0，再由强低GPIO切到AF，避免悬空窗口。 / Switch to AF only after zero-duty PWM is active. */
    if (!app_usb_power_ready_to_run())
        return display_start_failed(1U);
    HAL_GPIO_WritePin(SCREEN_POWER_EN_GPIO_Port, SCREEN_POWER_EN_Pin, GPIO_PIN_SET); /* PE15同时给LCD、LoRa与功放电源供电。 / PE15 controls the shared LCD/LoRa/amplifier rail. */
    s_start_stage = 3U;
    osDelay(200U); /* 电源稳定等待时LCD与触摸仍保持复位，背光始终0%。 / Keep both controllers reset and backlight off while the rail settles. */
    if (!app_usb_power_ready_to_run())
        return display_start_failed(1U);
    HAL_GPIO_WritePin(SCREEN_SD_CS_GPIO_Port, SCREEN_SD_CS_Pin, GPIO_PIN_SET); /* 屏幕附带SD保持未选中，避免SPI命令误入。 / Deselect the optional screen SD socket. */
    HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_SET);
    s_start_stage = 4U;
    if (ScreenBus_Bind(&port) != HAL_OK)
        return display_start_failed(3U); /* 3=端口绑定失败。 / Error 3: screen-port binding failed. */
    if (LCD_Init(0U) != HAL_OK)
        return display_start_failed(4U); /* 4=LCD初始化失败，保持USB诊断可用。 / Error 4: LCD initialization failed. */
    if (!app_usb_power_ready_to_run())
        return display_start_failed(1U);
    s_start_stage = 5U;
    HAL_GPIO_WritePin(TOUCH_BUS_EN_GPIO_Port, TOUCH_BUS_EN_Pin, GPIO_PIN_SET); /* LCD成功后再打开触摸通路，减少同时启用的负载。 / Enable touch only after LCD initialization succeeds. */
    s_touch_ready = Touch_Init() == HAL_OK;     //尝试初始化触摸 /* 触摸初始化结果独立保存，失败没有立即终止显示启动，后面touch_read会返回false。 */
    if (!s_touch_ready)
    {
        HAL_GPIO_WritePin(TOUCH_BUS_EN_GPIO_Port, TOUCH_BUS_EN_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(TOUCH_RST_GPIO_Port, TOUCH_RST_Pin, GPIO_PIN_RESET);
        s_start_error = 5U; /* 5=触摸降级，画面仍可使用；关闭故障触摸通路。 / Error 5: touch unavailable; keep the display usable. */
    }
#if defined(APP_DISPLAY_MAX_TEST) && APP_DISPLAY_MAX_TEST
    app_platform_backlight(100U); /* 仅在LCD/触摸初始化完成后进入满亮测试，之前仍0%。 / Enter full brightness only after display/touch initialization. */
#elif defined(APP_POWER_RECOVERY_TEST) && APP_POWER_RECOVERY_TEST
    app_platform_backlight(25U); /* 恢复候选从已测的25%起步，用户调亮仍受50%上限保护。 / Recovery starts at the measured 25 percent setting. */
#else
    app_platform_backlight(65U);        //启动背光 PWM /* 先设65%背光，设置服务后续可能再恢复用户亮度；这是初始值而非固定最终值。 */
#endif
    s_touch_retry_at = app_platform_time_ms() + 2000U;
    s_start_stage = 6U;
    return true; /* 表示显示及背光启动通过；触摸状态仍看s_touch_ready。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配：读取（app_platform_touch_read）。
 * EN: Display-flush adaptation: read (app_platform_touch_read).
 * 参数 / Parameters: app_touch_sample_t *sample
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, Touch_Read
 */
bool app_platform_touch_idle(void)
{
    /* Touch_Init把FT6336 R0xA4设为0：触点存在时INT保持低，松手为高。
     * 尚未就绪时不能把高电平当成有效松手，须让普通读取执行原有重试。 */
    return s_touch_ready && HAL_GPIO_ReadPin(TOUCH_INT_GPIO_Port, TOUCH_INT_Pin)==GPIO_PIN_SET;
}
bool app_platform_touch_read(app_touch_sample_t *sample)        //定义触摸读取接口 /* 向上层输出一次触摸样本，调用方必须传有效sample，当前不判NULL。 */
{
    TouchState touch;           //准备底层触摸结果 /* 临时保存底层多点触摸结果。 */
    memset(sample, 0, sizeof(*sample));     //如果不清空，调用者可能继续看到上一轮 /* 先把输出变为未按下/零坐标，读失败也不让上轮按下粘住。 */
    if (!s_touch_ready)
    {
        uint32_t now = app_platform_time_ms();
        if ((int32_t)(now - s_touch_retry_at) < 0 || !app_usb_power_ready_to_run()) return false;
        /* Retry only the touch controller; never reset LCD/shared DMA or the MCU.
         * 单次失败不再永久锁死输入；重试退避到30秒，不持续占用UI。 */
        HAL_GPIO_WritePin(TOUCH_BUS_EN_GPIO_Port, TOUCH_BUS_EN_Pin, GPIO_PIN_SET);
        s_touch_ready = Touch_Init() == HAL_OK;
        s_touch_failures = 0U;
        if (s_touch_ready)
        {
            if (s_start_error == 5U) s_start_error = 0U;
            s_touch_retry_delay = 2000U;
        }
        else
        {
            HAL_GPIO_WritePin(TOUCH_BUS_EN_GPIO_Port, TOUCH_BUS_EN_Pin, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(TOUCH_RST_GPIO_Port, TOUCH_RST_Pin, GPIO_PIN_RESET);
            s_start_error = 5U;
            if (s_touch_retry_delay < 30000U) s_touch_retry_delay *= 2U;
            if (s_touch_retry_delay > 30000U) s_touch_retry_delay = 30000U;
        }
        s_touch_retry_at = app_platform_time_ms() + s_touch_retry_delay;
        return false; /* Initialization is not a touch sample. */
    }
    if (Touch_Read(&touch) != HAL_OK)
    {
        if (++s_touch_failures >= 8U)
        {
            s_touch_ready = false;
            s_start_error = 5U;
            s_touch_retry_at = app_platform_time_ms() + 2000U;
        }
        return false;
    }
    s_touch_failures = 0U;
    sample->count = touch.count; /* 保留两指数量，触控板不能只看到point[0]。 */
    if (touch.count) /* 底层报告至少一个触点才把输出标为按下。 */
    {
        sample->pressed = true; /* 设置按下，后面复制第一触点坐标。 */
        sample->x = touch.point[0].x; /* 第一触点横坐标，保持普通LVGL控件的坐标语义。 */
        sample->y = touch.point[0].y; /* 同样取第一触点纵坐标。 */
    }
    if (touch.count == 2U) {
        sample->x2 = touch.point[1].x;
        sample->y2 = touch.point[1].y;
    }
    return true; /* 通信成功但count=0也返回true，区别“有效无触摸”和“读取失败”。 */
    /*返回值	sample->pressed	        含义
        true	true	            读取成功，有触摸
        true	false	            读取成功，没有触摸
        false	false	            未就绪或读取失败，输出已清空  */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配中的辅助函数 app_platform_rotate；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_rotate in Display-flush adaptation; see calls and return branches for its data flow.
 * 参数 / Parameters: bool landscape
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_display_wait, LCD_SetRotation
 */
bool app_platform_rotate(bool landscape)        //切换横竖屏 输入目标方向true  → 横屏  false → 竖屏 /* 旋转先协调旧刷新，避免改变地址方向时旧DMA仍在发像素。 */
{
    app_display_wait();     //先等当前显示传输结束 如果当前正在按旧方向向一个矩形写入像素，突然修改屏幕方向寄存器，会打乱当前传输的解释方式 /* 等待现有异步显示完成；此调用会推进LCD_Task，不是只轮询一个永远不变的标志。 */
    return LCD_SetRotation(landscape ? 1U : 0U) == HAL_OK;      //转换为底层方向编号并设置 /* 横屏选方向1，竖屏0；只返回底层旋转成功与否，UI须在成功后同步分辨率。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配中的辅助函数 app_display_flush；具体数据流见下面的调用和返回分支。
 * EN: Helper app_display_flush in Display-flush adaptation; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint16_t *pixels, app_display_done_fn done, void *context
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: LCD_IsBusy, LCD_FlushAsync
 */
/*x	更新区域左上角横坐标
y	更新区域左上角纵坐标
width	区域宽度
height	区域高度
pixels	像素数组的地址
done	结束后通知上层的函数
context	通知时原样交回的附带指针*/
bool app_display_flush(uint16_t x, uint16_t y, uint16_t width, uint16_t height, /* 定义刷新矩形的左上角与宽高，单位像素；本层不把它转换成完整帧缓存。 */
                       const uint16_t *pixels, app_display_done_fn done, void *context)     //提交一块像素，开始异步刷新 /* pixels是借用的RGB565缓冲，done/context用于完成通知；源内容须保持到完成。 */
{
    if (LCD_IsBusy())       //是否已有一次刷新尚未完成？ /* 一次只允许一个显示事务，已有在途刷新则拒绝，不覆盖旧回调上下文。 */
        return false;       //忙就拒绝新请求 /* 返回未接收，调用者仍拥有缓冲；不能因调用过flush就自动复用。 */
    s_done = done;          //保存上层的完成回调  因为本函数稍后会返回，而传输之后才完成。 所以回调地址需要保存在长期存在的位置。 /* 保存本次上层完成函数，供底层完成时转接。 */
    s_context = context;    //保存上下文  同理，保存上层附带的信息。 /* 保存关联对象地址，确保上层能识别是哪次刷新。 */
    if (LCD_FlushAsync(x, y, width, height, pixels, app_display_complete, NULL) != HAL_OK)  //向底层提交异步像素传输 /* 启动底层异步传输，回调由app_display_complete统一处理；成功启动不等于传输已结束。 */
    {
        s_done = NULL; /* 启动失败时清掉刚登记的回调，避免后来错误调用一个从未接受的事务。 */
        s_context = NULL; /* 同步清理上下文，保持空闲状态一致。 */
        return false; /* 告诉上层未接受，正常完成回调不会代替这次失败反馈。 */
    }
    return true; /* 表示刷新已启动；像素仍不可修改，必须等done。 */
    /*底层驱动完成
        ↓
    当前适配层的完成函数
        ↓
    上层UI提供的完成函数
    
    为什么需要中间这一层？
    因为这里要：
    清理本次保存状态。
    把 HAL 状态转成布尔结果。
    把上层上下文交还上层。*/
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配中的辅助函数 app_display_process；具体数据流见下面的调用和返回分支。
 * EN: Helper app_display_process in Display-flush adaptation; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: LCD_Task
 */
void app_display_process(void)      //推进一次显示工作 /* 由UI任务周期推进底层异步状态机，确保回调和收尾在预期上下文执行。 */
{
    LCD_Task(); /* 让LCD_Task处理DMA完成及分段发送等状态，不能认为启动DMA后永远不需要服务。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 显示刷新适配中的辅助函数 app_display_wait；具体数据流见下面的调用和返回分支。
 * EN: Helper app_display_wait in Display-flush adaptation; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: LCD_IsBusy, LCD_Task, osDelay
 */
void app_display_wait(void)     //必须等完时，怎样等待 /* 同步等待显示空闲，常用于旋转/休眠等需要排空事务的操作。 */
{
    /* LCD_Task 自带传输超时和 abort，缓冲仅在 DMA 停止后归还。 */
    while (LCD_IsBusy())        //只要还忙就继续 /* 只要底层仍忙就继续推进，不在这里建立额外显式超时。其有界性依赖底层错误/超时处理。 */
    {   
        LCD_Task();             //主动推进底层工作 /* 在等待中服务状态机，否则完成通知可能没机会被消费。 */
        if (LCD_IsBusy())       //推进之后，再检查是否仍忙 /* 处理后再看是否仍忙，避免刚完成还无谓延时一轮。 */
            (void)osThreadFlagsWait(APP_DISPLAY_DMA_FLAG, osFlagsWaitAny, 2U);
            /* DMA完成立即唤醒，避免每个小条带都凑整1ms；2tick回退仍推进超时/abort。
             * 标志保持到消费，不存在“先完成、再等待”丢唤醒；缓冲仍由LCD_Task确认后归还。 */
    }
}

/*第一步：UI 提交像素：
位置：x=10，y=30
大小：100×20
像素：2000个RGB565像素
完成回调：UI的刷新完成函数
上下文：LVGL显示驱动地址
进入 刷新提交函数。

第二步：适配层保存通知信息：
保存回调函数地址
保存显示驱动地址
然后把矩形和像素地址交给底层驱动。
这里没有复制整块像素数据。它借用上层的像素缓冲。
因此原来的 2000 个像素还必须留在原处，不能被重新绘制覆盖。

第三步：底层启动 DMA，提交接口返回：
如果启动成功，返回 true。
但此时可能仍在发送像素：
函数已经返回 ≠ DMA已经完成

第四步：UI 后续继续推进显示：
UI 主循环调用显示推进接口。
底层检查到传输完成或失败后，结束事务，调用适配层完成函数。

第五步：适配层转交结果：
取出保存的回调和上下文
清空自身的旧记录
把HAL结果转为true/false
通知UI

第六步：UI 通知 LVGL
UI 刷新完成回调最终通知 LVGL：
这次刷新已经结束，这块绘图缓冲可以再次使用。
这时 LVGL 才能放心把新的画面画进同一块内存。

最后：
硬件配置不等于硬件操作。
填写引脚结构体只是记录接线和有效电平；调用 GPIO/HAL 函数才真正操作硬件。
提交成功不等于传输成功。
返回值说明有没有接受请求，回调说明最终结果。
像素是借用，不是复制。
从成功提交到完成通知之间，上层必须保持缓冲有效且不修改。
完成回调由任务侧推进触发。
这里把底层传输结束和 UI/LVGL 通知连接起来，没有在 DMA 中断里直接执行整套界面操作。
这个文件的核心作用，就是管理“上层怎样使用硬件”和“一块像素缓冲什么时候可以安全归还”。
*/
