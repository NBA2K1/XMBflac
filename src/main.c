/*
 * XMBflac - FLAC playback for the PSP XMB music player (ARK-4 VSH plugin).
 *
 * Module entry points. At this stage the plugin only starts the debug logger
 * and records that it was loaded; release builds do nothing at all.
 */
#define LOG_TAG "main"

#include <pspkernel.h>
#include <string.h>

#include "log.h"

/* Both are normally provided by the Makefile. */
#ifndef XMBFLAC_VERSION
#define XMBFLAC_VERSION "unknown"
#endif
#ifndef XMBFLAC_VARIANT
#define XMBFLAC_VARIANT "unknown"
#endif

/* Kernel module, loaded by ARK-4 in the vsh runlevel. */
PSP_MODULE_INFO("XMBflac", PSP_MODULE_KERNEL, 0, 1);

/* module_start's argument is the path the plugin was loaded from. Only trust
 * it if it is NUL-terminated within the size the loader reports. */
static const char *module_path(SceSize args, const void *argp)
{
    if (args == 0 || argp == NULL || memchr(argp, '\0', args) == NULL)
        return NULL;
    return argp;
}

int module_start(SceSize args, void *argp)
{
    const char *path = module_path(args, argp);

    log_init(path);
    LOG_I("XMBflac %s (%s) loaded from %s", XMBFLAC_VERSION, XMBFLAC_VARIANT,
          path ? path : "<unknown>");

    return 0;
}

int module_stop(SceSize args, void *argp)
{
    (void)args;
    (void)argp;

    LOG_I("stopping");
    log_shutdown();
    return 0;
}
