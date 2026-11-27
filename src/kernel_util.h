/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - small kernel-mode helpers: caller privilege (k1) and the SCE
 * error codes the plugin returns.
 *
 * k1 is non-zero while a kernel function runs on behalf of a user-mode
 * syscall. Kernel services then refuse kernel-space pointers, so code that
 * passes its own (kernel) buffers to them must clear k1 first.
 */
#ifndef XMBFLAC_KERNEL_UTIL_H
#define XMBFLAC_KERNEL_UTIL_H

#include <pspsdk.h>
#include <psptypes.h>
#include <stdbool.h>

#define SCE_ERROR_ERRNO_ENOENT      0x80010002
#define SCE_ERROR_ERRNO_EMFILE      0x80010018
#define SCE_ERROR_ERRNO_EINVAL      0x80010016
#define SCE_KERNEL_ERROR_ILLEGAL_ADDR 0x800200D3
#define SCE_KERNEL_ERROR_BADF       0x80020323

/* Clears k1 and returns the previous value, for k1_restore(). */
static inline u32 k1_enter_kernel(void)
{
    return pspSdkSetK1(0);
}

static inline void k1_restore(u32 k1)
{
    pspSdkSetK1(k1);
}

/* Whether the current caller may access [p, p + len): anything for kernel
 * callers, user memory only for user callers. */
static inline bool caller_may_access(const void *p, u32 len)
{
    u32 a = (u32)p;
    return p != NULL && (s32)((a | (a + len) | len) & pspSdkGetK1()) >= 0;
}

#endif /* XMBFLAC_KERNEL_UTIL_H */
