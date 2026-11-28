/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - tests for jpeg.c and cover.c.
 */
#include <stdlib.h>

#include "cover.h"
#include "jpeg.h"
#include "test.h"

typedef struct {
    uint8_t *data;
    uint32_t size;
} Mem;

static int mem_read(void *ctx, uint32_t offset, void *buf, uint32_t len)
{
    const Mem *m = ctx;
    if (offset >= m->size)
        return 0;
    uint32_t n = m->size - offset < len ? m->size - offset : len;
    memcpy(buf, m->data + offset, n);
    return (int)n;
}

/* A JPEG-shaped file: SOI, APP0, a frame header (`sof` marker), filler for
 * the scan, EOI. Enough structure for jpeg_probe and cover_read. */
static Mem fake_jpeg(uint8_t sof, uint16_t w, uint16_t h, uint32_t body)
{
    Mem m = { malloc(64 + body), 0 };
    uint8_t *p = m.data;
    *p++ = 0xFF; *p++ = 0xD8;
    *p++ = 0xFF; *p++ = 0xE0; *p++ = 0; *p++ = 16;      /* APP0, 14 bytes */
    memcpy(p, "JFIF\0\1\1\0\0\1\0\1\0\0", 14);
    p += 14;
    *p++ = 0xFF; *p++ = 0xFF;                           /* a fill byte */
    *p++ = 0xFF; *p++ = sof; *p++ = 0; *p++ = 11; *p++ = 8;
    *p++ = (uint8_t)(h >> 8); *p++ = (uint8_t)h;
    *p++ = (uint8_t)(w >> 8); *p++ = (uint8_t)w;
    *p++ = 1; *p++ = 1; *p++ = 0x11; *p++ = 0;
    for (uint32_t i = 0; i < body; i++)
        *p++ = (uint8_t)(i * 7 + 1);
    *p++ = 0xFF; *p++ = 0xD9;
    m.size = (uint32_t)(p - m.data);
    return m;
}

static void probe(void)
{
    JpegInfo info;
    Mem m = fake_jpeg(0xC0, 1500, 1400, 10);
    CHECK(jpeg_probe(mem_read, &m, 0, m.size, &info));
    CHECK_EQ(info.width, 1500);
    CHECK_EQ(info.height, 1400);
    CHECK(info.huffman_dct);
    free(m.data);

    m = fake_jpeg(0xC2, 300, 300, 10);                  /* progressive */
    CHECK(jpeg_probe(mem_read, &m, 0, m.size, &info));
    CHECK(info.huffman_dct);
    free(m.data);
    m = fake_jpeg(0xC9, 300, 300, 10);                  /* arithmetic coding */
    CHECK(jpeg_probe(mem_read, &m, 0, m.size, &info));
    CHECK(!info.huffman_dct);
    m.data[1] = 0xD9;                                   /* no SOI */
    CHECK(!jpeg_probe(mem_read, &m, 0, m.size, &info));
    free(m.data);
}

static void prepare(void)
{
    Cover c;
    Mem m = fake_jpeg(0xC0, 600, 600, 1000);
    FlacPicture pic = { 0, m.size, 3 };

    CHECK(cover_prepare(mem_read, &m, &pic, COVER_LEAD + 10000, &c));
    CHECK_EQ(c.length, m.size);
    CHECK_EQ(c.width, 600);
    uint32_t fit = COVER_LEAD + m.size - 2;
    CHECK(cover_prepare(mem_read, &m, &pic, fit, &c));          /* exact fit */
    CHECK(!cover_prepare(mem_read, &m, &pic, fit - 1, &c));     /* too big */
    CHECK_EQ(c.length, 0);
    free(m.data);

    m = fake_jpeg(0xC0, COVER_MAX_DIM + 1, 600, 10);
    pic.length = m.size;
    CHECK(!cover_prepare(mem_read, &m, &pic, COVER_LEAD + 10000, &c));
    free(m.data);
    m = fake_jpeg(0xC2, 600, 600, 10);
    pic.length = m.size;
    CHECK(cover_prepare(mem_read, &m, &pic, COVER_LEAD + 10000, &c));       /* progressive */
    free(m.data);
    m = fake_jpeg(0xC3, 600, 600, 10);
    pic.length = m.size;
    CHECK(!cover_prepare(mem_read, &m, &pic, COVER_LEAD + 10000, &c));      /* lossless */
    free(m.data);
}

/* The slot: SOI, one comment segment up to COVER_LEAD, the JPEG from its
 * byte 2, zeros; read whole or in odd-sized pieces. */
static void slot(void)
{
    Mem m = fake_jpeg(0xC0, 500, 500, 5000);
    FlacPicture pic = { 0, m.size, 3 };
    const uint32_t end = COVER_LEAD + m.size - 2, size = end + 3000;
    Cover c;
    CHECK(cover_prepare(mem_read, &m, &pic, size, &c));

    uint8_t *s = malloc(size), *t = malloc(size);
    memset(s, 0xAA, size);
    cover_read(&c, 0, s, size, mem_read, &m);
    CHECK(s[0] == 0xFF && s[1] == 0xD8 && s[2] == 0xFF && s[3] == 0xFE);
    CHECK_EQ(4 + (((uint32_t)s[4] << 8) | s[5]), COVER_LEAD);   /* segment ends there */
    uint32_t nonzero = 0;
    for (uint32_t i = 6; i < COVER_LEAD; i++)
        nonzero += s[i] != 0;
    for (uint32_t i = end; i < size; i++)
        nonzero += s[i] != 0;
    CHECK_EQ(nonzero, 0);
    CHECK(memcmp(s + COVER_LEAD, m.data + 2, m.size - 2) == 0);

    memset(t, 0xAA, size);
    for (uint32_t at = 0, step = 1; at < size; at += step, step = step * 3 % 997 + 1)
        cover_read(&c, at, t + at, at + step <= size ? step : size - at, mem_read, &m);
    CHECK(memcmp(s, t, size) == 0);

    /* A short read: what is missing is zeros. */
    Mem cut = { m.data, m.size - 100 };
    cover_read(&c, 0, t, size, mem_read, &cut);
    CHECK(memcmp(t, s, end - 100) == 0);
    CHECK_EQ(t[end - 100], 0);
    free(s);
    free(t);
    free(m.data);

    /* No cover: zeros. */
    Cover none = { 0 };
    uint8_t b[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
    cover_read(&none, 0, b, 8, mem_read, NULL);
    for (int i = 0; i < 8; i++)
        CHECK_EQ(b[i], 0);
}

void test_cover(void)
{
    probe();
    prepare();
    slot();
}
