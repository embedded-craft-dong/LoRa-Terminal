/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_runtime.h
 * ZH: 任务装配、事件队列与运行健康监督。先创建服务资源再启动任务；监督任务统一检查进度，避免各任务自行喂狗掩盖卡死。
 * EN: Task assembly, event queue and health supervision.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_RUNTIME_H /* 防事件、任务和快照类型在同一编译单元重复定义。 */
#define APP_RUNTIME_H /* 设置运行时契约头标记。 */
#include <stdbool.h> /* 诊断状态和接口成功标志用bool。 */
#include <stdint.h> /* 事件时间、值、来源使用明确位宽。 */
/** 队列消息按值复制，绝不携带栈指针或 lv_obj_t。 */
typedef enum /* 规定跨任务输入事件的种类，不把底层GPIO电平直接交给UI。 */
{
    APP_EVENT_KEY_CLICK, /* 点击事件，具体哪个键由source区分。 */
    APP_EVENT_KEY_LONG, /* 长按事件，与点击走不同业务处理。 */
    APP_EVENT_ENCODER /* 旋转事件，方向/增量放value。 */
} app_event_kind_t; /* 事件种类类型名，枚举默认从0递增。 */
typedef struct /* 开始定义队列中复制的一条事件。 */
{
    app_event_kind_t kind; /* kind先说明如何解释value和source。 */
    uint32_t time_ms; /* 产生事件时的毫秒时间戳，不是队列接收时刻。 */
    int32_t value; /* 有符号值容纳旋钮正反增量；按键事件可保持0。 */
    uint8_t source; /* 单字节来源编号，例如0电源键、1旋钮按压。 */
} app_event_t; /* 结构是值对象，排队时复制字段，无需借用按键任务栈指针。 */
typedef enum /* 任务编号用于健康进度数组和静默确认位，顺序是接口约定。 */
{
    APP_TASK_UI, /* UI任务编号0。 */
    APP_TASK_INPUT, /* 输入任务编号1。 */
    APP_TASK_STORAGE, /* 存储任务编号2。 */
    APP_TASK_SENSORS, /* 传感器任务编号3。 */
    APP_TASK_AUDIO, /* 音频任务编号4。 */
    APP_TASK_LINKS /* 通信任务编号5；监督任务自己不列入这六个被监督对象。 */
} app_task_id_t; /* 定义任务编号类型，和APP_HEALTH_TASK_COUNT=6配套。 */
typedef enum /* 存储快照状态枚举，不把FatFs所有错误细节直接暴露成UI状态。 */
{
    APP_STORAGE_ABSENT, /* 卡不存在或未可用的缺席状态。 */
    APP_STORAGE_MOUNTING, /* 检测到介质并正在挂载，尚不能进行正常文件请求。 */
    APP_STORAGE_READY, /* 挂载完成、服务可接受文件操作；不保证后续每次读写都成功。 */
    APP_STORAGE_ERROR /* 存储错误，具体原因由快照error提供。 */
} app_storage_state_t; /* 状态类型名。 */
typedef struct /* 定义跨任务可复制存储状态。 */
{
    app_storage_state_t state; /* 当前总体介质状态。 */
    uint32_t generation; /* 介质代次用于识别拔卡重插，旧请求即使路径相同也不能污染新卡。 */
    uint32_t error; /* 平台/服务错误信息，0或具体码按发布者定义解释。 */
} app_storage_snapshot_t; /* 存储快照是值结构，不包含FatFs内部指针。 */
typedef struct /* 诊断快照汇总资源和健康观察，用于UI查看。 */
{
    uint32_t free_heap_bytes; /* 当前RTOS堆可用字节，不是LVGL私有堆总剩余。 */
    uint32_t minimum_heap_bytes; /* 运行以来最小可用RTOS堆字节，用于观察历史峰值。 */
    uint32_t /* 下一行数组的元素类型uint32，这两行合起来是一条声明。 */
        stack_free_bytes[7]; /* ui/input/storage/sensors/audio/links/supervisor，历史最小余量 */ /* 七个任务的栈可用量统计，包含监督；它与六业务任务枚举长度不同，不能错用同一循环上界。 */
    uint32_t dropped_events; /* 事件队列提交失败累计，揭示输入丢失，不表示所有业务消息丢失。 */
    bool task_health_ok; /* 最近一次监督计算是否健康，不能代替所有功能正确性判断。 */
} app_diagnostics_snapshot_t; /* 诊断快照类型名。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督：读取（app_runtime_diagnostics_read）。
 * EN: Task assembly, event queue and health supervision: read (app_runtime_diagnostics_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_runtime_diagnostics_read(app_diagnostics_snapshot_t *snapshot); /* 复制诊断状态给调用者，调用方提供可写对象；具体原子性看实现的临界保护。 */
/** 从 CubeMX defaultTask 调用一次。返回后 defaultTask 自行退出。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 先初始化服务和消息队列，再按栈大小/优先级创建七个任务；任何必要资源失败即返回false。
 * EN: Initialize services and the event queue before creating seven tasks; reject missing resources.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_runtime_start(void); /* 创建运行时资源并启动业务任务，false应进入启动故障处理。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督中的辅助函数 app_runtime_post；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_post in Task assembly, event queue and health supervision; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_runtime_post(const app_event_t *event); /* 向输入事件队列提交一条值副本；队列满可能false，不能默认每次点击都被消费。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督：接收（app_runtime_receive）。
 * EN: Task assembly, event queue and health supervision: receive (app_runtime_receive).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_runtime_receive(app_event_t *event); /* 从事件队列取一条，false表示本次未取到；不是等待用户输入的永久阻塞接口。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督中的辅助函数 app_runtime_progress；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_progress in Task assembly, event queue and health supervision; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_runtime_progress(app_task_id_t task); /* 任务完成一轮有意义的工作后报告进度，监督据此决定是否喂狗。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督中的辅助函数 app_runtime_storage_publish；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_storage_publish in Task assembly, event queue and health supervision; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_runtime_storage_publish(const app_storage_snapshot_t *snapshot); /* 存储任务发布新快照，其他任务通过read观察，避免直接摸FatFs状态。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督：读取（app_runtime_storage_read）。
 * EN: Task assembly, event queue and health supervision: read (app_runtime_storage_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_runtime_storage_read(app_storage_snapshot_t *snapshot); /* 复制当前存储快照给调用者。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督中的辅助函数 app_runtime_dropped_events；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_dropped_events in Task assembly, event queue and health supervision; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t app_runtime_dropped_events(void); /* 查询累计丢事件数供诊断。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 初始化显示/输入后持续推进LVGL和UI拥有的业务；休眠前等待所有UI资源静默。
 * EN: Initialize display/input, then advance LVGL and UI-owned work; quiesce UI resources before sleep.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_ui_task(void *argument); /* UI任务入口符合CMSIS的void*参数签名，由运行时创建，不由普通调用反复执行。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督：执行任务循环（app_input_task）。
 * EN: Task assembly, event queue and health supervision: run the task loop (app_input_task).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_input_task(void *argument); /* 输入任务入口，内部长期循环采样并发事件。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务装配、事件队列与运行健康监督：执行任务循环（app_storage_task）。
 * EN: Task assembly, event queue and health supervision: run the task loop (app_storage_task).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_storage_task(void *argument); /* 存储任务入口，是串行处理SD文件请求的执行者。 */
#endif /* 结束契约头保护。 */
