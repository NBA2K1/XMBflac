/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - the FLAC codec icon, delivered through the XMB's own resource
 * file. Pure code; the I/O hooks apply it.
 *
 * The XMB gets its codec icons by name from music_browser_plugin.rco, and
 * there is no FLAC one. That file has an image nothing uses,
 * music_tex_arrow_shadow: as the XMB reads the file, its compressed bytes
 * are replaced with the FLAC icon (tools/flac_icon.py), which fits in the
 * same space. Nothing is written to flash0, and the replacement only
 * happens if the file and those bytes are exactly the expected ones.
 */
#ifndef XMBFLAC_RCO_ICON_H
#define XMBFLAC_RCO_ICON_H

#include <stdbool.h>
#include <stdint.h>

#define RCO_ICON_PATH           "flash0:/vsh/resource/music_browser_plugin.rco"
#define RCO_ICON_TEXTURE        "music_tex_arrow_shadow"
#define RCO_ICON_FILE_SIZE      56828       /* 6.60/6.61 */
#define RCO_ICON_SLOT_OFFSET    0xDBACu     /* the image's compressed data */
#define RCO_ICON_SLOT_SIZE      352u
#define RCO_ICON_SLOT_CRC       0x44E47123u /* of the original bytes */

/* The replacement (flac_icon_data.c, generated). */
extern const uint8_t rco_icon_data[RCO_ICON_SLOT_SIZE];

/* Whether `path` names the resource file, in any case. */
bool rco_icon_is_path(const char *path);

/* CRC-32 (IEEE), to check the original bytes. */
uint32_t rco_icon_crc32(const uint8_t *data, uint32_t len);

/* Puts the icon into `buf`, which holds `len` bytes of the file read from
 * offset `pos`, where they overlap the slot. */
void rco_icon_apply(uint64_t pos, uint8_t *buf, uint32_t len);

#endif /* XMBFLAC_RCO_ICON_H */
