/* buffer.c - Paylaşılan sınırlı tampon ve senkronizasyon */
#include <stdlib.h>
#include <string.h>
#include "buffer.h"
#include "logger.h"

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

int buffer_put(Buffer *b, int value, const char *who)
{
    pthread_mutex_lock(&b->lock);          /* kritik bölge başlangıcı */
    log_event(LOG_LOCK, "%s %c kilidini aldı", who, b->name);

    if (b->count == b->capacity && !b->closed)
        log_event(LOG_WAIT, "%s bekliyor: %c dolu", who, b->name);

    /* "if" değil "while": uyanınca koşul tekrar kontrol edilmeli */
    while (b->count == b->capacity && !b->closed)
        pthread_cond_wait(&b->not_full, &b->lock);

    if (b->closed) {
        log_event(LOG_LOCK, "%s %c kilidini bıraktı", who, b->name);
        pthread_mutex_unlock(&b->lock);
        return -1;
    }

    b->items[b->tail].value = value;
    clock_gettime(CLOCK_MONOTONIC, &b->items[b->tail].put_time);
    b->tail = (b->tail + 1) % b->capacity;
    b->count++;

    pthread_cond_signal(&b->not_empty);    /* bir tüketiciyi uyandır */
    log_event(LOG_LOCK, "%s %c kilidini bıraktı", who, b->name);
    pthread_mutex_unlock(&b->lock);        /* kritik bölge sonu */
    return 0;
}

int buffer_get(Buffer *b, Item *item, const char *who)
{
    pthread_mutex_lock(&b->lock);
    log_event(LOG_LOCK, "%s %c kilidini aldı", who, b->name);

    if (b->count == 0 && !b->closed)
        log_event(LOG_WAIT, "%s bekliyor: %c boş", who, b->name);

    while (b->count == 0 && !b->closed)
        pthread_cond_wait(&b->not_empty, &b->lock);

    /* Süre dolunca tamponda eleman kalsa bile tüketim durur */
    if (b->closed) {
        log_event(LOG_LOCK, "%s %c kilidini bıraktı", who, b->name);
        pthread_mutex_unlock(&b->lock);
        return -1;
    }

    *item = b->items[b->head];
    b->head = (b->head + 1) % b->capacity;
    b->count--;

    pthread_cond_signal(&b->not_full);     /* bir üreticiyi uyandır */
    log_event(LOG_LOCK, "%s %c kilidini bıraktı", who, b->name);
    pthread_mutex_unlock(&b->lock);
    return 0;
}

void buffer_close(Buffer *b)
{
    pthread_mutex_lock(&b->lock);
    b->closed = 1;
    pthread_cond_broadcast(&b->not_full);  /* herkes uyanıp çıksın */
    pthread_cond_broadcast(&b->not_empty);
    pthread_mutex_unlock(&b->lock);
}
