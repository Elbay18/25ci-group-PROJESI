/* buffer.h - Paylaşılan sınırlı tampon ve senkronizasyon */
#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>
#include <time.h>

typedef struct {
    int value;                /* üretilen tam sayı */
    struct timespec put_time; /* tampona giriş anı (bekleme süresi ölçümü) */
} Item;

typedef struct {
    char name;                /* 'A' veya 'B' */
    Item *items;              /* dairesel dizi */
    int capacity;
    int count;                /* tampondaki eleman sayısı */
    int head;                 /* sıradaki okunacak konum */
    int tail;                 /* sıradaki yazılacak konum */
    int closed;               /* 1: simülasyon bitti */
    pthread_mutex_t lock;     /* yukarıdaki alanları korur */
    pthread_cond_t not_full;  /* üreticiler burada bekler */
    pthread_cond_t not_empty; /* tüketiciler burada bekler */
} Buffer;

/* Tamponu hazırlar. Başarılıysa 0, hata varsa -1. */
int buffer_init(Buffer *b, char name, int capacity);

/* Kaynakları bırakır. Tüm iş parçacıkları bittikten sonra çağrılmalı. */
void buffer_destroy(Buffer *b);

/* who: işlemi yapan iş parçacığının kimliği (günlük için)
 * Eleman ekler; tampon doluysa bekler. Tampon kapandıysa -1 döndürür. */
int buffer_put(Buffer *b, int value, const char *who);

/* Eleman alır; tampon boşsa bekler. Tampon kapandıysa -1 döndürür. */
int buffer_get(Buffer *b, Item *item, const char *who);

/* Tamponu kapatır ve bekleyen tüm iş parçacıklarını uyandırır */
void buffer_close(Buffer *b);

#endif
