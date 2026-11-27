/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - layout of the virtual WAV file presented for a FLAC file.
 * Pure code, no system calls.
 *
 * The XMB plays 16-bit PCM WAV with 1 or 2 channels at the rates in
 * wav_rate_supported(). FLAC files that map onto that without resampling
 * or downmixing are supported; the others are left alone (not listed).
 *
 * The header always has the same size, whatever the tags:
 *
 *   "RIFF" "WAVE"  "fmt " (16)  ["LIST" "INFO" tags]  "JUNK" (padding)  "data"
 *   |<------------------------- WAV_HEADER_SIZE ------------------------->|
 *
 * so the size of the virtual file only depends on STREAMINFO, and listing
 * a folder never has to read the tags. The XMB skips the JUNK chunk.
 */
#ifndef XMBFLAC_WAV_H
#define XMBFLAC_WAV_H

#include <stdbool.h>
#include <stdint.h>

#include "flac_meta.h"

#define WAV_HEADER_SIZE 2048            /* fixed; the PCM starts here */
#define WAV_BITS_PER_SAMPLE 16

typedef struct {
    uint32_t sample_rate;
    uint16_t channels;
    uint32_t frames;                    /* samples per channel */
    uint32_t data_offset;               /* where the PCM starts */
    uint32_t data_size;                 /* bytes of PCM */
    uint32_t file_size;                 /* total; the st_size reported */
} WavLayout;

typedef enum {
    WAV_OK = 0,
    WAV_ERR_RATE = -1,                  /* sample rate the XMB rejects */
    WAV_ERR_CHANNELS = -2,              /* more than 2 channels */
    WAV_ERR_LENGTH = -3,                /* total samples unknown */
    WAV_ERR_TOO_LARGE = -4,             /* over the 4 GiB RIFF limit */
} WavStatus;

bool wav_rate_supported(uint32_t rate);

/* Computes the virtual WAV for a FLAC stream. */
WavStatus wav_layout_for(const FlacStreamInfo *flac, WavLayout *layout);

/*
 * Writes the WAV_HEADER_SIZE bytes of header for `layout`. `tags` (may be
 * NULL) become a LIST/INFO chunk: TITLE -> INAM, ARTIST -> IART, ALBUM ->
 * IPRD, DATE -> ICRD (the year only), GENRE -> IGNR. The XMB reads them
 * as Latin-1: other characters are replaced by an ASCII look-alike (dashes,
 * typographic quotes, ellipsis) or '?'.
 */
void wav_write_header(const WavLayout *layout, const FlacTags *tags,
                      uint8_t out[WAV_HEADER_SIZE]);

#endif /* XMBFLAC_WAV_H */
