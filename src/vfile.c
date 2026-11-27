/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - virtual WAV files (see vfile.h).
 *
 * A fixed table of open files, guarded by one kernel semaphore. The XMB
 * keeps at most two fds open per track, plus short-lived ones while
 * listing, so VFILE_MAX leaves plenty of room.
 */
#define LOG_TAG "vfile"

#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <string.h>

#include "flac_meta.h"
#include "kernel_util.h"
#include "log.h"
#include "vfile.h"

#define VFILE_MAX 8
#define FD_FREE   (-1)

typedef struct {
    volatile SceUID fd;             /* backing FLAC fd, or FD_FREE */
    u32 pos;
    WavLayout layout;
    u8 header[WAV_HEADER_SIZE];
} VFile;

static VFile g_files[VFILE_MAX];
static SceUID g_lock = -1;
static const IoFuncs *g_io;

/* ----------------------------------------------------------------- lock */

/* Kernel semaphores reject callers with a user k1, hence the k1 switch. */
static void lock(void)
{
    u32 k1 = k1_enter_kernel();
    sceKernelWaitSema(g_lock, 1, NULL);
    k1_restore(k1);
}

static void unlock(void)
{
    u32 k1 = k1_enter_kernel();
    sceKernelSignalSema(g_lock, 1);
    k1_restore(k1);
}

/* Caller holds the lock. */
static VFile *find(SceUID fd)
{
    for (int i = 0; i < VFILE_MAX; i++)
        if (g_files[i].fd == fd)
            return &g_files[i];
    return NULL;
}

/* --------------------------------------------------------------- probing */

typedef struct {
    const IoFuncs *io;
    SceUID fd;
} FdReader;

/* FlacReadFn over a kernel fd. Requires k1 = 0. */
static int read_at(void *ctx, uint32_t offset, void *buf, uint32_t len)
{
    const FdReader *r = ctx;
    if (r->io->lseek(r->fd, offset, PSP_SEEK_SET) != (SceOff)offset)
        return -1;
    u32 done = 0;
    while (done < len) {
        int n = r->io->read(r->fd, (u8 *)buf + done, len - done);
        if (n <= 0)
            break;
        done += n;
    }
    return (int)done;
}

/* Requires k1 = 0. */
static int probe_fd(SceUID fd, const char *path, WavLayout *layout)
{
    FdReader reader = { g_io, fd };
    FlacStreamInfo info;

    FlacStatus fs = flac_read_streaminfo(read_at, &reader, &info);
    if (fs != FLAC_OK) {
        LOG_D("not a FLAC (%d): %s", fs, path);
        return -1;
    }
    WavStatus ws = wav_layout_for(&info, layout);
    if (ws != WAV_OK) {
        LOG_D("unsupported (%d): %u Hz, %u ch: %s", ws, (unsigned)info.sample_rate,
              (unsigned)info.channels, path);
        return -1;
    }
    return 0;
}

int vfile_probe(const char *flac_path, WavLayout *layout)
{
    u32 k1 = k1_enter_kernel();
    int ret = -1;
    SceUID fd = g_io->open(flac_path, PSP_O_RDONLY, 0);
    if (fd >= 0) {
        ret = probe_fd(fd, flac_path, layout);
        g_io->close(fd);
    }
    k1_restore(k1);
    return ret;
}

/* ------------------------------------------------------------ open files */

int vfile_init(const IoFuncs *io)
{
    g_io = io;
    for (int i = 0; i < VFILE_MAX; i++)
        g_files[i].fd = FD_FREE;
    g_lock = sceKernelCreateSema("xmbflac_vfile", 0, 1, 1, NULL);
    return g_lock < 0 ? g_lock : 0;
}

SceUID vfile_open(const char *flac_path)
{
    u32 k1 = k1_enter_kernel();
    WavLayout layout;

    SceUID fd = g_io->open(flac_path, PSP_O_RDONLY, 0);
    if (fd < 0)
        goto out;
    if (probe_fd(fd, flac_path, &layout) != 0) {
        g_io->close(fd);
        fd = SCE_ERROR_ERRNO_ENOENT;
        goto out;
    }

    lock();
    VFile *v = find(FD_FREE);
    if (v) {
        v->pos = 0;
        v->layout = layout;
        wav_write_header(&layout, v->header);
        v->fd = fd;                     /* last: publishes the slot */
    }
    unlock();

    if (!v) {
        LOG_W("too many open files, refusing %s", flac_path);
        g_io->close(fd);
        fd = SCE_ERROR_ERRNO_EMFILE;
        goto out;
    }
    LOG_I("open fd %08X: %u Hz, %u ch, %u s: %s", (unsigned)fd, (unsigned)layout.sample_rate,
          (unsigned)layout.channels, (unsigned)(layout.frames / layout.sample_rate), flac_path);

out:
    k1_restore(k1);
    return fd;
}

bool vfile_owns(SceUID fd)
{
    if (fd < 0)
        return false;
    for (int i = 0; i < VFILE_MAX; i++)
        if (g_files[i].fd == fd)
            return true;
    return false;
}

/* Header bytes, then silence until the end of the file. */
int vfile_read(SceUID fd, void *buf, u32 len)
{
    lock();
    VFile *v = find(fd);
    if (!v) {
        unlock();
        return SCE_KERNEL_ERROR_BADF;
    }

    u32 size = v->layout.file_size;
    u32 pos = v->pos;
    u32 n = pos < size ? size - pos : 0;
    if (n > len)
        n = len;

    u8 *out = buf;
    u32 head = 0;
    if (pos < WAV_HEADER_SIZE) {
        head = WAV_HEADER_SIZE - pos;
        if (head > n)
            head = n;
        memcpy(out, v->header + pos, head);
    }
    memset(out + head, 0, n - head);
    v->pos = pos + n;

    unlock();
    return (int)n;
}

SceOff vfile_lseek(SceUID fd, SceOff offset, int whence)
{
    lock();
    VFile *v = find(fd);
    if (!v) {
        unlock();
        return (s32)SCE_KERNEL_ERROR_BADF;
    }

    SceOff base;
    switch (whence) {
    case PSP_SEEK_SET: base = 0; break;
    case PSP_SEEK_CUR: base = v->pos; break;
    case PSP_SEEK_END: base = v->layout.file_size; break;
    default: base = -1; break;
    }
    SceOff target = base + offset;
    SceOff ret;
    if (base < 0 || target < 0 || target > 0xFFFFFFFFLL) {
        ret = (s32)SCE_ERROR_ERRNO_EINVAL;
    } else {
        v->pos = (u32)target;
        ret = target;
    }

    unlock();
    return ret;
}

int vfile_close(SceUID fd)
{
    lock();
    VFile *v = find(fd);
    if (v)
        v->fd = FD_FREE;                /* freed before the fd can be reused */
    unlock();
    if (!v)
        return SCE_KERNEL_ERROR_BADF;

    u32 k1 = k1_enter_kernel();
    int ret = g_io->close(fd);
    k1_restore(k1);
    LOG_D("close fd %08X", (unsigned)fd);
    return ret;
}
