/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - MIPS interpreter for the host tests (see mips_sim.h).
 */
#include <string.h>

#include "mips_sim.h"

#define STEP_LIMIT 1000000

void sim_init(MipsSim *s)
{
    memset(s, 0, sizeof(*s));
}

void *sim_ptr(MipsSim *s, uint32_t addr, uint32_t len)
{
    if (addr < SIM_BASE || addr - SIM_BASE > SIM_SIZE || len > SIM_SIZE - (addr - SIM_BASE)) {
        s->error = "memory access out of range";
        return NULL;
    }
    return s->mem + (addr - SIM_BASE);
}

void sim_load(MipsSim *s, uint32_t addr, const uint32_t *words, uint32_t count)
{
    uint8_t *p = sim_ptr(s, addr, count * 4);
    if (p)
        memcpy(p, words, count * 4);
}

static uint32_t load(MipsSim *s, uint32_t addr, uint32_t size)
{
    if (addr % size) {
        s->error = "unaligned load";
        return 0;
    }
    const uint8_t *p = sim_ptr(s, addr, size);
    if (!p)
        return 0;
    uint32_t v = 0;
    for (uint32_t i = size; i-- > 0;)
        v = (v << 8) | p[i];
    return v;
}

static void store(MipsSim *s, uint32_t addr, uint32_t size, uint32_t v)
{
    if (addr % size) {
        s->error = "unaligned store";
        return;
    }
    uint8_t *p = sim_ptr(s, addr, size);
    for (uint32_t i = 0; p && i < size; i++, v >>= 8)
        p[i] = (uint8_t)v;
}

/* Executes the instruction at s->pc. For a taken jump or branch, sets
 * `*jumps` and its `*target`. Returns false on an unknown instruction. */
static bool step(MipsSim *s, uint32_t *target, bool *jumps)
{
    uint32_t insn = load(s, s->pc, 4);
    uint32_t op = insn >> 26, rs = (insn >> 21) & 31, rt = (insn >> 16) & 31;
    uint32_t rd = (insn >> 11) & 31, sa = (insn >> 6) & 31, funct = insn & 63;
    uint32_t imm = insn & 0xFFFF, simm = (uint32_t)(int32_t)(int16_t)imm;
    uint32_t *r = s->r, a = r[rs], b = r[rt];
    uint32_t branch = s->pc + 4 + simm * 4;
    uint32_t w = 0, wreg = 0;           /* register written, 0 = none */

    *jumps = false;
    switch (op) {
    case 0x00:
        switch (funct) {
        case 0x00: wreg = rd; w = b << sa; break;
        case 0x02: wreg = rd; w = b >> sa; break;
        case 0x08: *jumps = true; *target = a; break;
        case 0x09: *jumps = true; *target = a; wreg = rd; w = s->pc + 8; break;
        case 0x10: wreg = rd; w = s->hi; break;
        case 0x12: wreg = rd; w = s->lo; break;
        case 0x19: {
            uint64_t m = (uint64_t)a * b;
            s->lo = (uint32_t)m;
            s->hi = (uint32_t)(m >> 32);
            break;
        }
        case 0x21: wreg = rd; w = a + b; break;
        case 0x23: wreg = rd; w = a - b; break;
        case 0x24: wreg = rd; w = a & b; break;
        case 0x25: wreg = rd; w = a | b; break;
        case 0x26: wreg = rd; w = a ^ b; break;
        case 0x2B: wreg = rd; w = a < b; break;
        default: return false;
        }
        break;
    case 0x01:
        if (rt == 0x11) {                       /* bgezal */
            wreg = 31;
            w = s->pc + 8;
        } else if (rt != 0x01) {                /* bgez */
            return false;
        }
        if ((int32_t)a >= 0) {
            *jumps = true;
            *target = branch;
        }
        break;
    case 0x02: case 0x03:
        *jumps = true;
        *target = ((s->pc + 4) & 0xF0000000u) | ((insn & 0x03FFFFFFu) << 2);
        if (op == 0x03) {
            wreg = 31;
            w = s->pc + 8;
        }
        break;
    case 0x04: if (a == b) { *jumps = true; *target = branch; } break;
    case 0x05: if (a != b) { *jumps = true; *target = branch; } break;
    case 0x09: wreg = rt; w = a + simm; break;
    case 0x0B: wreg = rt; w = a < simm; break;
    case 0x0C: wreg = rt; w = a & imm; break;
    case 0x0D: wreg = rt; w = a | imm; break;
    case 0x0F: wreg = rt; w = imm << 16; break;
    case 0x23: wreg = rt; w = load(s, a + simm, 4); break;
    case 0x25: wreg = rt; w = load(s, a + simm, 2); break;
    case 0x24: wreg = rt; w = load(s, a + simm, 1); break;
    case 0x28: store(s, a + simm, 1, b); break;
    case 0x29: store(s, a + simm, 2, b); break;
    case 0x2B: store(s, a + simm, 4, b); break;
    default: return false;
    }
    if (wreg)
        r[wreg] = w;
    return true;
}

uint32_t sim_call(MipsSim *s, uint32_t addr, const uint32_t args[4])
{
    for (int i = 0; i < 4; i++)
        s->r[4 + i] = args[i];
    s->r[29] = SIM_BASE + SIM_SIZE - 256;
    s->r[31] = SIM_RETURN;
    s->pc = addr;
    s->error = NULL;

    for (int n = 0; n < STEP_LIMIT; n++) {
        uint32_t target, slot_target;
        bool jumps, slot_jumps;
        if (!step(s, &target, &jumps)) {
            s->error = s->error ? s->error : "unknown instruction";
            return 0;
        }
        if (s->error)
            return 0;
        s->pc += 4;
        if (!jumps)
            continue;
        if (!step(s, &slot_target, &slot_jumps) || slot_jumps) {
            s->error = s->error ? s->error : "bad delay slot";
            return 0;
        }
        if (s->error)
            return 0;
        s->pc = target;
        if (target == SIM_RETURN)
            return s->r[2];
    }
    s->error = "step limit";
    return 0;
}
