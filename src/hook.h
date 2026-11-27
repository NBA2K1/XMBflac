/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - inline function hooks.
 *
 * The first two instructions of the target are replaced by "j replacement;
 * nop". They are moved to a trampoline that runs them and jumps back, so the
 * original function stays callable through it.
 */
#ifndef XMBFLAC_HOOK_H
#define XMBFLAC_HOOK_H

#include <psptypes.h>

typedef struct {
    u32 insn[4];    /* original 2 instructions, jump back, delay slot */
} HookTrampoline;

typedef enum {
    HOOK_OK = 0,
    HOOK_ERR_ARG = -1,          /* null argument */
    HOOK_ERR_PROLOGUE = -2,     /* first 2 instructions branch or jump */
    HOOK_ERR_RANGE = -3,        /* a "j" cannot reach between the addresses */
} HookStatus;

/*
 * Redirects `target` to `replacement`. `*original` is set to the trampoline
 * before the redirect goes live, so a concurrent call never sees it unset.
 * `tramp` must stay allocated for as long as the hook is installed.
 *
 * Assumes no branch inside the target lands on its second instruction.
 */
HookStatus hook_inline(void *target, void *replacement, HookTrampoline *tramp,
                       void **original);

#endif /* XMBFLAC_HOOK_H */
