/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - CPU clock floor (see cpu_clock.h).
 *
 * scePowerSetClockFrequency takes PLL, CPU and bus clocks; the CPU may not
 * The system's screen-off clock is 36 MHz with a 37 MHz bus, so a 74 MHz PLL:
 * the PLL is put back as twice the bus. A clock of 133 MHz reads back as 132.
 */
#define LOG_TAG "clock"

#include <psppower.h>
#include <stdbool.h>

#include "cpu_clock.h"
#include "log.h"

#define FLOOR_BUS_MHZ (CPU_CLOCK_FLOOR_MHZ / 2)

static enum {
    CLOCK_SYSTEM,           /* the system's clock, untouched */
    CLOCK_RAISED,           /* ours: restore_* hold the system's */
    CLOCK_GAVE_UP,          /* raising failed: not tried until release */
} g_state;

static int g_restore_cpu, g_restore_bus;
static int g_raised_mhz;    /* what the system reports after raising */

static bool at_floor(int mhz)
{
    return mhz >= CPU_CLOCK_FLOOR_MHZ - 1;
}

void cpu_clock_hold(void)
{
    if (g_state == CLOCK_GAVE_UP)
        return;
    int cpu = scePowerGetCpuClockFrequencyInt();
    if (at_floor(cpu))
        return;

    /* Below the floor: the first time, or the system lowered it again
     * (the screen turned off once more). Either way, its clock is this. */
    int bus = scePowerGetBusClockFrequencyInt();
    int ret = scePowerSetClockFrequency(CPU_CLOCK_FLOOR_MHZ, CPU_CLOCK_FLOOR_MHZ, FLOOR_BUS_MHZ);
    int now = scePowerGetCpuClockFrequencyInt();
    if (ret < 0 || !at_floor(now)) {
        LOG_W("cannot raise the CPU from %d MHz (%08X, now %d MHz): giving up", cpu,
              (unsigned)ret, now);
        g_state = CLOCK_GAVE_UP;
        return;
    }
    LOG_I("CPU raised from %d/%d MHz to %d/%d MHz", cpu, bus, now,
          scePowerGetBusClockFrequencyInt());
    g_restore_cpu = cpu;
    g_restore_bus = bus;
    g_raised_mhz = now;
    g_state = CLOCK_RAISED;
}

void cpu_clock_release(void)
{
    if (g_state == CLOCK_RAISED) {
        int cpu = scePowerGetCpuClockFrequencyInt();
        if (cpu == g_raised_mhz) {
            int ret = scePowerSetClockFrequency(g_restore_bus * 2, g_restore_cpu, g_restore_bus);
            if (ret < 0)
                LOG_W("cannot restore the CPU to %d/%d MHz: %08X", g_restore_cpu,
                      g_restore_bus, (unsigned)ret);
            else
                LOG_I("CPU restored to %d/%d MHz", g_restore_cpu, g_restore_bus);
        } else {
            LOG_D("CPU at %d MHz, set by the system: left as is", cpu);
        }
    }
    g_state = CLOCK_SYSTEM;
}

int cpu_clock_mhz(void)
{
    return scePowerGetCpuClockFrequencyInt();
}
