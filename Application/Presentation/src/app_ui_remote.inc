/* Wired remote view. All state and LVGL access belong to the UI task.
 * Read back the panel a few rows at a time; no framebuffer, SD writes or ISR UI. */
static uint8_t remote_packet[1152];
static unsigned remote_size,remote_sent,remote_y,remote_w,remote_h,remote_frame;
static uint32_t remote_progress_ms,remote_touch_ms,remote_down_ms;
static bool remote_stream,remote_pressed,remote_release;
static uint16_t remote_x,remote_touch_y;
/* Two-pixel columns fit both orientations into 640 bytes, without a framebuffer. */
static uint8_t remote_left[320],remote_right[320];
static bool remote_baseline;
static uint8_t remote_full; /* 0 pixel delta, 1 full pixels, 2 bounded atlas stream. */
static void remote_scene_idle(void);
static uint32_t remote_read_ms,remote_rows,remote_bytes,remote_packets,remote_fulls,remote_diffs;
static void remote_dirty_area(const lv_area_t *area) {
    unsigned y,left,right;
    if(!remote_baseline || area->x2<0 || area->y2<0)return;
    left=area->x1<0?0:(unsigned)area->x1/2;
    right=(unsigned)area->x2/2+1;if(right>160)right=160;
    for(y=area->y1<0?0:(unsigned)area->y1;y<320 && y<=(unsigned)area->y2;++y) {
        if(remote_left[y]>left)remote_left[y]=(uint8_t)left;
        if(remote_right[y]<right)remote_right[y]=(uint8_t)right;
    }
}
bool app_remote_active(void) {return remote_stream || remote_sent<remote_size;}
static unsigned remote_sum(const uint8_t *p,unsigned n) {
    unsigned sum=0;while(n--)sum=(sum+*p++)&65535;return sum;
}
static void remote_sample(void) {
    if(!s_touch_valid){s_touch.pressed=false;s_touch.count=0;}
    if(remote_release && (uint32_t)(app_platform_time_ms()-remote_down_ms)>=60U)
        remote_pressed=remote_release=false;
    if(remote_pressed && (uint32_t)(app_platform_time_ms()-remote_touch_ms)>1200U)
        remote_pressed=false; /* Closing the PC window cannot leave a stuck finger. */
    if(remote_pressed && !s_touch.pressed) {
        memset(&s_touch,0,sizeof(s_touch));s_touch_valid=true;
        s_touch.pressed=true;s_touch.count=1;s_touch.x=remote_x;s_touch.y=remote_touch_y;
    }
}
void app_remote_cancel(void) {
    remote_stream=remote_pressed=remote_release=remote_baseline=false;remote_size=remote_sent=0;
}
static void remote_message(const char *s) {
    remote_size=(unsigned)snprintf((char *)remote_packet,sizeof(remote_packet),"%s\n",s);
    remote_sent=0;remote_progress_ms=app_platform_time_ms();
}
bool app_remote_tx_busy(void) {
    unsigned n;
    if(remote_sent>=remote_size)return false;
    if((uint32_t)(app_platform_time_ms()-remote_progress_ms)>1500U) {
        app_remote_cancel();return false;
    }
    n=remote_size-remote_sent;if(n>256)n=256;
    if(app_console_port_send((const char *)remote_packet+remote_sent,(uint16_t)n)) {
        remote_sent+=n;remote_bytes+=n;remote_progress_ms=app_platform_time_ms();
    }
    return true; /* Even the final chunk owns CDC until its completion. */
}
void app_remote_idle(void) {
    uint16_t pixels[320];
    unsigned start,n=0,used=0,header,left=0,right=remote_w;
    uint32_t started=app_platform_time_ms();
    if(!remote_stream || remote_sent<remote_size)return;
    if(remote_full==2){remote_scene_idle();return;}
    if(remote_w!=(unsigned)lv_disp_get_hor_res(NULL) || remote_h!=(unsigned)lv_disp_get_ver_res(NULL)) {
        remote_stream=false;remote_message("RERR ROTATED");return;
    }
    if(!remote_full)while(remote_y<remote_h && remote_left[remote_y]>=remote_right[remote_y])++remote_y;
    if(remote_y>=remote_h) {
        char end[48];snprintf(end,sizeof(end),"RDONE %u",remote_frame);
        remote_stream=false;remote_message(end);return;
    }
    start=remote_y;
    if(!remote_full){left=2U*remote_left[start];right=2U*remote_right[start];if(right>remote_w)right=remote_w;}
    while(n<4 && remote_y<remote_h && (!n || (uint32_t)(app_platform_time_ms()-started)<12U)) {
        unsigned i,runs=0,need,at,count=right-left;
        uint32_t reading;
        if(!remote_full && (2U*remote_left[remote_y]!=left || 2U*remote_right[remote_y]!=right))break;
        /* Reserve a worst-case row before reading, so a full packet never discards a read. */
        if(used && 96+used+1+count*2>sizeof(remote_packet))break;
        reading=app_platform_time_ms();
        if(!app_display_read_span((uint16_t)left,(uint16_t)remote_y,pixels,(uint16_t)count)) {
            remote_stream=false;remote_message("RERR DISPLAY_READ");return;
        }
        remote_read_ms+=app_platform_time_ms()-reading;++remote_rows;
        for(i=0;i<count;) {
            unsigned end=i+1;while(end<count && end-i<255 && pixels[end]==pixels[i])++end;
            ++runs;i=end;
        }
        need=1+(runs*3<count*2?runs*3:count*2);
        if(96+used+need>sizeof(remote_packet))break;
        at=96+used;
        remote_packet[at++]=runs*3<count*2?1:0;
        for(i=0;i<count;) {
            unsigned end=i+1;
            if(runs*3<count*2) {
                while(end<count && end-i<255 && pixels[end]==pixels[i])++end;
                remote_packet[at++]=(uint8_t)(end-i);
            }
            remote_packet[at++]=(uint8_t)pixels[i];remote_packet[at++]=(uint8_t)(pixels[i]>>8);i=end;
        }
        remote_left[remote_y]=255;remote_right[remote_y]=0;
        used+=need;++n;++remote_y;
    }
    if(remote_full)header=(unsigned)snprintf((char *)remote_packet,96,"RPIX %u %u %u %u %u %u %u\n",
        remote_frame,remote_w,remote_h,start,n,used,remote_sum(remote_packet+96,used));
    else header=(unsigned)snprintf((char *)remote_packet,96,"RREC %u %u %u %u %u %u %u %u %u\n",
        remote_frame,remote_w,remote_h,left,start,right-left,n,used,remote_sum(remote_packet+96,used));
    memmove(remote_packet+header,remote_packet+96,used);
    remote_size=header+used;remote_sent=0;remote_progress_ms=app_platform_time_ms();
    ++remote_packets;
}
static lv_obj_t *remote_textarea(void) {
    unsigned i;
    for(i=0;i<lv_obj_get_child_cnt(lv_layer_top());++i) {
        lv_obj_t *k=lv_obj_get_child(lv_layer_top(),i);
        if(lv_obj_check_type(k,&lv_keyboard_class) && !lv_obj_has_flag(k,LV_OBJ_FLAG_HIDDEN))
            return lv_keyboard_get_textarea(k);
    }
    return NULL;
}
static int remote_hex(char c) {
    if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;
    if(c>='a'&&c<='f')return c-'a'+10;return -1;
}
static bool remote_utf8(const unsigned char *s,unsigned n) {
    unsigned i=0;
    while(i<n) {
        unsigned c=s[i++],k,v,min;
        if(c<128){if(c<32 && c!=10)return false;if(c==127)return false;continue;}
        if(c>=0xC2 && c<=0xDF){k=1;v=c&31;min=128;}
        else if(c>=0xE0 && c<=0xEF){k=2;v=c&15;min=2048;}
        else if(c>=0xF0 && c<=0xF4){k=3;v=c&7;min=65536;}
        else return false;
        if(n-i<k)return false;
        while(k--){c=s[i++];if((c&192)!=128)return false;v=(v<<6)|(c&63);}
        if(v<min || v>0x10FFFF || (v>=0xD800 && v<=0xDFFF))return false;
    }
    return true;
}
#include "app_ui_remote_home.inc"
#include "app_ui_remote_scene.inc"
bool app_remote_command(const char *line,char *reply,unsigned capacity) {
    bool ok=false;unsigned x,y,pressed;char extra;
    if(strncmp(line,"R ",2))return false;
    if(!lv_disp_get_default()){snprintf(reply,capacity,"ERR R NOT_READY\r\n");return true;}
    if(remote_home_command(line,reply,capacity))return true;
    if(remote_scene_command(line,reply,capacity))return true;
    if(!strcmp(line,"R INFO")) {
        snprintf(reply,capacity,"OK R V=5 W=%u H=%u PAGE=%u\r\n",(unsigned)lv_disp_get_hor_res(NULL),
                 (unsigned)lv_disp_get_ver_res(NULL),(unsigned)s_current);return true;
    }
    if(!strcmp(line,"R STATS")) {
        snprintf(reply,capacity,"OK RSTATS READ_MS=%lu ROWS=%lu BYTES=%lu PACKETS=%lu FULL=%lu DIFF=%lu\r\n",
            (unsigned long)remote_read_ms,(unsigned long)remote_rows,(unsigned long)remote_bytes,
            (unsigned long)remote_packets,(unsigned long)remote_fulls,(unsigned long)remote_diffs);return true;
    }
    if(!strcmp(line,"R VIEW") || !strcmp(line,"R DIFF")) {
        if(!remote_stream) {
            remote_full=!strcmp(line,"R VIEW") || !remote_baseline || remote_w!=(unsigned)lv_disp_get_hor_res(NULL) || remote_h!=(unsigned)lv_disp_get_ver_res(NULL);
            remote_y=0;remote_w=lv_disp_get_hor_res(NULL);remote_h=lv_disp_get_ver_res(NULL);
            ++remote_frame;remote_stream=remote_baseline=true;app_power_activity();
            if(remote_full){memset(remote_left,255,sizeof(remote_left));memset(remote_right,0,sizeof(remote_right));++remote_fulls;}
            else ++remote_diffs;
            snprintf(reply,capacity,"OK R FRAME=%u W=%u H=%u FULL=%u\r\n",remote_frame,remote_w,remote_h,(unsigned)remote_full);return true;
        }
    } else if(!strcmp(line,"R OFF")){app_remote_cancel();ok=true;}
    else if(sscanf(line,"R TOUCH %u %u %u %c",&x,&y,&pressed,&extra)==3 && pressed<=1 &&
            x<(unsigned)lv_disp_get_hor_res(NULL) && y<(unsigned)lv_disp_get_ver_res(NULL)) {
        remote_x=(uint16_t)x;remote_touch_y=(uint16_t)y;
        if(pressed) {
            if(!remote_pressed)remote_down_ms=app_platform_time_ms();
            remote_pressed=true;remote_release=false;
        } else if(remote_pressed && (uint32_t)(app_platform_time_ms()-remote_down_ms)<60U)
            remote_release=true; /* Preserve clicks shorter than the LVGL input period. */
        else remote_pressed=remote_release=false;
        remote_touch_ms=app_platform_time_ms();app_power_activity();ok=true;
    } else if(!strncmp(line,"R TEXT ",7)) {
        char text[97];unsigned i,n=strlen(line+7);lv_obj_t *ta=remote_textarea();
        if(ta && n && n<=192 && !(n&1)) {
            ok=true;for(i=0;i<n/2;++i){int a=remote_hex(line[7+2*i]),b=remote_hex(line[8+2*i]);if(a<0||b<0){ok=false;break;}text[i]=(char)((a<<4)|b);}
            if(ok && remote_utf8((unsigned char *)text,n/2)){text[n/2]=0;lv_textarea_add_text(ta,text);}
            else ok=false;
        }
    } else if(!strncmp(line,"R KEY ",6)) {
        lv_obj_t *ta=remote_textarea();const char *key=line+6;
        if(ta) {
            ok=true;
            if(!strcmp(key,"BACKSPACE"))lv_textarea_del_char(ta);
            else if(!strcmp(key,"DELETE"))lv_textarea_del_char_forward(ta);
            else if(!strcmp(key,"LEFT"))lv_textarea_cursor_left(ta);
            else if(!strcmp(key,"RIGHT"))lv_textarea_cursor_right(ta);
            else if(!strcmp(key,"ENTER"))lv_textarea_add_text(ta,"\n");
            else ok=false;
        }
    } else if(!strcmp(line,"R HOME")){app_ui_request_home();ok=true;}
    else if(!strcmp(line,"R BACK")){app_ui_request_back();ok=true;}
    else if(sscanf(line,"R OPEN %u %c",&x,&extra)==1 && x<UI_APP_COUNT) {
        s_pending=(app_ui_page_t)x;s_navigation_pending=true;ok=true;
    }
    snprintf(reply,capacity,ok?"OK R\r\n":"ERR R INVALID_OR_BUSY\r\n");return true;
}
