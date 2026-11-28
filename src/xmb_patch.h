/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - patching XMB modules as they load.
 *
 * The XMB's modules run in user mode and are loaded at varying addresses,
 * so patches are applied from ARK-4's module start handler, relative to
 * each module's text_addr, every time the module is loaded.
 *
 * Patches come in features (a set of sites that only make sense together).
 * A feature first checks every original instruction it relies on, and only
 * if all of them match does it write anything: on another firmware, a
 * mismatch leaves the XMB untouched instead of crashing it.
 */
#ifndef XMBFLAC_XMB_PATCH_H
#define XMBFLAC_XMB_PATCH_H

#include <psploadcore.h>
#include <psptypes.h>
#include <stdbool.h>

#define XMB_CONTENT_BROWSER "content_browser_module"
#define XMB_MUSIC_BROWSER   "music_browser_module"

/* An instruction (or data word) a feature expects at text_addr + offset. */
typedef struct {
    u32 offset;
    u32 value;
} PatchWord;

/* Whether every word matches. Logs the first mismatch under `feature`. */
bool patch_expect(const SceModule *mod, const char *feature, const PatchWord *words,
                  u32 count);

/* Reads / writes the word at text_addr + offset. */
u32 patch_read(const SceModule *mod, u32 offset);
void patch_write(const SceModule *mod, u32 offset, u32 value);

/*
 * Space for `words` instructions of trampoline code, in user memory (the
 * XMB runs in user mode). All of it belongs to music_browser, and is reused
 * every time it loads again. NULL if exhausted.
 */
u32 *patch_code_alloc(u32 words);
void patch_code_reset(void);

/* Makes patched and trampoline code visible to instruction fetch. */
void patch_commit(void);

/* Hooks ARK-4's module start handler. Returns 0 or a negative error. */
int xmb_patch_install(void);

#endif /* XMBFLAC_XMB_PATCH_H */
