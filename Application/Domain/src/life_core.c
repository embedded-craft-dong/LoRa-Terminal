/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/life_core.c
 * ZH: 日历时间与生活记录模型。纯C数据规则便于主机测试；持久化和提醒执行留给服务层。
 * EN: Calendar time and life-record model.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "life_core.h"
#include <string.h>
#include <stdio.h>
#include <stddef.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 days；具体数据流见下面的调用和返回分支。
 * EN: Helper days in Calendar time and life-record model; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned y,unsigned m
 * 返回类型 / Return type: unsigned
 */
static unsigned days(unsigned y,unsigned m)
{static const unsigned char d[]={31,28,31,30,31,30,31,31,30,31,30,31};return d[m-1]+(m==2 && y%4==0);}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 LifeCore_Text；具体数据流见下面的调用和返回分支。
 * EN: Helper LifeCore_Text in Calendar time and life-record model; see calls and return branches for its data flow.
 * 参数 / Parameters: char *out,unsigned cap,const char *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memcpy
 */
void LifeCore_Text(char *out,unsigned cap,const char *s)
{
    unsigned n,k=0;if(!cap)return;
    /* Truncate only at UTF-8 codepoint boundaries, not in a Chinese character. */
    while(*s) {
        unsigned char c=(unsigned char)*s;
        n=c<128?1:(c>=0xC2 && c<=0xDF?2:(c>=0xE0 && c<=0xEF?3:(c>=0xF0 && c<=0xF4?4:0)));
        if(!n || k+n>=cap)break;
        {unsigned j;for(j=1;j<n;j++)if(!s[j] || ((unsigned char)s[j]&0xC0)!=0x80)break;if(j<n)break;}
        memcpy(out+k,s,n);k+=n;s+=n;
    }out[k]=0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型：初始化（LifeCore_Init）。
 * EN: Calendar time and life-record model: initialize (LifeCore_Init).
 * 参数 / Parameters: LifeStore *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void LifeCore_Init(LifeStore *s)
{unsigned i,j;memset(s,0,sizeof(*s));s->magic=0x4C494610U;for(i=0;i<2;i++)for(j=0;j<4;j++)s->layout[i][j]=j;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型：计算循环冗余校验（LifeCore_CRC）。
 * EN: Calendar time and life-record model: calculate CRC (LifeCore_CRC).
 * 参数 / Parameters: const LifeStore*s
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: offsetof
 */
uint32_t LifeCore_CRC(const LifeStore*s)
{const uint8_t*p=(const uint8_t*)s;uint32_t c=~0U;unsigned i,j;for(i=0;i<offsetof(LifeStore,crc);i++){c^=p[i];for(j=0;j<8;j++)c=(c>>1)^((0U-(c&1U))&0xEDB88320U);}return ~c;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型：校验有效性（LifeCore_Valid）。
 * EN: Calendar time and life-record model: validate (LifeCore_Valid).
 * 参数 / Parameters: const LifeStore*s
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: LifeCore_CRC, memchr
 */
int LifeCore_Valid(const LifeStore*s)
{
    unsigned i,j;
    if(s->magic!=0x4C494610U || s->messages>LIFE_MESSAGES || s->dnd>1 || s->crc!=LifeCore_CRC(s))return 0;
    for(i=0;i<2;i++)for(j=0;j<4;j++)if(s->layout[i][j]>5)return 0;
    for(i=0;i<LIFE_NOTES;i++)if(s->notes[i].used>1 || s->notes[i].fired>1 || s->notes[i].kind>2 ||
        !memchr(s->notes[i].text,0,161) || !memchr(s->notes[i].path,0,64))return 0;
    for(i=0;i<s->messages;i++)if(s->message[i].unread>1 || !memchr(s->message[i].text,0,82))return 0;
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 LifeCore_Notify；具体数据流见下面的调用和返回分支。
 * EN: Helper LifeCore_Notify in Calendar time and life-record model; see calls and return branches for its data flow.
 * 参数 / Parameters: LifeStore*s,unsigned kind,uint32_t at,const char*text
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memmove, memset, LifeCore_Text
 */
void LifeCore_Notify(LifeStore*s,unsigned kind,uint32_t at,const char*text)
{
    LifeMessage*m;
    if(s->messages==LIFE_MESSAGES){memmove(s->message,s->message+1,(LIFE_MESSAGES-1)*sizeof(*s->message));s->messages--;}
    m=&s->message[s->messages++];memset(m,0,sizeof(*m));m->at=at;m->kind=kind;m->unread=1;LifeCore_Text(m->text,sizeof(m->text),text);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 LifeCore_Time；具体数据流见下面的调用和返回分支。
 * EN: Helper LifeCore_Time in Calendar time and life-record model; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned y,unsigned m,unsigned d,unsigned h,unsigned min,unsigned sec
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: days
 */
uint32_t LifeCore_Time(unsigned y,unsigned m,unsigned d,unsigned h,unsigned min,unsigned sec)
{
    unsigned yy,mm;uint32_t n=0;
    if(y<2000||y>2099||m<1||m>12||d<1||d>days(y,m)||h>23||min>59||sec>59)return 0;
    for(yy=2000;yy<y;yy++)n+=365+(yy%4==0);
    for(mm=1;mm<m;mm++)n+=days(y,mm);
    return ((n+d-1)*24+h)*3600+min*60+sec;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 LifeCore_Date；具体数据流见下面的调用和返回分支。
 * EN: Helper LifeCore_Date in Calendar time and life-record model; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t at,char*out,unsigned cap
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: snprintf, days
 */
void LifeCore_Date(uint32_t at,char*out,unsigned cap)
{
    unsigned y=2000,m=1,n=at/86400;
    if(!at){snprintf(out,cap,"No reminder");return;}
    while(y<2099 && n>=365U+(y%4==0)){n-=365+(y%4==0);y++;}
    while(m<12 && n>=days(y,m)){n-=days(y,m);m++;}
    snprintf(out,cap,"%04u-%02u-%02u %02u:%02u",y,m,n+1,(unsigned)(at/3600%24),(unsigned)(at/60%60));
}
/* UTF-8 tokens below use byte escapes so ARMCC5 locale cannot change matching. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 digit；具体数据流见下面的调用和返回分支。
 * EN: Helper digit in Calendar time and life-record model; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: strncmp
 */
static int digit(const char *p)
{
    static const char *words[]={"\xE9\x9B\xB6","\xE4\xB8\x80","\xE4\xBA\x8C","\xE4\xB8\x89","\xE5\x9B\x9B","\xE4\xBA\x94","\xE5\x85\xAD","\xE4\xB8\x83","\xE5\x85\xAB","\xE4\xB9\x9D"};
    int i;
    if(!strncmp(p,"\xE4\xB8\xA4",3))return 2;
    for(i=0;i<10;i++)if(!strncmp(p,words[i],3))return i;
    return -1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型中的辅助函数 number；具体数据流见下面的调用和返回分支。
 * EN: Helper number in Calendar time and life-record model; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p,const char **end
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: digit, strncmp
 */
static int number(const char *p,const char **end)
{
    int value=0,i,n=0;
    if(*p>='0'&&*p<='9'){
        while(*p>='0'&&*p<='9'&&n++<3)value=value*10+*p++-'0';
        *end=p;return value;
    }
    i=digit(p);
    if(i>=0){value=i;p+=3;if(strncmp(p,"\xE5\x8D\x81",3)){*end=p;return value;}}
    else if(strncmp(p,"\xE5\x8D\x81",3)){*end=p;return 0;}
    value=value?value*10:10;p+=3;
    i=digit(p);if(i>=0){value+=i;p+=3;}
    *end=p;return value;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日历时间与生活记录模型：解析（LifeCore_ParseTime）。
 * EN: Calendar time and life-record model: parse (LifeCore_ParseTime).
 * 参数 / Parameters: const char*s,uint32_t now
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: sscanf, LifeCore_Time, number, strstr, strncmp
 */
uint32_t LifeCore_ParseTime(const char*s,uint32_t now)
{
    unsigned y,m,d,h,min;int consumed=0,day=0,pm=0,hour;const char*p,*end;
    uint32_t due;
    if(!now||!s||!*s)return 0;
    if(sscanf(s,"%u-%u-%u %u:%u%n",&y,&m,&d,&h,&min,&consumed)==5 && !s[consumed]) {
        due=LifeCore_Time(y,m,d,h,min,0);return due>now?due:0;
    }
    if(*s=='+'){hour=number(s+1,&end);if(!*end && hour>0&&hour<=1440)return now+(uint32_t)hour*60;return 0;}
    /* Deliberately narrow grammar: today/tomorrow + period + hour + hour marker + optional half/minutes.
     * Unknown/recurrent dates are rejected rather than guessed. */
    if(strstr(s,"\xE6\xAF\x8F\xE5\xA4\xA9")||strstr(s,"\xE6\xAF\x8F\xE5\x91\xA8")||strstr(s,"\xE5\x90\x8E\xE5\xA4\xA9"))return 0;
    p=strstr(s,"\xE6\x98\x8E\xE5\xA4\xA9");if(p){day=1;p+=6;}else {p=strstr(s,"\xE4\xBB\x8A\xE5\xA4\xA9");if(!p)return 0;p+=6;}
    if(!strncmp(p,"\xE4\xB8\x8B\xE5\x8D\x88",6)||!strncmp(p,"\xE6\x99\x9A\xE4\xB8\x8A",6)){pm=1;p+=6;}
    else if(!strncmp(p,"\xE4\xB8\x8A\xE5\x8D\x88",6)||!strncmp(p,"\xE6\x97\xA9\xE4\xB8\x8A",6))p+=6;
    hour=number(p,&end);if(end==p || strncmp(end,"\xE7\x82\xB9",3) || hour>23)return 0;
    if(pm && hour<12)hour+=12;
    p=end+3;min=0;
    if(!strncmp(p,"\xE5\x8D\x8A",3))min=30;
    else if((*p>='0'&&*p<='9') || (unsigned char)*p>=0x80) {
        int q=number(p,&end);if(end!=p){if(strncmp(end,"\xE5\x88\x86",3)||q>59)return 0;min=q;}
    }
    due=(now/86400+day)*86400+(uint32_t)hour*3600+min*60;
    return due>now?due:0;
}
