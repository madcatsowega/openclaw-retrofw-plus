#ifndef OPENCLAW_BOOTLOG_H
#define OPENCLAW_BOOTLOG_H

#ifdef __cplusplus
extern "C" {
#endif

void bootlog(const char *fmt, ...);
void bootlog_mark(const char *fmt, ...);

#ifdef __cplusplus
}
#endif

#endif
