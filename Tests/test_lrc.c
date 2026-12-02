#include "app_lrc.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static app_lrc_t *parse(const char *text,int expected)
{
    unsigned n=(unsigned)strlen(text);app_lrc_t *p=malloc(sizeof(*p)+n+4);
    memcpy(p->text,text,n+1);memset((char *)p+sizeof(*p)+n,0xA5,4);
    assert(app_lrc_parse(p,n)==expected);
    for(unsigned i=0;i<4;i++)assert(((unsigned char *)p)[sizeof(*p)+n+i]==0xA5);
    return p;
}
int main(void)
{
    app_lrc_t *p=parse("\xEF\xBB\xBF[ti:demo]\r\n[00:03.125][00:01.2] 同一句 \r\n[00:02]second\n[offset:-200]\n",1);
    assert(p->count==3 && p->line[0].ms==1000 && p->line[1].ms==1800 && p->line[2].ms==2925);
    assert(!strcmp(p->text+p->line[0].offset,"同一句"));
    assert(app_lrc_current(p,999)==-1 && app_lrc_current(p,1000)==0 && app_lrc_current(p,1800)==1 && app_lrc_current(p,UINT32_MAX)==2);free(p);
    p=parse("[00:00.100]first\n[00:00.100]translation\n[00:05.02]\n[offset:+100]",1);
    assert(p->count==3 && p->line[2].ms==5120 && !p->text[p->line[2].offset]);assert(app_lrc_current(p,200)==1);free(p);
    p=parse("[00:00.1]clamped\n[offset:-1000]",1);assert(p->line[0].ms==0);free(p);
    free(parse("plain lyrics\n[ar:artist]\n[00:99.0]invalid\n[xx:01]invalid",0));
    free(parse("[00:01.0]\xED\xA0\x80",-1));
    free(parse("[00:01.0]\xC0\xAF",-1));
    free(parse("[00:01.0]\xE4\xB8",-1));
    free(parse("[offset:600001]",-1));
    free(parse("[offset:999999999999999999]",-1));
    {char lines[8192];unsigned at=0;for(unsigned i=0;i<193;i++)at+=(unsigned)sprintf(lines+at,"[00:01]line %u\n",i);free(parse(lines,-1));}
    {char line[300]="[00:01]";memset(line+7,'x',257);line[264]=0;free(parse(line,-1));}
    /* Arbitrary bytes must stay bounded even when metadata, CR/LF and UTF-8 are malformed. */
    for(unsigned seed=1;seed<=10000;seed++) {
        unsigned state=seed,n=seed%1024;app_lrc_t *v=malloc(sizeof(*v)+n+4);
        for(unsigned j=0;j<n;j++){state=state*1664525U+1013904223U;v->text[j]=(char)(state>>24);}
        memset((char *)v+sizeof(*v)+n,0x5A,4);(void)app_lrc_parse(v,n);
        for(unsigned j=0;j<4;j++)assert(((unsigned char *)v)[sizeof(*v)+n+j]==0x5A);free(v);
    }
    puts("PASS LRC: timestamps, fractions, repeats, offset, BOM/CRLF, UTF-8, stable ordering, bounds, 10000 malformed inputs");
}
