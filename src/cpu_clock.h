/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - a CPU clock floor while FLAC is being decoded.
 *
 * Callers serialise the calls (vfile's lock) and run with k1 = 0.
 */
#ifndef XMBFLAC_CPU_CLOCK_H
#define XMBFLAC_CPU_CLOCK_H

#define CPU_CLOCK_FLOOR_MHZ 133

/*
 * Raises the clock to the floor if it is below. Cheap when it is not: call
 * it often (vfile does before each decoding step), since the screen may
 * turn off at any moment. If raising fails or does not take, it is not
 * tried again until cpu_clock_release.
 */
void cpu_clock_hold(void);

/* Playback is over: puts back the clock the system had set, unless the
 * system has set another one since. */
void cpu_clock_release(void);

/* The current CPU clock in MHz, for logging. */
int cpu_clock_mhz(void);

#endif /* XMBFLAC_CPU_CLOCK_H */
