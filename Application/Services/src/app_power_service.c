/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_power_service.c
 * ZH: 活动、AOD、STOP和关机协调。用epoch和确认位图等待资源拥有者停稳；外接电源不自动休眠。
 * EN: Active, AOD, STOP and shutdown coordination.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_usb_storage.h"
#include "app_power.h" /* 引入电源模式、快照和握手API，向业务提供状态而不是直接暴露STOP寄存器。 */
#include "app_power_port.h" /* 平台层负责真正保持供电和进入STOP；服务决定何时允许执行。 */
#include "app_platform.h" /* 取得时间、外部供电、按键等硬件信息。 */
#include "app_audio.h" /* 读录放音状态，避免关机截断音频操作。 */
#include "app_links.h" /* 读取通信状态，烧ESP或无线等待时不随意睡眠。 */
#include "app_cloud.h" /* 云请求也会持有网络/文件资源，需要参与忙判断。 */
#include "app_settings.h" /* 空闲超时后选择AOD或STOP，要读取用户设置。 */
#include "app_update.h" /* 升级正在进行时禁止普通休眠打断。 */
#include "cmsis_os2.h" /* 状态通过RTOS互斥锁串行访问。 */
static osMutexId_t s_lock;                      //多个任务会同时读取或修改电源状态。如果不协调，就可能互相打架。 /* 多个任务请求/确认电源转换，锁保护同一份协调状态。 */
static app_power_snapshot_t s_view;             //当前电源状态 /* 包含模式、epoch和ACK位图的共享视图，读者应取快照。 */
static uint32_t s_transition_ms, s_activity_ms;     //这轮休眠请求是什么时候开始的。   最近一次活动发生在什么时候 /* 分别记本轮转换开始与最近用户活动时间，不能用同一时间混算两个门限。 */
static bool s_manual;                           //true  → 手动请求  false → 自动请求 /* 记录是否用户主动请求；插电时自动休眠可取消，手动选择则尊重。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调：判断忙状态（busy）。
 * EN: Active, AOD, STOP and shutdown coordination: check busy state (busy).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_audio_read, app_links_read, app_cloud_busy, app_update_busy
 */
static bool busy(void)          //判断当前是否忙 /* 集中判断会被休眠破坏的业务是否仍忙，供请求入口先拒绝危险切换。 */
{   //先准备两份局部变量，用来接收音频和通信状态。
    app_audio_snapshot_t audio; /* 用局部副本读取音频状态，避免直接访问其内部变量。 */
    app_links_snapshot_t links; /* 通信快照包含ESP烧录及无线等待等忙标志。 */
    /* Avoid a 4 KiB cloud snapshot on the supervisor stack. Radio and audio are
     * blocked here; the link owner cancels any in-flight HTTPS before ack. */
    if (!app_audio_read(&audio) || !app_links_read(&links)) //音频或通信状态只要有一份读取失败，就按“忙”处理。 /* 任何快照读取失败都不能证明安全空闲，因此走保守拒绝。 */
        return true; /* 把不确定视为忙，而非在信息缺失时继续切电。 */
    return (audio.state != APP_AUDIO_IDLE && audio.state != APP_AUDIO_ERROR) ||     //音频既不是空闲，也不是错误状态，就认为它仍在工作。 /* 音频既不是IDLE也不是ERROR才认为仍活动；ERROR被当作可停止状态，底层仍应完成其清理。 */
           links.esp_flashing || links.radio_waiting || app_cloud_busy() || app_update_busy() ||
           app_usb_storage_busy(); /* PC owns the card: keep the storage worker awake. */ /* 通信烧录、无线等待、云业务或升级任一忙就拒绝；||短路避免不必要后续查询。 */
           //后面任意条件成立，也认为忙：
           //ESP 正在刷写。
            // 无线通信仍在等待。
            // 云端业务忙。
            // 更新业务忙
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调：启动/初始化（app_power_start）。
 * EN: Active, AOD, STOP and shutdown coordination: start/initialize (app_power_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew, app_platform_time_ms
 */
bool app_power_start(void) /* 创建电源协调锁并建立活动时间基线，不在初始化时就进入休眠。 */
{   //初始化协调员
    const osMutexAttr_t attr = {.name = "power_coordinator", .attr_bits = osMutexPrioInherit}; /* 锁启用优先级继承，让请求/确认共享状态时尽量避免优先级倒置。 */
    //优先级继承：当高优先级任务等待低优先级任务持有的锁时，帮助持锁任务尽快完成，减轻优先级倒置问题。
    if (s_lock)             //已经创建过锁，就拒绝重复初始化。 /* 已有锁说明启动过，拒绝重复创建导致状态分叉。 */
        return false; /* 重复启动返回false，不视为幂等成功。 */
    s_lock = osMutexNew(&attr);     //根据配置创建互斥锁，保存返回的句柄。 /* 申请RTOS锁，失败可能返回NULL。 */
    s_activity_ms = app_platform_time_ms();     //把初始化时刻记作最近活动时间。 /* 无论锁是否申请成功，初始化活动时间；真正成功仍由下面句柄判断。 */
    return s_lock != NULL;                  //创建得到有效句柄，返回成功；得到空指针，返回失败。 /* 只有锁创建成功才向runtime报告服务可用。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调：读取（app_power_read）。
 * EN: Active, AOD, STOP and shutdown coordination: read (app_power_read).
 * 参数 / Parameters: app_power_snapshot_t *view
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_power_read(app_power_snapshot_t *view)     //读取电源状态 /* 把共享电源状态复制给调用者，true表示快照可读，不表示处于ACTIVE。 */
{   /*依次检查：调用者有没有提供接收结果的地址。锁有没有创建。能不能成功取得锁。*/
    /* A contended power transition must block resource owners, never look like
     * ACTIVE. The supervisor holds this lock across the final STOP commit. */
    if (!view || !s_lock || osMutexAcquire(s_lock, osWaitForever) != osOK)  //osWaitForever 表示锁被占用时允许一直等待。 /* 先检查输出与初始化，再等待锁；osWaitForever可能阻塞，所以此接口不能在中断中调用。 */
        return false; /* 没有拿到可靠快照，调用者不得使用未初始化view。 */
    *view = s_view;     //把共享电源状态，整体复制到调用者提供的位置。 /* 结构体赋值复制全部状态字段到调用者，之后的共享更新不自动同步这份副本。 */
    osMutexRelease(s_lock);     //释放锁，报告读取成功。 /* 复制完成就释放锁，不能让读者长期占用协调锁。 */
    return true; /* 表示快照获取成功。 */
    //为什么读也要上锁？因为不能让读者恰好看到“模式刚改了，但轮次和确认标志还没改完”的中间状态。
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 request；具体数据流见下面的调用和返回分支。
 * EN: Helper request in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 参数 / Parameters: app_power_mode_t mode, bool manual
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_power_wake, busy, osMutexAcquire, app_platform_time_ms, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static bool request(app_power_mode_t mode, bool manual)     //发起一次请求 /* 内部请求函数带manual参数，区分用户主动选择和空闲策略自动选择。 */
{
    bool accepted = false;      // 先假设请求没有被接受。 /* 默认未接收，本轮只有ACTIVE转到目标模式时才改true。 */
    if (mode == APP_POWER_ACTIVE)       //如果要求恢复 ACTIVE，直接走唤醒处理。 /* 请求ACTIVE被解释为唤醒，与请求睡眠的忙检查路径分开。 */
    {
        app_power_wake(); /* 交给唤醒函数恢复保持供电和活动状态。 */
        return true; /* 本分支直接返回true；wake未初始化时会直接返回，因此不能仅凭这个true证明硬件已唤醒。 */
    }//拒绝这些情况：模式值超过定义的上限。服务还没初始化。当前有阻止休眠的忙碌业务。
    if (mode > APP_POWER_OFF || !s_lock || busy()) /* 拒绝超出OFF的值、未初始化和忙业务；此处没有显式无符号下界验证，传入非法负枚举值不应视为已被严密防住。 */
        return false; /* 没有接受转换，调用者应保持现有业务或给出提示。 */
    osMutexAcquire(s_lock, osWaitForever);      //后面要修改共享状态，先拿锁。 /* 等待协调锁；当前实现未检查返回码，是代码的依赖/风险，不是“调用后必然持锁”的语言保证。 */
    if (s_view.mode == APP_POWER_ACTIVE)    //只有当前处于 ACTIVE，才在这里接受新的非 ACTIVE 请求。也就是说，这个函数不是任意模式之间都能随便切换。 /* 只有当前ACTIVE才建立新的转换，不能在一轮尚未结束时无条件替换目标。 */
    {   //接下来是一次完整的“发布新请求”：
        s_view.mode = mode;             //记录目标模式。 /* mode先变为目标表示转换开始，各任务看到非ACTIVE后准备静默；不等于芯片已经STOP。 */
        s_view.acknowledged = 0U;       //清空任务确认记录。 /* 清掉旧ACK，所有参与任务必须为新轮次重新确认。 */
        ++s_view.epoch;                 //轮次编号加一。 /* 代次加1，拒绝之前一轮延迟到达的ACK。 */
        s_view.transition_failed = false;//清除上次切换失败的标记。 /* 清除上一次转换失败提示，开始一轮新尝试。 */
        s_manual = manual;              //记录是手动请求还是自动请求。记录是手动请求还是自动请求。 /* 保留请求来源，插电后处理自动/手动转换时使用。 */
        s_transition_ms = app_platform_time_ms();  //开始计时，后面要判断“等待任务准备”是否超时。 /* 启动本轮等待ACK的计时，之后超过7秒会回退。 */
        accepted = true;                //标记请求已经接受。 /* 状态已切换并登记，返回时可表示请求被接受。 */
    }
    osMutexRelease(s_lock);         //最后释放锁，返回是否接受。 /* 无论是否ACTIVE都释放锁，不能因拒绝新转换把旧状态锁住。 */
    return accepted; /* 只表示是否接收转换，不表示所有任务收尾或硬件休眠已完成。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_request；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_request in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 参数 / Parameters: app_power_mode_t mode
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: request
 */
bool app_power_request(app_power_mode_t mode)       //对外提供的手动请求入口 /* 公开给用户操作调用的请求接口，内部固定标手动。 */
{
    return request(mode, true);     //对外提交的模式请求，被标记为手动请求。而服务内部的自动休眠，会传 false。 /* 传manual=true，因此即使插电，监督也不会按自动睡眠规则取消用户明确选择。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_activity；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_activity in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, app_platform_time_ms, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_power_activity(void)       //记录用户活动 /* 用户活动通知，用来推迟电池模式下自动休眠。 */
{
    if (!s_lock)            //没初始化就不做。 /* 未初始化时不触碰锁或状态。 */
        return; /* 忽略这次活动记录请求，启动期调用者不能据此认为记录成功。 */
    osMutexAcquire(s_lock, osWaitForever);      //然后加锁： /* 等待协调锁后才改共享时间；当前没有检查等待返回。 */
    s_activity_ms = app_platform_time_ms();     //更新最近活动时间，再解锁。 /* 活动基线改为当前毫秒，监督用它计算连续空闲时间。 */
    osMutexRelease(s_lock);         //这个函数只刷新活动时间，没有把模式改为 ACTIVE。 记录活动 ≠ 请求唤醒 /* 及时解锁，记录活动不需要执行任何慢外设动作。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_wake；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_wake in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, app_power_port_latch, app_platform_time_ms, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_power_wake(void)   //恢复正常工作状态 /* 使系统逻辑回到活动态，同时恢复电源自锁，供按键/插电/超时回退共用。 */
{
    if (!s_lock) /* 服务还没启动就无法修改受锁保护的状态。 */
        return; /* 未初始化直接返回，没有完成唤醒的布尔反馈。 */
    osMutexAcquire(s_lock, osWaitForever); /* 获得协调锁，后面的模式/epoch/ACK要作为一组更新。 */
    //检查初始化、取得锁之后：
    app_power_port_latch(true);     //拉起供电保持信号，保持板级供电。 /* 先重新拉住电源保持，再宣布ACTIVE，避免电源松脱时只改软件状态。 */
    s_view.mode = APP_POWER_ACTIVE; //把逻辑模式恢复为正常工作。 /* 模式回ACTIVE，使其它任务恢复正常工作。 */
    s_view.acknowledged = 0U;       //清空之前的休眠确认。 /* 旧休眠ACK不再有效，清零。 */
    ++s_view.epoch;                 //再次增加轮次编号，让旧请求的确认失效。 /* 推进epoch，迟到的旧任务ACK会被拒绝。 */
    s_activity_ms = app_platform_time_ms(); //从唤醒时刻重新计算空闲时间。 /* 唤醒也是一次活动，不能刚醒就用旧空闲时间立即再次自动睡。 */
    osMutexRelease(s_lock);         //最后解锁。 /* 发布完一致状态后释放锁。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 仅接受本轮epoch的任务确认，并把任务编号对应位置1。
 * EN: Accept an acknowledgement only for the current epoch and set the task bit.
 * 参数 / Parameters: app_task_id_t task, uint32_t epoch
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_power_ack(app_task_id_t task, uint32_t epoch)      //任务如何报告“我准备好了”？ /* 任务携带自己看到的epoch确认已停稳，不能不带代次只置位。 */
{   //检查初始化以及任务编号范围。
    if (!s_lock || (unsigned)task > APP_TASK_LINKS) /* 服务必须存在且task在六业务任务范围内；转无符号也拒绝负编号。 */
        return; /* 非法ACK直接忽略，不污染位图。 */
    osMutexAcquire(s_lock, osWaitForever);  //然后加锁，并检查： /* 锁内比较模式/epoch并置位，避免比较后被另一任务切换轮次。 */
    //只有同时满足以下条件，确认才有效：当前确实处于非 ACTIVE 状态。任务确认的是当前这一轮请求
    if (s_view.mode != APP_POWER_ACTIVE && s_view.epoch == epoch) /* 必须还处于转换/休眠模式，而且确认属于当前轮次；ACTIVE时收到ACK也不接受。 */
        s_view.acknowledged |= 1UL << (unsigned)task;   //在这名任务对应的格子里打勾，其他格子保持原样。任务编号定义在 app_runtime.h。 /* 置该任务的专用位，保留其他任务已确认的位；重复ACK幂等。 */
    osMutexRelease(s_lock);                         //1UL << task 就是把数字 1 向左移动到对应的位置。 /* 完成确认后解锁。 */
    //为什么需要轮次编号？：：
    /*第 8 轮：准备休眠
        ↓
    存储任务开始收尾
        ↓
    用户按键，取消休眠，轮次变成 9
        ↓
    存储任务稍后提交：“第 8 轮我准备好了”*/     //第 8 轮已经作废，当然不能接受这个迟到的确认。 轮次编号就是为了解决这种情况。
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 监督休眠握手和超时回退；必要资源确认后才调用平台低功耗动作。
 * EN: Supervise the sleep handshake and timeout recovery before entering platform low-power states.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms, app_power_read, osMutexAcquire, osMutexRelease, app_platform_external_power, app_settings_read, request, app_power_wake, app_platform_key_pressed, app_power_port_latch ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
// 谁在持续推进这件事？它不是新建一个电源线程。已有的监督任务在健康检查通过时调用它，循环末尾再延时
void app_power_supervise(void) /* 由监督任务周期调用，决定自动休眠、转换超时和实际STOP/OFF。不是另一个独立任务入口。 */
{   //创建局部变量。
    app_power_snapshot_t view;       /* 第一份电源快照用于选择分支，后面执行关键硬件动作前还要重查。 */
    uint32_t now = app_platform_time_ms(), idle, transition_ms; /* 取当前时间并准备空闲时间、转换起点局部变量；now先于获取快照，所以它不是锁内原子采样时间。 */
    bool manual; /* 复制本轮是否手动，避免锁外直接读共享标志。 */
    if (!app_power_read(&view))     //读不到状态，本次就不继续操作 /* 没有可靠电源快照就不推进策略。 */
        return; /* 返回等待下一监督周期，避免猜测当前状态。 */
    osMutexAcquire(s_lock, osWaitForever);      //然后加锁，读取其他信息 /* 再次获得锁复制辅助时间/手动字段；与前一次view不是同一次原子快照，关键路径后面会再验证。 */
    idle = now - s_activity_ms;             //空闲时长。 /* 计算无符号空闲时长；假定活动时间与读取时序/时间跨度合理。 */
    manual = s_manual;                      //是否手动请求 /* 复制手动来源以区别插电取消规则。 */
    transition_ms = s_transition_ms;        //本轮切换开始时间 /* 复制转换计时基线。 */
    osMutexRelease(s_lock);                 //读取完后解锁。 /* 取完辅助值释放锁，普通策略判断不占锁。 */
    if (view.mode == APP_POWER_ACTIVE)      //正常工作时，判断是否需要自动休眠 /* 活动态只考虑是否发起自动休眠，不在这一分支直接进STOP。 */
    {   //只有 ACTIVE 才进入这条分支。
        /* External power never triggers automatic sleep. User requests still work. */
        if (!app_platform_external_power() && idle >= 120000U)  //没有外接电源已经空闲至少 120000 毫秒，也就是两分钟 /* 仅未接外部电源且连续空闲至少120秒才考虑自动睡，插电保持运行。 */
        {
            app_settings_snapshot_t settings; /* 读取用户保存的空闲模式设置。 */
            app_power_mode_t mode = APP_POWER_AOD;      //先默认选 AOD。 /* 默认AOD，设置读取失败也保守沿用此默认。 */
            if (app_settings_read(&settings) && settings.value.idle_mode == 2U)// 成功读取设置，且对应设置值为 2，才改成 STOP。 /* 只有设置有效且idle_mode为2才选择STOP。 */
                mode = APP_POWER_STOP; /* 改目标为STOP，仍需经过任务静默握手，不是立即停时钟。 */
            (void)request(mode, false);     //发起自动请求。如果当前忙，请求会被拒绝；后续监督循环仍有机会再次判断。 /* 发起manual=false请求，忙则可能拒绝；忽略返回，后续周期可再尝试。 */
        }
    }
    else if (!manual && app_platform_external_power())          //自动休眠期间接上外部电源 /* 已非ACTIVE且属于自动转换时，外部供电出现就取消自动睡眠。 */
        app_power_wake();   //如果这次是自动进入的非 ACTIVE 状态，且检测到外接电源，就恢复正常工作  它与“手动请求允许在外接电源时发生”并不冲突。 /* 恢复ACTIVE并更新epoch，使旧ACK失效。 */
    else if (view.acknowledged != APP_POWER_ALL_TASKS)  //等待各任务确认，但不能无限等 /* ACK未齐全不能执行真正STOP/OFF，只能继续等待或超时回退。 */
    {
        if ((uint32_t)(now - transition_ms) > 7000U)    //确认还没收齐。 /* 本轮转换等待超过7秒即失败，严格大于不是大于等于。 */
        {   //如果等待超过七秒：
            app_power_wake();               //取消这次休眠，回到 ACTIVE。 /* 先恢复ACTIVE，让等待静默的任务回到正常模式。 */
            osMutexAcquire(s_lock, osWaitForever); /* 再拿锁设置失败诊断，wake本身已经完成一次状态更新。 */
            s_view.transition_failed = true;        //然后加锁写入：这次休眠失败。 /* 告诉UI本轮转换未完成；不是硬件已经睡下又唤醒。 */
            osMutexRelease(s_lock);             //这里七秒是准备阶段的超时门槛，不是“睡七秒就醒”。 /* 释放诊断写锁。 */
        }
    }
    else if (view.mode == APP_POWER_STOP || view.mode == APP_POWER_OFF) //确认收齐，真正进入 STOP 或关机流程 /* ACK齐全后，仅STOP/OFF需要平台低功耗调用；AOD由各任务保持其静默/低功耗显示行为。 */
    {       //AOD 不走这里的硬件 STOP 分支
        bool wake = false;   /* 默认本次STOP返回不要求完整唤醒，平台可能做维护唤醒后继续睡。 */
        osMutexAcquire(s_lock, osWaitForever);  //准备最终提交，再次取得锁。 /* 进入硬件转换前持锁，阻止模式/epoch在最终验证与动作之间被普通任务修改。 */
        /* Input can cancel after the snapshot. Revalidate under the same lock
         * that excludes owner resume until clocks have been restored. */
        if (s_view.mode == view.mode && s_view.epoch == view.epoch && /* 重查共享模式与先前快照一致，且epoch一致，防止依据旧快照执行已取消请求。 */
            s_view.acknowledged == APP_POWER_ALL_TASKS) /* 同时确保六个任务仍全部确认，不能只重查模式。 */
        {
            if (view.mode == APP_POWER_OFF) //OFF 分支 /* OFF要在关闭保持电源之前额外检查电源键释放。 */
            {   /*先等物理按键松开，再释放供电保持信号。
            物理按键本身可能绕过保持电路继续维持供电，因此不能在按键还按着时就认为已经关掉。
            如果释放保持信号后设备仍然有电，例如 USB 仍供电，就继续走 STOP 后备流程。
            这不是调用 STM32 的 Standby 模式*/
                /* The physical button can bypass the latch; wait for release. */
                if (!app_platform_key_pressed(0U)) /* 用户仍按电源键时不能撤销保持，否则机械按住可能导致关不掉/重新开机；等释放后再执行。 */
                {
                    app_power_port_latch(false); /* 释放电源自锁请求掉电；若USB等仍供电，CPU未必立刻停止，所以还要进入STOP。 */
                    wake = app_power_port_stop();   //交给平台层执行真正的低功耗过程 /* 执行平台STOP并取得是否应返回活动态的结果；外部供电可能使系统仍然存活。 */
                }
            }
            else    //STOP 分支 /* 目标不是OFF而是STOP时，不撤销电源保持。 */
                wake = app_power_port_stop(); /* 进入STOP，返回值区分完整用户唤醒和维护性唤醒。 */
        }
        if (wake)   //最后判断是否恢复 ACTIVE /* 只有平台报告需要恢复活动才更新共享模式，否则保持睡眠状态以便再次STOP。 */
        { //如果平台层报告“应恢复正常工作”，才更新这些状态。
            app_power_port_latch(true);     /* 恢复保持供电，确保唤醒后电源稳定保留。 */
            s_view.mode = APP_POWER_ACTIVE; /* 发布ACTIVE，让各任务解除静默。 */
            s_view.acknowledged = 0U; /* 清掉休眠ACK。 */
            ++s_view.epoch; /* 新epoch使迟到的旧确认无法污染后续请求。 */
            s_activity_ms = app_platform_time_ms(); /* 完整唤醒重置活动时间，避免立刻自动睡。 */
        }
        osMutexRelease(s_lock); //然后释放锁 /* 所有硬件返回路径最后释放协调锁；长时间在STOP前后持锁是需要理解的调度约束。 */
        //从最终检查，到进入 STOP，再到恢复时钟，这段过程一直持有电源锁。这样其他任务不能通过读取电源状态，误以为可以在时钟还没恢复时重新开始操作硬件。
    }
}
