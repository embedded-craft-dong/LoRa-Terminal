/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_update_service.c
 * ZH: 升级检查、安装及平台边界。下载、验证、安装是不同步骤；只写非活动槽，签名不等于加密。
 * EN: Update validation, installation and platform boundary.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_update.h"
#include "app_update_internal.h"
#include "app_update_port.h"
#include "app_storage_port.h"
#include "app_platform.h"
#include "app_power.h"
#include "app_audio.h"
#include "update_format.h"
#include "monocypher-ed25519.h"
#include "cmsis_os2.h"
#include <string.h>
typedef enum
{
    U_IDLE,
    U_OPEN,
    U_HEADER,
    U_HASH,
    U_ERASE,
    U_COPY,
    U_COMMIT,
    U_RECEIVE_OPEN,
    U_RECEIVE
} phase_t;
static osMutexId_t s_lock;
static app_update_snapshot_t s_view;
static unsigned s_command;
static bool s_cancel, s_open, s_install;
static phase_t s_phase;
static uint8_t s_header[UPDATE_HEADER_SIZE], s_vectors[8];
static crypto_sha512_ctx s_hash;
static uint32_t s_generation, s_position, s_total, s_version;
static unsigned s_target, s_erase;
static uint8_t s_receive_data[512];
static unsigned s_receive_bytes;
static bool s_receiving, s_receive_open, s_receive_done;
static uint32_t s_receive_ms;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界中的辅助函数 file；具体数据流见下面的调用和返回分支。
 * EN: Helper file in Update validation, installation and platform boundary; see calls and return branches for its data flow.
 * 参数 / Parameters: app_file_operation_t op, unsigned bytes, app_file_reply_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, strcpy, memcpy, app_storage_port_execute
 */
static bool file(app_file_operation_t op, unsigned bytes, app_file_reply_t *a)
{
    app_file_request_t q;
    memset(&q, 0, sizeof(q));
    q.operation = op;
    q.generation = s_generation;
    q.size_bytes = (uint16_t)bytes;
    if (op == APP_FILE_OPEN_READ || op == APP_FILE_REPLACE)
        strcpy(q.path, "update.ltu");
    if (op == APP_FILE_WRITE)
        memcpy(q.data, s_receive_data, bytes);
    memset(a, 0, sizeof(*a));
    app_storage_port_execute(APP_STORAGE_UPDATE, &q, a);
    return a->status == APP_FILE_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界中的辅助函数 publish；具体数据流见下面的调用和返回分支。
 * EN: Helper publish in Update validation, installation and platform boundary; see calls and return branches for its data flow.
 * 参数 / Parameters: app_update_state_t state, app_update_error_t error, bool busy
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static void publish(app_update_state_t state, app_update_error_t error, bool busy)
{
    osMutexAcquire(s_lock, osWaitForever);
    s_view.state = state;
    s_view.error = error;
    s_view.busy = busy;
    s_view.processed = s_position;
    s_view.total = s_total;
    s_view.version = s_version;
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界中的辅助函数 finish；具体数据流见下面的调用和返回分支。
 * EN: Helper finish in Update validation, installation and platform boundary; see calls and return branches for its data flow.
 * 参数 / Parameters: app_update_state_t state, app_update_error_t error
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: file, osMutexAcquire, osMutexRelease, publish
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static void finish(app_update_state_t state, app_update_error_t error)
{
    app_file_reply_t a;
    if (s_open && !file(APP_FILE_CLOSE, 0, &a))
    {
        state = APP_UPDATE_ERROR;
        error = APP_UPDATE_MEDIA;
    }
    s_open = false;
    s_phase = U_IDLE;
    osMutexAcquire(s_lock, osWaitForever);
    s_receive_open = false;
    osMutexRelease(s_lock);
    publish(state, error, false);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：启动/初始化（app_update_start）。
 * EN: Update validation, installation and platform boundary: start/initialize (app_update_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew
 */
bool app_update_start(void)
{
    const osMutexAttr_t attr = {.name = "update_commands", .attr_bits = osMutexPrioInherit};
    if (s_lock)
        return false;
    s_lock = osMutexNew(&attr);
    return s_lock != NULL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界中的辅助函数 command；具体数据流见下面的调用和返回分支。
 * EN: Helper command in Update validation, installation and platform boundary; see calls and return branches for its data flow.
 * 参数 / Parameters: bool install
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_power_read, osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static bool command(bool install)
{
    bool accepted = false;
    app_power_snapshot_t power;
    if (!s_lock || !app_power_read(&power) || power.mode != APP_POWER_ACTIVE)
        return false;
    osMutexAcquire(s_lock, osWaitForever);
    if (!s_view.busy && (!install || s_view.state == APP_UPDATE_READY))
    {
        s_command = install ? 2U : 1U;
        s_cancel = false;
        s_view.busy = true;
        s_view.state = install ? APP_UPDATE_INSTALLING : APP_UPDATE_CHECKING;
        s_view.error = APP_UPDATE_OK;
        accepted = true;
    }
    osMutexRelease(s_lock);
    return accepted;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：检查（app_update_check）。
 * EN: Update validation, installation and platform boundary: check (app_update_check).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: command
 */
bool app_update_check(void)
{
    return command(false);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_install）。
 * EN: Update validation, installation and platform boundary: update (app_update_install).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: command
 */
bool app_update_install(void)
{
    return command(true);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：请求取消（app_update_cancel）。
 * EN: Update validation, installation and platform boundary: request cancellation (app_update_cancel).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_update_cancel(void)
{
    if (s_lock)
    {
        osMutexAcquire(s_lock, osWaitForever);
        s_cancel = true;
        osMutexRelease(s_lock);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：读取（app_update_read）。
 * EN: Update validation, installation and platform boundary: read (app_update_read).
 * 参数 / Parameters: app_update_snapshot_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_update_read(app_update_snapshot_t *v)
{
    if (!s_lock || !v)
        return false;
    osMutexAcquire(s_lock, osWaitForever);
    *v = s_view;
    osMutexRelease(s_lock);
    v->current_version = PRODUCT_VERSION;
    v->current_slot = (int8_t)app_update_port_slot();
    v->confirmed = app_update_port_confirmed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：判断忙状态（app_update_busy）。
 * EN: Update validation, installation and platform boundary: check busy state (app_update_busy).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_update_read
 */
bool app_update_busy(void)
{
    app_update_snapshot_t v;
    return app_update_read(&v) && v.busy;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：接收（app_update_receive_begin）。
 * EN: Update validation, installation and platform boundary: receive (app_update_receive_begin).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_power_read, osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_update_receive_begin(void)
{
    bool ok = false;
    app_power_snapshot_t power;
    if (!s_lock || !app_power_read(&power) || power.mode != APP_POWER_ACTIVE)
        return false;
    osMutexAcquire(s_lock, osWaitForever);
    if (!s_view.busy)
    {
        s_command = 3;
        s_cancel = false;
        s_receive_open = false;
        s_receive_done = false;
        s_receive_bytes = 0;
        s_view.busy = true;
        s_view.state = APP_UPDATE_DOWNLOADING;
        ok = true;
    }
    osMutexRelease(s_lock);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：接收（app_update_receive_ready）。
 * EN: Update validation, installation and platform boundary: receive (app_update_receive_ready).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_update_receive_ready(void)
{
    bool ok;
    if (!s_lock)
        return false;
    osMutexAcquire(s_lock, osWaitForever);
    ok = s_receive_open && !s_receive_bytes && !s_receive_done && s_view.busy;
    osMutexRelease(s_lock);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：写入（app_update_receive_write）。
 * EN: Update validation, installation and platform boundary: write (app_update_receive_write).
 * 参数 / Parameters: const uint8_t *data, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, memcpy, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_update_receive_write(const uint8_t *data, unsigned n)
{
    bool ok = false;
    if (!s_lock || !data || !n || n > sizeof(s_receive_data))
        return false;
    osMutexAcquire(s_lock, osWaitForever);
    if (s_receive_open && !s_receive_bytes && !s_receive_done && s_view.busy)
    {
        memcpy(s_receive_data, data, n);
        s_receive_bytes = n;
        ok = true;
    }
    osMutexRelease(s_lock);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：接收（app_update_receive_end）。
 * EN: Update validation, installation and platform boundary: receive (app_update_receive_end).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_update_receive_end(void)
{
    if (s_lock)
    {
        osMutexAcquire(s_lock, osWaitForever);
        s_receive_done = true;
        osMutexRelease(s_lock);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：推进一个状态机步骤（app_update_step）。
 * EN: Update validation, installation and platform boundary: advance one state-machine step (app_update_step).
 * 参数 / Parameters: const app_storage_snapshot_t *sd, bool active
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease, app_platform_time_ms, finish, app_audio_read, app_platform_external_power, app_update_port_confirmed, file, memcmp, app_update_port_slot ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_update_step(const app_storage_snapshot_t *sd, bool active)
{
    unsigned cmd;
    bool cancel;
    app_file_reply_t a;
    if (!s_lock)
        return;
    osMutexAcquire(s_lock, osWaitForever);
    cmd = s_command;
    s_command = 0;
    cancel = s_cancel;
    s_cancel = false;
    osMutexRelease(s_lock);
    if (cmd)
    {
        s_install = cmd == 2U;
        s_receiving = cmd == 3U;
        if (!s_install)
        {
            s_generation = sd->generation;
            s_total = s_version = 0;
        }
        s_position = 0;
        s_phase = s_receiving ? U_RECEIVE_OPEN : U_OPEN;
        s_receive_ms = app_platform_time_ms();
    }
    if (s_phase == U_IDLE)
        return;
    if (sd->state != APP_STORAGE_READY || sd->generation != s_generation)
    {
        s_open = false; /* mount/removal invalidated all backend handles already */
        finish(APP_UPDATE_ERROR, APP_UPDATE_MEDIA);
        return;
    }
    if (cancel || !active)
    {
        finish(APP_UPDATE_ERROR, APP_UPDATE_CANCELLED);
        return;
    }
    {
        app_audio_snapshot_t audio;
        if (!app_audio_read(&audio) ||
            (audio.state != APP_AUDIO_IDLE && audio.state != APP_AUDIO_ERROR))
        {
            finish(APP_UPDATE_ERROR, APP_UPDATE_CANCELLED);
            return;
        }
    }
    if (s_install && (!app_platform_external_power() || !app_update_port_confirmed()))
    {
        finish(APP_UPDATE_ERROR, APP_UPDATE_POWER);
        return;
    }
    switch (s_phase)
    {
    case U_RECEIVE_OPEN:
        if (!file(APP_FILE_REPLACE, 0, &a))
        {
            finish(APP_UPDATE_ERROR, APP_UPDATE_MEDIA);
            break;
        }
        s_open = true;
        s_phase = U_RECEIVE;
        osMutexAcquire(s_lock, osWaitForever);
        s_receive_open = true;
        osMutexRelease(s_lock);
        break;
    case U_RECEIVE:
    {
        unsigned n;
        bool done;
        osMutexAcquire(s_lock, osWaitForever);
        n = s_receive_bytes;
        done = s_receive_done;
        osMutexRelease(s_lock);
        if (n)
        {
            if (n > UPDATE_MAX_IMAGE + UPDATE_HEADER_SIZE - s_position)
            {
                finish(APP_UPDATE_ERROR, APP_UPDATE_PACKAGE);
                break;
            }
            if (!file(APP_FILE_WRITE, n, &a) || a.size_bytes != n)
            {
                finish(APP_UPDATE_ERROR, APP_UPDATE_MEDIA);
                break;
            }
            s_position += n;
            s_receive_ms = app_platform_time_ms();
            osMutexAcquire(s_lock, osWaitForever);
            s_receive_bytes = 0;
            osMutexRelease(s_lock);
        }
        else if (done)
        {
            if (s_position < UPDATE_HEADER_SIZE + 8U || !file(APP_FILE_SYNC, 0, &a))
            {
                finish(APP_UPDATE_ERROR, APP_UPDATE_MEDIA);
                break;
            }
            s_total = s_position;
            finish(APP_UPDATE_DOWNLOADED, APP_UPDATE_OK);
        }
        else if ((uint32_t)(app_platform_time_ms() - s_receive_ms) > 20000U)
            finish(APP_UPDATE_ERROR, APP_UPDATE_MEDIA);
        break;
    }
    case U_OPEN:
        if (!file(APP_FILE_OPEN_READ, 0, &a))
        {
            finish(APP_UPDATE_ERROR, APP_UPDATE_MEDIA);
            break;
        }
        s_open = true;
        if (a.file_size_bytes <= UPDATE_HEADER_SIZE ||
            a.file_size_bytes > UPDATE_HEADER_SIZE + UPDATE_MAX_IMAGE)
        {
            finish(APP_UPDATE_ERROR, APP_UPDATE_PACKAGE);
            break;
        }
        if (s_install && a.file_size_bytes != s_total + UPDATE_HEADER_SIZE)
        {
            finish(APP_UPDATE_ERROR, APP_UPDATE_CHANGED);
            break;
        }
        s_total = a.file_size_bytes - UPDATE_HEADER_SIZE;
        s_phase = U_HEADER;
        break;
    case U_HEADER:
        if (!file(APP_FILE_READ, UPDATE_HEADER_SIZE, &a) || a.size_bytes != UPDATE_HEADER_SIZE)
        {
            finish(APP_UPDATE_ERROR, APP_UPDATE_MEDIA);
            break;
        }
        if (s_install)
        {
            if (memcmp(a.data, s_header, UPDATE_HEADER_SIZE))
            {
                finish(APP_UPDATE_ERROR, APP_UPDATE_CHANGED);
                break;
            }
        }
        else
        {
            int slot = app_update_port_slot();
            if (!Update_HeaderValid(a.data) || Update_Read32(a.data + 20) != s_total ||
                Update_Read32(a.data + 16) <= PRODUCT_VERSION)
            {
                finish(APP_UPDATE_ERROR, APP_UPDATE_PACKAGE);
                break;
            }
            s_target = Update_Read32(a.data + 24) == UPDATE_APP_B_BASE ? 1U : 0U;
            if (slot < 0 || (unsigned)slot == s_target)
            {
                finish(APP_UPDATE_ERROR, APP_UPDATE_TARGET);
                break;
            }
            memcpy(s_header, a.data, UPDATE_HEADER_SIZE);
            s_version = Update_Read32(a.data + 16);
        }
        crypto_sha512_init(&s_hash);
        s_erase = 0;
        s_phase = s_install ? U_ERASE : U_HASH;
        break;
    case U_ERASE:
        if (!app_update_port_erase(s_target, s_erase++))
        {
            finish(APP_UPDATE_ERROR, APP_UPDATE_FLASH);
            break;
        }
        if (s_erase == 8U)
            s_phase = U_COPY;
        break;
    case U_HASH:
    case U_COPY:
    {
        unsigned n = s_total - s_position;
        uint8_t digest[64];
        if (n > APP_STORAGE_BLOCK_BYTES)
            n = APP_STORAGE_BLOCK_BYTES;
        if (!file(APP_FILE_READ, n, &a) || a.size_bytes != n)
        {
            finish(APP_UPDATE_ERROR, APP_UPDATE_MEDIA);
            break;
        }
        if (!s_position)
            memcpy(s_vectors, a.data, 8);
        crypto_sha512_update(&s_hash, a.data, n);
        if (s_phase == U_COPY && !app_update_port_write(s_target, s_position, a.data, n))
        {
            finish(APP_UPDATE_ERROR, APP_UPDATE_FLASH);
            break;
        }
        s_position += n;
        if (s_position == s_total)
        {
            crypto_sha512_final(&s_hash, digest);
            if (crypto_verify64(digest, s_header + 32) ||
                !Update_VectorsAt(s_vectors, s_total, Update_Read32(s_header + 24)))
            {
                finish(APP_UPDATE_ERROR, APP_UPDATE_PACKAGE);
                break;
            }
            if (!s_install)
            {
                finish(APP_UPDATE_READY, APP_UPDATE_OK);
                break;
            }
            if (!app_update_port_verify(s_target, s_header))
            {
                finish(APP_UPDATE_ERROR, APP_UPDATE_FLASH);
                break;
            }
            if (!file(APP_FILE_CLOSE, 0, &a))
            {
                s_open = false;
                finish(APP_UPDATE_ERROR, APP_UPDATE_MEDIA);
                break;
            }
            s_open = false;
            s_phase = U_COMMIT;
        }
        break;
    }
    case U_COMMIT:
    {
        bool committed = app_update_port_commit(s_target, s_header);
        finish(committed ? APP_UPDATE_INSTALLED : APP_UPDATE_ERROR,
               committed ? APP_UPDATE_OK : APP_UPDATE_FLASH);
        /* A completed update activates at the next normal restart. No reset
         * here: another owner may still be writing settings or recording audio. */
        break;
    }
    default:
        break;
    }
    if (s_phase != U_IDLE)
        publish(s_receiving ? APP_UPDATE_DOWNLOADING
                            : (s_install ? APP_UPDATE_INSTALLING : APP_UPDATE_CHECKING),
                APP_UPDATE_OK, true);
}
