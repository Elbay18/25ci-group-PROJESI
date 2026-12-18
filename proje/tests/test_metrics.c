/* test_metrics.c - Metrik modülü testleri */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "../src/buffer.h"
#include "../src/logger.h"
#include "../src/metrics.h"

#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("BAŞARISIZ: %s\n", msg); exit(EXIT_FAILURE); } \
    printf("TAMAM: %s\n", msg); } while (0)

int main(void)
{
    Buffer b;
    Item item;

    log_init("/dev/null", 0);
    CHECK(metrics_residence_avg_ms(0) < 0, "eleman yokken ortalama tanımsız");

    /* Eleman 50 ms bekletilir; ölçülen bekleme en az 50 ms olmalı */
    buffer_init(&b, 'A', 4);
    buffer_put(&b, 1, "T");
    usleep(50000);
    buffer_get(&b, &item, "T");
    double avg = metrics_residence_avg_ms(0);
    CHECK(avg >= 50.0 && avg < 200.0, "tamponda kalma süresi ölçüldü (~50 ms)");

    /* Bloke süresi toplamı */
    metrics_block("T1", METRIC_LOCK, 3000000);
    metrics_block("T2", METRIC_LOCK, 2000000);
    CHECK(metrics_block_total(METRIC_LOCK) >= 5000000, "kilit bloke süreleri toplandı");
    CHECK(metrics_block_total(METRIC_COND) == 0, "tampon bekleme süresi ayrı sayıldı");

    buffer_destroy(&b);
    return EXIT_SUCCESS;
}
