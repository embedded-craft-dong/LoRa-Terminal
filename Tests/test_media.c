/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_media.c
 * ZH: media 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for media.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_media.h"
#include "app_r565.h"
#include "cmsis_os2.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t now;
static bool pending, hang;
static unsigned closes, dir_closes;
static app_file_request_t saved;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: media 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for media; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: media 主机测试替身/断言中的辅助函数 osDelay；具体数据流见下面的调用和返回分支。
 * EN: Helper osDelay in Host test fixtures and assertions for media; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t t
 * 返回类型 / Return type: void
 */
void osDelay(uint32_t t)
{
    now += t;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 参数 / Parameters: app_storage_client_t c, const app_file_request_t *q
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_storage_submit(app_storage_client_t c, const app_file_request_t *q)
{
    assert(c == APP_STORAGE_MEDIA);
    assert(!pending);
    saved = *q;
    pending = true;
    if (q->operation == APP_FILE_CLOSE)
        ++closes;
    if (q->operation == APP_FILE_DIR_CLOSE)
        ++dir_closes;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t c, app_file_reply_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_storage_take(app_storage_client_t c, app_file_reply_t *a)
{
    (void)c;
    if (!pending || hang)
        return false;
    memset(a, 0, sizeof(*a));
    pending = false;
    a->status = APP_FILE_OK;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: media 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for media: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_media_acquire, app_media_release, app_r565_header, app_r565_fit, app_media_call, app_media_poll, puts
 */
int main(void)
{
    assert(app_media_acquire(APP_MEDIA_PHOTO));
    assert(!app_media_acquire(APP_MEDIA_TOOLS));
    app_media_release(APP_MEDIA_TOOLS);
    assert(!app_media_acquire(APP_MEDIA_TOOLS));
    app_media_release(APP_MEDIA_PHOTO);
    assert(app_media_acquire(APP_MEDIA_TOOLS));
    app_media_release(APP_MEDIA_TOOLS);
    app_file_request_t q = {0};
    app_file_reply_t a;
    uint16_t w, h;
    uint8_t raw[12] = {'R', '5', '6', '5', 0xF0, 0, 0x40, 1};
    assert(app_r565_header(raw, 153612U, &w, &h) && w == 240U && h == 320U);
    assert(!app_r565_header(raw, 153610U, &w, &h));
    raw[4] = raw[5] = 0;
    assert(!app_r565_header(raw, 12U, &w, &h));
    app_r565_fit(240, 320, 320, 240, &w, &h);
    assert(w == 180U && h == 240U);
    app_r565_fit(320, 1, 1, 320, &w, &h);
    assert(w == 1U && h == 1U);
    q.operation = APP_FILE_OPEN_READ;
    q.generation = 17U;
    assert(app_media_call(&q, &a));
    hang = true;
    now = 0xffffff00U;
    assert(!app_media_call(&q, &a));
    assert(pending);
    assert(!app_media_call(&q, &a));
    assert(pending && closes == 0U);
    hang = false;
    app_media_poll();
    assert(pending && closes == 1U && saved.generation == 17U);
    app_media_poll();
    assert(pending && dir_closes == 1U && saved.generation == 17U);
    app_media_poll();
    assert(!pending);
    assert(app_media_call(&q, &a));
    assert(app_media_acquire(APP_MEDIA_PHOTO));
    q.operation = APP_FILE_READ_BULK;
    q.generation = 31U;
    assert(app_storage_submit(APP_STORAGE_MEDIA, &q));
    hang = true;
    app_media_abort(APP_MEDIA_PHOTO, 31U, true);
    assert(!app_media_quiescent());
    app_media_poll();
    assert(pending && saved.operation == APP_FILE_READ_BULK);
    app_media_release(APP_MEDIA_PHOTO);
    assert(!app_media_acquire(APP_MEDIA_READER));
    hang = false;
    app_media_poll();
    assert(saved.operation == APP_FILE_CLOSE && saved.generation == 31U);
    app_media_poll();
    assert(saved.operation == APP_FILE_DIR_CLOSE && !app_media_quiescent());
    app_media_poll();
    assert(app_media_quiescent() && app_media_acquire(APP_MEDIA_READER));
    app_media_abort(APP_MEDIA_READER, 32U, false);
    app_media_poll(); app_media_poll(); app_media_poll();
    assert(app_media_quiescent());
    app_media_release(APP_MEDIA_READER);
    puts("PASS media: async borrowed read cancellation/drain/close before reuse; R565 size/bounds/aspect fit, timeout across tick wrap, abandoned request "
         "quarantine and file/directory cleanup");
    return 0;
}
