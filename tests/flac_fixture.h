/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - builds the start of a FLAC file in memory for the tests.
 */
#ifndef XMBFLAC_FLAC_FIXTURE_H
#define XMBFLAC_FLAC_FIXTURE_H

#include <stdint.h>
#include <string.h>

typedef struct {
    uint8_t data[512];
    uint32_t size;
    int reads;                  /* read() calls made by the code under test */
} FlacFixture;

/* Optional ID3v2 tag of `id3_body` bytes (plus a footer if asked), then
 * "fLaC" and a STREAMINFO block. */
static inline void fixture_build(FlacFixture *f, uint32_t rate, unsigned channels,
                                 unsigned bits, uint64_t total, uint32_t id3_body,
                                 int id3_footer)
{
    memset(f, 0, sizeof(*f));
    uint8_t *p = f->data;

    if (id3_body) {
        p[0] = 'I'; p[1] = 'D'; p[2] = '3'; p[3] = 4;
        p[5] = id3_footer ? 0x10 : 0;
        p[6] = (id3_body >> 21) & 0x7F;
        p[7] = (id3_body >> 14) & 0x7F;
        p[8] = (id3_body >> 7) & 0x7F;
        p[9] = id3_body & 0x7F;
        p += 10 + id3_body + (id3_footer ? 10 : 0);
    }

    memcpy(p, "fLaC", 4);
    p[4] = 0x80;                /* last block, type 0 (STREAMINFO) */
    p[7] = 34;
    uint8_t *s = p + 8;
    s[10] = (uint8_t)(rate >> 12);
    s[11] = (uint8_t)(rate >> 4);
    s[12] = (uint8_t)(((rate & 0x0F) << 4) | ((channels - 1) << 1) | ((bits - 1) >> 4));
    s[13] = (uint8_t)((((bits - 1) & 0x0F) << 4) | ((total >> 32) & 0x0F));
    s[14] = (uint8_t)(total >> 24);
    s[15] = (uint8_t)(total >> 16);
    s[16] = (uint8_t)(total >> 8);
    s[17] = (uint8_t)total;

    f->size = (uint32_t)(s + 34 - f->data);
}

/* FlacReadFn over a fixture. */
static inline int fixture_read(void *ctx, uint32_t offset, void *buf, uint32_t len)
{
    FlacFixture *f = ctx;
    f->reads++;
    if (offset >= f->size)
        return 0;
    uint32_t n = f->size - offset < len ? f->size - offset : len;
    memcpy(buf, f->data + offset, n);
    return (int)n;
}

#endif /* XMBFLAC_FLAC_FIXTURE_H */
