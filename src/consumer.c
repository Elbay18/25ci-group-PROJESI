/* consumer.c - Tüketici iş parçacığı */
#include "consumer.h"
#include "logger.h"
#include "sim.h"
#include "util.h"

void *consumer_main(void *arg)
{
    ThreadArgs *a = arg;
    Buffer *in = &a->buffers[a->cfg->input];
    Item item;

    while (!atomic_load(a->stop)) {
        if (buffer_get(in, &item) != 0)       /* tampon kapandı */
            break;
        log_msg("%s tüketti: %d <- %c", a->cfg->id, item.value, in->name);

        sleep_ms(a->cfg->period_ms);          /* hesaplamayı simüle et */
        a->count++;

        /* Zincirleme tüketici: işlenen veriyi diğer tampona koy */
        if (a->cfg->output != NO_BUFFER) {
            Buffer *out = &a->buffers[a->cfg->output];

            if (buffer_put(out, item.value) != 0)
                break;
            log_msg("%s üretti: %d -> %c", a->cfg->id, item.value, out->name);
        }
    }
    return NULL;
}
