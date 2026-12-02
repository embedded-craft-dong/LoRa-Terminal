/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Runtime/src/app_runtime.c
 * ZH: 任务装配、事件队列与运行健康监督。先创建服务资源再启动任务；监督任务统一检查进度，避免各任务自行喂狗掩盖卡死。
 * EN: Task assembly, event queue and health supervision.
 * 上下文 / Context: 启动时装配任务；共享快照使用短临界区。 / Assemble tasks at startup; protect shared snapshots with short critical sections.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_feedback.h" /* 反馈服务要在输入任务启动前建好资源，任务随后推进振动而非自行初始化两次。 */
#include "app_runtime.h" /* 本模块实现运行时契约，包括事件队列、进度和诊断快照。 */
#include "app_platform.h" /* 使用平台时间、故障、看门狗及镜像确认，不直接在runtime写寄存器。 */
#include "app_health.h" /* 引入纯健康判断算法，运行时负责它的并发保护和时间来源。 */
#include "app_boot_health.h" /* 新镜像确认要求连续健康活动窗口，不能只因为进了main就标成功。 */
#include "app_update.h" /* 升级服务是启动时必须准备的组件之一。 */
#include "app_transfer.h" /* 准备传输协议服务，再由链路任务推进。 */
#include "app_file_radio.h" /* 无线文件服务使用持久化和传输资源，启动顺序确保资源先存在。 */
#include "app_mail.h" /* 邮件服务在启动装配中初始化。 */
#include "app_i2c.h" /* I2C锁和通知要先于传感器/音频任务创建。 */
#include "app_sensors.h" /* 传感器任务入口和相关类型供任务装配使用。 */
#include "app_storage.h" /* 存储服务资源先建，再创建唯一文件系统拥有者任务。 */
#include "app_audio.h" /* 音频任务及服务资源在本模块统一装配。 */
#include "app_links.h" /* 链路任务负责通信轮询，启动函数只建资源不等于网络连接。 */
#include "app_clock.h" /* 时钟服务在任务并发使用前启动。 */
#include "app_cloud.h" /* 云服务初始化先于业务请求。 */
#include "app_settings.h" /* 设置服务的内存状态/同步资源启动时建立，落盘属于后续任务工作。 */
#include "app_power.h" /* 监督需要电源协调接口决定睡眠与新镜像健康条件。 */
#include "cmsis_os2.h" /* 使用CMSIS-RTOS2队列和线程API，不能把它们与裸FreeRTOS单位随意互换。 */
#include "FreeRTOS.h" /* 提供FreeRTOS内核配置和类型。 */
#include "task.h" /* 使用短临界区、堆诊断等具体FreeRTOS能力，说明本文件不是完全与RTOS实现无关。 */
#include <string.h> /* 提供本文件可能使用的标准内存操作声明，不会在include时执行清零。 */
#define APP_EVENT_CAPACITY 24U /* 事件队列最多24份固定大小消息；容量有限，拥塞时post返回false并统计丢失。 */
#define APP_HEALTH_TIMEOUT_MS 10000U /* 健康算法允许任务最长10000ms无进展，不能把它与硬件IWDG约8秒混成同一门限。 */
static osMessageQueueId_t s_events; /* 保存RTOS队列句柄，静态初始化为NULL；创建前post/receive拒绝使用。 */
static app_health_state_t s_health; /* 六业务任务的最后进度和seen位图，由短临界区保护。 */
static app_storage_snapshot_t s_storage; /* 存储任务发布的共享卷快照，runtime只转存，不直接操作FatFs。 */
static uint32_t s_dropped_events; /* 累计入队失败数量，诊断拥塞；不是当前队列长度。 */
static bool s_started; /* 记录是否已经尝试启动，失败后也不允许简单重新创建一半资源。 */
static osThreadId_t s_threads[7]; /* 保存七个线程句柄用于检查创建结果和采集栈余量；健康业务集合只有六个，不包括监督自己。 */
static app_diagnostics_snapshot_t s_diagnostics; /* 对外发布一次采集的诊断快照，读者不会直接逐个读取内核内部变量。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 周期检查所有任务进度、采集堆栈水位；健康时喂狗，持续健康后确认新镜像。
 * EN: Check task progress and memory watermarks; feed the watchdog only when healthy and confirm a healthy image.
 * 参数 / Parameters: void *argument
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms, taskENTER_CRITICAL, taskEXIT_CRITICAL, app_health_check, xPortGetFreeHeapSize, xPortGetMinimumEverFreeHeapSize, app_runtime_dropped_events, osThreadGetStackSpace, app_platform_watchdog_start, app_platform_watchdog_refresh ...
 */
static void app_supervisor_task(void *argument) /* 监督线程入口；不负责业务绘图/文件工作，只聚合进度、喂狗、确认镜像和协调电源。 */
{
    bool watchdog_started = false; /* 本线程是否已切换为运行期看门狗预算，false不代表硬件此前未启动。 */
    app_boot_health_t boot_health = {0}; /* 连续健康观察的私有状态清零，observing/attempted从false开始。 */
    uint32_t started_ms = app_platform_time_ms(); /* 记录监督线程启动时刻，15秒宽限始终相对它，不随每次不健康重置。 */
    (void)argument; /* 线程参数未用，显式忽略，避免告警。 */
    for (;;) /* 监督线程持续运行，局部watchdog_started和boot_health跨循环保留。 */
    {
        app_health_state_t health; /* 本轮健康局部副本，离开临界区后可安全做较长判断。 */
        bool healthy; /* 保存本轮所有业务任务是否健康的结果，供后面多处分支共用。 */
        taskENTER_CRITICAL(); /* 进入短临界区，防止其他任务在复制健康结构体中途更新字段。 */
        health = s_health; /* 按值复制共享健康状态，后续检查的是一致快照而非不断变化的对象。 */
        taskEXIT_CRITICAL(); /* 尽快退出临界区，后面循环判断和诊断不能都屏蔽相关抢占。 */
        healthy = app_health_check(&health, app_platform_time_ms(), APP_HEALTH_TIMEOUT_MS); /* 以当前毫秒和10秒门限检查快照；结果既要求见过全部任务，也要求没有过期者。 */
        {
            app_diagnostics_snapshot_t diagnostics = {0}; /* 诊断局部结构先清零，避免未填字段带出栈垃圾。 */
            unsigned index; /* 遍历线程句柄的下标。 */
            diagnostics.free_heap_bytes = (uint32_t)xPortGetFreeHeapSize(); /* 取当前FreeRTOS堆可用字节，不是LVGL专用堆剩余，也不是链接器静态剩余。 */
            diagnostics.minimum_heap_bytes = (uint32_t)xPortGetMinimumEverFreeHeapSize(); /* 取内核运行以来最小可用堆，反映峰值压力，通常不会随释放而回升。 */
            diagnostics.dropped_events = app_runtime_dropped_events(); /* 获取累计事件丢失数，读取接口内部保护共享统计。 */
            diagnostics.task_health_ok = healthy; /* 把本轮健康结果一起放进诊断，UI看到的是这次采样时刻状态。 */
            for (index = 0U; index < 7U; ++index) /* 遍历七个已创建线程，监督自己也参与栈诊断。 */
                diagnostics.stack_free_bytes[index] = /* 为当前线程填写栈余量，具体值由下一行条件表达式给出。 */
                    s_threads[index] ? osThreadGetStackSpace(s_threads[index]) : 0U; /* 句柄存在才查询栈空间，否则记0，不把NULL传给RTOS。此接口单位为字节，不等于任务栈分配大小。 */
            taskENTER_CRITICAL(); /* 进入短临界区发布完整诊断，避免读者看到一半新一半旧。 */
            s_diagnostics = diagnostics; /* 整体复制局部诊断到共享对象。 */
            taskEXIT_CRITICAL(); /* 发布完成马上退出保护。 */
        }
        if (healthy) /* 只有业务健康才进入正常喂狗路径。 */
        {
            if (!watchdog_started) /* 首次健康时切换看门狗预算，后面周期只刷新不重复配置。 */
            {
                app_platform_watchdog_start(); /* 调用平台把启动期预算改为运行期预算；此函数配置失败会走平台故障路径。 */
                watchdog_started = true; /* 记已执行配置步骤；它不读取硬件来验证寄存器，只依赖平台函数成功返回。 */
            }
            app_platform_watchdog_refresh(); /* 健康情况下喂一次硬件看门狗；不能为了防复位把此行移到无条件循环末尾。 */
        }
        else if ((uint32_t)(app_platform_time_ms() - started_ms) > 15000U) /* 本轮不健康且监督启动超过15秒则走故障；在宽限内也不会进入健康喂狗分支。硬件仍可能独立先复位。 */
        {
            /* 丢失任务进度时禁止继续喂狗，记录原因后复位。 */
            app_platform_fault(0x1001U); /* 用0x1001记录业务进度不健康并复位；仅当CPU来得及执行才留下软件原因。 */
        }
        { // 变量出了{}就会被销毁
            app_power_snapshot_t power; /* 获取电源模式以排除睡眠/转换期间的新固件健康累计。 */
            bool active = app_power_read(&power) && power.mode == APP_POWER_ACTIVE; /* 只有成功取到快照且模式ACTIVE才为true，失败不允许确认新镜像。 */
            if (app_boot_health_observe(&boot_health, app_platform_time_ms(), healthy && active) && /* 健康且活动持续够久时observe返回一次true，才执行下一行真正确认；&&短路避免每轮都写Flash。 */
                !app_platform_boot_confirm()) /* 平台确认返回false才进入故障分支；observe为false时不会调用确认。 */
                app_platform_fault(0x1003U); /* 记录0x1003说明镜像确认动作失败，不能继续把它当作已接受的新版本。 */
        }
        if (healthy) /* 电源监督只在业务健康时推进，防止任务已卡住仍尝试复杂睡眠转换。 */
            app_power_supervise(); /* 执行自动睡眠判断、ACK等待及STOP/OFF协调。 */
        osDelay(250U); /* 阻塞250tick让其他任务运行，约每250ms检查一次，不是CPU忙等。 */
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 先初始化服务和消息队列，再按栈大小/优先级创建七个任务；任何必要资源失败即返回false。
 * EN: Initialize services and the event queue before creating seven tasks; reject missing resources.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osKernelGetTickFreq, app_i2c_start, app_storage_start, app_feedback_start, app_audio_start, app_links_start, app_clock_start, app_cloud_start, app_settings_start, app_power_start ...
 */
bool app_runtime_start(void) /* 统一装配资源和线程，返回bool供默认任务决定是否故障复位；不是可随时重复调用的重启接口。 */
{
    const osThreadAttr_t ui = {.name = "ui", .stack_size = 8192U, .priority = osPriorityNormal}; /* UI线程描述：8192字节栈、Normal优先级；这里只定义属性还没有创建线程。 */
    const osThreadAttr_t input = { /* 开始输入线程属性，下一行填具体参数。 */
        .name = "input", .stack_size = 2048U, .priority = osPriorityAboveNormal}; /* 输入用2048字节栈、AboveNormal，让采样及时但仍通过延时释放CPU。 */
    const osThreadAttr_t storage = { /* 开始存储线程描述，慢I/O由专门任务拥有。 */
        .name = "storage", .stack_size = 6144U, .priority = osPriorityNormal}; /* 原配置说明：存储6144字节栈、BelowNormal；更低调度优先级不代表磁盘操作可以无上限阻塞。现在提升到Normal与UI按1ms时片轮转，避免连续绘图饿住SD预读，仍低于AboveNormal音频；2ms单步和单一文件系统拥有者保持。 / Share CPU with UI while remaining below audio; retain bounded steps and one storage owner. */
    const osThreadAttr_t sensors = { /* 开始传感器线程属性。 */
        .name = "sensors", .stack_size = 3072U, .priority = osPriorityBelowNormal}; /* 传感器3072字节栈、BelowNormal，周期采集不抢占高优先级实时工作过久。 */
    const osThreadAttr_t audio = { /* 音频线程属性单独列出。 */
        .name = "audio", .stack_size = 4096U, .priority = osPriorityAboveNormal}; /* 音频4096字节栈、AboveNormal，为DMA半缓冲/文件推进留较及时响应。 */
    const osThreadAttr_t links = { /* 链路线程属性开始。 */
        .name = "links", .stack_size = 4096U, .priority = osPriorityAboveNormal}; /* 链路4096字节栈、AboveNormal，但不能用无限解析循环压住其他同优先级任务。 */
    const osThreadAttr_t supervisor = { /* 监督线程属性开始。 */
        .name = "supervisor", .stack_size = 2048U, .priority = osPriorityHigh}; /* 监督2048字节栈、High，让健康判定及时运行；它必须主动delay，不能高优先级空转。 */
    if (s_started || osKernelGetTickFreq() != 1000U) /* 重复启动或tick不是1000Hz都拒绝；后面一些tick常量按毫秒设计，因此必须守住该前提。 */
        return false; /* 返回失败，默认任务会处理；不是静默接受错误时基。 */
    s_started = true; /* 先标已尝试启动，后续分配失败也不允许再次调用造成重复资源。 */
    if (!app_i2c_start() || !app_storage_start() || !app_feedback_start() || !app_audio_start() || /* 依次启动I2C、存储、反馈、音频；||任一失败即短路，后续服务不再调用。 */
        !app_links_start() || !app_clock_start() || !app_cloud_start() || !app_settings_start() || /* 前组成功后继续链路、时钟、云、设置初始化；不是创建这些业务线程。 */
        !app_power_start() || !app_update_start() || !app_transfer_start() || /* 再建立电源、升级、传输服务；失败不会自动销毁前面资源。 */
        !app_file_radio_start() || !app_mail_start()) /* 最后初始化无线文件和邮件；多行共同构成一个失败条件。 */
        return false; /* 任何必要服务失败就拒绝继续创建线程，交给启动故障路径。 */
    s_events = osMessageQueueNew(APP_EVENT_CAPACITY, sizeof(app_event_t), NULL); /* 建立容量24、每条sizeof(app_event_t)的队列；消息按值拷贝，没有在这里分配业务指针对象。 */
    if (!s_events) /* NULL句柄表示队列创建失败，后面的任务不能安全使用它。 */
        return false; /* 拒绝启动而不是让任务运行到post时才不断丢消息。 */
    s_threads[0] = osThreadNew(app_ui_task, NULL, &ui); /* 创建UI任务，NULL是任务参数，&ui是属性指针；保存返回句柄用于诊断。 */
    s_threads[1] = osThreadNew(app_input_task, NULL, &input); /* 创建输入任务；新线程可能按调度优先级开始执行，不能想当然认为所有任务都等本函数返回才运行。 */
    s_threads[2] = osThreadNew(app_storage_task, NULL, &storage); /* 创建唯一存储任务，邮箱等服务资源此前已建好。 */
    if (!s_threads[0] || !s_threads[1] || !s_threads[2]) /* 检查前三个必需线程是否都创建成功。 */
        return false; /* 任一失败返回false，但已成功创建的线程不会自动消失；默认任务故障复位负责终止这个半启动系统。 */
    s_threads[3] = osThreadNew(app_sensors_task, NULL, &sensors); /* 创建传感器任务并保存句柄。 */
    if (!s_threads[3]) /* 独立检查该线程创建结果。 */
        return false; /* 失败进入启动错误路径。 */
    s_threads[4] = osThreadNew(app_audio_task, NULL, &audio); /* 创建音频业务线程，不能与音频DMA中断回调混成同一个执行上下文。 */
    s_threads[5] = osThreadNew(app_links_task, NULL, &links); /* 创建通信线程，网络/无线协议随后由它推进。 */
    s_threads[6] = osThreadNew(app_supervisor_task, NULL, &supervisor); /* 创建监督线程，使任务进度有统一检查者。 */
    if (!s_threads[4] || !s_threads[5] || !s_threads[6]) /* 三个后续线程也全部必须创建成功。 */
        return false; /* 拒绝缺少监督或关键业务线程的半成品运行状态。 */
    return true; /* 服务、队列、七线程均已建立；不表示SD已挂载、WiFi已联网或所有功能已验收。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督中的辅助函数 app_runtime_post；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_post in Task assembly, event queue and health supervision; see calls and return branches for its data flow.
 * 参数 / Parameters: const app_event_t *event
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMessageQueuePut, taskENTER_CRITICAL, taskEXIT_CRITICAL
 */
bool app_runtime_post(const app_event_t *event) /* 接收调用方事件指针，复制进队列；本函数不会直接调用LVGL。 */
{
    if (!event || !s_events) /* 指针无效或队列未建立时拒绝，防止非法读取或向NULL队列写。 */
        return false; /* 未接受事件，调用者需自行选择重试/忽略。 */
    if (osMessageQueuePut(s_events, event, 0U, 0U) == osOK) /* 以优先级0、不等待方式拷贝消息；若队列满立即失败，不把输入任务堵在UI速度上。 */
        return true; /* 成功仅表示队列接受，UI还可能稍后才取到。 */
    taskENTER_CRITICAL(); /* 入队失败后保护共享丢失计数，防多个生产者同时自增丢更新。 */
    ++s_dropped_events; /* 累计一次失败，诊断拥塞；此处没有将消息保存到其他备用队列。 */
    taskEXIT_CRITICAL(); /* 统计完成退出临界区。 */
    return false; /* 向生产者报告失败；编码器会保留旧计数基准，而普通按键当前选择忽略返回。 */
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督：接收（app_runtime_receive）。
 * EN: Task assembly, event queue and health supervision: receive (app_runtime_receive).
 * 参数 / Parameters: app_event_t *event
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMessageQueueGet
 */
bool app_runtime_receive(app_event_t *event) /* UI等消费者传入输出对象，尝试取一条消息，不等待。 */
{
    return event && s_events && osMessageQueueGet(s_events, event, NULL, 0U) == osOK; /* 先验证输出指针与队列，再Get；最后超时0。true表示event已填入一个有效消息，false时不要把旧event当新消息处理。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督中的辅助函数 app_runtime_progress；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_progress in Task assembly, event queue and health supervision; see calls and return branches for its data flow.
 * 参数 / Parameters: app_task_id_t task
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms, taskENTER_CRITICAL, app_health_progress, taskEXIT_CRITICAL
 */
void app_runtime_progress(app_task_id_t task) /* 业务任务主动报告一个推进点，由统一健康状态记录，不直接喂硬件狗。 */
{
    uint32_t now_ms = app_platform_time_ms(); /* 读取当前平台毫秒，统一所有任务的时基。 */
    taskENTER_CRITICAL(); /* 保护共享状态的时间和seen位更新。 */
    app_health_progress(&s_health, (unsigned)task, now_ms); /* 调用纯算法记该任务进度，编号转换后算法会检查范围。 */
    taskEXIT_CRITICAL(); /* 更新完成解锁，不能把任务全部业务工作放在这个临界区里。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督中的辅助函数 app_runtime_storage_publish；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_storage_publish in Task assembly, event queue and health supervision; see calls and return branches for its data flow.
 * 参数 / Parameters: const app_storage_snapshot_t *snapshot
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: taskENTER_CRITICAL, taskEXIT_CRITICAL
 */
void app_runtime_storage_publish(const app_storage_snapshot_t *snapshot) /* 存储任务发布自己的卷状态副本；snapshot必须有效，当前函数未做NULL检查。 */
{
    taskENTER_CRITICAL(); /* 防止读者在多字段结构体复制中途取到混合快照。 */
    s_storage = *snapshot; /* 把调用方指向的结构体整体复制，不保存它的指针，所以局部变量稍后失效无碍。 */
    taskEXIT_CRITICAL(); /* 共享卷状态发布完毕退出临界区。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督：读取（app_runtime_storage_read）。
 * EN: Task assembly, event queue and health supervision: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *snapshot
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: taskENTER_CRITICAL, taskEXIT_CRITICAL
 */
void app_runtime_storage_read(app_storage_snapshot_t *snapshot) /* 读者提供输出结构体地址，取得最近一次发布的卷状态。 */
{
    taskENTER_CRITICAL(); /* 与发布者同样用短临界区保护复制。 */
    *snapshot = s_storage; /* 复制共享快照到调用方，后续可锁外使用，但不会自动跟随变化。 */
    taskEXIT_CRITICAL(); /* 复制结束退出保护。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督中的辅助函数 app_runtime_dropped_events；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_dropped_events in Task assembly, event queue and health supervision; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: taskENTER_CRITICAL, taskEXIT_CRITICAL
 */
uint32_t app_runtime_dropped_events(void) /* 读取累计丢失数量的接口，调用者不直接访问静态变量。 */
{
    uint32_t count; /* 局部暂存，避免离开临界区后再次读取变化中的共享数。 */
    taskENTER_CRITICAL(); /* 保护读取，和写者使用一致同步方式。 */
    count = s_dropped_events; /* 取得当前累计值。 */
    taskEXIT_CRITICAL(); /* 拿到局部值后立即退出保护。 */
    return count; /* 返回这次快照，不代表返回瞬间之后没有新的丢失。 */
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督：读取（app_runtime_diagnostics_read）。
 * EN: Task assembly, event queue and health supervision: read (app_runtime_diagnostics_read).
 * 参数 / Parameters: app_diagnostics_snapshot_t *snapshot
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: taskENTER_CRITICAL, taskEXIT_CRITICAL
 */
void app_runtime_diagnostics_read(app_diagnostics_snapshot_t *snapshot) /* 向调用者复制诊断对象，包含堆余量、任务栈和健康信息；输出指针由调用契约保证有效。 */
{
    taskENTER_CRITICAL(); /* 短保护避免与监督发布交错。 */
    *snapshot = s_diagnostics; /* 整体复制最近一次监督采样结果，不在这个读取接口重新查询全部任务。 */
    taskEXIT_CRITICAL(); /* 复制完立即解除临界区。 */
}
