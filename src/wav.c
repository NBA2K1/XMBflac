/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - virtual WAV layout (see wav.h).
 */
#include "wav.h"

#define WAVE_FORMAT_PCM 1
#define RIFF_CHUNK_HEADER 8             /* id + size */
#define FMT_CHUNK_SIZE 16

/* Rates the XMB accepted for 16-bit WAV in the research tests. */
bool wav_rate_supported(uint32_t rate)
{
    switch (rate) {
    case 11025:
    case 22050:
    case 32000:
    case 44100:
    case 48000:
        return true;
    default:
        return false;
    }
}

WavStatus wav_layout_for(const FlacStreamInfo *flac, WavLayout *layout)
{
    if (!wav_rate_supported(flac->sample_rate))
        return WAV_ERR_RATE;
    if (flac->channels > 2)
        return WAV_ERR_CHANNELS;
    if (flac->total_samples == 0)
        return WAV_ERR_LENGTH;

    uint32_t block_align = flac->channels * (WAV_BITS_PER_SAMPLE / 8);
    uint64_t data_size = flac->total_samples * block_align;
    if (data_size > UINT32_MAX - WAV_HEADER_SIZE)
        return WAV_ERR_TOO_LARGE;

    layout->sample_rate = flac->sample_rate;
    layout->channels = flac->channels;
    layout->frames = (uint32_t)flac->total_samples;
    layout->data_offset = WAV_HEADER_SIZE;
    layout->data_size = (uint32_t)data_size;
    layout->file_size = WAV_HEADER_SIZE + (uint32_t)data_size;
    return WAV_OK;
}

static uint8_t *put_tag(uint8_t *p, const char tag[4])
{
    p[0] = tag[0];
    p[1] = tag[1];
    p[2] = tag[2];
    p[3] = tag[3];
    return p + 4;
}

static uint8_t *put_le16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    return p + 2;
}

static uint8_t *put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
    return p + 4;
}

void wav_write_header(const WavLayout *layout, uint8_t out[WAV_HEADER_SIZE])
{
    uint32_t block_align = layout->channels * (WAV_BITS_PER_SAMPLE / 8);
    uint8_t *p = out;

    p = put_tag(p, "RIFF");
    p = put_le32(p, layout->file_size - RIFF_CHUNK_HEADER);
    p = put_tag(p, "WAVE");

    p = put_tag(p, "fmt ");
    p = put_le32(p, FMT_CHUNK_SIZE);
    p = put_le16(p, WAVE_FORMAT_PCM);
    p = put_le16(p, layout->channels);
    p = put_le32(p, layout->sample_rate);
    p = put_le32(p, layout->sample_rate * block_align);    /* bytes per second */
    p = put_le16(p, block_align);
    p = put_le16(p, WAV_BITS_PER_SAMPLE);

    p = put_tag(p, "data");
    put_le32(p, layout->data_size);
}
