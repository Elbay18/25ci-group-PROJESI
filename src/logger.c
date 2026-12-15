/* logger.c - Olay günlükleme (iş parçacığı güvenli) */
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <time.h>
#include "logger.h"

static pthread_mutex_t log_lock = PTHREAD_MUTEX_INITIALIZER;
static struct timespec start_time;

void log_init(void)
{
    clock_gettime(CLOCK_MONOTONIC, &start_time);
}

void log_msg(const char *fmt, ...)
{
    struct timespec now;
    va_list ap;

    clock_gettime(CLOCK_MONOTONIC, &now);
    long ms = (now.tv_sec - start_time.tv_sec) * 1000L +
              (now.tv_nsec - start_time.tv_nsec) / 1000000L;

    /* Satırların birbirine karışmaması için tek kilit altında yazılır */
    pthread_mutex_lock(&log_lock);
    printf("[%6ld ms] ", ms);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
    pthread_mutex_unlock(&log_lock);
}
