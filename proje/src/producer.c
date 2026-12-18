/* producer.c - Üretici iş parçacığı */
#include "logger.h"
#include "producer.h"
#include "sim.h"
#include "common/utils.h"

void *producer_main(void *arg)
{
    ThreadArgs *a = arg;
    Buffer *out = &a->buffers[a->cfg->output];
    int value = 0;

    while (!atomic_load(a->stop)) {
        sleep_ms(a->cfg->period_ms);          /* üretim aralığı */
        if (atomic_load(a->stop))
            break;

        value++;
        if (buffer_put(out, value, a->cfg->id) != 0)      /* tampon kapandı */
            break;
        a->count++;
        log_event(LOG_ITEM, "%s üretti: %d -> %c", a->cfg->id, value, out->name);
    }
    return NULL;
}
