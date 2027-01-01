#include "reimpl/bionic.h"

#include <errno.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <psp2/kernel/processmgr.h>

#include "utils/logger.h"

/* ---- _FORTIFY_SOURCE ---------------------------------------------------- */

static void check(const char *fn, size_t need, size_t size) {
    if (need <= size) return;
    l_fatal("%s: %u bytes don't fit in a buffer of %u", fn, (unsigned)need, (unsigned)size);
    abort();
}

void *__memcpy_chk(void *dst, const void *src, size_t n, size_t dst_size) {
    check("memcpy", n, dst_size);
    return memcpy(dst, src, n);
}

void *__memset_chk(void *dst, int c, size_t n, size_t dst_size) {
    check("memset", n, dst_size);
    return memset(dst, c, n);
}

char *__strcat_chk(char *dst, const char *src, size_t dst_size) {
    check("strcat", strlen(dst) + strlen(src) + 1, dst_size);
    return strcat(dst, src);
}

char *__strcpy_chk(char *dst, const char *src, size_t dst_size) {
    check("strcpy", strlen(src) + 1, dst_size);
    return strcpy(dst, src);
}

size_t __strlen_chk(const char *s, size_t size) {
    size_t len = strlen(s);
    check("strlen", len + 1, size);
    return len;
}

char *__strncpy_chk(char *dst, const char *src, size_t n, size_t dst_size) {
    check("strncpy", n, dst_size);
    return strncpy(dst, src, n);
}

// Also guards against reading past the end of an unterminated source
char *__strncpy_chk2(char *dst, const char *src, size_t n, size_t dst_size, size_t src_size) {
    check("strncpy", n, dst_size);
    size_t len = strnlen(src, n);
    if (len < n) len++; // the terminator is read as well
    check("strncpy (source)", len, src_size);
    return strncpy(dst, src, n);
}

int __vsnprintf_chk(char *dst, size_t n, int flags, size_t dst_size, const char *fmt, va_list ap) {
    check("vsnprintf", n, dst_size);
    return vsnprintf(dst, n, fmt, ap);
}

int __vsprintf_chk(char *dst, int flags, size_t dst_size, const char *fmt, va_list ap) {
    // dst_size is SIZE_MAX if the compiler didn't know it
    size_t n = dst_size > 0x7fffffff ? 0x7fffffff : dst_size;
    int len = vsnprintf(dst, n, fmt, ap);
    if (len >= 0) check("vsprintf", (size_t)len + 1, dst_size);
    return len;
}

/* ---- Others ------------------------------------------------------------- */

void android_set_abort_message(const char *msg) {
    l_fatal("Abort message: %s", msg ? msg : "(none)");
}

size_t __ctype_get_mb_cur_max(void) { return 1; }

// bionic has more locale categories, and newlib rejects masks it doesn't know
locale_t newlocale_soloader(int mask, const char *name, locale_t base) {
    return newlocale(LC_ALL_MASK, "C", base);
}

int posix_memalign_soloader(void **out, size_t alignment, size_t size) {
    void *p = memalign(alignment, size);
    if (!p) return ENOMEM;
    *out = p;
    return 0;
}

void syslog_soloader(int priority, const char *fmt, ...) {
    char text[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    l_warn("[syslog] %s", text);
}

int64_t AMotionEvent_getEventTime_soloader(const void *event) {
    return (int64_t)sceKernelGetProcessTimeWide() * 1000;
}
