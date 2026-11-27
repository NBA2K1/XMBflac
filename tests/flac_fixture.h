/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - builds the start of a FLAC file in memory for the tests.
 */
#ifndef XMBFLAC_FLAC_FIXTURE_H
#define XMBFLAC_FLAC_FIXTURE_H

#include <stdint.h>
#include <string.h>

typedef struct {
    uint8_t data[16384];
    uint32_t size;
    uint32_t last_block;        /* offset of the last block's header */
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
    f->last_block = (uint32_t)(p + 4 - f->data);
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

/* Appends a metadata block, which becomes the last one. */
static inline void fixture_add_block(FlacFixture *f, unsigned type, const void *body,
                                     uint32_t len)
{
    uint8_t *h = f->data + f->size;
    f->data[f->last_block] &= 0x7F;
    h[0] = (uint8_t)(0x80 | type);
    h[1] = (uint8_t)(len >> 16);
    h[2] = (uint8_t)(len >> 8);
    h[3] = (uint8_t)len;
    memcpy(h + 4, body, len);
    f->last_block = f->size;
    f->size += 4 + len;
}

/* Builds a VORBIS_COMMENT body from NULL-terminated "KEY=value" strings.
 * Returns its length. */
static inline uint32_t vorbis_comment(uint8_t *out, const char *const *comments)
{
    static const char vendor[] = "reference libFLAC 1.4.3";
    uint8_t *p = out;
    uint32_t n = 0;
    while (comments[n])
        n++;

    uint32_t vl = sizeof(vendor) - 1;
    memcpy(p, &vl, 4);                  /* the tests run little-endian */
    memcpy(p + 4, vendor, vl);
    p += 4 + vl;
    memcpy(p, &n, 4);
    p += 4;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t len = (uint32_t)strlen(comments[i]);
        memcpy(p, &len, 4);
        memcpy(p + 4, comments[i], len);
        p += 4 + len;
    }
    return (uint32_t)(p - out);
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
