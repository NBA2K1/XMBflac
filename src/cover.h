/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - the cover image slot of the virtual WAV. Pure code.
 *
 * The XMB asks for a folder's cover without saying which file it is, so
 * the cover is always at the same place and announced with the same size
 * (see wav.h). The XMB reads it as one JPEG, up to the image's EOI marker:
 *
 *   0          6                COVER_LEAD
 *   | FF D8 FF FE len | zeros   | rest of the JPEG | zeros
 *     SOI, a comment segment      from its byte 2
 *
 * The image comes almost first, so the XMB's scans of its headers stop
 * after a few KiB. The comment segment keeps it out of the first 16 KiB
 * of the file, which the XMB reads for every file it lists.
 */
#ifndef XMBFLAC_COVER_H
#define XMBFLAC_COVER_H

#include <stdbool.h>
#include <stdint.h>

#include "flac_meta.h"

/* Largest image side; the XMB patches raise its limit of 720 to this. */
#define COVER_MAX_DIM 1536

/* Where the JPEG's byte 2 goes in the slot: 16 KiB into the file. */
#define COVER_LEAD 0x3800

typedef struct {
    uint32_t offset;                /* of the JPEG in the FLAC file */
    uint32_t length;                /* 0: no cover */
    uint16_t width, height;
} Cover;

/*
 * Checks that the picture can be shown: a Huffman-coded DCT JPEG
 * (baseline or progressive, as the XMB decodes them) of at most
 * COVER_MAX_DIM pixels a side that fits in `slot_size`. Reads the
 * JPEG's headers. Leaves `cover->length` at 0 if not.
 */
bool cover_prepare(FlacReadFn read, void *ctx, const FlacPicture *picture,
                   uint32_t slot_size, Cover *cover);

/*
 * Fills `dst` with bytes [pos, pos + len) of the slot. The JPEG's bytes
 * are read from the file with `read`. With no cover the slot is zeros, and
 * so are bytes that cannot be read (the XMB then shows no image).
 */
void cover_read(const Cover *cover, uint32_t pos, uint8_t *dst, uint32_t len,
                FlacReadFn read, void *ctx);

#endif /* XMBFLAC_COVER_H */
