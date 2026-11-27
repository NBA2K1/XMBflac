/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * XMBflac - debug logger.
 *
 * Only built with XMBFLAC_DEBUG. In release builds the LOG_* macros expand to
 * nothing and their arguments are not evaluated.
 *
 * Line format: "[seconds.micros] L tag: message", where L is E/W/I/D. Lines
 * that are too long are cut and end in '~'.
 *
 * The macros never block or do file I/O, so they are safe in I/O hooks. Lines
 * are buffered and written to the file periodically; if the buffer fills up,
 * lines are dropped and the count is logged.
 *
 * Define LOG_TAG before including this header to label a file's lines.
 */
#ifndef XMBFLAC_LOG_H
#define XMBFLAC_LOG_H

#ifndef LOG_TAG
#define LOG_TAG "xmbflac"
#endif

typedef enum {
    LOG_LEVEL_ERROR = 0,
    LOG_LEVEL_WARN,
    LOG_LEVEL_INFO,
    LOG_LEVEL_DEBUG,
} LogLevel;

#ifdef XMBFLAC_DEBUG

/*
 * Starts the logger. module_path (may be NULL) is the plugin's own path, from
 * module_start; the log goes to the root of that device, e.g.
 * "ef0:/xmbflac_log.txt" on a PSP Go. Defaults to ms0:.
 */
void log_init(const char *module_path);

/* Flushes pending lines and stops the writer thread. */
void log_shutdown(void);

/* Use the LOG_* macros instead. */
void log_write(LogLevel level, const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

#define LOG_E(...) log_write(LOG_LEVEL_ERROR, LOG_TAG, __VA_ARGS__)
#define LOG_W(...) log_write(LOG_LEVEL_WARN, LOG_TAG, __VA_ARGS__)
#define LOG_I(...) log_write(LOG_LEVEL_INFO, LOG_TAG, __VA_ARGS__)
#define LOG_D(...) log_write(LOG_LEVEL_DEBUG, LOG_TAG, __VA_ARGS__)

#else /* !XMBFLAC_DEBUG */

static inline void log_init(const char *module_path)
{
    (void)module_path;
}

static inline void log_shutdown(void) {}

/* The arguments are compiled but never evaluated: they still count as used
 * and keep their format checking. */
static inline __attribute__((format(printf, 1, 2))) void log_discard(const char *fmt, ...)
{
    (void)fmt;
}

#define LOG_DISCARD(...) do { if (0) log_discard(__VA_ARGS__); } while (0)
#define LOG_E(...) LOG_DISCARD(__VA_ARGS__)
#define LOG_W(...) LOG_DISCARD(__VA_ARGS__)
#define LOG_I(...) LOG_DISCARD(__VA_ARGS__)
#define LOG_D(...) LOG_DISCARD(__VA_ARGS__)

#endif /* XMBFLAC_DEBUG */

#endif /* XMBFLAC_LOG_H */
