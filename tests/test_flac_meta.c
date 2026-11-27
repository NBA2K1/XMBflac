/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - tests for flac_meta.c.
 */
#include "flac_fixture.h"
#include "flac_meta.h"
#include "test.h"

static void plain(void)
{
    FlacFixture f;
    FlacStreamInfo info;
    fixture_build(&f, 44100, 2, 16, 10584000, 0, 0);

    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_OK);
    CHECK_EQ(info.sample_rate, 44100);
    CHECK_EQ(info.channels, 2);
    CHECK_EQ(info.bits_per_sample, 16);
    CHECK_EQ(info.total_samples, 10584000);
    CHECK_EQ(info.stream_offset, 0);
    CHECK_EQ(f.reads, 1);
}

static void extreme_fields(void)
{
    FlacFixture f;
    FlacStreamInfo info;

    /* Every bit of every field set: 20-bit rate, 8 channels, 32 bits,
     * 36-bit sample count. */
    fixture_build(&f, 0xFFFFF, 8, 32, 0xFFFFFFFFFULL, 0, 0);
    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_OK);
    CHECK_EQ(info.sample_rate, 0xFFFFF);
    CHECK_EQ(info.channels, 8);
    CHECK_EQ(info.bits_per_sample, 32);
    CHECK_EQ(info.total_samples, 0xFFFFFFFFFULL);

    fixture_build(&f, 96000, 1, 24, 0, 0, 0);
    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_OK);
    CHECK_EQ(info.sample_rate, 96000);
    CHECK_EQ(info.channels, 1);
    CHECK_EQ(info.bits_per_sample, 24);
    CHECK_EQ(info.total_samples, 0);
}

static void id3v2(void)
{
    FlacFixture f;
    FlacStreamInfo info;

    fixture_build(&f, 48000, 2, 16, 1000, 300, 0);
    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_OK);
    CHECK_EQ(info.stream_offset, 310);
    CHECK_EQ(info.sample_rate, 48000);
    CHECK_EQ(f.reads, 2);

    fixture_build(&f, 48000, 2, 16, 1000, 300, 1);
    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_OK);
    CHECK_EQ(info.stream_offset, 320);
}

static void invalid(void)
{
    FlacFixture f;
    FlacStreamInfo info;

    fixture_build(&f, 44100, 2, 16, 1000, 0, 0);
    memcpy(f.data, "RIFF", 4);
    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_ERR_NOT_FLAC);

    fixture_build(&f, 44100, 2, 16, 1000, 0, 0);
    f.data[4] = 0x84;                           /* first block is not STREAMINFO */
    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_ERR_BAD_STREAMINFO);

    fixture_build(&f, 44100, 2, 16, 1000, 0, 0);
    f.data[7] = 33;                             /* wrong STREAMINFO length */
    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_ERR_BAD_STREAMINFO);

    fixture_build(&f, 0, 2, 16, 1000, 0, 0);    /* sample rate 0 */
    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_ERR_BAD_STREAMINFO);

    fixture_build(&f, 44100, 2, 16, 1000, 0, 0);
    f.size = 41;                                /* truncated */
    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_ERR_IO);

    fixture_build(&f, 44100, 2, 16, 1000, 300, 0);
    f.data[6] = 0x80;                           /* ID3 size not synchsafe */
    CHECK_EQ(flac_read_streaminfo(fixture_read, &f, &info), FLAC_ERR_NOT_FLAC);
}

void test_flac_meta(void)
{
    plain();
    extreme_fields();
    id3v2();
    invalid();
}
