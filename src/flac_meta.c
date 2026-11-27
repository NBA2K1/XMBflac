/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - FLAC stream metadata (see flac_meta.h).
 *
 * Stream layout: "fLaC", then metadata blocks, each with a 4-byte header
 * (last-block flag and type, 24-bit big-endian length). STREAMINFO must be
 * the first block and is always 34 bytes.
 */
#include "flac_meta.h"

#define ID3V2_HEADER_SIZE   10
#define FLAC_MARKER_SIZE    4
#define BLOCK_HEADER_SIZE   4
#define STREAMINFO_TYPE     0
#define STREAMINFO_SIZE     34

/* Marker + block header + STREAMINFO: everything one probe needs. */
#define PROBE_SIZE (FLAC_MARKER_SIZE + BLOCK_HEADER_SIZE + STREAMINFO_SIZE)

/* Size of the ID3v2 tag at the start of `b`, footer included; 0 if none. */
static uint32_t id3v2_size(const uint8_t *b)
{
    if (b[0] != 'I' || b[1] != 'D' || b[2] != '3')
        return 0;
    if ((b[6] | b[7] | b[8] | b[9]) & 0x80)
        return 0;                       /* size is not synchsafe */
    uint32_t size = ((uint32_t)b[6] << 21) | ((uint32_t)b[7] << 14) |
                    ((uint32_t)b[8] << 7) | b[9];
    uint32_t footer = (b[5] & 0x10) ? ID3V2_HEADER_SIZE : 0;
    return ID3V2_HEADER_SIZE + size + footer;
}

static FlacStatus parse(const uint8_t *b, uint32_t offset, FlacStreamInfo *info)
{
    if (b[0] != 'f' || b[1] != 'L' || b[2] != 'a' || b[3] != 'C')
        return FLAC_ERR_NOT_FLAC;

    const uint8_t *h = b + FLAC_MARKER_SIZE;
    uint32_t len = ((uint32_t)h[1] << 16) | ((uint32_t)h[2] << 8) | h[3];
    if ((h[0] & 0x7F) != STREAMINFO_TYPE || len != STREAMINFO_SIZE)
        return FLAC_ERR_BAD_STREAMINFO;

    /* Bytes 10..17: rate (20 bits), channels - 1 (3), bits - 1 (5), total
     * samples (36). The first 10 bytes are block and frame size limits. */
    const uint8_t *s = h + BLOCK_HEADER_SIZE;
    uint32_t rate = ((uint32_t)s[10] << 12) | ((uint32_t)s[11] << 4) | (s[12] >> 4);
    uint32_t channels = ((s[12] >> 1) & 0x07) + 1;
    uint32_t bits = (((uint32_t)(s[12] & 0x01) << 4) | (s[13] >> 4)) + 1;
    uint64_t total = ((uint64_t)(s[13] & 0x0F) << 32) | ((uint32_t)s[14] << 24) |
                     ((uint32_t)s[15] << 16) | ((uint32_t)s[16] << 8) | s[17];

    if (rate == 0 || bits < 4)
        return FLAC_ERR_BAD_STREAMINFO;

    info->sample_rate = rate;
    info->channels = (uint8_t)channels;
    info->bits_per_sample = (uint8_t)bits;
    info->total_samples = total;
    info->stream_offset = offset;
    return FLAC_OK;
}

FlacStatus flac_read_streaminfo(FlacReadFn read, void *ctx, FlacStreamInfo *info)
{
    uint8_t b[PROBE_SIZE];

    if (read(ctx, 0, b, sizeof(b)) != (int)sizeof(b))
        return FLAC_ERR_IO;

    uint32_t offset = id3v2_size(b);
    if (offset != 0 && read(ctx, offset, b, sizeof(b)) != (int)sizeof(b))
        return FLAC_ERR_IO;

    return parse(b, offset, info);
}
