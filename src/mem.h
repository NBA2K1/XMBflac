/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - heap allocation for the decoder. Implemented in mem.c on the
 * PSP and with malloc in the host tests.
 */
#ifndef XMBFLAC_MEM_H
#define XMBFLAC_MEM_H

#include <stddef.h>

/* 16-byte aligned. NULL if out of memory. */
void *mem_alloc(size_t size);

/* Like realloc; on failure the old block is left untouched. */
void *mem_realloc(void *p, size_t size);

/* Accepts NULL. */
void mem_free(void *p);

#endif /* XMBFLAC_MEM_H */
