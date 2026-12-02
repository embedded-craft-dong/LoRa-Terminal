/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_settings_service.c
 * ZH: 系统设置与延迟持久化。合并频繁编辑减少写卡；加载旧数据时保护已经发生的新编辑。
 * EN: System settings and deferred persistence.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_settings.h" /* 引入设置服务快照和字段掩码，UI通过此契约修改设置。 */
#include "app_storage.h" /* 设置文件通过存储邮箱异步访问，避免设置服务直接并发调用FatFs。 */
#include "app_runtime.h" /* 获取存储状态/介质代次的运行时快照。 */
#include "app_platform.h" /* 使用平台毫秒给延迟保存计时。 */
#include "app_audio.h" /* 设置写盘可等待，先确认录音/WAV等音频拥有者已经空闲。 */
#include "app_music.h" /* 连已接受但尚未起播的音乐命令也必须保护，不能只检查DMA状态。 */
#include "cmsis_os2.h" /* 用互斥锁保护可被其他任务读改的设置快照。 */
#include <string.h> /* 需要清请求结构、复制城市/记录缓冲和拼固定文件名。 */
typedef enum /* 定义一步步推进的文件操作状态；不是每状态各起一个任务。 */
{
    LOAD_OPEN, /* 下一步发起读取文件的OPEN。 */
    LOAD_READ, /* 文件已开，下一步读取记录。 */
    LOAD_CLOSE, /* 读取后关闭句柄，再比较下一份记录或结束加载。 */
    IDLE, /* 空闲，等待用户修改后的延迟保存门限。 */
    SAVE_OPEN, /* 开始保存，打开另一份记录文件并替换内容。 */
    SAVE_WRITE, /* 向已打开文件写512字节新记录。 */
    SAVE_SYNC, /* 请求同步，尽量把文件系统缓冲提交到介质。 */
    SAVE_CLOSE /* 关闭保存句柄并根据结果更新dirty等状态。 */
} state_t; /* 枚举类型只在本源文件可见。 */
static osMutexId_t s_lock; /* s_lock保护快照与用户修改相关字段，不代表所有静态状态都可被任意任务无锁访问。 */
static app_settings_snapshot_t s_view; /* 供UI读到的当前值、修订号、脏状态及错误提示。 */
static app_preferences_t s_candidate; /* 加载两份文件期间暂存最合适的候选设置。 */
static uint8_t s_record[APP_PREFERENCES_BYTES]; /* 固定512字节编码缓冲，保存请求各步骤间持续有效，不能用短命局部数组代替。 */
static state_t s_state; /* 当前状态机状态；静态零初始化对应LOAD_OPEN。 */
static bool s_pending, s_seen, s_valid, s_save_failed; /* pending表示有未取回请求；seen表示已识别本介质；valid表示已有加载候选；save_failed累计本轮保存错误。 */
static unsigned s_slot, s_active_slot, s_changed; /* slot为当前处理副本，active_slot为已认可最新副本，changed是用户改过字段的位图。 */
static uint32_t s_generation, s_sequence, s_candidate_sequence, s_save_revision, s_changed_at; /* generation绑定卡代次；sequence是成功记录序号；candidate_sequence是加载候选序号；save_revision冻结本轮写入版本；changed_at用于合并频繁改动。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：判断空闲状态（app_settings_idle）。
 * EN: System settings and deferred persistence: check idle state (app_settings_idle).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_runtime_storage_read
 */
bool app_settings_idle(void) /* 供其他服务判断设置是否还有必须收尾的存储工作；当前直接读部分共享字段，并非持锁完整快照。 */
{
    app_storage_snapshot_t sd; /* 准备一份SD状态快照。 */
    app_runtime_storage_read(&sd); /* 从运行时复制存储状态，避免直接读卡驱动。 */
    return !s_pending && (sd.state != APP_STORAGE_READY || (s_state == IDLE && !s_view.dirty)); /* 没有未完成请求，并且卡不可用或状态空闲且无脏设置才认为可闲置；无卡时允许dirty留RAM，不会永久阻止休眠。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化中的辅助函数 merge；具体数据流见下面的调用和返回分支。
 * EN: Helper merge in System settings and deferred persistence; see calls and return branches for its data flow.
 * 参数 / Parameters: app_preferences_t *a, const app_preferences_t *b, unsigned mask
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memcpy
 */
static void merge(app_preferences_t *a, const app_preferences_t *b, unsigned mask) /* 按mask把b选中的字段合并到a，不无条件覆盖整设置，支持并发来源修改不同选项。 */
{
    if (mask & APP_SETTING_BRIGHTNESS) /* 检测亮度位，按位与非0表示需要更新。 */
        a->brightness = b->brightness; /* 只替换亮度。 */
    if (mask & APP_SETTING_VOLUME) /* 检测音量位。 */
        a->volume = b->volume; /* 只替换音量。 */
    if (mask & APP_SETTING_ORIENTATION) /* 检测横竖屏位。 */
        a->landscape = b->landscape; /* 只替换landscape。 */
    if (mask & APP_SETTING_AUTO_ROTATE) /* 检测自动旋转位，不与当前方向混为一项。 */
        a->auto_rotate = b->auto_rotate; /* 只更新自动旋转开关。 */
    if (mask & APP_SETTING_IDLE_MODE) /* 检测空闲省电模式位。 */
        a->idle_mode = b->idle_mode; /* 只替换AOD/STOP选择。 */
    if (mask & APP_SETTING_CITIES) /* 城市相关字段作为一组处理，避免只改数量不改数组导致不一致。 */
    {
        a->city_count = b->city_count; /* 更新有效城市数量。 */
        a->selected_city = b->selected_city; /* 更新当前城市索引。 */
        memcpy(a->cities, b->cities, sizeof(a->cities)); /* 复制整个城市数组，包括未用槽，不保留指向调用者临时数组的指针。 */
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：启动/初始化（app_settings_start）。
 * EN: System settings and deferred persistence: start/initialize (app_settings_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew, app_preferences_defaults
 */
bool app_settings_start(void) /* 启动设置服务，建立锁并准备默认值，尚未读取SD文件。 */
{
    const osMutexAttr_t attr = {.name = "preferences", .attr_bits = osMutexPrioInherit}; /* 使用名为preferences的优先级继承锁。 */
    if (s_lock) /* 已有句柄拒绝重复初始化。 */
        return false; /* 返回false防资源重复创建。 */
    s_lock = osMutexNew(&attr); /* 创建锁，可能因RTOS资源不足返回NULL。 */
    app_preferences_defaults(&s_view.value); /* 即使锁创建失败也会填默认设置，但最终返回false，上层不能据默认值存在就当服务启动成功。 */
    return s_lock != NULL; /* 以锁创建是否成功作为启动结果。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：读取（app_settings_read）。
 * EN: System settings and deferred persistence: read (app_settings_read).
 * 参数 / Parameters: app_settings_snapshot_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_settings_read(app_settings_snapshot_t *v) /* 把当前设置快照复制给读者，不返回内部可修改指针。 */
{
    if (!v || !s_lock || osMutexAcquire(s_lock, 0U) != osOK) /* 要求输出和锁有效，且能立即拿锁；0tick等待避免UI卡住。 */
        return false; /* 失败不给新快照，调用者可保留旧显示再重试。 */
    *v = s_view; /* 整结构赋值，在锁内复制一致的值和状态。 */
    osMutexRelease(s_lock); /* 复制完成即解锁。 */
    return true; /* 快照读取成功，和SD落盘成功不是一回事。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：更新（app_settings_update）。
 * EN: System settings and deferred persistence: update (app_settings_update).
 * 参数 / Parameters: const app_preferences_t *value, unsigned mask
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, merge, app_preferences_valid, osMutexRelease, app_platform_time_ms
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_settings_update(const app_preferences_t *value, unsigned mask) /* 接受一组用户设置修改，输入结构只对mask指定字段有意义。 */
{
    app_preferences_t next; /* 局部next用于试合并；失败不污染当前设置。 */
    if (!value || !s_lock || !mask || (mask & ~63U) || osMutexAcquire(s_lock, 0U) != osOK) /* 拒绝NULL、未初始化、空掩码、低6位以外的未知位、或锁忙；掩码常量扩展时此63也必须同步修改。 */
        return false; /* 没有接受修改，UI不能认为已经生效。 */
    next = s_view.value; /* 先复制当前设置，保留本次不改的字段。 */
    merge(&next, value, mask); /* 按选中的字段把value并入候选。 */
    if (!app_preferences_valid(&next)) /* 对合并后的完整候选做领域校验，而非只检查某一新字段。 */
    {
        osMutexRelease(s_lock); /* 候选非法时先释放已经拿到的锁。 */
        return false; /* 拒绝本次修改，保持当前值和修订号。 */
    }
    s_view.value = next; /* 候选合法，提交到共享值。 */
    ++s_view.revision; /* 修订号加1，识别保存期间有没有新的用户修改。 */
    s_view.dirty = true; /* 标为脏，表示RAM值还未由本轮保存确认落盘。 */
    s_changed |= mask; /* 把本次变更位并入累计位图，加载旧文件后需保留这些用户改动。 */
    s_changed_at = app_platform_time_ms(); /* 更新最后变更时刻，延迟2秒合并保存，减少拖动滑块时频繁写卡。 */
    osMutexRelease(s_lock); /* 锁内共享状态更新完成后释放。 */
    return true; /* 修改已接受并在RAM生效，未承诺已写入SD。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：加载（finish_load）。
 * EN: System settings and deferred persistence: load (finish_load).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, merge, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static void finish_load(void) /* 两份记录都尝试后结束加载，把候选和启动期间用户改动合并。 */
{
    osMutexAcquire(s_lock, osWaitForever); /* 获取设置锁；此处未检查Acquire结果，依赖有效任务上下文和锁。 */
    if (s_valid) /* 有有效文件候选才从文件恢复。 */
    {
        merge(&s_candidate, &s_view.value, s_changed); /* 用加载期间用户改过的字段覆盖文件候选，防迟到的SD读取把用户刚调的音量改回去。 */
        s_view.value = s_candidate; /* 提交合并后的完整值。 */
        s_sequence = s_candidate_sequence; /* 保存已选择文件序号作为下一次保存基线。 */
    }
    else
        s_view.dirty = true; /* 没有任何有效文件，保留默认/用户RAM值并标脏，之后创建有效记录。 */
    s_view.loaded = true; /* 标加载阶段结束；loaded不等于两份文件都有效。 */
    ++s_view.revision; /* 修订号递增通知读者数据/加载状态变化。 */
    osMutexRelease(s_lock); /* 共享值发布完成解锁。 */
    s_state = IDLE; /* 状态机回IDLE，等待是否需要保存。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：加载（next_load）。
 * EN: System settings and deferred persistence: load (next_load).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: finish_load
 */
static void next_load(void) /* 加载当前副本处理结束，决定换下一副本还是完成。 */
{
    if (s_slot == 0U) /* 当前处理的是A副本时还需尝试B。 */
    {
        s_slot = 1U; /* 改当前槽为B。 */
        s_state = LOAD_OPEN; /* 下一步重新从OPEN开始，而不是沿用A的文件句柄。 */
    }
    else
        finish_load(); /* B也处理完后统一结束加载。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：推进一个状态机步骤（app_settings_step）。
 * EN: System settings and deferred persistence: advance one state-machine step (app_settings_step).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_runtime_storage_read, app_storage_take, next_load, memcmp, app_preferences_decode, app_preferences_newer, osMutexAcquire, app_platform_time_ms, osMutexRelease, app_preferences_encode ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 */
void app_settings_step(void) /* 由拥有设置状态机的执行上下文周期调用；每次最多推进有限步骤，不在函数里等待整个文件流程。 */
{
    app_storage_snapshot_t sd; /* 本轮存储状态局部快照。 */
    app_file_reply_t a; /* a容纳已完成邮箱回复，包括状态、实际字节数和数据。 */
    app_file_request_t q; /* q容纳将要提交的下一步请求；对象较大，任务栈预算需要计入它和a。 */
    bool have_reply = false; /* 默认本轮没有回复；只有take成功才改真。 */
    if (!s_lock) /* 服务没启动不能进入状态机。 */
        return; /* 直接跳过。 */
    app_runtime_storage_read(&sd); /* 先取当前存储状态，用它判断卡是否就绪及是否换代。 */
    if (s_pending) /* 已有未完成请求时必须先收其结果，不能再向同一客户端邮箱塞第二个。 */
    {
        if (!app_storage_take(APP_STORAGE_SETTINGS, &a)) /* 尝试取SETTINGS客户端回复，没完成就不阻塞。 */
            return; /* 仍在等待时结束本次step，下一轮再来。 */
        s_pending = false; /* 回复已取走，清本地pending允许提交下一步。 */
        have_reply = true; /* 标本轮有可消费回复。 */
    }
    if (sd.state != APP_STORAGE_READY) /* 卡不处于READY时停止推进文件流程。 */
    {
        s_seen = false; /* 清seen，下次READY将重新扫描副本，避免沿用旧卡状态。 */
        return; /* 本轮返回；已有pending是在前面先处理的。 */
    }
    if (!s_seen || sd.generation != s_generation) /* 首次看到READY或介质generation改变都重新开始加载，旧卡的句柄/候选不能继承。 */
    {
        s_seen = true; /* 标已识别当前介质。 */
        s_generation = sd.generation; /* 绑定本轮卡代次，用于后续所有请求。 */
        s_state = LOAD_OPEN; /* 新卡从打开A文件开始。 */
        s_slot = 0U; /* 先选A槽0。 */
        s_valid = false; /* 新卡还没有任何已验证候选。 */
        s_active_slot = 1U; /* 默认把活动槽设为B，使找不到有效记录时首次保存会写A（后面异或1）。 */
        s_sequence = 0U; /* 序号基线归零，新记录从1开始。 */
        have_reply = false; /* 丢弃之前取到但属于旧状态流程的回复，不拿它推进新卡LOAD_OPEN。 */
    }
    if (have_reply) /* 只有确有已完成请求才解析状态对应的结果。 */
    {
        bool ok = a.status == APP_FILE_OK; /* 先将回复状态归一化为成功/失败，实际字节数仍需另查。 */
        switch (s_state) /* 当前状态同时表示上一个提交操作的种类，因此可据它解释a。 */
        {
        case LOAD_OPEN: /* 处理打开加载文件的回复。 */
            if (ok) /* OPEN成功才有可读句柄。 */
                s_state = LOAD_READ; /* 下一状态变成READ。 */
            else
                next_load(); /* 文件不存在等失败就尝试另一份，不强行READ未打开句柄。 */
            break; /* 结束本case，稍后统一构造新状态对应请求。 */
        case LOAD_READ: /* 处理读取记录回复。 */
            if (ok && (a.size_bytes == APP_PREFERENCES_BYTES || /* 新格式应恰好读到512字节，不能短读也当成功。 */
                       (a.size_bytes == 256U && !memcmp(a.data, "LTP1", 4U)))) /* 兼容旧格式256字节但必须魔数LTP1；||只放行这两类长度/格式组合。 */
            {
                app_preferences_t v; /* 局部v承接解析候选，解析失败不能污染s_candidate。 */
                uint32_t sequence; /* 局部sequence接该记录序号。 */
                if (app_preferences_decode(a.data, &v, &sequence) && /* 先要求CRC/字段等解码成功。 */
                    (!s_valid || app_preferences_newer(sequence, s_candidate_sequence))) /* 尚无候选则接纳，已有候选则只有序号更新才替代，处理uint32回绕规则。 */
                {
                    s_candidate = v; /* 复制新候选设置。 */
                    s_candidate_sequence = sequence; /* 记录新候选序号，供下一副本比较。 */
                    s_active_slot = s_slot; /* 标这份文件所在槽为当前最新有效槽，后续保存写另一槽。 */
                    s_valid = true; /* 已有可恢复设置。 */
                }
            }
            s_state = LOAD_CLOSE; /* 无论读到的内容有效与否，都要先关闭已打开文件。 */
            break; /* 退出读回复分支。 */
        case LOAD_CLOSE: /* 处理加载关闭回复。 */
            next_load(); /* 当前实现不以close状态阻止换下一副本，直接next_load；不能说所有加载close错误均被上报。 */
            break; /* 结束case。 */
        case SAVE_OPEN: /* 处理保存打开/替换文件回复。 */
            if (ok) /* 成功才能写记录。 */
                s_state = SAVE_WRITE; /* 下步WRITE。 */
            else
            {
                s_save_failed = true; /* 打开失败记下本轮保存失败。 */
                s_state = SAVE_CLOSE; /* 仍进入CLOSE收尾，由存储服务处理未打开句柄的情况。 */
            }
            break; /* 退出OPEN保存分支。 */
        case SAVE_WRITE: /* 处理写入回复。 */
            s_save_failed = !ok || a.size_bytes != APP_PREFERENCES_BYTES; /* 状态失败或实际写入不是512字节都算失败，捕获短写。 */
            s_state = SAVE_SYNC; /* 即使写失败仍转SYNC再CLOSE统一收尾，失败标志不会因此自动消失。 */
            break; /* 结束写回复分支。 */
        case SAVE_SYNC: /* 处理同步回复。 */
            s_save_failed = s_save_failed || !ok; /* 把本轮SYNC失败并入之前失败状态，不能用本步成功覆盖先前失败。 */
            s_state = SAVE_CLOSE; /* 下一步关闭句柄。 */
            break; /* 结束SYNC分支。 */
        case SAVE_CLOSE: /* 处理最后关闭回复，决定能否认可保存。 */
            osMutexAcquire(s_lock, osWaitForever); /* 锁内更新共享快照状态。 */
            s_view.storage_error = s_save_failed || !ok; /* 此前任一步失败或此次close失败都标storage_error。 */
            if (!s_view.storage_error) /* 整轮无错才推进有效副本与序号。 */
            {
                s_active_slot = s_slot; /* 新写槽成为活动副本，旧副本仍保留用于容错。 */
                ++s_sequence; /* 成功保存的序号加1，与本轮编码时用的s_sequence+1对应。 */
                if (s_view.revision == s_save_revision) /* 只有RAM修订号仍等于保存快照的修订号，才说明这次落盘包含全部最新用户修改。 */
                {
                    s_view.dirty = false; /* 没有后来修改，可以清dirty。 */
                    s_changed = 0U; /* 同时清累计变更掩码，表示全部已落盘。 */
                }
            }
            s_changed_at = app_platform_time_ms(); /* 无论成功失败，重新设等待基线；失败后不会每个step都立即疯狂重写。 */
            osMutexRelease(s_lock); /* 释放共享状态锁。 */
            s_state = IDLE; /* 保存收尾回IDLE，若dirty还在，之后再保存。 */
            break; /* 退出close分支。 */
        default: /* 未识别/不应有回复的状态走默认分支。 */
            break; /* 忽略这次回复，不虚构一次成功转换；状态破坏本身没有额外故障码。 */
        }
    }
    if (s_state == IDLE) /* 在IDLE检查是否到了发起新一轮保存的时机。 */
    {
        app_audio_snapshot_t audio; /* 只在准备新保存时查询，已提交请求仍在前面消费和收尾。 */
        if (app_music_busy() || !app_audio_read(&audio) || /* 音乐忙或快照拿不到时不能证明可安全写盘。 */
            (audio.state != APP_AUDIO_IDLE && audio.state != APP_AUDIO_ERROR)) /* 空闲/错误已停声才放行；录音及暂停的音乐仍延后。 */
            return; /* 最新设置继续在RAM生效并保持dirty，结束播放后统一保存，不在这里持锁等音频。 */
        osMutexAcquire(s_lock, osWaitForever); /* 拿锁，避免读取dirty和编码值期间被UI修改。 */
        if (!s_view.dirty || (uint32_t)(app_platform_time_ms() - s_changed_at) < 2000U) /* 没有未保存改动，或距最后改动不足2000毫秒，都先不写；这是保存去抖，不是固定每两秒保存一次。 */
        {
            osMutexRelease(s_lock); /* 不需保存路径必须解锁。 */
            return; /* 结束本次step，等待后续变化或超时。 */
        }
        s_save_revision = s_view.revision; /* 记住此次编码对应的RAM修订号，结束时用来判断有无并发新改动。 */
        app_preferences_encode(&s_view.value, s_sequence + 1U, s_record); /* 把当前设置和下一序号编码进持久s_record；当前忽略encode返回值，依赖共享值始终合法，这是实际前提而非无条件成功。 */
        osMutexRelease(s_lock); /* 已冻结编码记录后释放锁，后面的SD慢操作不挡UI修改。 */
        s_slot = s_active_slot ^ 1U; /* 异或1选择另一副本，保留最近成功文件，降低断电破坏唯一副本的风险；不能据此保证SD内部写缓存绝不损坏两者。 */
        s_save_failed = false; /* 新一轮保存清旧失败标志。 */
        s_state = SAVE_OPEN; /* 从OPEN/REPLACE开始。 */
    }
    memset(&q, 0, sizeof(q)); /* 请求对象全清零，防无关字段残留上次栈数据。 */
    q.generation = s_generation; /* 请求绑定当前介质代次，服务可拒绝已换卡的旧请求。 */
    if (s_state == LOAD_OPEN || s_state == SAVE_OPEN) /* 加载和保存打开请求都需要文件路径。 */
    {
        strcpy(q.path, s_slot ? "prefs_b.bin" : "prefs_a.bin"); /* 固定路径选择prefs_a.bin或prefs_b.bin，不接受用户任意路径输入；固定名字必须能放进q.path。 */
        q.operation = s_state == LOAD_OPEN ? APP_FILE_OPEN_READ : APP_FILE_REPLACE; /* 加载用只读打开，保存用替换打开；两种模式不能混用。 */
    }
    else if (s_state == LOAD_READ) /* 若下步是加载读取，构造READ。 */
    {
        q.operation = APP_FILE_READ; /* 设置读取操作码。 */
        q.size_bytes = APP_PREFERENCES_BYTES; /* 最多读取512字节，实际数量由回复提供，兼容旧256字节文件。 */
    }
    else if (s_state == SAVE_WRITE) /* 若下步是保存写入，构造WRITE。 */
    {
        q.operation = APP_FILE_WRITE; /* 设置写操作码。 */
        q.size_bytes = APP_PREFERENCES_BYTES; /* 本轮整记录512字节。 */
        memcpy(q.data, s_record, sizeof(s_record)); /* 复制冻结的编码记录进请求内嵌数据，邮箱拥有副本，不借用可被下一轮编码改写的缓冲。 */
    }
    else if (s_state == SAVE_SYNC) /* 同步状态只有操作码，无需再次带数据。 */
        q.operation = APP_FILE_SYNC; /* SYNC请求让存储执行者同步句柄。 */
    else
        q.operation = APP_FILE_CLOSE; /* 其余路径按CLOSE收尾；正常只有两种关闭状态，异常枚举也会落到此处分支。 */
    s_pending = app_storage_submit(APP_STORAGE_SETTINGS, &q); /* 向SETTINGS专用邮箱提交；true标pending等待回复，false保留当前状态，下次step重试，不误认为已执行。 */
}
