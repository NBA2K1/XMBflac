/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - heap allocation on the PSP (see mem.h).
 *
 * Each allocation is its own partition memory block, with a header holding
 * its UID and size. The decoder makes only a handful of allocations per
 * file, so sysmem's 256-byte granularity does not matter. Kernel memory is
 * tried first and user memory second: the VSH leaves little of either.
 */
#define LOG_TAG "mem"

#include <pspkernel.h>
#include <pspsysmem_kernel.h>
#include <string.h>

#include "log.h"
#include "mem.h"

#define PARTITION_KERNEL 1
#define PARTITION_USER   2

typedef struct {
    SceUID uid;
    u32 size;
    u32 reserved[2];                /* keeps the payload 16-byte aligned */
} BlockHeader;

void *mem_alloc(size_t size)
{
    u32 total = size + sizeof(BlockHeader);
    SceUID uid = sceKernelAllocPartitionMemory(PARTITION_KERNEL, "xmbflac", PSP_SMEM_Low,
                                               total, NULL);
    if (uid < 0)
        uid = sceKernelAllocPartitionMemory(PARTITION_USER, "xmbflac", PSP_SMEM_Low, total, NULL);
    if (uid < 0) {
        LOG_W("out of memory for %u bytes: %08X", (unsigned)size, (unsigned)uid);
        return NULL;
    }
    BlockHeader *h = sceKernelGetBlockHeadAddr(uid);
    h->uid = uid;
    h->size = size;
    return h + 1;
}

void *mem_realloc(void *p, size_t size)
{
    if (!p)
        return mem_alloc(size);
    BlockHeader *h = (BlockHeader *)p - 1;
    if (size <= h->size)
        return p;
    void *n = mem_alloc(size);
    if (n) {
        memcpy(n, p, h->size);
        mem_free(p);
    }
    return n;
}

void mem_free(void *p)
{
    if (p)
        sceKernelFreePartitionMemory(((BlockHeader *)p - 1)->uid);
}
