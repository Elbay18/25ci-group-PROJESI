/* utils.c - Yardımcı fonksiyonlar */
#include <errno.h>
#include <time.h>
#include "utils.h"

void sleep_ms(int ms)
{
    struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L };

    /* Sinyalle kesilirse kalan süre kadar tekrar uyu */
    while (nanosleep(&ts, &ts) == -1 && errno == EINTR)
        ;
}
