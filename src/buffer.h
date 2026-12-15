/* buffer.h - Paylaşılan sınırlı tampon ve senkronizasyon */
#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>
#include <stdatomic.h>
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
    atomic_int closed;        /* 1: simülasyon bitti (kilitsiz okunabilir) */
    pthread_mutex_t lock;     /* yukarıdaki alanları korur */
    pthread_cond_t not_full;  /* üreticiler burada bekler */
    pthread_cond_t not_empty; /* tüketiciler burada bekler */
} Buffer;

/* buffer_transfer sonuç kodları */
enum { TR_OK = 0, TR_CLOSED = -1, TR_ABORTED = 1, TR_FULL = 2 };

/* Tamponu hazırlar. Başarılıysa 0, hata varsa -1. */
int buffer_init(Buffer *b, char name, int capacity);

/* Kaynakları bırakır. Tüm iş parçacıkları bittikten sonra çağrılmalı. */
void buffer_destroy(Buffer *b);

/* who: işlemi yapan iş parçacığının kimliği (günlük ve kilitlenme tespiti için)
 * Eleman ekler; tampon doluysa bekler. Tampon kapandıysa -1 döndürür. */
int buffer_put(Buffer *b, int value, const char *who);

/* Eleman alır; tampon boşsa bekler. Tampon kapandıysa -1 döndürür. */
int buffer_get(Buffer *b, Item *item, const char *who);

/* İç içe kilit: önce in kilidini alır, hold_ms bekler, sonra out kilidini ister
 * ve elemanı in'den out'a taşır. İki iş parçacığı zıt sırada kilitlerse
 * kilitlenme oluşabilir. Kilitlenmede kurban seçilirse TR_ABORTED döner;
 * out doluysa TR_FULL; kapandıysa TR_CLOSED. Başarılıysa taşınan değer *value'ya yazılır. */
int buffer_transfer(Buffer *in, Buffer *out, const char *who, int hold_ms, int *value);

/* Tamponu kapatır ve bekleyen tüm iş parçacıklarını uyandırır */
void buffer_close(Buffer *b);

#endif
