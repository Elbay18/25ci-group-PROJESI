/* logger.c - Olay günlükleme (iş parçacığı güvenli) */
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <time.h>
#include "logger.h"

static pthread_mutex_t log_lock = PTHREAD_MUTEX_INITIALIZER;
static struct timespec start_time;
static FILE *log_file;
static int log_verbose;

static const char *const tags[] = { "SİSTEM", "ÖĞE", "KİLİT", "BEKLE", "DEADLOCK" };

int log_init(const char *path, int verbose)
{
    clock_gettime(CLOCK_MONOTONIC, &start_time);
    log_verbose = verbose;
    log_file = fopen(path, "w");
    if (log_file == NULL) {
        perror(path);
        return -1;
    }
    return 0;
}

void log_close(void)
{
    if (log_file != NULL)
        fclose(log_file);
    log_file = NULL;
}

void log_event(LogCategory cat, const char *fmt, ...)
{
    struct timespec now;
    char msg[256];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    clock_gettime(CLOCK_MONOTONIC, &now);
    long ms = (now.tv_sec - start_time.tv_sec) * 1000L +
              (now.tv_nsec - start_time.tv_nsec) / 1000000L;

    /* Satırların karışmaması için tek kilit altında yazılır */
    pthread_mutex_lock(&log_lock);
    if (log_file != NULL)
        fprintf(log_file, "[%6ld ms] [%s] %s\n", ms, tags[cat], msg);
    if (log_verbose || (cat != LOG_LOCK && cat != LOG_WAIT))
        printf("[%6ld ms] [%s] %s\n", ms, tags[cat], msg);
    pthread_mutex_unlock(&log_lock);
}
