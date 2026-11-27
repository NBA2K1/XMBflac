/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - larger kernel stack for deep work (see kstack.h).
 */
#define LOG_TAG "kstack"

#include <pspkernel.h>
#include <pspthreadman_kernel.h>
#include <stdbool.h>

#include "kernel_util.h"
#include "kstack.h"
#include "log.h"

typedef struct {
    int (*fn)(void *arg);
    void *arg;
    int ret;
    bool ran;
} Call;

/* The result travels in Call rather than through sceKernelExtendKernelStack's
 * return value, which the SDK does not document. */
static void trampoline(void *p)
{
    Call *c = p;
    c->ret = c->fn(c->arg);
    c->ran = true;
}

int kstack_run(int (*fn)(void *arg), void *arg)
{
    Call c = { fn, arg, 0, false };
    u32 k1 = k1_enter_kernel();
    int r = sceKernelExtendKernelStack(KSTACK_SIZE, trampoline, &c);
    k1_restore(k1);
    if (!c.ran)
        return r < 0 ? r : -1;
    return c.ret;
}

/* Uses most of the extended stack, so a stack that is not really there
 * crashes here at startup rather than later inside the XMB. */
static int probe(void *arg)
{
    volatile char buf[KSTACK_SIZE * 3 / 4];
    buf[0] = 1;
    buf[sizeof(buf) - 1] = 2;
    *(int *)arg = buf[0] + buf[sizeof(buf) - 1];
    return 0;
}

int kstack_self_test(void)
{
    int value = 0;
    int r = kstack_run(probe, &value);
    if (r < 0 || value != 3) {
        LOG_E("kernel stack extension failed: %08X", (unsigned)r);
        return r < 0 ? r : -1;
    }
    LOG_I("kernel stack extension works (%u KiB)", (unsigned)(KSTACK_SIZE / 1024));
    return 0;
}
