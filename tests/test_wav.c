/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - tests for wav.c.
 */
#include "test.h"
#include "wav.h"

static FlacStreamInfo flac(uint32_t rate, unsigned channels, unsigned bits, uint64_t total)
{
    FlacStreamInfo info = { rate, (uint8_t)channels, (uint8_t)bits, total, 0 };
    return info;
}

static uint32_t le32(const uint8_t *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t le16(const uint8_t *p)
{
    return p[0] | (p[1] << 8);
}

static void layout(void)
{
    WavLayout l;
    FlacStreamInfo f = flac(44100, 2, 24, 10584000);  /* 4 min at 44.1 kHz */

    CHECK_EQ(wav_layout_for(&f, &l), WAV_OK);
    CHECK_EQ(l.sample_rate, 44100);
    CHECK_EQ(l.channels, 2);
    CHECK_EQ(l.frames, 10584000);
    CHECK_EQ(l.data_offset, WAV_HEADER_SIZE);
    CHECK_EQ(l.data_size, 10584000u * 4);
    CHECK_EQ(l.file_size, 10584000u * 4 + WAV_HEADER_SIZE);

    f = flac(22050, 1, 8, 100);
    CHECK_EQ(wav_layout_for(&f, &l), WAV_OK);
    CHECK_EQ(l.data_size, 200);
}

static void rejected(void)
{
    WavLayout l;
    FlacStreamInfo f;

    f = flac(96000, 2, 24, 1000);
    CHECK_EQ(wav_layout_for(&f, &l), WAV_ERR_RATE);
    f = flac(88200, 2, 16, 1000);
    CHECK_EQ(wav_layout_for(&f, &l), WAV_ERR_RATE);
    f = flac(48000, 6, 16, 1000);
    CHECK_EQ(wav_layout_for(&f, &l), WAV_ERR_CHANNELS);
    f = flac(48000, 2, 16, 0);
    CHECK_EQ(wav_layout_for(&f, &l), WAV_ERR_LENGTH);

    /* Largest stereo file that fits, and one frame more. */
    uint64_t max_frames = (UINT32_MAX - WAV_HEADER_SIZE) / 4;
    f = flac(48000, 2, 16, max_frames);
    CHECK_EQ(wav_layout_for(&f, &l), WAV_OK);
    f = flac(48000, 2, 16, max_frames + 1);
    CHECK_EQ(wav_layout_for(&f, &l), WAV_ERR_TOO_LARGE);
}

static void header(void)
{
    WavLayout l;
    FlacStreamInfo f = flac(48000, 2, 16, 1000);
    uint8_t h[WAV_HEADER_SIZE];

    CHECK_EQ(wav_layout_for(&f, &l), WAV_OK);
    wav_write_header(&l, h);

    CHECK(memcmp(h, "RIFF", 4) == 0);
    CHECK_EQ(le32(h + 4), l.file_size - 8);
    CHECK(memcmp(h + 8, "WAVEfmt ", 8) == 0);
    CHECK_EQ(le32(h + 16), 16);
    CHECK_EQ(le16(h + 20), 1);                  /* PCM */
    CHECK_EQ(le16(h + 22), 2);
    CHECK_EQ(le32(h + 24), 48000);
    CHECK_EQ(le32(h + 28), 48000 * 4);
    CHECK_EQ(le16(h + 32), 4);
    CHECK_EQ(le16(h + 34), 16);
    CHECK(memcmp(h + 36, "data", 4) == 0);
    CHECK_EQ(le32(h + 40), 4000);
}

void test_wav(void)
{
    layout();
    rejected();
    header();
}
