/* bionic functions that newlib lacks or that behave differently there. */
#ifndef SOLOADER_BIONIC_H
#define SOLOADER_BIONIC_H

#include <locale.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

void *__memcpy_chk(void *dst, const void *src, size_t n, size_t dst_size);
void *__memset_chk(void *dst, int c, size_t n, size_t dst_size);
char *__strcat_chk(char *dst, const char *src, size_t dst_size);
char *__strcpy_chk(char *dst, const char *src, size_t dst_size);
size_t __strlen_chk(const char *s, size_t size);
char *__strncpy_chk(char *dst, const char *src, size_t n, size_t dst_size);
char *__strncpy_chk2(char *dst, const char *src, size_t n, size_t dst_size, size_t src_size);
int __vsnprintf_chk(char *dst, size_t n, int flags, size_t dst_size, const char *fmt, va_list ap);
int __vsprintf_chk(char *dst, int flags, size_t dst_size, const char *fmt, va_list ap);

void android_set_abort_message(const char *msg);
size_t __ctype_get_mb_cur_max(void);
locale_t newlocale_soloader(int mask, const char *name, locale_t base);
int posix_memalign_soloader(void **out, size_t alignment, size_t size);
void syslog_soloader(int priority, const char *fmt, ...);
int64_t AMotionEvent_getEventTime_soloader(const void *event);

#endif
