#include "app_lrc.h"
#include <string.h>

static int digit(char c) { return c >= '0' && c <= '9'; }
static unsigned number(const char **p, const char *end, unsigned limit)
{
    unsigned n=0;
    while (*p<end && digit(**p)) {
        if(n>limit/10U)return limit+1U;
        n=n*10U+(unsigned)(*(*p)++-'0');
        if(n>limit)return limit+1U;
    }
    return n;
}
static int stamp(const char **p,const char *end,uint32_t *ms)
{
    const char *q=*p;unsigned m,s,f=0,n=0;
    if(q>=end || *q++!='[' || q>=end || !digit(*q))return 0;
    m=number(&q,end,999U);
    if(m>999U || q>=end || *q++!=':' || q>=end || !digit(*q))return 0;
    s=number(&q,end,59U);if(s>59U)return 0;
    if(q<end && *q=='.') {
        ++q;
        while(q<end && digit(*q) && n<3U){f=f*10U+(unsigned)(*q++-'0');++n;}
        if(!n)return 0;
        while(n++<3U)f*=10U;
    }
    if(q>=end || *q++!=']')return 0;
    *ms=m*60000U+s*1000U+f;*p=q;return 1;
}
static int utf8(const char *p,const char *end)
{
    while(p<end) {
        unsigned c=(unsigned char)*p++,n,cp,min;
        if(c<128U){if(c<32U && c!='\t')return 0;continue;}
        if(c>=0xC2U && c<=0xDFU){n=1;cp=c&31U;min=128U;}
        else if(c>=0xE0U && c<=0xEFU){n=2;cp=c&15U;min=2048U;}
        else if(c>=0xF0U && c<=0xF4U){n=3;cp=c&7U;min=65536U;}
        else return 0;
        while(n--){if(p>=end || ((unsigned char)*p&0xC0U)!=0x80U)return 0;cp=(cp<<6)|((unsigned char)*p++&63U);}
        if(cp<min || cp>0x10FFFFU || (cp>=0xD800U && cp<=0xDFFFU))return 0;
    }
    return 1;
}
int app_lrc_parse(app_lrc_t *lrc,unsigned bytes)
{
    char *read,*end,*write;int offset=0;unsigned i;
    if(!lrc || bytes>APP_LRC_MAX_BYTES)return -1;
    lrc->count=0;read=write=lrc->text;end=read+bytes;*end=0;
    if(bytes>=3U && !memcmp(read,"\xEF\xBB\xBF",3))read+=3;
    while(read<end) {
        char *stop=read,*next;const char *body;uint32_t times[16];unsigned count=0,len;
        while(stop<end && *stop!='\n')++stop;
        next=stop<end?stop+1:end;
        if(stop>read && stop[-1]=='\r')--stop;
        if(stop-read>=8 && !memcmp(read,"[offset:",8)) {
            const char *p=read+8;int sign=1;unsigned value;
            if(p<stop && (*p=='-' || *p=='+')){if(*p=='-')sign=-1;++p;}
            if(p>=stop || !digit(*p))return -1;
            value=number(&p,stop,600000U);
            if(value>600000U || p>=stop || *p!=']')return -1;
            offset=sign*(int)value;
        }
        body=read;
        while(count<16U && stamp(&body,stop,&times[count]))++count;
        if(count) {
            uint32_t extra;const char *test=body;
            if(stamp(&test,stop,&extra) || lrc->count+count>APP_LRC_MAX_LINES)return -1;
            while(body<stop && (*body==' ' || *body=='\t'))++body;
            while(stop>body && (stop[-1]==' ' || stop[-1]=='\t'))--stop;
            len=(unsigned)(stop-body);
            if(len>256U || !utf8(body,stop))return -1;
            for(i=0;i<count;++i){lrc->line[lrc->count].ms=times[i];lrc->line[lrc->count++].offset=(uint16_t)(write-lrc->text);}
            memmove(write,body,len);write+=len;*write++=0;
        }
        read=next;
    }
    for(i=0;i<lrc->count;++i) {
        int32_t ms=(int32_t)lrc->line[i].ms+offset;
        unsigned j=i;app_lrc_line_t value=lrc->line[i];value.ms=ms<0?0U:(uint32_t)ms;
        while(j && lrc->line[j-1].ms>value.ms){lrc->line[j]=lrc->line[j-1];--j;}
        lrc->line[j]=value;
    }
    return lrc->count?1:0;
}
int app_lrc_current(const app_lrc_t *lrc,uint32_t ms)
{
    int low=0,high=lrc?lrc->count:0;
    while(low<high){int middle=low+(high-low)/2;if(lrc->line[middle].ms<=ms)low=middle+1;else high=middle;}
    return low-1;
}
