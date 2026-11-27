/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - trampolines for the XMB cover patches (see xmb_tramp.h).
 */
#include "mips.h"
#include "wav.h"
#include "xmb_tramp.h"

uint32_t tramp_folder_cover(uint32_t *code, uint32_t capacity, uint32_t wma, uint32_t resume)
{
    MipsAsm a;
    mips_init(&a, code, capacity);

    /* WMA: exactly what the original did. */
    mips_emit(&a, LI(R_V0, XMB_TRACK_TYPE_WMA));
    uint32_t not_wma = mips_emit(&a, BNE(R_A2, R_V0, 0));
    mips_emit(&a, NOP);
    mips_emit(&a, MOVE(R_A2, R_SP));
    mips_emit(&a, J(wma));
    mips_emit(&a, NOP);

    /* WAV: announce the cover slot, sp+0 = size and sp+4 = offset. */
    mips_bind(&a, not_wma);
    mips_emit(&a, LI(R_V0, XMB_TRACK_TYPE_WAV));
    uint32_t not_wav = mips_emit(&a, BNE(R_A2, R_V0, 0));
    mips_emit(&a, NOP);
    mips_emit(&a, LUI(R_V0, WAV_COVER_SLOT >> 16));
    mips_emit(&a, ORI(R_V0, R_V0, WAV_COVER_SLOT & 0xFFFF));
    mips_emit(&a, SW(R_V0, 0, R_SP));
    mips_emit(&a, LI(R_V0, WAV_COVER_OFFSET));
    mips_emit(&a, SW(R_V0, 4, R_SP));

    /* Everything else: back to the original path, registers as it left
     * them (v0 = 10, a2 = sp). */
    mips_bind(&a, not_wav);
    mips_emit(&a, LI(R_V0, XMB_TRACK_TYPE_WMA));
    mips_emit(&a, J(resume));
    mips_emit(&a, MOVE(R_A2, R_SP));


    return a.overflow ? 0 : a.count;
}

uint32_t tramp_track_cover(uint32_t *code, uint32_t capacity, uint32_t alloc,
                           uint32_t loader_init, uint32_t epilogue)
{
    MipsAsm a;
    mips_init(&a, code, capacity);

    /* Only the cover subtype; v1 = 0 is "no resource". */
    mips_emit(&a, LI(R_V0, XMB_SUBTYPE_COVER));
    uint32_t other = mips_emit(&a, BNE(R_A1, R_V0, 0));
    mips_emit(&a, MOVE(R_V1, R_ZERO));

    mips_emit(&a, ADDIU(R_SP, R_SP, -16));
    mips_emit(&a, SW(R_S0, 0, R_SP));
    mips_emit(&a, SW(R_S1, 4, R_SP));
    mips_emit(&a, SW(R_RA, 8, R_SP));
    mips_emit(&a, MOVE(R_S0, R_A3));                    /* this */

    mips_emit(&a, JAL(alloc));
    mips_emit(&a, LI(R_A0, XMB_IMAGE_LOADER_SIZE));
    uint32_t no_memory = mips_emit(&a, BEQZ(R_V0, 0));
    mips_emit(&a, MOVE(R_S1, R_V0));                    /* loader (0 if none) */

    /* Stream and path, as the MP3 case finds them. */
    mips_emit(&a, LW(R_A2, 36, R_S0));
    uint32_t no_stream = mips_emit(&a, BEQZ(R_A2, 0));
    mips_emit(&a, NOP);
    mips_emit(&a, LW(R_A1, 12, R_A2));
    uint32_t have_stream = mips_emit(&a, BEQZ(R_ZERO, 0));   /* always */
    mips_emit(&a, NOP);
    mips_bind(&a, no_stream);
    mips_emit(&a, LW(R_A1, 28, R_S0));
    mips_emit(&a, ADDIU(R_A2, R_S0, 16));
    mips_bind(&a, have_stream);
    mips_emit(&a, LW(R_A2, 4, R_A2));                   /* path */

    /* loader_init(loader, stream, path, offset, size, 0, 0) */
    mips_emit(&a, LI(R_A3, WAV_COVER_OFFSET));
    mips_emit(&a, LUI(R_T0, WAV_COVER_SLOT >> 16));
    mips_emit(&a, ORI(R_T0, R_T0, WAV_COVER_SLOT & 0xFFFF));
    mips_emit(&a, MOVE(R_A0, R_S1));
    mips_emit(&a, MOVE(R_T1, R_ZERO));
    mips_emit(&a, JAL(loader_init));
    mips_emit(&a, MOVE(R_T2, R_ZERO));

    mips_bind(&a, no_memory);
    mips_emit(&a, MOVE(R_V1, R_S1));                    /* the resource */
    mips_emit(&a, LW(R_S0, 0, R_SP));
    mips_emit(&a, LW(R_S1, 4, R_SP));
    mips_emit(&a, LW(R_RA, 8, R_SP));
    mips_emit(&a, ADDIU(R_SP, R_SP, 16));
    mips_emit(&a, J(epilogue));
    mips_emit(&a, NOP);

    mips_bind(&a, other);
    mips_emit(&a, J(epilogue));
    mips_emit(&a, NOP);


    return a.overflow ? 0 : a.count;
}
