/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_update_service.c
 * ZH: update_service 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for update_service.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
/* Reuse the signed package/NOR fixture, not the production private key. */
#define main boot_core_tests
#include "test_boot_ab.c"
#undef main
#include "app_update.h"
#include "app_update_internal.h"
#include "app_update_port.h"
#include "app_storage_port.h"
#include "app_power.h"
#include "app_audio.h"
#include "cmsis_os2.h"
static bool mutex_locked, opened, external_power = true, audio_running;
static bool confirmed_image = true, active_power = true;
static int running_slot;
static uint32_t file_offset;
static unsigned closes, erase_steps;
static uint8_t received[5000];
static unsigned received_bytes;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for update_service; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return 0;
}
static app_storage_snapshot_t sd;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for update_service; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *a
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *a)
{
    (void)a;
    return &mutex_locked;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for update_service; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t m, uint32_t t
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexAcquire(osMutexId_t m, uint32_t t)
{
    (void)m;
    (void)t;
    assert(!mutex_locked);
    mutex_locked = true;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for update_service; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t m
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexRelease(osMutexId_t m)
{
    (void)m;
    assert(mutex_locked);
    mutex_locked = false;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言：读取（app_power_read）。
 * EN: Host test fixtures and assertions for update_service: read (app_power_read).
 * 参数 / Parameters: app_power_snapshot_t *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_power_read(app_power_snapshot_t *p)
{
    memset(p, 0, sizeof(*p));
    p->mode = active_power ? APP_POWER_ACTIVE : APP_POWER_STOP;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言中的辅助函数 app_platform_external_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_external_power in Host test fixtures and assertions for update_service; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_platform_external_power(void)
{
    return external_power;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言：读取（app_audio_read）。
 * EN: Host test fixtures and assertions for update_service: read (app_audio_read).
 * 参数 / Parameters: app_audio_snapshot_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_audio_read(app_audio_snapshot_t *a)
{
    memset(a, 0, sizeof(*a));
    a->state = audio_running ? APP_AUDIO_RECORDING : APP_AUDIO_IDLE;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言：更新（app_update_port_slot）。
 * EN: Host test fixtures and assertions for update_service: update (app_update_port_slot).
 * 返回类型 / Return type: int
 */
int app_update_port_slot(void)
{
    return running_slot;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言：更新（app_update_port_confirmed）。
 * EN: Host test fixtures and assertions for update_service: update (app_update_port_confirmed).
 * 返回类型 / Return type: bool
 */
bool app_update_port_confirmed(void)
{
    return confirmed_image;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言：更新（app_update_port_erase）。
 * EN: Host test fixtures and assertions for update_service: update (app_update_port_erase).
 * 参数 / Parameters: unsigned target, unsigned step
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, erase
 */
bool app_update_port_erase(unsigned target, unsigned step)
{
    assert(target != (unsigned)running_slot && step == erase_steps++);
    if (step == 0)
        return erase(target ? 16 : 4, 1);
    if (step == 1)
        return erase(target ? 17 : 5, 7);
    return ++mutations != cut_at;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言：写入（app_update_port_write）。
 * EN: Host test fixtures and assertions for update_service: write (app_update_port_write).
 * 参数 / Parameters: unsigned target, uint32_t offset, const uint8_t *p, uint32_t n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, write_flash, BootAB_Base
 */
bool app_update_port_write(unsigned target, uint32_t offset, const uint8_t *p, uint32_t n)
{
    assert(target != (unsigned)running_slot);
    return write_flash(BootAB_Base(target) + offset, p, n);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言：更新（app_update_port_verify）。
 * EN: Host test fixtures and assertions for update_service: update (app_update_port_verify).
 * 参数 / Parameters: unsigned target, const uint8_t *h
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: Update_ImageValid
 */
bool app_update_port_verify(unsigned target, const uint8_t *h)
{
    return Update_ImageValid(h, images[target]);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言：更新（app_update_port_commit）。
 * EN: Host test fixtures and assertions for update_service: update (app_update_port_commit).
 * 参数 / Parameters: unsigned target, const uint8_t *h
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: write_flash, BootAB_Record, word
 */
bool app_update_port_commit(unsigned target, const uint8_t *h)
{
    return write_flash(BootAB_Record(target), h, 256) &&
           word(BootAB_Record(target) + AB_COMMIT_OFFSET, UPDATE_COMMIT);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言中的辅助函数 app_storage_port_execute；具体数据流见下面的调用和返回分支。
 * EN: Helper app_storage_port_execute in Host test fixtures and assertions for update_service; see calls and return branches for its data flow.
 * 参数 / Parameters: app_storage_client_t client, const app_file_request_t *q, app_file_reply_t *a
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, memset, memcpy
 */
void app_storage_port_execute(app_storage_client_t client, const app_file_request_t *q,
                              app_file_reply_t *a)
{
    assert(!mutex_locked && client == APP_STORAGE_UPDATE);
    memset(a, 0, sizeof(*a));
    a->status = APP_FILE_OK;
    if (q->operation == APP_FILE_OPEN_READ)
    {
        assert(!opened);
        opened = true;
        file_offset = 0;
        a->file_size_bytes = 256 + sizeof(package);
    }
    else if (q->operation == APP_FILE_REPLACE)
    {
        assert(!opened);
        opened = true;
        received_bytes = 0;
    }
    else if (q->operation == APP_FILE_WRITE)
    {
        assert(opened && received_bytes + q->size_bytes <= sizeof(received));
        memcpy(received + received_bytes, q->data, q->size_bytes);
        received_bytes += q->size_bytes;
        a->size_bytes = q->size_bytes;
    }
    else if (q->operation == APP_FILE_SYNC)
    {
        assert(opened);
    }
    else if (q->operation == APP_FILE_CLOSE)
    {
        assert(opened);
        opened = false;
        ++closes;
    }
    else
    {
        assert(opened && q->operation == APP_FILE_READ);
        if (read_fail)
        {
            a->status = APP_FILE_BACKEND_ERROR;
            return;
        }
        if (!file_offset)
        {
            assert(q->size_bytes == 256);
            memcpy(a->data, header, 256);
        }
        else
        {
            assert(file_offset + q->size_bytes <= 256 + sizeof(package));
            memcpy(a->data, package + file_offset - 256, q->size_bytes);
        }
        a->size_bytes = q->size_bytes;
        file_offset += q->size_bytes;
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言中的辅助函数 view；具体数据流见下面的调用和返回分支。
 * EN: Helper view in Host test fixtures and assertions for update_service; see calls and return branches for its data flow.
 * 返回类型 / Return type: app_update_snapshot_t
 * 阅读下游调用 / Follow calls: assert, app_update_read
 */
static app_update_snapshot_t view(void)
{
    app_update_snapshot_t v;
    assert(app_update_read(&v));
    return v;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言中的辅助函数 reset_case；具体数据流见下面的调用和返回分支。
 * EN: Helper reset_case in Host test fixtures and assertions for update_service; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned slot
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, app_update_busy, fixture, signed_header
 */
static void reset_case(unsigned slot)
{
    assert(!opened && !app_update_busy());
    fixture(slot);
    running_slot = (int)slot;
    signed_header(header, package, 1 - slot, PRODUCT_VERSION + 1);
    sd.state = APP_STORAGE_READY;
    ++sd.generation;
    external_power = confirmed_image = active_power = true;
    audio_running = false;
    closes = erase_steps = 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言中的辅助函数 run；具体数据流见下面的调用和返回分支。
 * EN: Helper run in Host test fixtures and assertions for update_service; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_update_busy, app_update_step, assert
 */
static void run(void)
{
    unsigned n;
    for (n = 0; n < 80 && app_update_busy(); n++)
        app_update_step(&sd, true);
    assert(!app_update_busy() && !opened);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言中的辅助函数 ready；具体数据流见下面的调用和返回分支。
 * EN: Helper ready in Host test fixtures and assertions for update_service; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, app_update_check, run, view
 */
static void ready(void)
{
    assert(app_update_check());
    assert(!app_update_check());
    run();
    assert(view().state == APP_UPDATE_READY && !mutations && closes == 1);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: update_service 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for update_service: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: boot_core_tests, assert, app_update_start, reset_case, ready, app_update_install, run, view, BootAB_Valid, app_update_check ...
 */
int main(void)
{
    unsigned slot, point;
    boot_core_tests();
    assert(app_update_start());
    for (slot = 0; slot < 2; slot++)
    {
        reset_case(slot);
        assert(view().current_version == PRODUCT_VERSION && view().current_slot == (int)slot &&
               view().confirmed);
        ready();
        assert(app_update_install());
        run();
        assert(view().state == APP_UPDATE_INSTALLED && view().error == APP_UPDATE_OK);
        assert(erase_steps == 8 && closes == 2 && BootAB_Valid(&writer.flash, 1 - slot));
        assert(BootAB_Valid(&writer.flash, slot));
    }
    reset_case(0);
    ready();
    header[16] ^= 1;
    assert(app_update_install());
    run();
    assert(view().error == APP_UPDATE_CHANGED && !mutations);
    reset_case(0);
    ready();
    external_power = false;
    assert(app_update_install());
    run();
    assert(view().error == APP_UPDATE_POWER && !mutations);
    reset_case(0);
    ready();
    confirmed_image = false;
    assert(app_update_install());
    run();
    assert(view().error == APP_UPDATE_POWER && !mutations);
    reset_case(0);
    package[20] ^= 1;
    assert(app_update_check());
    run();
    assert(view().error == APP_UPDATE_PACKAGE && !mutations);
    reset_case(0);
    running_slot = -1;
    assert(app_update_check());
    run();
    assert(view().error == APP_UPDATE_TARGET && !mutations);
    reset_case(0);
    read_fail = 1;
    assert(app_update_check());
    run();
    assert(view().error == APP_UPDATE_MEDIA);
    reset_case(0);
    audio_running = true;
    assert(app_update_check());
    run();
    assert(view().error == APP_UPDATE_CANCELLED);
    reset_case(0);
    assert(app_update_check());
    app_update_step(&sd, true);
    app_update_cancel();
    run();
    assert(view().error == APP_UPDATE_CANCELLED && closes == 1);
    reset_case(0);
    assert(app_update_check());
    app_update_step(&sd, true);
    opened = false;
    ++sd.generation;
    run();
    assert(view().error == APP_UPDATE_MEDIA);
    for (point = 1; point <= 18; point++)
    {
        reset_case(0);
        ready();
        cut_at = point;
        assert(app_update_install());
        run();
        assert(view().state == APP_UPDATE_ERROR);
        assert(BootAB_Valid(&writer.flash, 0));
        assert(!BootAB_Valid(&writer.flash, 1));
    }
    reset_case(0);
    ready();
    assert(app_update_install());
    for (point = 0; point < 4; point++)
        app_update_step(&sd, true);
    external_power = false;
    run();
    assert(view().error == APP_UPDATE_POWER && BootAB_Valid(&writer.flash, 0));
    reset_case(0);
    assert(app_update_receive_begin());
    assert(!app_update_check());
    assert(!app_update_receive_ready());
    app_update_step(&sd, true);
    assert(app_update_receive_ready());
    assert(app_update_receive_write(header, 256));
    assert(!app_update_receive_ready());
    assert(!app_update_receive_write(header, 256));
    app_update_step(&sd, true);
    for (point = 0; point < sizeof(package); point += 512)
    {
        assert(app_update_receive_write(package + point, 512));
        app_update_step(&sd, true);
    }
    app_update_receive_end();
    run();
    assert(view().state == APP_UPDATE_DOWNLOADED);
    assert(received_bytes == 256 + sizeof(package) && !memcmp(received, header, 256) &&
           !memcmp(received + 256, package, sizeof(package)));
    puts("PASS update service: actual signed preflight, both slots, changed package, "
         "power/trial/dev rejection, short/error read, cancellation/removal, each "
         "erase/write/commit failure, active slot preserved");
    return 0;
}
