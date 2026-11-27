/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - run code on a larger kernel stack, in the calling thread.
 *
 * Hooks run inside the caller's syscall, on a small kernel stack. Work that
 * needs more (opening a decoder takes ~9 KiB) goes through kstack_run, which
 * uses ThreadManForKernel's sceKernelExtendKernelStack: no thread switch, and
 * the work keeps the caller's priority.
 */
#ifndef XMBFLAC_KSTACK_H
#define XMBFLAC_KSTACK_H

#define KSTACK_SIZE (16 * 1024)

/* Runs fn(arg) with k1 = 0 on a KSTACK_SIZE stack. Returns fn's result,
 * or a negative SCE error if the stack could not be extended. */
int kstack_run(int (*fn)(void *arg), void *arg);

/* Checks once that stack extension works; logs and returns the result. */
int kstack_self_test(void);

#endif /* XMBFLAC_KSTACK_H */
