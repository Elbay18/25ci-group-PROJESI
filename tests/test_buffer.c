/* test_buffer.c - Sınırlı tamponun testleri */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "../src/buffer.h"
#include "../src/logger.h"

#define THREADS 4
#define PER_THREAD 10000

#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("BAŞARISIZ: %s\n", msg); exit(EXIT_FAILURE); } \
    printf("TAMAM: %s\n", msg); } while (0)

static Buffer buf;

static void *produce(void *arg)
{
    (void)arg;
    for (int i = 1; i <= PER_THREAD; i++)
        buffer_put(&buf, i, "T");
    return NULL;
}

static void *consume(void *arg)
{
    long *sum = arg;
    Item item;

    for (int i = 0; i < PER_THREAD; i++)
        if (buffer_get(&buf, &item, "T") == 0)
            *sum += item.value;
    return NULL;
}

/* Boş tamponda bekler; kapatılınca -1 almalı */
static void *wait_on_empty(void *arg)
{
    Item item;
    *(int *)arg = buffer_get(&buf, &item, "T");
    return NULL;
}

int main(void)
{
    pthread_t p[THREADS], c[THREADS];
    long sums[THREADS] = { 0 }, total = 0;
    Item item;
    int result = 0;

    log_init("/dev/null", 0);
    alarm(20);   /* test takılırsa program sonlandırılır */

    /* 1: FIFO sırası */
    CHECK(buffer_init(&buf, 'A', 3) == 0, "tampon oluşturuldu");
    for (int i = 1; i <= 3; i++)
        buffer_put(&buf, i, "T");
    for (int i = 1; i <= 3; i++)
        if (buffer_get(&buf, &item, "T") != 0 || item.value != i)
            CHECK(0, "FIFO sırası");
    CHECK(buf.count == 0, "FIFO sırası");

    /* 2: eşzamanlı erişimde veri kaybı veya tekrarı olmamalı */
    for (int i = 0; i < THREADS; i++) {
        if (pthread_create(&p[i], NULL, produce, NULL) != 0 ||
            pthread_create(&c[i], NULL, consume, &sums[i]) != 0)
            CHECK(0, "iş parçacığı oluşturma");
    }
    for (int i = 0; i < THREADS; i++) {
        pthread_join(p[i], NULL);
        pthread_join(c[i], NULL);
        total += sums[i];
    }
    CHECK(total == (long)THREADS * PER_THREAD * (PER_THREAD + 1) / 2,
          "40000 eleman kayıpsız aktarıldı");

    /* 3: kapatma, bekleyen iş parçacığını uyandırmalı */
    if (pthread_create(&c[0], NULL, wait_on_empty, &result) != 0)
        CHECK(0, "iş parçacığı oluşturma");
    usleep(100000);
    buffer_close(&buf);
    pthread_join(c[0], NULL);
    CHECK(result == -1, "kapatma bekleyen tüketiciyi uyandırdı");
    CHECK(buffer_put(&buf, 1, "T") == -1, "kapalı tampona ekleme yapılamadı");

    buffer_destroy(&buf);
    return EXIT_SUCCESS;
}
