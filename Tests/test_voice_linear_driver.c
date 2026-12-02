#include "app_audio_denoise.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
uint32_t app_audio_port_cycles(void){static uint32_t n;n+=100;return n;}
uint32_t app_audio_port_cycle_hz(void){return 1000000;}
int main(int argc,char **argv)
{
    int16_t x[256],first[256],second[256],again[256];
    for(unsigned i=0;i<256;i++)x[i]=(int)i-128;
    app_audio_denoise_enable(true);assert(app_audio_denoise_begin(15997));
    memcpy(first,x,sizeof(x));app_audio_denoise_block(first);
    app_audio_denoise_enable(false);memcpy(second,x,sizeof(x));app_audio_denoise_block(second);
    app_audio_denoise_enable(true);assert(app_audio_denoise_begin(15997));
    memcpy(again,x,sizeof(x));app_audio_denoise_block(again);assert(!memcmp(first,again,sizeof(x)));
    memcpy(again,x,sizeof(x));app_audio_denoise_block(again);assert(!memcmp(second,again,sizeof(x)));
    app_audio_denoise_end();memcpy(again,x,sizeof(x));app_audio_denoise_block(again);assert(!memcmp(x,again,sizeof(x)));
    assert(argc==5);FILE *in=fopen(argv[1],"rb"),*out=fopen(argv[2],"wb");assert(in&&out);
    app_audio_denoise_enable(atoi(argv[4])!=0);app_audio_denoise_begin((uint32_t)atoi(argv[3]));
    size_t n;
    while((n=fread(x,2,256,in))){memset(x+n,0,(256-n)*2);app_audio_denoise_block(x);assert(fwrite(x,2,n,out)==n);}
    fclose(in);fclose(out);return 0;
}
