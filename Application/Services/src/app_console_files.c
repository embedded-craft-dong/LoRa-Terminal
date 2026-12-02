/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_console_files.c
 * ZH: USB串口文件传输状态机。偏移、长度、CRC都要核对；临时文件同步关闭后才发布。
 * EN: USB serial file-transfer state machine.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_console_files.h"
#include "app_storage.h"
#include "app_runtime.h"
#include "app_platform.h"
#include "app_audio.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
/* Single upload, bounded blocks, no FIL or borrowed command pointers. */
enum
{
    IDLE,
    BEGIN_DIR,
    BEGIN_OPEN,
    CHUNK_WRITE,
    CHUNK_SYNC,
    END_SYNC,
    END_CLOSE,
    END_RENAME,
    READ_OPEN,
    READ_DATA,
    READ_CLOSE,
    LIST_OPEN,
    LIST_NEXT,
    LIST_CLOSE,
    PUBLISH_DIR,
    PUBLISH_RENAME,
    ABORT_CLOSE
};
static unsigned s_state, s_chunk_size, s_list_bytes;
static bool s_pending, s_open, s_dir, s_upload, s_abort;
static uint32_t s_generation, s_offset, s_size, s_crc, s_expected, s_at, s_read_offset;
static uint8_t s_chunk[80];
static char s_path[96], s_reply[240], s_list[220];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机：计算循环冗余校验（crc）。
 * EN: USB serial file-transfer state machine: calculate CRC (crc).
 * 参数 / Parameters: uint32_t v, const uint8_t *p, unsigned n
 * 返回类型 / Return type: uint32_t
 */
static uint32_t crc(uint32_t v, const uint8_t *p, unsigned n)
{
    unsigned i;
    while (n--)
    {
        v ^= *p++;
        for (i = 0; i < 8; i++)
            v = (v >> 1) ^ ((v & 1) ? 0xedb88320U : 0);
    }
    return v;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机中的辅助函数 filename；具体数据流见下面的调用和返回分支。
 * EN: Helper filename in USB serial file-transfer state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, strstr
 */
static bool filename(const char *s)
{
    unsigned i;
    if (!s || !*s || strlen(s) > 47 || strstr(s, ".."))
        return false;
    for (i = 0; s[i]; i++)
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z') ||
              (s[i] >= '0' && s[i] <= '9') || s[i] == '_' || s[i] == '-' || s[i] == '.'))
            return false;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机中的辅助函数 hex；具体数据流见下面的调用和返回分支。
 * EN: Helper hex in USB serial file-transfer state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: char c
 * 返回类型 / Return type: int
 */
static int hex(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机中的辅助函数 integer；具体数据流见下面的调用和返回分支。
 * EN: Helper integer in USB serial file-transfer state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *text, unsigned base, unsigned *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: hex
 */
static bool integer(const char *text, unsigned base, unsigned *out)
{
    uint32_t value = 0;
    if (!*text)
        return false;
    while (*text)
    {
        int digit = hex(*text++);
        if (digit < 0 || (unsigned)digit >= base || value > (UINT32_MAX - (unsigned)digit) / base)
            return false;
        value = value * base + (unsigned)digit;
    }
    *out = (unsigned)value;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机中的辅助函数 error；具体数据流见下面的调用和返回分支。
 * EN: Helper error in USB serial file-transfer state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: snprintf
 */
static void error(const char *s)
{
    snprintf(s_reply, sizeof(s_reply), "ERR %s\r\n", s);
    s_upload = false;
    s_abort = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机中的辅助函数 app_console_files_command；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_files_command in USB serial file-transfer state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *line
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strncmp, app_runtime_storage_read, error, app_platform_time_ms, strcmp, snprintf, sscanf, integer, filename, strlen ...
 */
bool app_console_files_command(const char *line)
{
    char name[48], data[161], extra, number_text[11], crc_text[9];
    unsigned size, expected, offset, n, i;
    app_storage_snapshot_t sd;
    if (!line || strncmp(line, "file ", 5))
        return false;
    if (s_reply[0] || s_state != IDLE || s_pending)
    {
        return false;
    }
    app_runtime_storage_read(&sd);
    if (sd.state != APP_STORAGE_READY)
    {
        error("no SD");
        return true;
    }
    if (s_upload && s_generation != sd.generation)
    {
        error("card changed");
        return true;
    }
    s_generation = sd.generation;
    s_at = app_platform_time_ms();
    if (!strcmp(line, "file cancel"))
    {
        error("cancelled");
        return true;
    }
    if (!strcmp(line, "file status"))
    {
        snprintf(s_reply, sizeof(s_reply), "OK %lu %lu %u\r\n", (unsigned long)s_offset,
                 (unsigned long)s_size, s_upload ? 1 : 0);
        return true;
    }
    if (!s_upload &&
        sscanf(line, "file begin %47s %10s %8s %c", name, number_text, crc_text, &extra) == 3 &&
        integer(number_text, 10, &size) && integer(crc_text, 16, &expected) && filename(name) &&
        size > 0 && size <= 2U * 1024U * 1024U)
    {
        snprintf(s_path, sizeof(s_path), "inbox/%s", name);
        s_size = size;
        s_expected = expected;
        s_offset = 0;
        s_crc = 0xffffffff;
        s_state = BEGIN_DIR;
        return true;
    }
    if (s_upload && sscanf(line, "file chunk %10s %160s %c", number_text, data, &extra) == 2 &&
        integer(number_text, 10, &offset))
    {
        n = strlen(data);
        if (!n || (n & 1) || n > 160 || offset != s_offset || n / 2 > s_size - s_offset)
        {
            snprintf(s_reply, sizeof(s_reply), "ERR offset %lu\r\n", (unsigned long)s_offset);
            return true;
        }
        for (i = 0; i < n; i += 2)
        {
            int a = hex(data[i]), b = hex(data[i + 1]);
            if (a < 0 || b < 0)
            {
                error("hex");
                return true;
            }
            s_chunk[i / 2] = (uint8_t)(a * 16 + b);
        }
        s_chunk_size = n / 2;
        s_state = CHUNK_WRITE;
        return true;
    }
    if (s_upload && !strcmp(line, "file end"))
    {
        if (s_offset != s_size || ~s_crc != s_expected)
        {
            error("CRC/size");
            return true;
        }
        s_state = END_SYNC;
        return true;
    }
    if (!s_upload && sscanf(line, "file read %47s %10s %c", name, number_text, &extra) == 2 &&
        integer(number_text, 10, &offset) && filename(name))
    {
        if (!strcmp(name, "LASTVOICE"))
        {
            app_audio_snapshot_t a;
            if (!app_audio_read(&a) || (a.state != APP_AUDIO_IDLE && a.state != APP_AUDIO_ERROR) ||
                strncmp(a.path, "voice/", 6))
            {
                error("no voice");
                return true;
            }
            strcpy(s_path, a.path);
        }
        else
            snprintf(s_path, sizeof(s_path), "inbox/%s", name);
        s_read_offset = offset;
        s_state = READ_OPEN;
        return true;
    }
    if (!s_upload && !strcmp(line, "file list"))
    {
        strcpy(s_list, "FILES");
        s_list_bytes = 5;
        s_state = LIST_OPEN;
        return true;
    }
    if (!s_upload && sscanf(line, "file publish %47s %c", name, &extra) == 1 && filename(name) &&
        strlen(name) > 4 && !strcmp(name + strlen(name) - 4, ".r56"))
    {
        snprintf(s_path, sizeof(s_path), "inbox/%s", name);
        s_state = PUBLISH_DIR;
        return true;
    }
    error("file command/busy");
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机中的辅助函数 app_console_files_reply；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_files_reply in USB serial file-transfer state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: char *out, unsigned cap
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: snprintf
 */
bool app_console_files_reply(char *out, unsigned cap)
{
    if (!out || !cap || !s_reply[0] || s_abort || s_pending || s_state != IDLE)
        return false;
    snprintf(out, cap, "%s", s_reply);
    s_reply[0] = 0;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机：推进一个状态机步骤（app_console_files_step）。
 * EN: USB serial file-transfer state machine: advance one state-machine step (app_console_files_step).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_runtime_storage_read, app_storage_take, strcpy, error, crc, snprintf, memcpy, app_platform_time_ms, memset, strlen ...
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 */
void app_console_files_step(void)
{
    app_storage_snapshot_t sd;
    app_file_reply_t a;
    app_file_request_t q;
    bool have = false, ok;
    unsigned i, n;
    app_runtime_storage_read(&sd);
    if (s_pending)
    {
        if (!app_storage_take(APP_STORAGE_PC, &a))
            return;
        s_pending = false;
        have = true;
    }
    if ((s_upload || s_state != IDLE || s_open || s_dir) &&
        (sd.state != APP_STORAGE_READY || sd.generation != s_generation))
    {
        s_open = s_dir = s_upload = s_abort = false;
        s_state = IDLE;
        strcpy(s_reply, "ERR card removed/changed\r\n");
        return;
    }
    if (have)
    {
        ok = a.status == APP_FILE_OK;
        switch (s_state)
        {
        case BEGIN_DIR:
            if (ok || a.status == APP_FILE_EXISTS)
                s_state = BEGIN_OPEN;
            else
                error("mkdir");
            break;
        case BEGIN_OPEN:
            if (ok)
            {
                s_open = s_upload = true;
                s_state = IDLE;
                strcpy(s_reply, "OK 0\r\n");
            }
            else
                error("open");
            break;
        case CHUNK_WRITE:
            if (ok && a.size_bytes == s_chunk_size)
            {
                s_crc = crc(s_crc, s_chunk, s_chunk_size);
                s_offset += s_chunk_size;
                s_state = CHUNK_SYNC;
            }
            else
                error("write");
            break;
        case CHUNK_SYNC:
            if (ok)
            {
                s_state = IDLE;
                snprintf(s_reply, sizeof(s_reply), "OK %lu\r\n", (unsigned long)s_offset);
            }
            else
                error("sync");
            break;
        case END_SYNC:
            if (ok)
                s_state = END_CLOSE;
            else
                error("sync");
            break;
        case END_CLOSE:
            s_open = false;
            if (ok)
                s_state = END_RENAME;
            else
                error("close");
            break;
        case END_RENAME:
            s_upload = false;
            s_state = IDLE;
            strcpy(s_reply, ok ? "OK saved\r\n" : "ERR exists/rename\r\n");
            break;
        case READ_OPEN:
            if (ok)
            {
                s_open = true;
                s_size = a.file_size_bytes;
                if (s_read_offset <= s_size)
                    s_state = READ_DATA;
                else
                    error("read offset");
            }
            else
                error("read open");
            break;
        case READ_DATA:
            if (ok && a.size_bytes <= 80)
            {
                n = (unsigned)snprintf(s_reply, sizeof(s_reply), "DATA %lu %lu ",
                                       (unsigned long)s_size, (unsigned long)s_read_offset);
                for (i = 0; i < a.size_bytes; i++)
                {
                    static const char h[] = "0123456789abcdef";
                    s_reply[n++] = h[a.data[i] >> 4];
                    s_reply[n++] = h[a.data[i] & 15];
                }
                strcpy(s_reply + n, "\r\n");
                s_state = READ_CLOSE;
            }
            else
                error("read");
            break;
        case READ_CLOSE:
            s_open = false;
            s_state = IDLE;
            if (!ok)
                strcpy(s_reply, "ERR close\r\n");
            break;
        case LIST_OPEN:
            if (ok)
            {
                s_dir = true;
                s_state = LIST_NEXT;
            }
            else
                error("list open");
            break;
        case LIST_NEXT:
            if (!ok)
            {
                error("list read");
                break;
            }
            if (!a.size_bytes)
            {
                s_state = LIST_CLOSE;
                break;
            }
            if (a.size_bytes >= sizeof(a.data) || a.data[a.size_bytes] != 0)
            {
                error("directory name");
                break;
            }
            if (s_list_bytes + a.size_bytes + 6 < sizeof(s_list))
            {
                s_list[s_list_bytes++] = '|';
                memcpy(s_list + s_list_bytes, a.data, a.size_bytes);
                s_list_bytes += a.size_bytes;
                s_list[s_list_bytes] = 0;
            }
            else
            {
                s_state = LIST_CLOSE;
                strcpy(s_list + s_list_bytes, "|...");
            }
            break;
        case LIST_CLOSE:
            s_dir = false;
            s_state = IDLE;
            snprintf(s_reply, sizeof(s_reply), ok ? "%s\r\n" : "ERR directory close\r\n", s_list);
            break;
        case PUBLISH_DIR:
            if (ok || a.status == APP_FILE_EXISTS)
                s_state = PUBLISH_RENAME;
            else
                error("photos mkdir");
            break;
        case PUBLISH_RENAME:
            s_state = IDLE;
            strcpy(s_reply, ok ? "OK photo moved; reopen Photos\r\n" : "ERR exists/rename\r\n");
            break;
        case ABORT_CLOSE:
            s_open = s_dir = false;
            s_state = IDLE;
            break;
        default:
            break;
        }
    }
    if (s_upload && (uint32_t)(app_platform_time_ms() - s_at) > 30000U)
        error("timeout");
    if (s_abort)
    {
        s_upload = false;
        if (s_open || s_dir)
            s_state = ABORT_CLOSE;
        else
        {
            s_state = IDLE;
            s_abort = false;
        }
    }
    if (s_state == IDLE)
        return;
    memset(&q, 0, sizeof(q));
    q.generation = s_generation;
    switch (s_state)
    {
    case BEGIN_DIR:
        q.operation = APP_FILE_MKDIR;
        strcpy(q.path, "inbox");
        break;
    case BEGIN_OPEN:
        q.operation = APP_FILE_REPLACE;
        strcpy(q.path, "inbox/receive.part");
        break;
    case CHUNK_WRITE:
        q.operation = APP_FILE_WRITE;
        q.size_bytes = (uint16_t)s_chunk_size;
        memcpy(q.data, s_chunk, s_chunk_size);
        break;
    case CHUNK_SYNC:
    case END_SYNC:
        q.operation = APP_FILE_SYNC;
        break;
    case END_CLOSE:
    case READ_CLOSE:
        q.operation = APP_FILE_CLOSE;
        break;
    case END_RENAME:
        q.operation = APP_FILE_RENAME;
        strcpy(q.path, "inbox/receive.part");
        strcpy((char *)q.data, s_path);
        q.size_bytes = (uint16_t)(strlen(s_path) + 1);
        break;
    case READ_OPEN:
        q.operation = APP_FILE_OPEN_READ;
        strcpy(q.path, s_path);
        break;
    case READ_DATA:
        q.operation = APP_FILE_READ_AT;
        q.offset_bytes = s_read_offset;
        q.size_bytes = 80;
        break;
    case LIST_OPEN:
        q.operation = APP_FILE_DIR_OPEN;
        strcpy(q.path, "inbox");
        break;
    case LIST_NEXT:
        q.operation = APP_FILE_DIR_NEXT;
        break;
    case LIST_CLOSE:
        q.operation = APP_FILE_DIR_CLOSE;
        break;
    case PUBLISH_DIR:
        q.operation = APP_FILE_MKDIR;
        strcpy(q.path, "photos");
        break;
    case PUBLISH_RENAME:
        q.operation = APP_FILE_RENAME;
        strcpy(q.path, s_path);
        snprintf((char *)q.data, sizeof(q.data), "photos/%s", s_path + 6);
        q.size_bytes = (uint16_t)(strlen((char *)q.data) + 1);
        break;
    default:
        q.operation = s_dir ? APP_FILE_DIR_CLOSE : APP_FILE_CLOSE;
        break;
    }
    s_pending = app_storage_submit(APP_STORAGE_PC, &q);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机中的辅助函数 app_console_files_quiesce；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_files_quiesce in USB serial file-transfer state machine; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: error, app_console_files_step
 */
bool app_console_files_quiesce(void)
{
    if (s_upload || s_pending || s_state != IDLE)
    {
        error("sleep cancelled transfer");
    }
    app_console_files_step();
    return !s_pending && !s_open && !s_dir && s_state == IDLE;
}
