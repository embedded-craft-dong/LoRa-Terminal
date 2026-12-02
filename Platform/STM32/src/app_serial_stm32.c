/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_serial_stm32.c
 * ZH: UART DMA缓冲与接收序号。环形接收位置和回绕计数共同表示新字节，不能仅比较当前DMA位置。
 * EN: UART DMA buffers and receive sequence.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_serial_port.h" /* 实现Wi-Fi/LoRa共用串口契约，业务用逻辑串口编号而非HAL句柄。 */
#include "usart.h" /* 取得CubeMX配置的huart1/huart3及DMA连接。 */
#include "main.h" /* 取得LoRa AUX、Wi-Fi EN/BOOT等板级引脚。 */
#include <string.h> /* 发送时复制用户数据到驱动自己的持续缓冲，使用memcpy。 */
#define SERIAL_RX_BYTES 2048U /* 接收环形缓冲2048字节，必须保持2的幂，因为读取索引用位掩码代替取模。 */
#define SERIAL_TX_BYTES 1024U /* 单次异步发送最多1024字节，超过要由上层分包。 */
typedef struct /* 定义每个串口的独立状态及DMA缓冲。 */
{
    uint8_t rx[SERIAL_RX_BYTES], tx[SERIAL_TX_BYTES]; /* 接收和发送缓冲放在状态对象里，静态实例寿命贯穿运行期；链接位置必须DMA可达，不能随意移到CCM。 */
    volatile uint32_t wraps; /* wraps由DMA完成中断增加，volatile使任务看到更新；它不是自动加锁或防丢中断机制。 */
    volatile bool failed; /* failed由错误回调置位，任务轮询后恢复，避免在中断里做复杂重启。 */
    uint32_t tail, losses, tx_ms; /* tail是累计消费位置，losses统计异常/覆盖次数而非丢失字节数，tx_ms是最近一次发送启动时刻。 */
    bool started; /* 记录接收DMA是否已启动成功。 */
} serial_state_t; /* 完成串口状态类型。 */
static serial_state_t s_serial[APP_SERIAL_COUNT]; /* 每逻辑串口一个静态状态，不共用收发缓冲；默认清零。 */
void app_serial_wifi_pins(bool enabled, bool download)
{
    /* BOOT(GPIO9)先稳定，再改变EN；复位脉宽由links任务状态机保证，禁止忙等。 */
    HAL_GPIO_WritePin(WIFI_BOOT_GPIO_Port, WIFI_BOOT_Pin, download ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(WIFI_EN_GPIO_Port, WIFI_EN_Pin, enabled ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号中的辅助函数 handle；具体数据流见下面的调用和返回分支。
 * EN: Helper handle in UART DMA buffers and receive sequence; see calls and return branches for its data flow.
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: UART_HandleTypeDef *
 */
static UART_HandleTypeDef *handle(app_serial_id_t id) /* 内部函数把逻辑编号映射成HAL句柄。 */
{
    return id == APP_SERIAL_WIFI ? &huart1 : &huart3; /* Wi-Fi用USART1，其余分支用USART3；此函数自身不验证编号，调用者必须先valid。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：校验有效性（valid）。
 * EN: UART DMA buffers and receive sequence: validate (valid).
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: bool
 */
static bool valid(app_serial_id_t id) /* 集中验证逻辑串口编号范围。 */
{
    return (unsigned)id < APP_SERIAL_COUNT; /* 先转unsigned使负枚举也成为大值被拒绝，只接受小于APP_SERIAL_COUNT。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：启动/初始化（app_serial_start）。
 * EN: UART DMA buffers and receive sequence: start/initialize (app_serial_start).
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: valid, HAL_UART_Abort, handle, HAL_UART_Receive_DMA
 */
bool app_serial_start(app_serial_id_t id) /* 启动/重启该串口DMA接收，丢弃旧环形位置。 */
{
    serial_state_t *s; /* s将指向当前串口状态，尚未赋值前不能用。 */
    if (!valid(id)) /* 非法编号不能索引状态数组。 */
        return false; /* 返回失败，不触碰硬件。 */
    s = &s_serial[id]; /* 取得本串口状态地址，没有复制大缓冲。 */
    (void)HAL_UART_Abort(handle(id)); /* 中止现有收发，避免重启与旧DMA同时写缓冲；返回值当前被忽略，是恢复路径限制。 */
    s->tail = s->wraps = 0U; /* 消费累计位置和完成圈数一起归零，旧未处理字节不再交付；losses未清零以保留累计诊断。 */
    s->failed = false; /* 清历史错误标志，准备新一轮。 */
    s->started = HAL_UART_Receive_DMA(handle(id), s->rx, SERIAL_RX_BYTES) == HAL_OK; /* 启动2048字节DMA接收，HAL_OK才设started；必须由CubeMX配置循环DMA，本行本身不会切循环模式。 */
    return s->started; /* 返回接收启动结果，发送通道是否能立即用还需看HAL状态。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：请求停止（app_serial_stop）。
 * EN: UART DMA buffers and receive sequence: request stop (app_serial_stop).
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: valid, HAL_UART_Abort, handle
 */
void app_serial_stop(app_serial_id_t id) /* 停止逻辑串口，供掉电/休眠等调用。 */
{
    if (!valid(id)) /* 停止也要检查编号，不能向未知句柄Abort。 */
        return; /* 非法编号直接忽略。 */
    (void)HAL_UART_Abort(handle(id)); /* 中止收发并忽略返回，不能仅由这句保证硬件所有故障都恢复。 */
    s_serial[id].started = false; /* 标未启动，后续read/send将拒绝；若继续调用poll，它会重新启动，所以stop需配合上层停止轮询。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：轮询推进（app_serial_poll）。
 * EN: UART DMA buffers and receive sequence: poll/advance (app_serial_poll).
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: valid, handle, HAL_GetTick, app_serial_start
 */
void app_serial_poll(app_serial_id_t id) /* 任务定期检查串口状态并尝试恢复，不在ISR里做复杂HAL重启。 */
{
    serial_state_t *s; /* 本轮状态指针。 */
    if (!valid(id)) /* 先检查编号。 */
        return; /* 非法调用不操作。 */
    s = &s_serial[id]; /* 选本串口状态。 */
    if (s->failed || !s->started || handle(id)->RxState == HAL_UART_STATE_READY || /* 报错、未启动、或接收状态回READY（循环接收不应自然结束）都需要重启。 */
        (handle(id)->gState != HAL_UART_STATE_READY && /* 发送总状态不是READY时还检查发送是否超时。 */
         (uint32_t)(HAL_GetTick() - s->tx_ms) > 2000U)) /* 距发送启动超过2000毫秒才判断卡住；无符号差可跨tick回绕，前提间隔合理。 */
    {
        ++s->losses; /* 记录一次恢复/丢数据事件，不精确计丢了几个字符。 */
        (void)app_serial_start(id); /* 重新启动并显式丢弃返回；失败下次poll还会再尝试，不会凭一次调用保证恢复成功。 */
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号中的辅助函数 head；具体数据流见下面的调用和返回分支。
 * EN: Helper head in UART DMA buffers and receive sequence; see calls and return branches for its data flow.
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: handle, __get_PRIMASK, __HAL_DMA_GET_TC_FLAG_INDEX, __disable_irq, __HAL_DMA_GET_FLAG, __HAL_DMA_GET_COUNTER, __set_PRIMASK
 */
static uint32_t head(app_serial_id_t id) /* 估算DMA已经写到的累计位置，用圈数×容量加当前圈偏移。 */
{
    DMA_HandleTypeDef *d = handle(id)->hdmarx; /* 取该UART的接收DMA句柄；前提CubeMX已正确连接非空hdmarx。 */
    uint32_t mask = __get_PRIMASK(), wrap, pos, before, after, /* 保存当前PRIMASK，稍后恢复原状态而非无条件开中断；另准备圈数和采样值。 */
             flag = __HAL_DMA_GET_TC_FLAG_INDEX(d); /* 取得该DMA流传输完成标志位索引，不是所有流共用一个固定位。 */
    __disable_irq(); /* 暂时屏蔽普通中断，防RxCplt在采样中间增加wraps；DMA硬件本身仍继续传输。 */
    wrap = s_serial[id].wraps; /* 读取软件已计数的完成圈数。 */
    before = __HAL_DMA_GET_FLAG(d, flag); /* 先读硬件完成标志，判断是否已有完成但回调尚未处理。 */
    pos = SERIAL_RX_BYTES - __HAL_DMA_GET_COUNTER(d); /* 容量减DMA剩余计数，得到本圈写入位置；循环重装附近可能接近0或容量。 */
    after = __HAL_DMA_GET_FLAG(d, flag); /* 再读完成标志，检查读计数期间是否刚跨圈。 */
    if (after && !before) /* 后标志有而前标志无，说明采样过程中发生传输完成。 */
        pos = SERIAL_RX_BYTES - __HAL_DMA_GET_COUNTER(d); /* 重读DMA剩余计数，尽量使位置属于跨圈后的状态。 */
    if (after) /* 硬件完成尚待处理时，软件wraps还未反映本圈。 */
    {
        ++wrap; /* 在本次局部快照补一圈；不直接修改共享wraps，ISR稍后会更新。 */
        if (pos == SERIAL_RX_BYTES) /* 计数恰为容量代表边界瞬间，和补圈配合需要归为新圈起点。 */
            pos = 0U; /* 把边界偏移归零，防同一圈被加两次容量。 */
    }
    __set_PRIMASK(mask); /* 恢复调用前PRIMASK；若原来已关中断，此处仍保持关中断。 */
    return wrap * SERIAL_RX_BYTES + pos; /* 返回32位累计位置。成立依赖DMA完成中断及时处理，若长时间屏蔽导致多圈只保留一个TC标志，不能恢复丢掉的圈数。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：读取（app_serial_read）。
 * EN: UART DMA buffers and receive sequence: read (app_serial_read).
 * 参数 / Parameters: app_serial_id_t id, uint8_t *data, uint16_t capacity
 * 返回类型 / Return type: uint16_t
 * 阅读下游调用 / Follow calls: valid, head, __DMB
 */
uint16_t app_serial_read(app_serial_id_t id, uint8_t *data, uint16_t capacity) /* 从环形接收区复制最多capacity字节到调用者缓冲；返回实际交付数量，0也可能是无数据或错误。 */
{
    serial_state_t *s; /* 指向当前串口状态。 */
    uint32_t start, n, h, i; /* start为读取起点，n候选字节数，h硬件写位置快照，i为逐字节复制索引。 */
    if (!valid(id) || !data || !capacity || !s_serial[id].started) /* 编号、输出、容量和启动状态都必须有效，短路防越界索引。 */
        return 0U; /* 条件不满足交付0字节。 */
    s = &s_serial[id]; /* 取得状态。 */
    h = head(id); /* 读取本轮DMA累计头位置。 */
    start = s->tail; /* 保存读取前消费位置，用于复制后再检查是否被DMA追上。 */
    n = h - start; /* 累计头减尾得到未消费数，用无符号差支持正常32位回绕。 */
    if (n > SERIAL_RX_BYTES) /* 未消费数据超过缓冲容量说明旧字节已被覆盖。 */
    {
        ++s->losses; /* 记一次覆盖损失。 */
        s->tail = h; /* 消费位置追到最新头，丢弃无法确定连续性的旧内容。 */
        return 0U; /* 返回0，不把混杂数据交给协议解析器。 */
    }
    if (n > capacity) /* 可用字节超过用户输出容量时只取一部分。 */
        n = capacity; /* 将本次复制长度限制为capacity，剩余留待下次。 */
    __DMB(); /* 内存屏障约束访问顺序；不是暂停DMA或给任意缓存系统做cache invalidate。 */
    for (i = 0U; i < n; ++i) /* 逐字节复制这次选定范围。 */
        data[i] = s->rx[(start + i) & (SERIAL_RX_BYTES - 1U)]; /* 用&2047把累计位置映射到2048环形下标，可跨数组尾读回数组头；只有容量是2的幂才成立。 */
    __DMB(); /* 复制完成再设内存顺序屏障，然后复查硬件位置。 */
    h = head(id); /* DMA在CPU复制时仍运行，重新获取头。 */
    if (h - start > SERIAL_RX_BYTES) /* 若从读取起点算已超一圈，刚复制区可能在中途被覆盖。 */
    {
        ++s->losses; /* 记录一次丢数据事件。 */
        s->tail = h; /* 消费位置追到新头以重新建立边界。 */
        return 0U; /* 报告0，调用者必须忽略data里的这次已复制内容，不能“缓冲有字节”就拿来解析。 */
    }
    s->tail = start + n; /* 安全复制成功后才推进消费尾指针n字节。 */
    return (uint16_t)n; /* 返回交付量，n已被uint16容量限制，转换不丢范围。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：发送/提交（app_serial_send）。
 * EN: UART DMA buffers and receive sequence: send/submit (app_serial_send).
 * 参数 / Parameters: app_serial_id_t id, const uint8_t *data, uint16_t bytes
 * 返回类型 / Return type: app_serial_result_t
 * 阅读下游调用 / Follow calls: valid, handle, HAL_GPIO_ReadPin, memcpy, HAL_GetTick, HAL_UART_Transmit_DMA
 */
app_serial_result_t app_serial_send(app_serial_id_t id, const uint8_t *data, uint16_t bytes) /* 异步发送接口，成功仅代表DMA启动，不代表最后一位已离开发送引脚。 */
{
    HAL_StatusTypeDef result; /* 保存HAL启动结果。 */
    if (!valid(id) || !data || !bytes || bytes > SERIAL_TX_BYTES || !s_serial[id].started) /* 拒绝非法编号、NULL、0字节、超1024和未启动串口。 */
        return APP_SERIAL_ERROR; /* 输入/状态不合法报ERROR，不伪装BUSY让上层无限重试。 */
    if (handle(id)->gState != HAL_UART_STATE_READY) /* 上一次发送未结束时不覆盖tx缓冲。 */
        return APP_SERIAL_BUSY; /* 返回BUSY要求调用者稍后重试；这里依赖串口单任务所有者，检查状态和复制不是跨任务互斥事务。 */
    if (id == APP_SERIAL_RADIO && /* LoRa还需受模块AUX流控约束，Wi-Fi不走此条件。 */
        HAL_GPIO_ReadPin(LORA_AUX_GPIO_Port, LORA_AUX_Pin) == GPIO_PIN_RESET) /* AUX低表示当前不能开始发送，不能只看UART空闲就塞给模块。 */
        return APP_SERIAL_BUSY; /* 流控忙返回BUSY，保留上层数据。 */
    memcpy(s_serial[id].tx, data, bytes); /* 复制到驱动静态tx缓冲，调用者在函数返回后可复用原data；DMA不会继续借用原指针。 */
    s_serial[id].tx_ms = HAL_GetTick(); /* 记录本次启动时间，poll用它检测2秒卡住。 */
    result = HAL_UART_Transmit_DMA(handle(id), s_serial[id].tx, bytes); /* 启动DMA发送驱动自己的缓冲，耗时发送交给硬件。 */
    return result == HAL_OK     ? APP_SERIAL_OK /* HAL_OK映射为已接受发送。 */
           : result == HAL_BUSY ? APP_SERIAL_BUSY /* HAL_BUSY映射成可重试忙。 */
                                : APP_SERIAL_ERROR; /* 其余HAL状态统一报ERROR。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号中的辅助函数 app_serial_losses；具体数据流见下面的调用和返回分支。
 * EN: Helper app_serial_losses in UART DMA buffers and receive sequence; see calls and return branches for its data flow.
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: valid
 */
uint32_t app_serial_losses(app_serial_id_t id) /* 查询该串口累计异常/覆盖次数。 */
{
    return valid(id) ? s_serial[id].losses : 0U; /* 编号有效返回losses，无效返回0；0不能区分无错误和无此串口。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号中的辅助函数 app_serial_wifi_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_serial_wifi_power in UART DMA buffers and receive sequence; see calls and return branches for its data flow.
 * 参数 / Parameters: bool enabled
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: HAL_GPIO_WritePin
 */
void app_serial_wifi_power(bool enabled) /* 控制Wi-Fi模块使能及启动模式脚，不处理AT网络连接。 */
{
    HAL_GPIO_WritePin(WIFI_BOOT_GPIO_Port, WIFI_BOOT_Pin, GPIO_PIN_SET); /* 先把BOOT拉高，确保正常启动模式；不是进入下载模式。 */
    HAL_GPIO_WritePin(WIFI_EN_GPIO_Port, WIFI_EN_Pin, enabled ? GPIO_PIN_SET : GPIO_PIN_RESET); /* enabled真拉高EN使能、假拉低复位/关闭；实际电源是否断开取决于硬件，EN低不等于切断VCC。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号中的辅助函数 HAL_UART_RxCpltCallback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_UART_RxCpltCallback in UART DMA buffers and receive sequence; see calls and return branches for its data flow.
 * 参数 / Parameters: UART_HandleTypeDef *h
 * 返回类型 / Return type: void
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h) /* HAL循环接收完整缓冲回调，通常在中断上下文。 */
{
    if (h == &huart1) /* 只认Wi-Fi对应句柄，不把别的UART完成当本环形跨圈。 */
        ++s_serial[APP_SERIAL_WIFI].wraps; /* Wi-Fi软件圈数加1，不在中断里解析协议或复制大量数据。 */
    else if (h == &huart3) /* 再判断LoRa句柄。 */
        ++s_serial[APP_SERIAL_RADIO].wraps; /* LoRa独立圈数加1。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号中的辅助函数 HAL_UART_ErrorCallback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_UART_ErrorCallback in UART DMA buffers and receive sequence; see calls and return branches for its data flow.
 * 参数 / Parameters: UART_HandleTypeDef *h
 * 返回类型 / Return type: void
 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *h) /* HAL错误中断回调，仅发布错误标志。 */
{
    if (h == &huart1) /* Wi-Fi句柄的错误只影响Wi-Fi状态。 */
        s_serial[APP_SERIAL_WIFI].failed = true; /* 置failed，后续任务poll负责Abort和重启。 */
    else if (h == &huart3) /* LoRa对应独立状态。 */
        s_serial[APP_SERIAL_RADIO].failed = true; /* 置LoRa错误待恢复标志，不在此等待模块或调用长超时操作。 */
}

bool app_serial_radio_aux(void)
{
    return HAL_GPIO_ReadPin(LORA_AUX_GPIO_Port,LORA_AUX_Pin)==GPIO_PIN_SET;
}
