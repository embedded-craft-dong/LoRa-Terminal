/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/mini_json.c
 * ZH: 有界JSON值扫描。引用原始文本切片，限制递归深度；切片并不自动以零字符结尾。
 * EN: Bounded JSON value scanning.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "mini_json.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描中的辅助函数 space；具体数据流见下面的调用和返回分支。
 * EN: Helper space in Bounded JSON value scanning; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p, const char *e
 * 返回类型 / Return type: const char *
 */
static const char *space(const char *p, const char *e)
{
    while (p < e && (*p == ' ' || *p == '\r' || *p == '\n' || *p == '\t'))
        p++;
    return p;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描中的辅助函数 value；具体数据流见下面的调用和返回分支。
 * EN: Helper value in Bounded JSON value scanning; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p, const char *e, unsigned depth
 * 返回类型 / Return type: const char *
 * 阅读下游调用 / Follow calls: space, isxdigit, strchr, memcmp, isdigit
 */
static const char *value(const char *p, const char *e, unsigned depth)
{
    char close;
    const char *q;
    p = space(p, e);
    if (p >= e || depth > 12)
        return NULL;
    if (*p == '"')
    {
        for (p++; p < e; p++)
        {
            if ((unsigned char)*p < 32)
                return NULL;
            if (*p == '"')
                return p + 1;
            if (*p == '\\')
            {
                if (++p >= e)
                    return NULL;
                if (*p == 'u')
                {
                    unsigned i;
                    for (i = 0; i < 4; i++)
                        if (++p >= e || !isxdigit((unsigned char)*p))
                            return NULL;
                }
                else if (!strchr("\"\\/bfnrt", *p))
                    return NULL;
            }
        }
        return NULL;
    }
    if (*p == '{' || *p == '[')
    {
        close = *p == '{' ? '}' : ']';
        p = space(p + 1, e);
        if (p < e && *p == close)
            return p + 1;
        for (;;)
        {
            if (close == '}')
            {
                if (p >= e || *p != '"')
                    return NULL;
                p = value(p, e, depth + 1);
                if (!p)
                    return NULL;
                p = space(p, e);
                if (p >= e || *p++ != ':')
                    return NULL;
            }
            p = value(p, e, depth + 1);
            if (!p)
                return NULL;
            p = space(p, e);
            if (p >= e)
                return NULL;
            if (*p == close)
                return p + 1;
            if (*p++ != ',')
                return NULL;
            p = space(p, e);
        }
    }
    if (e - p >= 4 && (!memcmp(p, "true", 4) || !memcmp(p, "null", 4)))
        return p + 4;
    if (e - p >= 5 && !memcmp(p, "false", 5))
        return p + 5;
    q = p;
    if (*p == '-')
        p++;
    if (p >= e)
        return NULL;
    if (*p == '0')
        p++;
    else
    {
        if (*p < '1' || *p > '9')
            return NULL;
        while (p < e && isdigit((unsigned char)*p))
            p++;
    }
    if (p < e && *p == '.')
    {
        p++;
        if (p >= e || !isdigit((unsigned char)*p))
            return NULL;
        while (p < e && isdigit((unsigned char)*p))
            p++;
    }
    if (p < e && (*p == 'e' || *p == 'E'))
    {
        p++;
        if (p < e && (*p == '+' || *p == '-'))
            p++;
        if (p >= e || !isdigit((unsigned char)*p))
            return NULL;
        while (p < e && isdigit((unsigned char)*p))
            p++;
    }
    return p > q ? p : NULL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描：解析（Json_Parse）。
 * EN: Bounded JSON value scanning: parse (Json_Parse).
 * 参数 / Parameters: const char *s, size_t n, JsonValue *o
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: space, value
 */
int Json_Parse(const char *s, size_t n, JsonValue *o)
{
    const char *e = s + n, *p = space(s, e), *q = value(p, e, 0);
    if (!q || space(q, e) != e)
        return 0;
    o->begin = p;
    o->end = q;
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描：取得（Json_Get）。
 * EN: Bounded JSON value scanning: get (Json_Get).
 * 参数 / Parameters: JsonValue o, const char *key, JsonValue *out
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: strlen, space, value, memcmp
 */
int Json_Get(JsonValue o, const char *key, JsonValue *out)
{
    const char *p = o.begin, *k, *v, *q;
    size_t n = strlen(key);
    if (p >= o.end || *p != '{')
        return 0;
    p = space(p + 1, o.end);
    while (p < o.end && *p != '}')
    {
        k = p;
        q = value(p, o.end, 1);
        if (!q)
            return 0;
        p = space(q, o.end);
        if (p >= o.end || *p++ != ':')
            return 0;
        v = space(p, o.end);
        p = value(v, o.end, 1);
        if (!p)
            return 0;
        if ((size_t)(q - k) == n + 2 && !memcmp(k + 1, key, n))
        {
            out->begin = v;
            out->end = p;
            return 1;
        }
        p = space(p, o.end);
        if (p < o.end && *p == ',')
            p = space(p + 1, o.end);
        else
            break;
    }
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描中的辅助函数 Json_At；具体数据流见下面的调用和返回分支。
 * EN: Helper Json_At in Bounded JSON value scanning; see calls and return branches for its data flow.
 * 参数 / Parameters: JsonValue a, unsigned index, JsonValue *o
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: space, value
 */
int Json_At(JsonValue a, unsigned index, JsonValue *o)
{
    const char *p = a.begin, *q;
    if (p >= a.end || *p != '[')
        return 0;
    p = space(p + 1, a.end);
    while (p < a.end && *p != ']')
    {
        q = value(p, a.end, 1);
        if (!q)
            return 0;
        if (!index--)
        {
            o->begin = p;
            o->end = q;
            return 1;
        }
        p = space(q, a.end);
        if (p < a.end && *p == ',')
            p = space(p + 1, a.end);
        else
            break;
    }
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描中的辅助函数 Json_Number；具体数据流见下面的调用和返回分支。
 * EN: Helper Json_Number in Bounded JSON value scanning; see calls and return branches for its data flow.
 * 参数 / Parameters: JsonValue v, double *out
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: isdigit, memcpy, strtod
 */
int Json_Number(JsonValue v, double *out)
{
    char buf[40], *e;
    size_t n = (size_t)(v.end - v.begin);
    double d;
    if (!n || n >= sizeof(buf) || (*v.begin != '-' && !isdigit((unsigned char)*v.begin)))
        return 0;
    memcpy(buf, v.begin, n);
    buf[n] = 0;
    d = strtod(buf, &e);
    if (*e || !(d >= -1e30 && d <= 1e30))
        return 0;
    *out = d;
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描中的辅助函数 Json_String；具体数据流见下面的调用和返回分支。
 * EN: Helper Json_String in Bounded JSON value scanning; see calls and return branches for its data flow.
 * 参数 / Parameters: JsonValue v, char *out, size_t cap
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: isdigit, tolower
 */
int Json_String(JsonValue v, char *out, size_t cap)
{
    const char *p = v.begin;
    unsigned n = 0;
    if (!cap || p >= v.end || *p++ != '"')
        return 0;
    while (p < v.end - 1)
    {
        unsigned char c = (unsigned char)*p++;
        if (c == '\\')
        {
            if (p >= v.end - 1)
                return 0;
            c = *p++;
            if (c == 'n')
                c = '\n';
            else if (c == 'r')
                c = '\r';
            else if (c == 't')
                c = '\t';
            else if (c == 'u')
            {
                unsigned i, x = 0, d;
                for (i = 0; i < 4; i++)
                {
                    if (p >= v.end - 1)
                        return 0;
                    d = (unsigned char)*p++;
                    d = isdigit(d) ? d - '0' : (unsigned)tolower((int)d) - (unsigned)'a' + 10U;
                    if (d > 15)
                        return 0;
                    x = (x << 4) | d;
                }
                /* Decode escaped Chinese as UTF-8, including surrogate pairs.
                 * Reject embedded NUL and unpaired surrogates, never silently
                 * alter a recognised question before the user confirms it. */
                if (x >= 0xD800 && x <= 0xDBFF)
                {
                    unsigned low = 0;
                    if (v.end - p < 7 || *p++ != '\\' || *p++ != 'u') return 0;
                    for (i=0;i<4;i++)
                    {
                        d=(unsigned char)*p++;
                        d=isdigit(d)?d-'0':(unsigned)tolower((int)d)-(unsigned)'a'+10U;
                        if(d>15)return 0;
                        low=(low<<4)|d;
                    }
                    if(low<0xDC00 || low>0xDFFF)return 0;
                    x=0x10000+((x-0xD800)<<10)+(low-0xDC00);
                }
                else if(x>=0xDC00 && x<=0xDFFF)return 0;
                if(!x)return 0;
                if(x >= 0x80)
                {
                    unsigned count=x<0x800?2:x<0x10000?3:4;
                    if(n+count>=cap)return 0;
                    if(count==4)out[n++]=(char)(0xF0|(x>>18));
                    if(count>=3)out[n++]=(char)((count==3?0xE0:0x80)|((x>>12)&(count==3?15:63)));
                    out[n++]=(char)((count==2?0xC0:0x80)|((x>>6)&(count==2?31:63)));
                    out[n++]=(char)(0x80|(x&63));
                    continue;
                }
                c=(unsigned char)x;
            }
        }
        if (n + 1 >= cap)
            return 0;
        out[n++] = (char)c;
    }
    out[n] = 0;
    return p == v.end - 1 && *p == '"';
}
