/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - a small MIPS interpreter for the host tests, to run the XMB
 * trampolines (xmb_tramp.c) instead of only comparing their words. It
 * knows the integer instructions the trampolines and their test doubles
 * use, with branch delay slots; anything else stops it with an error.
 */
#ifndef XMBFLAC_MIPS_SIM_H
#define XMBFLAC_MIPS_SIM_H

#include <stdbool.h>
#include <stdint.h>

#define SIM_BASE    0x08800000u     /* like PSP user memory */
#define SIM_SIZE    0x00100000u
#define SIM_RETURN  0x0FFFFFF0u     /* ra sentinel: the call is over */

typedef struct {
    uint32_t r[32], hi, lo, pc;
    uint8_t mem[SIM_SIZE];
    const char *error;              /* set when execution stopped badly */
} MipsSim;

void sim_init(MipsSim *s);

/* Host pointer for a simulated address range; NULL (and an error) if it
 * falls outside memory. */
void *sim_ptr(MipsSim *s, uint32_t addr, uint32_t len);

/* Copies `words` into memory at `addr`. */
void sim_load(MipsSim *s, uint32_t addr, const uint32_t *words, uint32_t count);

/* Calls the function at `addr` with a0..a3 = args and sp near the top of
 * memory, until it returns. Returns v0; check s->error. */
uint32_t sim_call(MipsSim *s, uint32_t addr, const uint32_t args[4]);

#endif /* XMBFLAC_MIPS_SIM_H */
