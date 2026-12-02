#ifndef APP_LRC_H
#define APP_LRC_H
#include <stdint.h>
#define APP_LRC_MAX_BYTES 12288U
#define APP_LRC_MAX_LINES 192U
typedef struct { uint32_t ms; uint16_t offset; } app_lrc_line_t;
/* Allocate sizeof(app_lrc_t)+file_bytes. Parsing compacts text in place. */
typedef struct {
    uint16_t count;
    app_lrc_line_t line[APP_LRC_MAX_LINES];
    char text[1];
} app_lrc_t;
/* 0=no timed text, 1=success, -1=invalid/too large. No allocation or file I/O. */
int app_lrc_parse(app_lrc_t *lrc, unsigned bytes);
int app_lrc_current(const app_lrc_t *lrc, uint32_t ms);
#endif
