/* Exercise the actual WAV state machine with delayed storage and a known
 * identity processing model; the fixed filter has separate numeric tests. */
#include "app_audio_playback.h"
#include "app_audio_port.h"
#include "app_storage.h"
#include "app_audio_denoise.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned char file[90000], saved[90000];
static unsigned bytes,pos,seeks,reads,closes,starts,played_count,now,next_dma;
static unsigned learn_blocks,rewinds,fail_read;
static int16_t shared[8*256],played[48000];
static bool pending,opened,running,active;
static app_file_request_t request;
static void put32(unsigned at,unsigned value)
{ for(unsigned i=0;i<4;i++)file[at+i]=(unsigned char)(value>>(8*i)); }
static void setup(unsigned samples,unsigned rate)
{
    memset(file,0,sizeof(file));bytes=44+samples*2;
    memcpy(file,"RIFF",4);put32(4,bytes-8);memcpy(file+8,"WAVEfmt ",8);
    put32(16,16);file[20]=1;file[22]=1;put32(24,rate);put32(28,rate*2);
    file[32]=2;file[34]=16;memcpy(file+36,"data",4);put32(40,samples*2);
    for(unsigned i=0;i<samples;i++){unsigned v=1+i%30000;file[44+i*2]=v;file[45+i*2]=v>>8;}
    memcpy(saved,file,bytes);
    pos=seeks=reads=closes=starts=played_count=now=next_dma=learn_blocks=rewinds=fail_read=0;
    pending=opened=running=active=false;
}
bool app_storage_submit(app_storage_client_t c,const app_file_request_t *q)
{ assert(c==APP_STORAGE_AUDIO&&!pending);request=*q;pending=true;return true; }
bool app_storage_take(app_storage_client_t c,app_file_reply_t *a)
{
    assert(c==APP_STORAGE_AUDIO);if(!pending)return false;
    pending=false;memset(a,0,sizeof(*a));a->status=APP_FILE_OK;a->file_size_bytes=bytes;
    switch(request.operation){
    case APP_FILE_OPEN_READ:assert(!opened);opened=true;pos=0;break;
    case APP_FILE_SEEK:assert(opened);pos=request.offset_bytes;seeks++;break;
    case APP_FILE_READ:
        assert(opened);reads++;
        if(fail_read&&reads==fail_read){a->status=APP_FILE_BACKEND_ERROR;break;}
        a->size_bytes=request.size_bytes<bytes-pos?request.size_bytes:bytes-pos;
        memcpy(a->data,file+pos,a->size_bytes);pos+=a->size_bytes;break;
    case APP_FILE_CLOSE:assert(opened);opened=false;closes++;break;
    default:assert(!"Playback must never write or mutate a file");
    }
    return true;
}
int16_t *app_audio_shared_blocks(void){return shared;}
void app_audio_wave_feed(const int16_t *p,unsigned n){(void)p;(void)n;}
uint32_t app_platform_time_ms(void){return now;}
void app_audio_port_stop(void){running=false;}
bool app_audio_port_play_start_profile(const int16_t *p,uint8_t v,uint32_t hz,bool voice)
{
    (void)v;(void)hz;(void)voice;assert(!running);starts++;running=true;
    memcpy(played,p,1024);played_count=512;next_dma=now+16;return true;
}
app_capture_result_t app_audio_port_play_ready(void)
{ return running&&now>=next_dma?APP_CAPTURE_BLOCK:APP_CAPTURE_EMPTY; }
app_capture_result_t app_audio_port_play_feed(const int16_t *p,uint8_t v)
{
    (void)v;assert(running);assert(played_count+256<48000);
    if(p)memcpy(played+played_count,p,512);else memset(played+played_count,0,512);
    played_count+=256;next_dma=now+16;return APP_CAPTURE_BLOCK;
}
bool app_audio_denoise_begin(uint32_t rate)
{ active=(rate==15997||rate==16000);return active; }
void app_audio_denoise_block(int16_t *p)
{
    assert(active);(void)p;
    if(!rewinds)learn_blocks++;
}
void app_audio_denoise_rewind(void){assert(active);rewinds++;}
void app_audio_denoise_end(void){active=false;}
static app_audio_snapshot_t run(const char *path,unsigned stop_after_reads)
{
    app_audio_snapshot_t s;bool stop=false,done=false;app_audio_playback_begin(path,7);
    for(unsigned i=0;i<15000&&!done;i++){
        now+=2;if(stop_after_reads&&reads>=stop_after_reads)stop=true;
        done=app_audio_playback_step(stop,50,&s);
    }
    assert(done&&!pending&&!opened&&!running&&!active);
    assert(closes==1);assert(!memcmp(file,saved,bytes));return s;
}
int main(void)
{
    const unsigned lengths[]={1,128,256,257,1792,1793,2048,32001};
    for(unsigned k=0;k<sizeof(lengths)/sizeof(lengths[0]);k++){
        unsigned n=lengths[k];setup(n,15997);app_audio_snapshot_t s=run("voice/test.wav",0);
        assert(s.error==APP_AUDIO_ERROR_NONE&&starts==1&&seeks==1&&rewinds==0);
        assert(learn_blocks==(n+255)/256+1); /* 源PCM每块一次，只有一块零输入收尾，没有预读。 */
        assert(played_count>=n);
        for(unsigned i=0;i<n;i++)assert(played[i]==1+(int)(i%30000));
    }
    setup(1000,48000);assert(run("voice/old.wav",0).error==APP_AUDIO_ERROR_NONE);
    assert(!rewinds&&!learn_blocks&&seeks==1);for(unsigned i=0;i<1000;i++)assert(played[i]==(int)i+1);
    setup(1000,16000);assert(run("pet/hello.wav",0).error==APP_AUDIO_ERROR_NONE);
    assert(!rewinds&&!learn_blocks&&seeks==1);for(unsigned i=0;i<1000;i++)assert(played[i]==(int)i+1);
    setup(40000,16000);assert(run("voice/stop.wav",3).error==APP_AUDIO_ERROR_NONE);
    assert(!starts&&!rewinds&&learn_blocks>0);
    setup(40000,16000);fail_read=3;assert(run("voice/error.wav",0).error==APP_AUDIO_ERROR_STORAGE);
    assert(!starts&&!rewinds);
    puts("PASS voice playback: immutable source, single seek/no prepass, full first/last sample across queue boundaries, stop/error cleanup, 48k/pet bypass");
}
