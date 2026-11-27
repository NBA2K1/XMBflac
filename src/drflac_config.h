/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - dr_flac configuration. Include this instead of dr_flac.h: the
 * implementation and its users must agree on these, since some of them
 * (DR_FLAC_BUFFER_SIZE) change the size of dr_flac's structures.
 *
 * No stdio, Ogg or SIMD; no default allocator (callbacks are always passed
 * in). CRC checks stay on: they cost about a third more decoding time, but
 * without them dr_flac has no binary search and seeks by decoding from the
 * start of the file, and corrupt frames would play as noise.
 */
#ifndef XMBFLAC_DRFLAC_CONFIG_H
#define XMBFLAC_DRFLAC_CONFIG_H

#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_SIMD
#define DR_FLAC_NO_WCHAR
#define DR_FLAC_BUFFER_SIZE 8192    /* read size, bytes */

#include <dr_flac.h>

#endif /* XMBFLAC_DRFLAC_CONFIG_H */
