/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - FLAC stream metadata (see flac_meta.h).
 *
 * Stream layout: "fLaC", then metadata blocks, each with a 4-byte header
 * (last-block flag and type, 24-bit big-endian length). STREAMINFO must be
 * the first block and is always 34 bytes.
 */
#include <stdbool.h>
#include <string.h>

#include "flac_meta.h"

#define ID3V2_HEADER_SIZE   10
#define FLAC_MARKER_SIZE    4
#define BLOCK_HEADER_SIZE   4
#define STREAMINFO_TYPE     0
#define STREAMINFO_SIZE     34
#define VORBIS_COMMENT_TYPE 4
#define PICTURE_TYPE        6
#define FRONT_COVER         3
#define MAX_BLOCKS          128     /* give up on longer metadata chains */
#define MAX_KEY_LEN         16      /* longer keys are none of ours */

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

/* -------------------------------------------------------------- tags */

/* Sequential reads through the caller's window. */
typedef struct {
    FlacReadFn read;
    void *ctx;
    uint8_t *buf;
    uint32_t cap;
    uint32_t offset;                /* file offset of buf[0] */
    uint32_t len;                   /* valid bytes in buf */
} Window;

/* Points at `n` (<= cap) bytes at file offset `at`, or NULL past the end
 * of the file or on a read error. */
static const uint8_t *window_get(Window *w, uint32_t at, uint32_t n)
{
    if (at < w->offset || at + n > w->offset + w->len) {
        int r = w->read(w->ctx, at, w->buf, w->cap);
        w->offset = at;
        w->len = r > 0 ? (uint32_t)r : 0;
        if (n > w->len)
            return NULL;
    }
    return w->buf + (at - w->offset);
}

static uint32_t le32(const uint8_t *p)
{
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int to_upper(int c)
{
    return (c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c;
}

/* YEAR only counts when there is no DATE, so it is kept aside. */
#define TAG_YEAR FLAC_TAG_COUNT

/* Which tag a Vorbis comment key (not NUL-terminated) is, or -1. */
static int tag_for_key(const uint8_t *key, uint32_t len)
{
    static const char *const k_keys[] = { "TITLE", "ARTIST", "ALBUM", "DATE", "GENRE", "YEAR" };
    static const int k_tags[] = {
        FLAC_TAG_TITLE, FLAC_TAG_ARTIST, FLAC_TAG_ALBUM, FLAC_TAG_DATE, FLAC_TAG_GENRE,
        TAG_YEAR,
    };
    for (uint32_t k = 0; k < sizeof(k_keys) / sizeof(k_keys[0]); k++) {
        const char *name = k_keys[k];
        uint32_t i = 0;
        while (i < len && name[i] && to_upper(key[i]) == name[i])
            i++;
        if (i == len && name[i] == '\0')
            return k_tags[k];
    }
    return -1;
}

/* Length of the longest prefix of s[0..n) that does not end mid-character. */
static uint32_t utf8_whole(const uint8_t *s, uint32_t n)
{
    if (n == 0)
        return 0;
    uint32_t start = n - 1;
    while (start > 0 && n - start < 4 && (s[start] & 0xC0) == 0x80)
        start--;
    uint8_t lead = s[start];
    uint32_t need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    return start + need <= n ? n : start;
}

/* Copies a value of `len` bytes at file offset `at` into `dst`. */
static void copy_value(Window *w, uint32_t at, uint32_t len, char *dst)
{
    uint32_t n = len < FLAC_TAG_MAX ? len : FLAC_TAG_MAX;
    const uint8_t *v = window_get(w, at, n);
    if (!v)
        return;
    const uint8_t *nul = memchr(v, '\0', n);
    if (nul)
        n = (uint32_t)(nul - v);
    else if (n < len)
        n = utf8_whole(v, n);
    memcpy(dst, v, n);
    dst[n] = '\0';
}

/*
 * VORBIS_COMMENT, little-endian unlike the rest of FLAC:
 *   vendor length, vendor string, comment count,
 *   then per comment: length, "KEY=value" (not NUL-terminated).
 */
static void parse_comments(Window *w, uint32_t p, uint32_t end, FlacTags *tags,
                           char *year)
{
    if (end - p < 4)
        return;
    const uint8_t *b = window_get(w, p, 4);
    if (!b || le32(b) > end - p - 4)
        return;
    p += 4 + le32(b);

    b = window_get(w, p, 4);
    if (!b || end - p < 4)
        return;
    uint32_t count = le32(b);
    p += 4;

    for (uint32_t i = 0; i < count && end - p >= 4; i++) {
        b = window_get(w, p, 4);
        if (!b)
            return;
        uint32_t len = le32(b);
        p += 4;
        if (len > end - p)
            return;                     /* damaged: keep what we have */

        uint32_t head = len < MAX_KEY_LEN + 1 ? len : MAX_KEY_LEN + 1;
        const uint8_t *e = window_get(w, p, head);
        if (!e)
            return;
        const uint8_t *eq = memchr(e, '=', head);
        if (eq) {
            uint32_t key_len = (uint32_t)(eq - e);
            int tag = tag_for_key(e, key_len);
            char *dst = tag == TAG_YEAR ? year : tag >= 0 ? tags->value[tag] : NULL;
            if (dst && dst[0] == '\0')
                copy_value(w, p + key_len + 1, len - key_len - 1, dst);
        }
        p += len;
    }
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static bool mime_is_jpeg(const uint8_t *mime, uint32_t len)
{
    static const char *const k_types[] = { "IMAGE/JPEG", "IMAGE/JPG" };
    for (uint32_t k = 0; k < sizeof(k_types) / sizeof(k_types[0]); k++) {
        const char *t = k_types[k];
        uint32_t i = 0;
        while (i < len && t[i] && to_upper(mime[i]) == t[i])
            i++;
        if (i == len && t[i] == '\0')
            return true;
    }
    return false;
}

/*
 * PICTURE, big-endian: type, MIME length, MIME, description length,
 * description, width, height, depth, colours, data length, data. Keeps it
 * in `best` if it is a JPEG and better than what `best` holds.
 */
static void parse_picture(Window *w, uint32_t p, uint32_t end, FlacPicture *best)
{
    if (end - p < 8)
        return;
    const uint8_t *b = window_get(w, p, 8);
    if (!b)
        return;
    uint32_t type = be32(b), mime_len = be32(b + 4);
    p += 8;
    if (mime_len > 32 || end - p < mime_len + 4)
        return;
    const uint8_t *mime = window_get(w, p, mime_len + 4);
    if (!mime || !mime_is_jpeg(mime, mime_len))
        return;
    uint32_t desc_len = be32(mime + mime_len);
    p += mime_len + 4;
    if (desc_len > end - p || end - p - desc_len < 20)
        return;
    p += desc_len;
    b = window_get(w, p, 20);       /* width, height, depth, colours, length */
    if (!b)
        return;
    uint32_t len = be32(b + 16);
    p += 20;
    if (len == 0 || len > end - p)
        return;

    bool better = best->length == 0 || (type == FRONT_COVER && best->type != FRONT_COVER);
    if (better) {
        best->offset = p;
        best->length = len;
        best->type = type;
    }
}

FlacStatus flac_read_metadata(FlacReadFn read, void *ctx, const FlacStreamInfo *info,
                              uint8_t *window, uint32_t window_size, FlacTags *tags,
                              FlacPicture *picture)
{
    Window w = { read, ctx, window, window_size, 0, 0 };
    FlacPicture unused;
    if (!picture)
        picture = &unused;
    memset(tags, 0, sizeof(*tags));
    memset(picture, 0, sizeof(*picture));
    if (window_size < FLAC_TAG_MAX + 1)
        return FLAC_ERR_IO;

    /* Walk the metadata blocks after STREAMINFO. */
    char year[FLAC_TAG_MAX + 1] = "";
    bool have_comments = false;
    uint32_t p = info->stream_offset + FLAC_MARKER_SIZE;
    for (int blk = 0; blk < MAX_BLOCKS; blk++) {
        const uint8_t *h = window_get(&w, p, BLOCK_HEADER_SIZE);
        if (!h)
            return FLAC_ERR_IO;
        uint32_t type = h[0] & 0x7F;
        int last = h[0] & 0x80;
        uint32_t len = ((uint32_t)h[1] << 16) | ((uint32_t)h[2] << 8) | h[3];
        p += BLOCK_HEADER_SIZE;
        if (type == VORBIS_COMMENT_TYPE && !have_comments) {
            parse_comments(&w, p, p + len, tags, year);
            have_comments = true;
        } else if (type == PICTURE_TYPE) {
            parse_picture(&w, p, p + len, picture);
        }
        if (last)
            break;
        p += len;
    }

    if (tags->value[FLAC_TAG_DATE][0] == '\0')
        memcpy(tags->value[FLAC_TAG_DATE], year, sizeof(year));
    return FLAC_OK;
}
