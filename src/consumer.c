/* consumer.c - Tüketici iş parçacığı */
#include <stdlib.h>
#include "consumer.h"
#include "logger.h"
#include "sim.h"
#include "common/utils.h"

/* İç içe kilit modu: giriş ve çıkış tamponlarını aynı anda kilitleyerek taşır.
 * A>Cx>B ile B>Cy>A tüketicileri kilitleri zıt sırada aldığı için kilitlenme olur. */
static void consume_nested(ThreadArgs *a)
{
    Buffer *in = &a->buffers[a->cfg->input];
    Buffer *out = &a->buffers[a->cfg->output];
    int backoff = 10 + (atoi(a->cfg->id + 1) * 7) % 40;  /* kimliğe bağlı bekleme */
    int value;

    while (!atomic_load(a->stop)) {
        int rc = buffer_transfer(in, out, a->cfg->id, NESTED_HOLD_MS, &value);

        if (rc == TR_CLOSED)
            break;
        if (rc != TR_OK) {
            if (rc == TR_ABORTED)
                log_event(LOG_DEADLOCK, "%s kurban oldu, kilitlerini bıraktı, yeniden deneyecek",
                          a->cfg->id);
            sleep_ms(backoff);   /* aynı anda yeniden çakışmamak için kısa bekleme */
            continue;
        }
        log_event(LOG_ITEM, "%s tüketti: %d <- %c, üretti -> %c",
                  a->cfg->id, value, in->name, out->name);
        sleep_ms(a->cfg->period_ms);          /* hesaplamayı simüle et */
        a->count++;
    }
}

void *consumer_main(void *arg)
{
    ThreadArgs *a = arg;
    Buffer *in = &a->buffers[a->cfg->input];
    Item item;

    /* Giriş ve çıkış aynı tampon ise iç içe kilit kendini kilitlerdi, kullanılmaz */
    if (a->nested_locks && a->cfg->output != NO_BUFFER &&
        a->cfg->output != a->cfg->input) {
        consume_nested(a);
        return NULL;
    }

    while (!atomic_load(a->stop)) {
        if (buffer_get(in, &item, a->cfg->id) != 0)   /* tampon kapandı */
            break;
        log_event(LOG_ITEM, "%s tüketti: %d <- %c", a->cfg->id, item.value, in->name);

        sleep_ms(a->cfg->period_ms);          /* hesaplamayı simüle et */
        a->count++;

        /* Zincirleme tüketici: işlenen veriyi diğer tampona koy */
        if (a->cfg->output != NO_BUFFER) {
            Buffer *out = &a->buffers[a->cfg->output];

            if (buffer_put(out, item.value, a->cfg->id) != 0)
                break;
            log_event(LOG_ITEM, "%s üretti: %d -> %c", a->cfg->id, item.value, out->name);
        }
    }
    return NULL;
}
