/* main.c - Programın giriş noktası */
#include <stdio.h>
#include <stdlib.h>
#include "buffer.h"
#include "config.h"
#include "consumer.h"
#include "logger.h"
#include "producer.h"
#include "sim.h"
#include "util.h"

int main(int argc, char *argv[])
{
    Config cfg;
    Buffer buffers[BUFFER_COUNT];
    ThreadArgs args[MAX_THREADS];
    pthread_t tid[MAX_THREADS];
    atomic_int stop = 0;
    int started = 0;

    /* Yapılandırma dosyası komut satırından alınır */
    if (argc != 2) {
        fprintf(stderr, "Kullanım: %s <yapilandirma_dosyasi>\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (config_load(argv[1], &cfg) != 0)
        return EXIT_FAILURE;
    config_print(&cfg);

    /* Yalnızca tanımlı tamponlar oluşturulur */
    for (int i = 0; i < BUFFER_COUNT; i++) {
        if (cfg.buffer_size[i] > 0 &&
            buffer_init(&buffers[i], 'A' + i, cfg.buffer_size[i]) != 0) {
            fprintf(stderr, "Tampon %c oluşturulamadı\n", 'A' + i);
            return EXIT_FAILURE;
        }
    }

    setvbuf(stdout, NULL, _IOLBF, 0);
    log_init();
    log_msg("Simülasyon başladı (%d sn)", cfg.runtime_sec);

    for (int i = 0; i < cfg.thread_count; i++) {
        void *(*fn)(void *) = cfg.threads[i].type == THREAD_PRODUCER
                              ? producer_main : consumer_main;

        args[i] = (ThreadArgs){ &cfg.threads[i], buffers, &stop, 0 };
        if (pthread_create(&tid[i], NULL, fn, &args[i]) != 0) {
            fprintf(stderr, "%s oluşturulamadı\n", cfg.threads[i].id);
            break;                       /* başlayanlar normal kapatılır */
        }
        started++;
    }

    sleep_ms(cfg.runtime_sec * 1000);    /* çalışma süresi */

    /* Durdurma: bayrak + tamponları kapat, bekleyenleri uyandır */
    atomic_store(&stop, 1);
    for (int i = 0; i < BUFFER_COUNT; i++)
        if (cfg.buffer_size[i] > 0)
            buffer_close(&buffers[i]);
    for (int i = 0; i < started; i++)
        pthread_join(tid[i], NULL);
    log_msg("Simülasyon bitti");

    long produced = 0, consumed = 0;
    for (int i = 0; i < started; i++) {
        printf("  %-4s %ld eleman\n", cfg.threads[i].id, args[i].count);
        if (cfg.threads[i].type == THREAD_PRODUCER)
            produced += args[i].count;
        else
            consumed += args[i].count;
    }
    printf("Toplam üretilen: %ld, tüketilen: %ld\n", produced, consumed);

    for (int i = 0; i < BUFFER_COUNT; i++)
        if (cfg.buffer_size[i] > 0)
            buffer_destroy(&buffers[i]);
    return EXIT_SUCCESS;
}
