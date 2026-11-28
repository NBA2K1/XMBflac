/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - the set of virtual WAV names that are FLAC files, for the XMB
 * patches that label them (xmb_codec.c). Pure code.
 *
 * The XMB code that draws a track only knows its file name, in UTF-16.
 * The kernel side adds every FLAC it lists, by key; the trampolines look a
 * name up without calling into the kernel. The table is a cache: 2-way
 * sets, a collision forgets the oldest name (that track then shows as PCM).
 *
 * key: FNV-1a over the name's UTF-16 code units, ASCII letters lowered,
 * at most FLAC_NAME_MAX units; 0 is never a key (empty slot).
 */
#ifndef XMBFLAC_FLAC_NAMES_H
#define XMBFLAC_FLAC_NAMES_H

#include <stdbool.h>
#include <stdint.h>

#define FLAC_NAMES_SETS     512
#define FLAC_NAMES_WORDS    (FLAC_NAMES_SETS * 2)
#define FLAC_NAME_MAX       256     /* UTF-16 units; longer names never match */

#define FLAC_NAME_FNV_BASIS 0x811C9DC5u
#define FLAC_NAME_FNV_PRIME 0x01000193u

/* Key of a UTF-8 name, as the trampolines compute it from UTF-16; 0 if it
 * is too long or not valid UTF-8. */
uint32_t flac_name_key(const char *utf8);

/* Key of a NUL-terminated UTF-16 name; 0 if too long. The reference for
 * the trampoline code. */
uint32_t flac_name_key16(const uint16_t *name);

void flac_names_add(uint32_t *table, uint32_t key);
bool flac_names_has(const uint32_t *table, uint32_t key);

#endif /* XMBFLAC_FLAC_NAMES_H */
