/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - trampoline code for the XMB cover patches (see xmb_cover.c).
 * Pure: addresses come in as parameters, so the code can be checked on the
 * host. Each builder returns the words written, or 0 if `capacity` is too
 * small.
 */
#ifndef XMBFLAC_XMB_TRAMP_H
#define XMBFLAC_XMB_TRAMP_H

#include <stdint.h>

#define XMB_TRACK_TYPE_WAV      6
#define XMB_TRACK_TYPE_WMA      10
#define XMB_SUBTYPE_COVER       7
#define XMB_IMAGE_LOADER_SIZE   312     /* bytes */

/*
 * Folder cover selector. Replaces "li v0,10; beq a2,v0,wma; move a2,sp":
 * jumps to `wma` for type 10, as before; for WAV (type 6) stores the cover
 * slot's size at sp+0 and offset at sp+4; then resumes at `resume` with
 * v0 = 10 and a2 = sp, as the original left them.
 */
uint32_t tramp_folder_cover(uint32_t *code, uint32_t capacity, uint32_t wma, uint32_t resume);

/*
 * Cover resource of the WAV track class, entered from GetResource's jump
 * table (a3 = this, a1 = subtype). For the cover subtype, allocates a
 * loader with `alloc` and starts it with `loader_init` on the cover slot;
 * returns it in v1 (0 otherwise or if out of memory) through `epilogue`.
 */
uint32_t tramp_track_cover(uint32_t *code, uint32_t capacity, uint32_t alloc,
                           uint32_t loader_init, uint32_t epilogue);

#endif /* XMBFLAC_XMB_TRAMP_H */
