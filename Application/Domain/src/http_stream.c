/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/http_stream.c
 * ZH: 增量HTTP响应解析。解析位置跨输入块保留；长度边界与分块编码需要一致处理。
 * EN: Incremental HTTP response parsing.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "http_stream.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>
enum
{
    STATUS,
    HEADERS,
    BODY,
    CHUNK_SIZE,
    CHUNK_DATA,
    CHUNK_CR,
    CHUNK_LF,
    TRAILERS
};
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 增量HTTP响应解析：初始化（Http_Init）。
 * EN: Incremental HTTP response parsing: initialize (Http_Init).
 * 参数 / Parameters: HttpStream *s, uint32_t limit
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void Http_Init(HttpStream *s, uint32_t limit)
{
    memset(s, 0, sizeof(*s));
    s->limit = limit;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 增量HTTP响应解析中的辅助函数 reject；具体数据流见下面的调用和返回分支。
 * EN: Helper reject in Incremental HTTP response parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: HttpStream *s
 * 返回类型 / Return type: int
 */
static int reject(HttpStream *s)
{
    s->error = 1;
    return -1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 增量HTTP响应解析中的辅助函数 number；具体数据流见下面的调用和返回分支。
 * EN: Helper number in Incremental HTTP response parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p, unsigned base, uint32_t max, uint32_t *out
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: tolower
 */
static int number(const char *p, unsigned base, uint32_t max, uint32_t *out)
{
    uint32_t n = 0;
    unsigned digits = 0, d;
    while (*p == ' ' || *p == '\t')
        p++;
    while (*p)
    {
        if (*p >= '0' && *p <= '9')
            d = *p - '0';
        else if (base == 16 && tolower((unsigned char)*p) >= 'a' &&
                 tolower((unsigned char)*p) <= 'f')
            d = tolower((unsigned char)*p) - 'a' + 10;
        else
            break;
        if (d >= base || n > (max - d) / base || d > max)
            return 0;
        n = n * base + d;
        p++;
        digits++;
    }
    while (*p == ' ' || *p == '\t')
        p++;
    if (!digits || (*p && !(base == 16 && *p == ';')))
        return 0;
    *out = n;
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 增量HTTP响应解析中的辅助函数 line_ready；具体数据流见下面的调用和返回分支。
 * EN: Helper line_ready in Incremental HTTP response parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: HttpStream *s
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: sscanf, reject, number, strchr, tolower, strcmp, strncpy
 */
static int line_ready(HttpStream *s)
{
    char *p = s->line, *v;
    unsigned code, i;
    if (s->state == STATUS)
    {
        if (sscanf(p, "HTTP/%*u.%*u %u", &code) != 1) return reject(s);
        s->status = (uint16_t)code;
        if (code != 200) return reject(s);
        s->state = HEADERS;
        return 0;
    }
    if (s->state == CHUNK_SIZE)
    {
        if (!number(p, 16, s->limit - s->received, &s->chunk_left))
            return reject(s);
        s->state = s->chunk_left ? CHUNK_DATA : TRAILERS;
        return 0;
    }
    if (s->state == TRAILERS)
    {
        if (!*p)
            s->done = 1;
        return 0;
    }
    if (!*p)
    {
        if (s->has_length && s->chunked)
            return reject(s);
        s->state = s->chunked ? CHUNK_SIZE : BODY;
        if (s->has_length && !s->length)
            s->done = 1;
        return 0;
    }
    v = strchr(p, ':');
    if (!v)
        return reject(s);
    *v++ = 0;
    for (i = 0; p[i]; i++)
        p[i] = (char)tolower((unsigned char)p[i]);
    while (*v == ' ' || *v == '\t')
        v++;
    if (!strcmp(p, "content-length"))
    {
        if (s->has_length || !number(v, 10, s->limit, &s->length))
            return reject(s);
        s->has_length = 1;
    }
    else if (!strcmp(p, "transfer-encoding"))
    {
        for (i = 0; v[i]; i++)
            v[i] = (char)tolower((unsigned char)v[i]);
        if (s->chunked || strcmp(v, "chunked"))
            return reject(s);
        s->chunked = 1;
    }
    else if (!strcmp(p, "content-encoding"))
    {
        if (strcmp(v, "identity"))
            return reject(s);
    }
    else if (!strcmp(p, "content-type"))
    {
        strncpy(s->content_type, v, sizeof(s->content_type) - 1);
    }
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 增量HTTP响应解析中的辅助函数 Http_Byte；具体数据流见下面的调用和返回分支。
 * EN: Helper Http_Byte in Incremental HTTP response parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: HttpStream *s, uint8_t b
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: reject, line_ready
 */
int Http_Byte(HttpStream *s, uint8_t b)
{
    int r;
    if (s->error || s->done)
        return reject(s);
    if (s->state == BODY || s->state == CHUNK_DATA)
    {
        if (s->received >= s->limit)
            return reject(s);
        s->received++;
        if (s->state == CHUNK_DATA)
        {
            if (!--s->chunk_left)
                s->state = CHUNK_CR;
        }
        else if (s->has_length && s->received == s->length)
            s->done = 1;
        return 1;
    }
    if (s->state == CHUNK_CR)
    {
        if (b != '\r')
            return reject(s);
        s->state = CHUNK_LF;
        return 0;
    }
    if (s->state == CHUNK_LF)
    {
        if (b != '\n')
            return reject(s);
        s->state = CHUNK_SIZE;
        return 0;
    }
    if (s->state != CHUNK_SIZE && ++s->header_bytes >= sizeof(s->line))
        return reject(s);
    if (b == '\n')
    {
        if (!s->used || s->line[s->used - 1] != '\r')
            return reject(s);
        s->line[--s->used] = 0;
        r = line_ready(s);
        s->used = 0;
        return r;
    }
    if (!b || s->used >= sizeof(s->line) - 1)
        return reject(s);
    s->line[s->used++] = (char)b;
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 增量HTTP响应解析：关闭/释放（Http_Close）。
 * EN: Incremental HTTP response parsing: close/release (Http_Close).
 * 参数 / Parameters: HttpStream *s
 * 返回类型 / Return type: int
 */
int Http_Close(HttpStream *s)
{
    if (!s->error && (s->done || (s->state == BODY && !s->has_length)))
    {
        s->done = 1;
        return 1;
    }
    return 0;
}
