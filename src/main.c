/* main.c - Programın giriş noktası */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "buffer.h"
#include "config.h"
#include "consumer.h"
#include "deadlock.h"
#include "logger.h"
#include "producer.h"
#include "sim.h"
#include "util.h"

int main(int argc, char *argv[])
{
    Config cfg;
    Buffer buffers[BUFFER_COUNT];
    ThreadArgs args[MAX_THREADS];
    pthread_t tid[MAX_THREADS], monitor;
    int monitor_started = 0;
    atomic_int stop = 0;
    int started = 0;

    int verbose = 0;

    /* Kullanım: simulator [-v] <yapilandirma_dosyasi> */
    if (argc == 3 && strcmp(argv[1], "-v") == 0) {
        verbose = 1;
        argv++;
        argc--;
    }
    if (argc != 2) {
        fprintf(stderr, "Kullanım: %s [-v] <yapilandirma_dosyasi>\n", argv[0]);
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
    if (log_init("simulator.log", verbose) != 0)
        return EXIT_FAILURE;
    log_event(LOG_SYS, "Simülasyon başladı (%d sn)", cfg.runtime_sec);

    for (int i = 0; i < cfg.thread_count; i++) {
        void *(*fn)(void *) = cfg.threads[i].type == THREAD_PRODUCER
                              ? producer_main : consumer_main;

        args[i] = (ThreadArgs){ &cfg.threads[i], buffers, &stop, 0, cfg.nested_locks };
        if (pthread_create(&tid[i], NULL, fn, &args[i]) != 0) {
            fprintf(stderr, "%s oluşturulamadı\n", cfg.threads[i].id);
            break;                       /* başlayanlar normal kapatılır */
        }
        started++;
    }

    /* Kilitlenme izleme iş parçacığı */
    if (pthread_create(&monitor, NULL, deadlock_monitor_main, &stop) == 0)
        monitor_started = 1;

    sleep_ms(cfg.runtime_sec * 1000);    /* çalışma süresi */

    /* Durdurma: bayrak + tamponları kapat, bekleyenleri uyandır */
    atomic_store(&stop, 1);
    for (int i = 0; i < BUFFER_COUNT; i++)
        if (cfg.buffer_size[i] > 0)
            buffer_close(&buffers[i]);
    for (int i = 0; i < started; i++)
        pthread_join(tid[i], NULL);
    if (monitor_started)
        pthread_join(monitor, NULL);
    log_event(LOG_SYS, "Simülasyon bitti");

    long produced = 0, consumed = 0;
    for (int i = 0; i < started; i++) {
        printf("  %-4s %ld eleman\n", cfg.threads[i].id, args[i].count);
        if (cfg.threads[i].type == THREAD_PRODUCER)
            produced += args[i].count;
        else
            consumed += args[i].count;
    }
    printf("Toplam üretilen: %ld, tüketilen: %ld\n", produced, consumed);
    printf("Tespit edilen kilitlenme sayısı: %ld\n", dl_count());

    for (int i = 0; i < BUFFER_COUNT; i++)
        if (cfg.buffer_size[i] > 0)
            buffer_destroy(&buffers[i]);
    log_close();
    return EXIT_SUCCESS;
}
