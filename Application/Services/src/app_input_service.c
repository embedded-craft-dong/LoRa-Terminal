/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_input_service.c
 * ZH: 实体按键与编码器输入。候选电平稳定后才改变按键状态；开机按住的键必须先释放。
 * EN: Physical key and encoder input.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_input.h" /* 引入独立去抖/长按状态机，采样任务不重复实现算法。 */
#include "app_feedback.h" /* 输入周期顺便推进马达反馈状态机，避免额外创建一个仅等待振动的任务。 */
#include "app_platform.h" /* 通过平台读键/编码器/时间，业务不绑定GPIO端口。 */
#include "app_runtime.h" /* 通过运行时事件队列把动作交给UI，另报告任务进度。 */
#include "app_power.h" /* 参与休眠确认和输入唤醒，防休眠中照常执行点击业务。 */
#include "cmsis_os2.h" /* 需要内核tick与绝对期限延时。 */
#include <limits.h> /* limits标准头当前未见实际标识使用，不应把它说成已经执行了边界检查。 */
/*
读取硬件
   ↓
调用按键算法 / 计算编码器变化
   ↓
判断当前是否需要唤醒
   ↓
把正常操作放进消息队列
   ↓
报告任务仍在运行
   ↓
等待下一个扫描时刻，再来一轮
*/
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 实体按键与编码器输入：执行任务循环（app_input_task）。
 * EN: Physical key and encoder input: run the task loop (app_input_task).
 * 参数 / Parameters: void *argument
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_input_start, app_platform_fault, app_key_init, app_platform_key_pressed, app_platform_time_ms, app_platform_encoder_count, osKernelGetTickCount, app_power_read, app_feedback_step, app_power_ack ...
 */
void app_input_task(void *argument) /* FreeRTOS输入任务唯一执行入口，正常运行不返回。 */
{
    app_key_state_t keys[2];        //创建两个按键的记录表: 0电源键 , 1编码器按压键 /* 两个按键各自持有独立去抖历史，整个任务生命周期都在栈上保留。 */
    uint32_t encoder_previous, deadline; /* encoder_previous保存已成功交付的计数基线，deadline是下一次内核唤醒tick。两者不是同一个时间单位。 */
    /*encoder_previous：编码器计算增量时使用的旧计数基准。
    deadline：下一次计划扫描的系统节拍时刻。*/
    unsigned key;       //用它依次访问编号 0 和 1 的按键。 /* key作为0/1循环索引。 */
    (void)argument;     //这个函数不需要使用它 避免编译器报告“参数未使用”。 /* 显式忽略CMSIS传来的入口参数，当前任务不靠参数配置。 */
    if (!app_platform_input_start()) /* 启动硬件编码器计数，如果失败不能继续用未工作的计数器。 */
        app_platform_fault(0x2001U); /* 以2001故障码进入统一故障处理。 */
    for (key = 0; key < 2U; ++key)      //依次初始化两个按键 /* 初始化两个键。 */
        app_key_init(&keys[key], app_platform_key_pressed(key), app_platform_time_ms()); /* 以每个键当前真实电平初始化，防上电时仍按住电源键触发一次假长按；每次取平台毫秒时间。 */
    encoder_previous = app_platform_encoder_count();  //读取当前编码器计数，作为初始基准 /* 读初始编码器基线，防把上电初始计数当一次旋转。 */
    /*时间来源	    本文件中的用途
    平台毫秒时间	按键消抖、长按、事件时间
    操作系统 tick	安排任务什么时候再次运行 */
    deadline = osKernelGetTickCount(); /* 建立绝对调度起点；osKernelGetTickCount是内核tick，不自动等于毫秒。 */
    for (;;) /* 永久采样循环，每轮末尾用osDelayUntil让出CPU。 */
    {
        app_power_snapshot_t power;     //创建一个结构体变量，稍后用来接收电源管理模块的当前状态 快照理解为：把共享状态复制一份到我这里，接下来根据这份副本判断。 /* 本轮电源快照局部变量，用于确认模式和epoch。 */
        uint32_t now_ms = app_platform_time_ms();           //后面这轮处理两个按键，都使用这个时间值 /* 统一采样毫秒时刻供两个键使用，避免同轮键间时间判定偏差。 */
        uint32_t encoder = app_platform_encoder_count();    //编码器转动时，硬件定时器负责计数 /* 读本轮编码器绝对计数。 */
        uint32_t delta = encoder - encoder_previous;        //计算相对旧基准的变化 /* uint32相减形成模2^32差值；反向小增量会表现为很大的无符号数，后面再恢复符号。 */
        //关于sleeping 只要电源模式不是活动态，它就为真；这也可能是正在准备 AOD、STOP 或关机的阶段。
        bool sleeping = app_power_read(&power) && power.mode != APP_POWER_ACTIVE; //判断是否处于非活动电源状态 /* 只有读取电源快照成功且模式非ACTIVE才认为sleeping；读取失败当前按非睡眠处理，是明确的退路。 */
        app_feedback_step(now_ms, !sleeping);   //推进振动反馈 /* 推进振动，非活动时关闭/丢弃反馈，避免睡眠继续耗电振动。 */
        if (sleeping)   //如果当前处于非活动模式 /* 休眠/转换中要发送输入任务静默确认。 */
            app_power_ack(APP_TASK_INPUT, power.epoch); //报告输入任务已经配合本轮电源切换 其中 epoch 是电源切换的轮次编号。 /* 附带当前epoch，旧一轮ACK不会误认可本轮；确认后本任务仍轮询输入以便唤醒。 */
        for (key = 0; key < 2U; ++key) /* 遍历两个键，逐个推进独立状态。 */
        {
            app_key_event_t result = /* result保存这次更新产生的一个事件，声明和下一行初始化是一条语句。 */
                app_key_update(&keys[key], app_platform_key_pressed(key), now_ms); /* 每键取原始电平，去抖使用本轮共同now_ms。 */
            if (result == APP_KEY_CLICK || result == APP_KEY_LONG) /* 只把CLICK和LONG送到业务；DOWN/UP在当前服务未作为用户事件传播。 */
            {
                if (sleeping) /* 如果这轮开始时正休眠，此次键动作只负责唤醒。 */
                {
                    app_power_wake();   //请求回到活动态 /* 请求电源服务恢复活动。 */
                    continue;           //跳过当前按键后续处理 /* 跳过本键后续发事件，防一次按键既唤醒又误进入页面/关机；continue作用于内层按键循环。 */
                }
                //如果本轮读到的是活动态：
                app_power_activity();   //更新电源管理中的“最近用户活动时间”。 /* 正常交互重置自动休眠的空闲计时。 */
                app_event_t event = {APP_EVENT_KEY_CLICK, 0U, 0, 0U};   //初始化创建一条事件消息 /* 创建全部字段已知的事件值，默认kind点击、时间0、值0、来源0，再逐字段填真实信息。 */
                //填写真正的事件类型
                event.kind = result == APP_KEY_CLICK ? APP_EVENT_KEY_CLICK : APP_EVENT_KEY_LONG; /* 根据去抖结果选择点击或长按kind。 */
                event.time_ms = now_ms; /* 记录实际采样时间，而不是未来UI处理时刻。 */
                event.source = (uint8_t)key; /* 来源是键索引，uint8足以装0/1。 */
                (void)app_runtime_post(&event); //把消息放进队列  局部event → 内容复制到消息队列 → UI随后取出   队列满时，运行时会记录丢弃数量。 /* 提交失败当前不重试按键事件，显式丢弃bool；运行时会计丢事件，不能讲成输入永不丢失。 */
            }
        }
        if (delta != 0U)    //两个按键处理完后，继续处理编码器旋转。 /* 编码器无变化时不向队列发空事件。 */
        {
            if (sleeping) /* 睡眠时的旋转只唤醒。 */
            {
                encoder_previous = encoder;     //更新旧值 /* 先更新基线，避免唤醒后把这次旋转重放给页面。 */
                app_power_wake();               //请求唤醒 /* 恢复活动模式。 */
            }
            else    //要是处于活动态
            {
                app_power_activity();   //更新电源管理中的“最近用户活动时间”。 /* 正常旋转也算用户活动，推迟自动睡眠。 */
                app_event_t event = {APP_EVENT_KEY_CLICK, 0U, 0, 0U};       //初始化创建消息 /* 初始化一条事件，随后改kind和值。 */
                //填写完整消息
                event.kind = APP_EVENT_ENCODER; //编码器事件 /* 标明这是编码器事件，UI按value解释。 */
                event.time_ms = now_ms; /* 保存本轮毫秒时刻。 */
                /* 转换前限制，异常计数不能造成巨幅 UI 跳变。 */    //变化超过允许范围 如delta = 500则把异常增量变成零。
                /*旧计数：100 新计数：97 但 delta 是 32 位无符号数，不能保存 -3，结果会按无符号规则回绕成：4294967293 所以第一个条件不成立。
                接着计算：0U - delta 同样按无符号规则计算，就得到：3 于是第二个条件成立：event.value = -(int32_t)3; 最终：-3*/
                event.value = delta <= 100U ? (int32_t)delta /* 正向无符号差≤100直接转int32；阈值抑制异常大跳变，不是滤波器能还原任意高速旋转。 */
                                            : ((0U - delta) <= 100U ? -(int32_t)(0U - delta) : 0); /* 若反向幅度0−delta≤100则取负，其他大跳变输出0；依赖计数差按32位回绕，硬件计数若实际16位需额外审查跨零行为。 */
                if (app_runtime_post(&event))       //投递消息，并检查是否成功 /* 只有队列成功接收才确认这一增量已交付。 */
                    encoder_previous = encoder;     //成功才更新计数基准  假设：旧基准：100 第一次读到：103  准备发送 +3，但队列满了，发送失败。因为失败，所以不执行第 80 行，旧基准仍是 100。 /* 更新基线，若提交失败保留旧基线，下轮尝试累计增量；累计超过100可能被抑制，并非无限无损积累。 */
                    //下一轮又转了一点，读到 105：105 - 100 = 5 次发送 +5，就把上次没有交付的变化也合并进来了。
            }
        }
        app_runtime_progress(APP_TASK_INPUT);       //报告输入任务有进展它不是直接喂看门狗。工程由监督任务统一检查各任务的进展，再决定是否喂狗 /* 一轮采样推进完成，向健康监督报告输入任务还在工作。 */
        deadline += 10U; /* 绝对期限加10个内核tick；当前配置若1kHz则10ms，改变tick率后必须相应调整。 */
        if (osDelayUntil(deadline) != osOK) //until：不是“从现在开始再睡 10ms” 如：1000ms：开始本轮 1002ms：本轮处理完成 1002ms：本轮处理完成，它只需要等待约 8ms。 /* 等到绝对期限而不是从现在再睡10tick，减少正常情况下累计漂移；超期可能返回错误。 */
            deadline = osKernelGetTickCount();      //如果错过节奏，重新建立时间基准 /* 期限已过等异常时把基线重设为当前tick，下一轮重新安排，避免一直追赶历史时刻。 */
            //例如本轮因为某些等待耗时过久，原定的下次时刻已经过去，延时调用可能返回错误。
    }
}
