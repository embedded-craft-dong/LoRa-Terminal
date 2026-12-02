#ifndef RX_SEND_H
#define RX_SEND_H

#include "fatfs.h"
#include "e32_config.h"
#include "rx_store.h"
#include <string.h>

typedef struct {
    FIL source;
    uint32_t id,size,offset,crc,sent_at,progress_at;
    uint8_t base,stage,seq,tries,chunk,frame_size,result;
    uint8_t frame[55];
    bool active,from_ram;
} rx_send_t;

static void rx_send_put(uint8_t *dest,uint32_t value)
{
    for(unsigned i=0;i<4;i++)dest[i]=(uint8_t)(value>>(8U*i));
}

static void rx_send_finish(rx_send_t *tx,uint8_t result)
{
    if(tx->active && !tx->from_ram)(void)f_close(&tx->source);
    tx->active=false;
    tx->result=result;
}

static bool rx_send_start(rx_send_t *tx,bool ota,uint32_t ram_size,uint32_t now)
{
    if(tx->active || ram_size>RX_RAM_BYTES || (ota && ram_size))return false;
    tx->from_ram=ram_size!=0;
    tx->size=ram_size;
    if(!tx->from_ram){
        if(!rx_store_card() || f_open(&tx->source,ota?"UPDATE.LTU":"SEND.WAV",FA_READ)!=FR_OK){
            tx->result=2;
            return false;
        }
        tx->size=f_size(&tx->source);
        if(!tx->size || tx->size>2097152U || (ota && tx->size<264U)){
            (void)f_close(&tx->source);tx->result=2;return false;
        }
    }
    tx->active=true;tx->result=0;tx->base=ota?0x20U:0x10U;tx->stage=0;
    tx->offset=0;tx->crc=0xffffffffU;tx->frame_size=0;tx->tries=0;
    tx->id=(now<<12)^(tx->id+1U)^0x40700000U;
    tx->progress_at=now;
    return true;
}

static void rx_send_ack(rx_send_t *tx,uint8_t type,uint8_t seq,const uint8_t *p,unsigned n,uint32_t now)
{
    uint8_t expected[9];
    if(!tx->active || !tx->tries || type!=tx->base+3U || seq!=tx->seq || n!=9U)return;
    expected[0]=tx->base+tx->stage;
    rx_send_put(expected+1,tx->id);
    rx_send_put(expected+5,tx->stage==1?tx->offset:tx->size);
    if(memcmp(p,expected,sizeof(expected)))return;
    tx->progress_at=now;
    tx->frame_size=0;tx->tries=0;
    if(tx->stage==2){rx_send_finish(tx,1);return;}
    if(tx->stage==1)tx->offset+=tx->chunk;
    tx->stage=tx->offset==tx->size?2:1;
}

static void rx_send_poll(rx_send_t *tx,uint32_t now,e32_send_fn send)
{
    uint8_t payload[48];
    unsigned length=8;
    if(!tx->active)return;
    if((uint32_t)(now-tx->progress_at)>=30000U){rx_send_finish(tx,3);return;}
    if(tx->tries && (uint32_t)(now-tx->sent_at)<750U)return;
    if(tx->tries>=10U){rx_send_finish(tx,3);return;}
    if(!tx->frame_size){
        rx_send_put(payload,tx->id);
        rx_send_put(payload+4,tx->stage==1?tx->offset:tx->size);
        if(tx->stage==1){
            UINT got=0;
            uint32_t remaining=tx->size-tx->offset;
            tx->chunk=(uint8_t)(remaining>40U?40U:remaining);
            if(tx->from_ram)memcpy(payload+8,rx_ram+tx->offset,tx->chunk);
            else if(f_read(&tx->source,payload+8,tx->chunk,&got)!=FR_OK || got!=tx->chunk){
                rx_send_finish(tx,2);return;
            }
            length+=tx->chunk;
            for(unsigned i=8;i<length;i++){
                tx->crc^=payload[i];
                for(unsigned bit=0;bit<8;bit++)tx->crc=(tx->crc>>1)^((tx->crc&1U)?0xedb88320U:0U);
            }
        }else if(tx->stage==2){
            rx_send_put(payload+8,tx->crc^0xffffffffU);
            length=12;
        }
        /* Retries reuse the serialized frame, so they neither reread SD nor repeat CRC accumulation. */
        tx->frame_size=(uint8_t)app_radio_pack(tx->frame,tx->base+tx->stage,++tx->seq,payload,length);
    }
    if(send(NULL,tx->frame,tx->frame_size)){tx->sent_at=now;++tx->tries;}
}
#endif
