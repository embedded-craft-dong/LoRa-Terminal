/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/life_core.h
 * ZH: 日历时间与生活记录模型。纯C数据规则便于主机测试；持久化和提醒执行留给服务层。
 * EN: Calendar time and life-record model.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef LIFE_CORE_H
#define LIFE_CORE_H
#include <stdint.h>
#define LIFE_NOTES 8
#define LIFE_MESSAGES 12
typedef struct { uint32_t due; uint8_t used,fired,kind,reserved; char text[161],path[64]; } LifeNote;
typedef struct { uint32_t at; uint8_t unread,kind; char text[82]; } LifeMessage;
typedef struct {
    uint32_t magic,sequence;
    uint8_t dnd,layout[2][4],reserved[3];
    uint32_t messages;
    LifeNote notes[LIFE_NOTES];
    LifeMessage message[LIFE_MESSAGES];
    uint32_t crc;
} LifeStore;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型：初始化（LifeCore_Init）。
 * EN: Calendar time and life-record model: initialize (LifeCore_Init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void LifeCore_Init(LifeStore *s);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型：计算循环冗余校验（LifeCore_CRC）。
 * EN: Calendar time and life-record model: calculate CRC (LifeCore_CRC).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t LifeCore_CRC(const LifeStore *s);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型：校验有效性（LifeCore_Valid）。
 * EN: Calendar time and life-record model: validate (LifeCore_Valid).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int LifeCore_Valid(const LifeStore *s);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 LifeCore_Text；具体数据流见下面的调用和返回分支。
 * EN: Helper LifeCore_Text in Calendar time and life-record model; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void LifeCore_Text(char *out,unsigned cap,const char *s);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 LifeCore_Notify；具体数据流见下面的调用和返回分支。
 * EN: Helper LifeCore_Notify in Calendar time and life-record model; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void LifeCore_Notify(LifeStore *s,unsigned kind,uint32_t at,const char *text);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 LifeCore_Time；具体数据流见下面的调用和返回分支。
 * EN: Helper LifeCore_Time in Calendar time and life-record model; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t LifeCore_Time(unsigned year,unsigned month,unsigned day,unsigned hour,unsigned minute,unsigned second);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 LifeCore_Date；具体数据流见下面的调用和返回分支。
 * EN: Helper LifeCore_Date in Calendar time and life-record model; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void LifeCore_Date(uint32_t at,char *out,unsigned cap);
/* Suggestion only; caller MUST show the resolved date and ask for explicit Save. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型：解析（LifeCore_ParseTime）。
 * EN: Calendar time and life-record model: parse (LifeCore_ParseTime).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t LifeCore_ParseTime(const char *s,uint32_t now);
#endif
