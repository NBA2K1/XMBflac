/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - mem.h for the host tests, on top of malloc.
 */
#include <stdlib.h>

#include "mem.h"

void *mem_alloc(size_t size)
{
    void *p = NULL;
    return posix_memalign(&p, 16, size ? size : 1) == 0 ? p : NULL;
}

void *mem_realloc(void *p, size_t size)
{
    return realloc(p, size);
}

void mem_free(void *p)
{
    free(p);
}
