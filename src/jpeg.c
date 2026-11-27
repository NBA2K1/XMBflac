/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - JPEG frame header lookup (see jpeg.h).
 *
 * A JPEG is a sequence of segments "FF <marker> <16-bit length> <data>",
 * starting with SOI (FF D8). The frame header (SOFn) gives the dimensions
 * and, through n, the coding process.
 */
#include "jpeg.h"

#define MAX_SEGMENTS 64             /* the SOF comes early in practice */

static bool is_sof(uint8_t m)
{
    /* C0..CF, except DHT (C4), JPG (C8) and DAC (CC). */
    return m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC;
}

bool jpeg_probe(FlacReadFn read, void *ctx, uint32_t offset, uint32_t len, JpegInfo *info)
{
    uint8_t b[9];

    if (len < 4 || read(ctx, offset, b, 2) != 2 || b[0] != 0xFF || b[1] != 0xD8)
        return false;

    uint32_t p = 2;
    for (int i = 0; i < MAX_SEGMENTS && p + sizeof(b) <= len; i++) {
        if (read(ctx, offset + p, b, sizeof(b)) != (int)sizeof(b) || b[0] != 0xFF)
            return false;
        uint8_t m = b[1];
        if (m == 0xFF) {                /* fill byte before a marker */
            p++;
            continue;
        }
        if (m == 0xD9 || m == 0xDA)     /* end of image or start of scan */
            return false;
        uint32_t seg = ((uint32_t)b[2] << 8) | b[3];
        if (is_sof(m)) {
            info->height = (uint16_t)(((uint32_t)b[5] << 8) | b[6]);
            info->width = (uint16_t)(((uint32_t)b[7] << 8) | b[8]);
            info->baseline = m == 0xC0 || m == 0xC1;
            return true;
        }
        if (seg < 2)
            return false;
        p += 2 + seg;
    }
    return false;
}
