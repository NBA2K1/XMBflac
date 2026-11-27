/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - layout of the virtual WAV file presented for a FLAC file.
 * Pure code, no system calls.
 *
 * The XMB plays 16-bit PCM WAV with 1 or 2 channels at the rates in
 * wav_rate_supported(). FLAC files that map onto that without resampling
 * or downmixing are supported; the others are left alone (not listed).
 */
#ifndef XMBFLAC_WAV_H
#define XMBFLAC_WAV_H

#include <stdbool.h>
#include <stdint.h>

#include "flac_meta.h"

#define WAV_HEADER_SIZE 44              /* RIFF + "fmt " + "data" headers */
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

/* Writes the WAV_HEADER_SIZE bytes of header for `layout`. */
void wav_write_header(const WavLayout *layout, uint8_t out[WAV_HEADER_SIZE]);

#endif /* XMBFLAC_WAV_H */
