/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - tests for mips.h and the XMB trampolines (xmb_tramp.c).
 */
#include "mips.h"
#include "test.h"
#include "wav.h"
#include "xmb_tramp.h"

/* Encodings checked against the research branch's hand-written hex. */
static void encoder(void)
{
    CHECK_EQ(ADDIU(R_SP, R_SP, -16), 0x27BDFFF0);
    CHECK_EQ(SW(R_S0, 0, R_SP), 0xAFB00000);
    CHECK_EQ(SW(R_RA, 8, R_SP), 0xAFBF0008);
    CHECK_EQ(LW(R_A2, 36, R_S0), 0x8E060024);
    CHECK_EQ(LI(R_V0, 720), 0x240202D0);
    CHECK_EQ(SW(R_V0, 0, R_A1), 0xACA20000);
    CHECK_EQ(MOVE(R_A2, R_SP), 0x03A03021);
    CHECK_EQ(MOVE(R_V1, R_ZERO), 0x00001821);
    CHECK_EQ(JR(R_RA), 0x03E00008);
    CHECK_EQ(LUI(R_T0, 0x28), 0x3C080028);
    CHECK_EQ(ORI(R_T0, R_T0, 0x1234), 0x35081234);
    CHECK_EQ(BEQZ(R_A2, 4), 0x10C00004);
    CHECK_EQ(J(0x0A1DB568), 0x0A876D5A);
    CHECK_EQ(JAL(0x0A1E6E90), 0x0E879BA4);

    CHECK_EQ(mips_branch_target(0x1000, BNE(R_A1, R_V0, -2)), 0x1000 + 4 - 8);
    CHECK_EQ(mips_jump_target(0x0A000000, J(0x0A1DB568)), 0x0A1DB568);
    CHECK(mips_can_jump(0x09F00000, 0x0A1DB568));
    CHECK(!mips_can_jump(0x88000000, 0x0A1DB568));
}

static void labels(void)
{
    uint32_t code[8];
    MipsAsm a;
    mips_init(&a, code, 8);
    uint32_t b = mips_emit(&a, BEQZ(R_A0, 0));
    mips_emit(&a, NOP);
    mips_emit(&a, NOP);
    mips_bind(&a, b);
    mips_emit(&a, NOP);
    CHECK_EQ(code[b], BEQZ(R_A0, 2));           /* from the delay slot */
    CHECK(!a.overflow);

    mips_init(&a, code, 1);
    mips_emit(&a, NOP);
    mips_emit(&a, NOP);
    CHECK(a.overflow);
}

/* music_browser where the research dump had it. */
#define BASE 0x0A1BCD00u

static void folder(void)
{
    const uint32_t wma = BASE + 0x2128C, resume = BASE + 0x210D0, at = 0x09F00000;
    uint32_t code[32];
    uint32_t n = tramp_folder_cover(code, 32, wma, resume);
    const uint32_t expect[] = {
        LI(R_V0, 10), BNE(R_A2, R_V0, 4), NOP, MOVE(R_A2, R_SP), J(wma), NOP,
        LI(R_V0, 6), BNE(R_A2, R_V0, 6), NOP,
        LUI(R_V0, WAV_COVER_SLOT >> 16), ORI(R_V0, R_V0, WAV_COVER_SLOT & 0xFFFF),
        SW(R_V0, 0, R_SP), LI(R_V0, WAV_COVER_OFFSET), SW(R_V0, 4, R_SP),
        LI(R_V0, 10), J(resume), MOVE(R_A2, R_SP),
    };
    CHECK_EQ(n, sizeof(expect) / 4);
    for (uint32_t i = 0; i < n && i < sizeof(expect) / 4; i++)
        CHECK_EQ(code[i], expect[i]);

    /* The branches land on "li v0,6" and on the common exit. */
    CHECK_EQ(mips_branch_target(at + 4, code[1]), at + 6 * 4);
    CHECK_EQ(mips_branch_target(at + 7 * 4, code[7]), at + 14 * 4);
    CHECK_EQ(tramp_folder_cover(code, 10, wma, resume), 0);
}

/* The research branch's tested trampoline, plus the out-of-memory check
 * at word 10. */
static void track(void)
{
    const uint32_t alloc = BASE + 0x2A190, loader = BASE + 0x29C90, epilogue = BASE + 0x1E868;
    uint32_t code[48];
    uint32_t n = tramp_track_cover(code, 48, alloc, loader, epilogue);
    const uint32_t expect[] = {
        0x24020007, BNE(R_A1, R_V0, 33), 0x00001821,
        0x27BDFFF0, 0xAFB00000, 0xAFB10004, 0xAFBF0008, 0x00E08021,
        JAL(alloc), 0x24040138,
        BEQZ(R_V0, 17), 0x00408821,
        0x8E060024, 0x10C00004, 0x00000000, 0x8CC5000C, 0x10000003, 0x00000000,
        0x8E05001C, 0x26060010, 0x8CC60004,
        LI(R_A3, WAV_COVER_OFFSET), LUI(R_T0, WAV_COVER_SLOT >> 16),
        ORI(R_T0, R_T0, WAV_COVER_SLOT & 0xFFFF), 0x02202021, 0x00004821,
        JAL(loader), 0x00005021,
        0x02201821, 0x8FB00000, 0x8FB10004, 0x8FBF0008, 0x27BD0010, J(epilogue), 0x00000000,
        J(epilogue), 0x00000000,
    };
    CHECK_EQ(n, sizeof(expect) / 4);
    for (uint32_t i = 0; i < n && i < sizeof(expect) / 4; i++)
        CHECK_EQ(code[i], expect[i]);
    CHECK_EQ(tramp_track_cover(code, 20, alloc, loader, epilogue), 0);
}

void test_xmb(void)
{
    encoder();
    labels();
    folder();
    track();
}
