/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/pocket_tools.c
 * ZH: 口袋计算、单位和日期工具。纯算法与控件解耦；输入有效性属于算法边界。
 * EN: Pocket calculation, units and date tools.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "pocket_tools.h"
#include "life_core.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
typedef struct {const char *p; unsigned depth; int ok,degrees;} Parser;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 spaces；具体数据流见下面的调用和返回分支。
 * EN: Helper spaces in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 参数 / Parameters: Parser *p
 * 返回类型 / Return type: void
 */
static void spaces(Parser *p){while(*p->p==' ')p->p++;}
static double sum(Parser *p);
static double unary(Parser *p);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 atom；具体数据流见下面的调用和返回分支。
 * EN: Helper atom in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 参数 / Parameters: Parser *p
 * 返回类型 / Return type: double
 * 阅读下游调用 / Follow calls: spaces, sum, isdigit
 */
static double atom(Parser *p)
{
    double v=0,scale=1;int digits=0;
    spaces(p);
    if(++p->depth>16){p->ok=0;return 0;}
    if(*p->p=='('){p->p++;v=sum(p);spaces(p);if(*p->p!=')')p->ok=0;else p->p++;}
    else if(isalpha((unsigned char)*p->p)){
        char name[6];unsigned n=0;
        while(isalpha((unsigned char)*p->p)){if(n<5)name[n++]=*p->p;else p->ok=0;p->p++;}name[n]=0;
        if(!strcmp(name,"pi"))v=3.14159265358979323846;
        else if(!strcmp(name,"e"))v=2.71828182845904523536;
        else {
            spaces(p);if(*p->p!='('){p->ok=0;v=0;}
            else {p->p++;v=sum(p);spaces(p);if(*p->p!=')')p->ok=0;else p->p++;
                if(p->ok){double angle=p->degrees?v*0.01745329251994329577:v;
                    if(!strcmp(name,"sin")){v=p->degrees&&fmod(v,180.0)==0?0:sin(angle);}
                    else if(!strcmp(name,"cos")){v=p->degrees&&fmod(fabs(v),180.0)==90?0:cos(angle);}
                    else if(!strcmp(name,"tan")){if(fabs(cos(angle))<1e-12)p->ok=0;else v=tan(angle);}
                    else if(!strcmp(name,"sqrt")){if(v<0)p->ok=0;else v=sqrt(v);}
                    else if(!strcmp(name,"ln")){if(v<=0)p->ok=0;else v=log(v);}
                    else if(!strcmp(name,"log")){if(v<=0)p->ok=0;else v=log10(v);}
                    else p->ok=0;
                }
            }
        }
    }
    else{
        while(isdigit((unsigned char)*p->p)){digits++;v=v*10+(*p->p++-'0');}
        if(*p->p=='.'){p->p++;while(isdigit((unsigned char)*p->p)){digits++;scale*=0.1;v+=(*p->p++-'0')*scale;}}
        if(!digits)p->ok=0;
        if(digits&&(*p->p=='e'||*p->p=='E')){int exponent=0,negative=0;unsigned count=0;p->p++;
            if(*p->p=='+'||*p->p=='-')negative=*p->p++=='-';
            while(isdigit((unsigned char)*p->p)){if(++count<=3)exponent=exponent*10+(*p->p-'0');else p->ok=0;p->p++;}
            if(!count||exponent>308)p->ok=0;if(p->ok)v*=pow(10.0,negative?-exponent:exponent);
        }
    }
    spaces(p);while(*p->p=='%'){v/=100.0;p->p++;spaces(p);}
    p->depth--;return v;
}
/* Unary minus binds less tightly than power: -2^2=-4, and powers associate right. */
static double unary(Parser *p)
{
    double v;spaces(p);if(++p->depth>16){p->ok=0;return 0;}
    if(*p->p=='+'||*p->p=='-'){int negative=*p->p++=='-';v=unary(p);if(negative)v=-v;}
    else {v=atom(p);spaces(p);if(p->ok&&*p->p=='^'){double exponent;p->p++;exponent=unary(p);
        if(p->ok){if(v==0&&exponent<=0)p->ok=0;else v=pow(v,exponent);}}}
    if(!(v>=-1e100&&v<=1e100))p->ok=0;p->depth--;return v;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 product；具体数据流见下面的调用和返回分支。
 * EN: Helper product in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 参数 / Parameters: Parser*p
 * 返回类型 / Return type: double
 * 阅读下游调用 / Follow calls: atom, spaces
 */
static double product(Parser*p)
{
    double v=unary(p),r;char op;
    for(;;){spaces(p);op=*p->p;if(!p->ok||(op!='*'&&op!='/'))return v;p->p++;r=unary(p);
        if(op=='/'&&r==0){p->ok=0;return 0;}v=op=='*'?v*r:v/r;}
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 sum；具体数据流见下面的调用和返回分支。
 * EN: Helper sum in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 参数 / Parameters: Parser*p
 * 返回类型 / Return type: double
 * 阅读下游调用 / Follow calls: product, spaces
 */
static double sum(Parser*p)
{
    double v=product(p),r;char op;
    for(;;){spaces(p);op=*p->p;if(!p->ok||(op!='+'&&op!='-'))return v;p->p++;r=product(p);v=op=='+'?v+r:v-r;}
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 Pocket_Calculate；具体数据流见下面的调用和返回分支。
 * EN: Helper Pocket_Calculate in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 参数 / Parameters: const char*s,double*v
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: strlen, sum, spaces
 */
int Pocket_Calculate(const char*s,double*v)
{
    double result;
    /* Keep the original tool range; the scientific calculator has a wider explicit range. */
    if(!v||!Pocket_CalculateEx(s,1,&result)||!(result>=-1e12&&result<=1e12))return 0;
    *v=result;return 1;
}
int Pocket_CalculateEx(const char*s,int degrees,double*v)
{
    Parser p;double result;
    if(!s||!v||!*s||strlen(s)>96)return 0;
    p.p=s;p.depth=0;p.ok=1;p.degrees=degrees!=0;result=sum(&p);spaces(&p);
    /* Reject NaN/infinity and absurd magnitudes on both GCC and ARMCC. */
    if(!p.ok||*p.p||!(result>=-1e100&&result<=1e100))return 0;
    *v=result;return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 Pocket_U32；具体数据流见下面的调用和返回分支。
 * EN: Helper Pocket_U32 in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 参数 / Parameters: const char*s,unsigned base,uint32_t*v
 * 返回类型 / Return type: int
 */
int Pocket_U32(const char*s,unsigned base,uint32_t*v)
{
    uint32_t n=0;unsigned d,count=0;
    if(!s||!v||(base!=10&&base!=16))return 0;
    if(base==16&&s[0]=='0'&&(s[1]=='x'||s[1]=='X'))s+=2;
    while(*s){char c=*s++;d=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:99;
        if(++count>10||d>=base||n>(0xffffffffU-d)/base)return 0;n=n*base+d;}
    if(!count)return 0;*v=n;return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 date；具体数据流见下面的调用和返回分支。
 * EN: Helper date in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 参数 / Parameters: const char*s
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: strlen, isdigit, sscanf, LifeCore_Time
 */
static uint32_t date(const char*s)
{
    unsigned y,m,d,i;if(!s||strlen(s)!=10||s[4]!='-'||s[7]!='-')return 0;
    for(i=0;i<10;i++)if(i!=4&&i!=7&&!isdigit((unsigned char)s[i]))return 0;
    if(sscanf(s,"%u-%u-%u",&y,&m,&d)!=3||y<2000||y>2099)return 0;
    /* Time zero is a valid first date, so encode dates one second above it. */
    if(y==2000&&m==1&&d==1)return 1;
    {uint32_t t=LifeCore_Time(y,m,d,0,0,0);return t?t+1:0;}
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 Pocket_Tool；具体数据流见下面的调用和返回分支。
 * EN: Helper Pocket_Tool in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned mode,const char*a,const char*b,char*out,unsigned cap
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: snprintf, Pocket_Calculate, Pocket_U32, date, strlen
 */
int Pocket_Tool(unsigned mode,const char*a,const char*b,char*out,unsigned cap)
{
    static const char*color[]={"Black","Brown","Red","Orange","Yellow","Green","Blue","Violet","Grey","White"};
    double v;uint32_t n,x,y;char bits[33];unsigned i;
    if(!out||!cap)return 0;
    snprintf(out,cap,"Invalid input / overflow / division by zero");
    if(mode<4){
        if(!Pocket_Calculate(a,&v))return 0;
        if(mode==1)v=v*1.8+32;else if(mode==2)v/=2.54;else if(mode==3)v*=2.20462262185;
        snprintf(out,cap,"%.9g%s",v,mode==1?" F":mode==2?" inch":mode==3?" lb":"");return 1;
    }
    if(mode==4||mode==5){
        if(!Pocket_U32(a,mode==4?10:16,&n))return 0;
        for(i=0;i<32;i++)bits[i]=(n&(1U<<(31-i)))?'1':'0';bits[32]=0;
        snprintf(out,cap,"DEC %lu\nHEX %08lX\nBIN %s",(unsigned long)n,(unsigned long)n,bits);return 1;
    }
    if(mode==6){x=date(a);y=date(b);if(!x||!y)return 0;
        snprintf(out,cap,"B - A = %ld days",(long)(((int64_t)y-x)/86400));return 1;}
    if(mode==7){
        if(!a||strlen(a)!=3||!Pocket_U32(a,10,&n)||a[0]=='0')return 0;
        v=(a[0]-'0')*10+(a[1]-'0');for(i=0;i<(unsigned)(a[2]-'0');i++)v*=10;
        snprintf(out,cap,"%s / %s / %s\n%.9g ohm\n4th band: gold +/-5%%\nor silver +/-10%%",color[a[0]-'0'],color[a[1]-'0'],color[a[2]-'0'],v);return 1;
    }
    return 0;
}
