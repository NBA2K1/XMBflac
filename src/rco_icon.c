/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - the FLAC codec icon in the XMB's resource file (see rco_icon.h).
 */
#include <string.h>

#include "rco_icon.h"

bool rco_icon_is_path(const char *path)
{
    const char *want = RCO_ICON_PATH;
    for (; *want; path++, want++) {
        char c = *path;
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (c != *want)
            return false;
    }
    return *path == '\0';
}

uint32_t rco_icon_crc32(const uint8_t *data, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    while (len--) {
        crc ^= *data++;
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

void rco_icon_apply(uint64_t pos, uint8_t *buf, uint32_t len)
{
    uint64_t from = pos > RCO_ICON_SLOT_OFFSET ? pos : RCO_ICON_SLOT_OFFSET;
    uint64_t to = pos + len;
    if (to > RCO_ICON_SLOT_OFFSET + RCO_ICON_SLOT_SIZE)
        to = RCO_ICON_SLOT_OFFSET + RCO_ICON_SLOT_SIZE;
    if (from < to)
        memcpy(buf + (from - pos), rco_icon_data + (from - RCO_ICON_SLOT_OFFSET),
               (size_t)(to - from));
}
