/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - debug logger (debug builds only, see log.h).
 *
 * Lines go into a byte ring indexed by two free-running counters. Producers
 * only write past g_head and the writer thread only reads [g_tail, g_head),
 * so the writer can hand ring memory straight to sceIoWrite.
 */
#define LOG_TAG "log"

#include <pspkernel.h>
#include <pspintrman.h>
#include <pspiofilemgr.h>
#include <pspsysclib.h>
#include <stdarg.h>
#include <string.h>

#include "log.h"

#ifndef XMBFLAC_DEBUG
#error "log.c must only be compiled in debug builds"
#endif

/* ------------------------------------------------------------- tunables */

#define LOG_RING_SIZE           16384u  /* bytes */
#define LOG_LINE_MAX            160     /* bytes, newline included */
#define LOG_FLUSH_INTERVAL_US   250000
#define LOG_FILE_NAME           "xmbflac_log.txt"
#define LOG_DEVICE_MAX          8       /* "ms0", "ef0", ... */

#define LOG_THREAD_PRIORITY     0x70    /* below the XMB's threads */
#define LOG_THREAD_STACK        0x2000
#define LOG_SHUTDOWN_TIMEOUT_US 1000000

_Static_assert((LOG_RING_SIZE & (LOG_RING_SIZE - 1)) == 0,
               "LOG_RING_SIZE must be a power of two");
_Static_assert(LOG_LINE_MAX < LOG_RING_SIZE, "a line must fit in the ring");

/* Markers prnt() sends to the sink around the output. */
#define PRNT_BEGIN 0x200
#define PRNT_END   0x201

/* ----------------------------------------------------------------- state */

static char g_ring[LOG_RING_SIZE];
static volatile u32 g_head;     /* bytes ever committed */
static volatile u32 g_tail;     /* bytes ever written to the file */
static volatile u32 g_dropped;  /* lines lost because the ring was full */

static char g_path[LOG_DEVICE_MAX + sizeof(":/" LOG_FILE_NAME)] = "ms0:/" LOG_FILE_NAME;
static SceUID g_thread = -1;
static volatile int g_running;

/* -------------------------------------------------------- line formatting */

typedef struct {
    char *buf;
    u32 len;
    u32 cap;
    int truncated;
} LineBuf;

static void line_sink(void *ctx, int ch)
{
    LineBuf *b = ctx;
    if (ch == PRNT_BEGIN || ch == PRNT_END)
        return;
    if (b->len < b->cap)
        b->buf[b->len++] = (char)ch;
    else
        b->truncated = 1;
}

static void line_vprintf(LineBuf *b, const char *fmt, va_list ap)
{
    prnt(line_sink, b, fmt, ap);
}

static void line_printf(LineBuf *b, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    line_vprintf(b, fmt, ap);
    va_end(ap);
}

/* ------------------------------------------------------------------ ring */

/*
 * Appends the whole line or nothing. The PSP has a single CPU core, so
 * suspending interrupts is enough to serialise all producers.
 */
static void ring_push(const char *src, u32 len)
{
    int intr = sceKernelCpuSuspendIntr();
    u32 head = g_head;
    if (LOG_RING_SIZE - (head - g_tail) < len) {
        g_dropped++;
    } else {
        u32 at = head & (LOG_RING_SIZE - 1);
        u32 first = LOG_RING_SIZE - at;
        if (first > len)
            first = len;
        memcpy(g_ring + at, src, first);
        memcpy(g_ring, src + first, len - first);
        g_head = head + len;
    }
    sceKernelCpuResumeIntr(intr);
}

void log_write(LogLevel level, const char *tag, const char *fmt, ...)
{
    static const char k_level[] = { 'E', 'W', 'I', 'D' };
    char line[LOG_LINE_MAX];
    LineBuf b = { line, 0, sizeof(line) - 1, 0 };   /* room for '\n' */

    u32 us = sceKernelGetSystemTimeLow();           /* wraps after ~71 min */
    line_printf(&b, "[%5u.%06u] %c %s: ", (unsigned)(us / 1000000), (unsigned)(us % 1000000),
                (unsigned)level < sizeof(k_level) ? k_level[level] : '?', tag);

    va_list ap;
    va_start(ap, fmt);
    line_vprintf(&b, fmt, ap);
    va_end(ap);

    if (b.truncated)
        line[b.len - 1] = '~';
    line[b.len++] = '\n';
    ring_push(line, b.len);
}

/* ---------------------------------------------------------------- writer */

/* Writer thread only. */
static void drain(void)
{
    int intr = sceKernelCpuSuspendIntr();
    u32 head = g_head;
    u32 dropped = g_dropped;
    g_dropped = 0;
    sceKernelCpuResumeIntr(intr);

    u32 tail = g_tail;
    if (head == tail && dropped == 0)
        return;

    SceUID fd = sceIoOpen(g_path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd < 0) {
        /* Storage unavailable (removed, USB mode): retry next period. */
        intr = sceKernelCpuSuspendIntr();
        g_dropped += dropped;
        sceKernelCpuResumeIntr(intr);
        return;
    }

    if (dropped) {
        char msg[64];
        LineBuf b = { msg, 0, sizeof(msg), 0 };
        line_printf(&b, "--- %u log lines dropped (ring full) ---\n", (unsigned)dropped);
        sceIoWrite(fd, msg, b.len);
    }

    while (tail != head) {
        u32 at = tail & (LOG_RING_SIZE - 1);
        u32 n = head - tail;
        if (n > LOG_RING_SIZE - at)
            n = LOG_RING_SIZE - at;
        sceIoWrite(fd, g_ring + at, n);
        tail += n;
    }
    sceIoClose(fd);

    g_tail = tail;      /* single writer, aligned word store: atomic */
}

static int writer_thread(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    while (g_running) {
        sceKernelDelayThread(LOG_FLUSH_INTERVAL_US);
        drain();
    }
    drain();
    return 0;
}

/* ------------------------------------------------------------ lifecycle */

/* "ef0:/SEPLUGINS/xmbflac.prx" -> "ef0:/xmbflac_log.txt"; else keep ms0:. */
static void set_path_from(const char *module_path)
{
    if (!module_path)
        return;
    u32 n = 0;
    while (n < LOG_DEVICE_MAX && module_path[n] && module_path[n] != ':')
        n++;
    if (n == 0 || module_path[n] != ':')
        return;
    memcpy(g_path, module_path, n);
    memcpy(g_path + n, ":/" LOG_FILE_NAME, sizeof(":/" LOG_FILE_NAME));
}

void log_init(const char *module_path)
{
    set_path_from(module_path);

    g_running = 1;
    g_thread = sceKernelCreateThread("xmbflac_log", writer_thread, LOG_THREAD_PRIORITY,
                                     LOG_THREAD_STACK, 0, NULL);
    if (g_thread < 0 || sceKernelStartThread(g_thread, 0, NULL) < 0) {
        if (g_thread >= 0)
            sceKernelDeleteThread(g_thread);
        g_thread = -1;
        g_running = 0;
    }
}

void log_shutdown(void)
{
    if (g_thread < 0)
        return;
    g_running = 0;
    SceUInt timeout = LOG_SHUTDOWN_TIMEOUT_US;
    if (sceKernelWaitThreadEnd(g_thread, &timeout) < 0)
        sceKernelTerminateDeleteThread(g_thread);
    else
        sceKernelDeleteThread(g_thread);
    g_thread = -1;
}
