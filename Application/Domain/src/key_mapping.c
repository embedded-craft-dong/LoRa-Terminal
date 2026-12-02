/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/key_mapping.c
 * ZH: 输入事件到界面动作映射。把物理键编号与业务动作分开，换引脚不会影响界面行为。
 * EN: Input-event to UI-action mapping.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "key_mapping.h"
#include <string.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 输入事件到界面动作映射中的辅助函数 KeyMapping；具体数据流见下面的调用和返回分支。
 * EN: Helper KeyMapping in Input-event to UI-action mapping; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *s, uint8_t *mod, uint8_t *key
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: strchr, strcmp
 */
int KeyMapping(const char *s, uint8_t *mod, uint8_t *key)
{
    static const char digits[] = "!@#$%^&*()";
    static const char plain[] = "-=[]\\;'`,./";
    static const char shifted[] = "_+{}|:\"~<>?";
    static const uint8_t codes[] = {45, 46, 47, 48, 49, 51, 52, 53, 54, 55, 56};
    static const char *names[] = {"Enter", "Esc", "Bksp", "Tab",   "Space", "Ins",  "Home", "PgUp",
                                  "Del",   "End", "PgDn", "Right", "Left",  "Down", "Up"};
    static const uint8_t values[] = {40, 41, 42, 43, 44, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82};
    const char *p;
    unsigned i, n;
    unsigned char c = (unsigned char)s[0];
    *mod = 0;
    *key = 0;
    if (s[0] && !s[1])
    {
        if (c >= 'a' && c <= 'z')
            *key = c - 'a' + 4;
        else if (c >= 'A' && c <= 'Z')
        {
            *key = c - 'A' + 4;
            *mod = 2;
        }
        else if (c >= '1' && c <= '9')
            *key = c - '1' + 30;
        else if (c == '0')
            *key = 39;
        else if ((p = strchr(plain, c)) != 0)
            *key = codes[p - plain];
        else if ((p = strchr(shifted, c)) != 0)
        {
            *key = codes[p - shifted];
            *mod = 2;
        }
        else if ((p = strchr(digits, c)) != 0)
        {
            n = (unsigned)(p - digits);
            *key = n == 9 ? 39 : 30 + n;
            *mod = 2;
        }
        return *key != 0;
    }
    for (i = 0; i < sizeof(values); i++)
        if (!strcmp(s, names[i]))
        {
            *key = values[i];
            return 1;
        }
    if (s[0] == 'F' && s[1] >= '1' && s[1] <= '9')
    {
        n = s[1] - '0';
        if (s[2])
        {
            if (s[2] < '0' || s[2] > '9' || s[3])
                return 0;
            n = n * 10 + s[2] - '0';
        }
        if (n <= 12)
        {
            *key = 57 + n;
            return 1;
        }
    }
    return 0;
}
