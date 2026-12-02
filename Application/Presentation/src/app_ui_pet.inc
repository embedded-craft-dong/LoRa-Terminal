/* 原画帧常驻Flash；UI页仅持有一帧索引缓存，动画不读SD、不占音频堆。 */
#include "app_ui_pet_assets.inc"
static lv_obj_t *s_pet;
static bool s_pet_human;
static uint8_t s_pet_frame = 255, s_pet_pose = 255;
static uint8_t *s_pet_decoded;
static uint32_t s_pet_tick;

static bool pet_decode(unsigned pose)
{
    unsigned in=pet_offsets[pose],end=pet_offsets[pose+1],out=0;
    if(!s_pet_decoded)return false;
    while(in<end && out<PET_W*PET_H) {
        unsigned token=pet_pixels[in++],length,distance;
        if(token<32) {s_pet_decoded[out++]=(uint8_t)token;continue;}
        if(token<128) {length=token-30;distance=1;}
        else {
            if(in>=end)return false;
            length=((token>>2)&31U)+3U;distance=((token&3U)<<8)+pet_pixels[in++]+1U;
        }
        if(distance>out || length>PET_W*PET_H-out)return false;
        /* 前向复制允许重叠，重复颜色和周期像素均可复用已解码部分。 */
        while(length--) {s_pet_decoded[out]=s_pet_decoded[out-distance];++out;}
    }
    return out==PET_W*PET_H && in==end;
}
static void pet_draw(lv_event_t *e)
{
    static const int8_t breathe[]={0,0,0,-1,-1,-1,-2,-2,-2,-1,-1,-1,0,0,0,0};
    unsigned phase=s_pet_frame&63U,form=s_pet_human?1U:0U;
    unsigned pose=phase==0U?1U:(!form&&phase>=20U&&phase<=24U?2U:0U);
    lv_draw_ctx_t *ctx=lv_event_get_draw_ctx(e);lv_area_t object,span;
    lv_draw_rect_dsc_t d;int x,y,row,first,last;
    /* 变成人形只抬手一次，停留后放下；待机只眨眼/呼吸，不周期重复挥手。 */
    if(form && (uint32_t)(s_pet_tick-s_pet_at)<640U)pose=2U;
    pose+=form*3U;
    if(pose!=s_pet_pose) {
        if(!pet_decode(pose))return;
        s_pet_pose=(uint8_t)pose;
    }
    lv_obj_get_coords(lv_event_get_target(e),&object);
    x=object.x1+2;y=object.y1+2+breathe[phase/4U];
    first=LV_MAX(0,ctx->clip_area->y1-y);last=LV_MIN(PET_H-1,ctx->clip_area->y2-y);
    lv_draw_rect_dsc_init(&d);
    for(row=first;row<=last;row++) {
        unsigned column=0;
        while(column<PET_W) {
            unsigned color=s_pet_decoded[row*PET_W+column],start=column++;
            while(column<PET_W&&s_pet_decoded[row*PET_W+column]==color)++column;
            if(color==pet_background[form])continue;
            /* 直接提交当前刷新条带内的等色跨度；无需RGB565整帧和透明遮罩。 */
            d.bg_color.full=pet_palette[form][color];
            span.x1=x+start;span.x2=x+column-1;span.y1=span.y2=y+row;
            lv_draw_rect(ctx,&d,&span);
        }
    }
}
static void pet_poll(uint32_t tick)
{
    /* 一轮待机10.24秒，动作本身仍保持160ms响应；其余时间安静停留。 */
    uint8_t frame=(uint8_t)((tick/160U)%64U);lv_area_t pet,root;
    if(!s_pet || frame==s_pet_frame)return;
    s_pet_tick=tick;s_pet_frame=frame;
    lv_obj_get_coords(s_pet,&pet);lv_obj_get_coords(s_root,&root);
    if(pet.y2>=root.y1 && pet.y1<=root.y2 && lv_obj_is_visible(s_pet))lv_obj_invalidate(s_pet);
}
