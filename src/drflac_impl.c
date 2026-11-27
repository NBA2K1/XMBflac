/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - the dr_flac implementation, built with drflac_config.h.
 * Compiled with -O2: this is the decoding hot loop.
 */
#define DR_FLAC_IMPLEMENTATION

/* Never used: flac_decoder.c always passes allocation callbacks. */
#define DRFLAC_ASSERT(expr)         ((void)0)
#define DRFLAC_MALLOC(size)         ((void *)0)
#define DRFLAC_REALLOC(p, size)     ((void *)0)
#define DRFLAC_FREE(p)              ((void)0)

#include "drflac_config.h"

void drflac_enable_clz(void);

/*
 * dr_flac only uses a count-leading-zeros instruction on x86 and ARM and
 * otherwise falls back to a table, in its hottest loop (Rice codes). The
 * Allegrex has clz, which __builtin_clz emits, so turn it on by hand. dr_flac
 * never resets the flag outside x86, so once at startup is enough.
 */
void drflac_enable_clz(void)
{
#if defined(DRFLAC_HAS_LZCNT_INTRINSIC) && defined(__mips__)
    drflac__gIsLZCNTSupported = DRFLAC_TRUE;
#endif
}
