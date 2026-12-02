/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_media_service.c
 * ZH: UI媒体通道租约和超时清理。等待超时不代表底层操作消失；旧回复和句柄清理完成前不能复用通道。
 * EN: UI media lease and timeout cleanup.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_media.h" /* 引入MEDIA通道拥有者枚举和同步调用封装，多个UI功能共享同一通道。 */
#include "app_platform.h" /* 用平台毫秒限制等待，不能依赖文件操作最终总能返回。 */
#include "cmsis_os2.h" /* 等待回复时osDelay让出CPU；调用函数本身仍然阻塞其所在任务。 */
#include <string.h> /* 为清理请求结构清零提供memset。 */
static unsigned s_cleanup; /* 非零表示超时后正在排空旧事务/关闭句柄；数值也是清理阶段。 */
static uint32_t s_generation; /* 保存触发超时请求的卷代次，清理不能误作用到新插入的卡。 */
static bool s_cleanup_pending; /* 表示已有一笔尚待取结果的旧/清理请求；不重复向同邮箱提交。 */
static unsigned s_owner; /* MEDIA通道当前逻辑拥有者，0表示未被UI功能占用；不是RTOS互斥锁。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UI媒体通道租约和超时清理中的辅助函数 app_media_acquire；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_acquire in UI media lease and timeout cleanup; see calls and return branches for its data flow.
 * 参数 / Parameters: app_media_owner_t owner
 * 返回类型 / Return type: bool
 */
bool app_media_acquire(app_media_owner_t owner) /* UI功能尝试取得MEDIA使用资格，约定由同一UI拥有者上下文调用，不具备跨线程锁保护。 */
{
    if (s_cleanup || s_owner || /* 有未完成清理或已有拥有者就拒绝，不能因为界面关闭就覆盖在途文件请求。 */
        (owner != APP_MEDIA_PHOTO && owner != APP_MEDIA_TOOLS && owner != APP_MEDIA_READER && /* 只接受PHOTO、TOOLS、READER等显式合法拥有者，任意数字不应该取得资源。 */
         owner != APP_MEDIA_ATTACHMENTS && owner != APP_MEDIA_LOG && owner != APP_MEDIA_WEATHER)) /* 附件、日志、天气也在允许列表，六个枚举之外均拒绝。 */
        return false; /* 当前不能取得MEDIA，调用者应稍后尝试或显示忙状态。 */
    s_owner = (unsigned)owner; /* 记录新的逻辑拥有者，后续release必须提供相同身份。 */
    return true; /* 仅表示取得使用权，不表示SD存在或文件已经打开。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UI媒体通道租约和超时清理中的辅助函数 app_media_release；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_release in UI media lease and timeout cleanup; see calls and return branches for its data flow.
 * 参数 / Parameters: app_media_owner_t owner
 * 返回类型 / Return type: void
 */
void app_media_release(app_media_owner_t owner) /* 释放逻辑拥有权，不在这里同步关闭文件或取消DMA；调用者应先完成自己的事务收尾。 */
{
    if (s_owner == (unsigned)owner) /* 只有当前拥有者才能释放，错误模块不能把别人正在使用的通道清空。 */
        s_owner = 0U; /* 设0允许下一个拥有者；若s_cleanup非零，acquire仍会拒绝新使用。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UI媒体通道租约和超时清理：轮询推进（app_media_poll）。
 * EN: UI media lease and timeout cleanup: poll/advance (app_media_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_storage_take, memset, app_storage_submit
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 */
void app_media_poll(void) /* 逐步排空超时事务并发关闭命令，每次调用只推进，不再长时间等待。 */
{
    app_file_reply_t reply; /* 接收旧事务或清理事务回复，取到后才能复用邮箱。 */
    app_file_request_t request; /* 准备后续关闭文件/目录的请求对象，按值提交无需保持局部对象寿命。 */
    if (!s_cleanup) /* 没有清理任务就什么也不做。 */
        return; /* 立即返回，正常MEDIA业务不被额外关闭。 */
    if (s_cleanup_pending) /* 已有请求尚未完成时，先尝试取其结果。 */
    {
        if (!app_storage_take(APP_STORAGE_MEDIA, &reply)) /* 从MEDIA邮箱取回复，false表示还不能推进关闭步骤。 */
            return; /* 本轮保持等待状态，后续poll再检查，不重复提交。 */
        s_cleanup_pending = false; /* 旧回复已消费，该通道可接下一笔清理命令。 */
        if (++s_cleanup == 4U) /* 阶段加1，1→2表示旧事务完成后关文件，2→3关目录，3→4清理完毕。 */
        {
            s_cleanup = 0U; /* 清零恢复可用，新的acquire可以通过。 */
            return; /* 退出，不继续生成多余关闭请求。 */
        }
    }
    memset(&request, 0, sizeof(request)); /* 清零请求，确保未填写的数据/偏移不会携带栈垃圾。 */
    request.generation = s_generation; /* 用旧事务的卷代次发清理；若卡已变更，存储层拒绝旧代次而非误关新卷对象。 */
    request.operation = s_cleanup == 2U ? APP_FILE_CLOSE : APP_FILE_DIR_CLOSE; /* 阶段2发文件CLOSE，阶段3发目录DIR_CLOSE；阶段控制顺序。 */
    s_cleanup_pending = app_storage_submit(APP_STORAGE_MEDIA, &request); /* 成功提交才把pending设true；失败保持false，下次poll还会尝试同一步。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 提交一次媒体事务并让出CPU等待回复；最多等待4秒，超时后隔离旧事务而不是立即复用。
 * EN: Submit one media request and yield while waiting; after four seconds quarantine the old transaction.
 * 参数 / Parameters: app_file_request_t *request, app_file_reply_t *reply
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_media_poll, app_storage_submit, app_platform_time_ms, app_storage_take, osDelay
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 */
bool app_media_call(app_file_request_t *request, app_file_reply_t *reply) /* 封装一次同步式MEDIA事务：底层邮箱异步，但本函数在当前任务等待结果，UI调用会暂时停住。 */
{
    uint32_t start; /* 记录本次接收成功后的等待起点，非整个用户操作开始时刻。 */
    app_media_poll(); /* 先推进上次超时清理，避免旧结果被误当本次回复。 */
    if (!request || !reply || s_cleanup || !app_storage_submit(APP_STORAGE_MEDIA, request)) /* 拒绝空对象、仍在清理、或邮箱不接受；短路保证只有前提都满足才submit。 */
        return false; /* 没有进入本次等待，返回失败而不是向上层声称文件完成。 */
    start = app_platform_time_ms(); /* 记录已提交后的开始时间，后面最多约4秒轮询等待。 */
    do /* do确保提交后至少尝试取一次结果，再判断是否超时。 */
    {
        if (app_storage_take(APP_STORAGE_MEDIA, reply)) /* 一旦取得回复，邮箱已被take释放；随后要检查文件业务状态。 */
            return reply->status == APP_FILE_OK; /* reply.status为OK才返回true；“取到回复”与“文件操作成功”是两层不同成功。 */
        osDelay(1U); /* 尚未完成则让出1tick，但调用本函数的UI线程仍在这个函数内，不能继续处理自己的页面逻辑。 */
    } while ((uint32_t)(app_platform_time_ms() - start) < 4000U); /* 差值不足4000ms就继续；调度延迟和底层调用使它不是严格墙钟4.000秒硬上限。 */
    /* Never reuse the channel while an old operation is running. */
    s_cleanup = 1U; /* 超时后进入清理阶段1，旧请求未必取消，不能马上复用MEDIA邮箱。 */
    s_generation = request->generation; /* 记住超时请求generation，后面关闭只针对该代次。 */
    s_cleanup_pending = true; /* 标记仍有旧结果待收；poll会先排空它，再关闭文件/目录。 */
    return false; /* 向调用方报告等待失败，不意味着底层写操作肯定没发生，重试需考虑副作用。 */
}

/* UI-owner cancellation only changes who consumes the reply. It does not cancel
 * an in-flight SD DMA, and never lets a borrowed destination disappear early. */
void app_media_abort(app_media_owner_t owner, uint32_t generation, bool pending)
{
    if (s_owner != (unsigned)owner || s_cleanup) return;
    s_generation = generation;
    s_cleanup = pending ? 1U : 2U;
    s_cleanup_pending = pending;
}
bool app_media_quiescent(void)
{
    return s_cleanup == 0U;
}
