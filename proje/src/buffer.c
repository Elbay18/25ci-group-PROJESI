/* buffer.c - Paylaşılan sınırlı tampon ve senkronizasyon */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "buffer.h"
#include "config.h"
#include "deadlock.h"
#include "logger.h"
#include "metrics.h"
#include "common/utils.h"

#define LOCK_SLICE_MS 10   /* timedlock dilimi: her dilimde kurban/kapanma kontrol edilir */

enum { LOCK_OK = 0, LOCK_CLOSED = -1, LOCK_VICTIM = 1 };

int buffer_init(Buffer *b, char name, int capacity)
{
    memset(b, 0, sizeof(*b));
    if (capacity < 1)
        return -1;

    b->name = name;
    b->capacity = capacity;
    b->items = malloc((size_t)capacity * sizeof(*b->items));
    if (b->items == NULL)
        return -1;

    /* Hata olursa o ana kadar oluşturulanlar geri alınır */
    if (pthread_mutex_init(&b->lock, NULL) != 0)
        goto fail_items;
    if (pthread_cond_init(&b->not_full, NULL) != 0)
        goto fail_lock;
    if (pthread_cond_init(&b->not_empty, NULL) != 0)
        goto fail_not_full;
    return 0;

fail_not_full:
    pthread_cond_destroy(&b->not_full);
fail_lock:
    pthread_mutex_destroy(&b->lock);
fail_items:
    free(b->items);
    b->items = NULL;
    return -1;
}

void buffer_destroy(Buffer *b)
{
    pthread_cond_destroy(&b->not_empty);
    pthread_cond_destroy(&b->not_full);
    pthread_mutex_destroy(&b->lock);
    free(b->items);
    b->items = NULL;
}

/* Tampon kilidini alır. Önce hızlı deneme yapar; kilit doluysa kilitlenme
 * tespitine bildirip pthread_mutex_timedlock ile dilimler halinde bekler.
 * Beklerken kurban seçilirse LOCK_VICTIM, tampon kapanırsa LOCK_CLOSED döner. */
static int lock_buffer(Buffer *b, const char *who)
{
    int idx = b->name - 'A';
    int rc = pthread_mutex_trylock(&b->lock);

    if (rc == EBUSY) {
        long long t0 = metrics_now_ns();   /* bloke olma süresi ölçümü */

        log_event(LOG_LOCK, "%s %c kilidi için bekliyor", who, b->name);
        dl_note_wait(who, idx);
        for (;;) {
            struct timespec ts;

            clock_gettime(CLOCK_REALTIME, &ts);
            ts.tv_nsec += LOCK_SLICE_MS * 1000000L;
            if (ts.tv_nsec >= 1000000000L) {
                ts.tv_sec++;
                ts.tv_nsec -= 1000000000L;
            }
            rc = pthread_mutex_timedlock(&b->lock, &ts);
            if (rc != ETIMEDOUT)
                break;
            if (dl_is_victim(who)) {
                dl_cancel_wait(who);
                metrics_block(who, METRIC_LOCK, metrics_now_ns() - t0);
                return LOCK_VICTIM;
            }
            if (b->closed) {
                dl_cancel_wait(who);
                metrics_block(who, METRIC_LOCK, metrics_now_ns() - t0);
                return LOCK_CLOSED;
            }
        }
        metrics_block(who, METRIC_LOCK, metrics_now_ns() - t0);
    }
    if (rc != 0) {                         /* beklenmeyen hata */
        dl_cancel_wait(who);
        return LOCK_CLOSED;
    }

    dl_note_acquire(who, idx);
    log_event(LOG_LOCK, "%s %c kilidini aldı", who, b->name);
    return LOCK_OK;
}

static void unlock_buffer(Buffer *b, const char *who)
{
    log_event(LOG_LOCK, "%s %c kilidini bıraktı", who, b->name);
    dl_note_release(who, b->name - 'A');
    pthread_mutex_unlock(&b->lock);
}

/* Koşul değişkeninde bekler. Beklerken kilit serbest kalır; tespit
 * modülüne de bildirilir ki sahte kilit sahipliği görünmesin. */
static void wait_cond(Buffer *b, pthread_cond_t *cond, const char *who)
{
    long long t0 = metrics_now_ns();

    dl_note_release(who, b->name - 'A');
    pthread_cond_wait(cond, &b->lock);
    dl_note_acquire(who, b->name - 'A');
    metrics_block(who, METRIC_COND, metrics_now_ns() - t0);
}

int buffer_put(Buffer *b, int value, const char *who)
{
    if (lock_buffer(b, who) != LOCK_OK)    /* kritik bölge başlangıcı */
        return -1;

    if (b->count == b->capacity && !b->closed)
        log_event(LOG_WAIT, "%s bekliyor: %c dolu", who, b->name);

    /* "if" değil "while": uyanınca koşul tekrar kontrol edilmeli */
    while (b->count == b->capacity && !b->closed)
        wait_cond(b, &b->not_full, who);

    if (b->closed) {
        unlock_buffer(b, who);
        return -1;
    }

    b->items[b->tail].value = value;
    clock_gettime(CLOCK_MONOTONIC, &b->items[b->tail].put_time);
    b->tail = (b->tail + 1) % b->capacity;
    b->count++;

    pthread_cond_signal(&b->not_empty);    /* bir tüketiciyi uyandır */
    unlock_buffer(b, who);                 /* kritik bölge sonu */
    return 0;
}

int buffer_get(Buffer *b, Item *item, const char *who)
{
    if (lock_buffer(b, who) != LOCK_OK)
        return -1;

    if (b->count == 0 && !b->closed)
        log_event(LOG_WAIT, "%s bekliyor: %c boş", who, b->name);

    while (b->count == 0 && !b->closed)
        wait_cond(b, &b->not_empty, who);

    /* Süre dolunca tamponda eleman kalsa bile tüketim durur */
    if (b->closed) {
        unlock_buffer(b, who);
        return -1;
    }

    *item = b->items[b->head];
    metrics_residence(b->name - 'A', &item->put_time);   /* tamponda kalma süresi */
    b->head = (b->head + 1) % b->capacity;
    b->count--;

    pthread_cond_signal(&b->not_full);     /* bir üreticiyi uyandır */
    unlock_buffer(b, who);
    return 0;
}

int buffer_transfer(Buffer *in, Buffer *out, const char *who, int hold_ms, int *value)
{
    int rc = lock_buffer(in, who);                 /* 1. kilit */

    if (rc != LOCK_OK)
        return rc == LOCK_VICTIM ? TR_ABORTED : TR_CLOSED;

    if (in->count == 0 && !in->closed)
        log_event(LOG_WAIT, "%s bekliyor: %c boş", who, in->name);
    while (in->count == 0 && !in->closed)
        wait_cond(in, &in->not_empty, who);

    if (in->closed) {
        unlock_buffer(in, who);
        return TR_CLOSED;
    }

    /* 1. kilit tutulurken geçen süre: kilitlenme penceresi */
    sleep_ms(hold_ms);

    rc = lock_buffer(out, who);                    /* 2. kilit (1. kilit hâlâ elde) */
    if (rc != LOCK_OK) {
        unlock_buffer(in, who);                    /* kurban: elemanı taşımadan çekil */
        return rc == LOCK_VICTIM ? TR_ABORTED : TR_CLOSED;
    }

    if (out->closed || out->count == out->capacity) {
        int result = out->closed ? TR_CLOSED : TR_FULL;

        unlock_buffer(out, who);                   /* ters sırada bırakma da güvenli */
        unlock_buffer(in, who);
        return result;
    }

    /* Elemanı in'den çıkar, out'a ekle */
    Item item = in->items[in->head];
    metrics_residence(in->name - 'A', &item.put_time);
    in->head = (in->head + 1) % in->capacity;
    in->count--;
    pthread_cond_signal(&in->not_full);

    out->items[out->tail].value = item.value;
    clock_gettime(CLOCK_MONOTONIC, &out->items[out->tail].put_time);
    out->tail = (out->tail + 1) % out->capacity;
    out->count++;
    pthread_cond_signal(&out->not_empty);

    *value = item.value;
    unlock_buffer(out, who);
    unlock_buffer(in, who);
    return TR_OK;
}

void buffer_close(Buffer *b)
{
    /* Önce kilitsiz bayrak: kilit bekleyenler (timedlock) bunu görüp çekilir */
    b->closed = 1;

    pthread_mutex_lock(&b->lock);
    pthread_cond_broadcast(&b->not_full);  /* herkes uyanıp çıksın */
    pthread_cond_broadcast(&b->not_empty);
    pthread_mutex_unlock(&b->lock);
}
