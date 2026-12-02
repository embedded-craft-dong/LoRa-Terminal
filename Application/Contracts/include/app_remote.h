#ifndef APP_REMOTE_H
#define APP_REMOTE_H
#include <stdbool.h>
#include <stdint.h>
/* All entry points run in the UI owner, alongside the existing USB console. */
bool app_remote_command(const char *line, char *reply, unsigned capacity);
bool app_remote_tx_busy(void);
bool app_remote_active(void);
void app_remote_idle(void);
void app_remote_cancel(void);
#endif
