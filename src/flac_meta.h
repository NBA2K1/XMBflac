/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - FLAC stream metadata. Pure code, no system calls: the caller
 * supplies a read callback.
 */
#ifndef XMBFLAC_FLAC_META_H
#define XMBFLAC_FLAC_META_H

#include <stdint.h>

typedef struct {
    uint32_t sample_rate;       /* Hz */
    uint8_t  channels;          /* 1..8 */
    uint8_t  bits_per_sample;   /* 4..32 */
    uint64_t total_samples;     /* per channel; 0 if unknown */
    uint32_t stream_offset;     /* offset of "fLaC", after any ID3v2 tag */
} FlacStreamInfo;

typedef enum {
    FLAC_OK = 0,
    FLAC_ERR_IO = -1,               /* short read or read error */
    FLAC_ERR_NOT_FLAC = -2,         /* no "fLaC" marker */
    FLAC_ERR_BAD_STREAMINFO = -3,   /* first block missing or invalid */
} FlacStatus;

/* Reads `len` bytes at `offset`. Returns the bytes read or a negative error. */
typedef int (*FlacReadFn)(void *ctx, uint32_t offset, void *buf, uint32_t len);

/*
 * Reads the STREAMINFO block, skipping a leading ID3v2 tag if present.
 * Costs one read, or two when there is an ID3v2 tag.
 */
FlacStatus flac_read_streaminfo(FlacReadFn read, void *ctx, FlacStreamInfo *info);

#endif /* XMBFLAC_FLAC_META_H */
