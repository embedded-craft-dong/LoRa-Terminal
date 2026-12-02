/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/shortcut_config.c
 * ZH: USB快捷键配置解析。整份校验后再替换，避免半份有效配置改变键盘行为。
 * EN: USB shortcut configuration parsing.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "shortcut_config.h"
#include <string.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB快捷键配置解析中的辅助函数 number；具体数据流见下面的调用和返回分支。
 * EN: Helper number in USB shortcut configuration parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: const char **p, unsigned max, unsigned *v
 * 返回类型 / Return type: int
 */
static int number(const char **p, unsigned max, unsigned *v)
{
    unsigned n = 0, digits = 0;
    while (**p >= '0' && **p <= '9')
    {
        if (++digits > 3)
            return 0;
        n = n * 10 + (unsigned)(*(*p)++ - '0');
        if (n > max)
            return 0;
    }
    *v = n;
    return digits != 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB快捷键配置解析：解析（Shortcuts_Parse）。
 * EN: USB shortcut configuration parsing: parse (Shortcuts_Parse).
 * 参数 / Parameters: const char *p, Shortcut out[6]
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: memset, number, memcpy
 */
int Shortcuts_Parse(const char *p, Shortcut out[6])
{
    Shortcut tmp[6];
    unsigned i, n, m, k;
    memset(tmp, 0, sizeof(tmp));
    for (i = 0; i < 6; i++)
    {
        n = 0;
        while (*p && *p != '|')
        {
            if ((unsigned char)*p < 32 || (unsigned char)*p > 126 || n >= 19)
                return 0;
            tmp[i].label[n++] = *p++;
        }
        if (!n || *p++ != '|' || !number(&p, 255, &m) || *p++ != '|' || !number(&p, 115, &k) ||
            k < 4)
            return 0;
        tmp[i].modifiers = m;
        tmp[i].usage = k;
        if (*p == '\r')
            p++;
        if (*p == '\n')
            p++;
        else if (i < 5)
            return 0;
    }
    if (*p)
        return 0;
    memcpy(out, tmp, sizeof(tmp));
    return 1;
}
