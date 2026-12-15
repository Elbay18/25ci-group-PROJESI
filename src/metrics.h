/* metrics.h - Performans ölçümleri */
#ifndef METRICS_H
#define METRICS_H

#include <time.h>

typedef enum {
    METRIC_LOCK,   /* kilit (mutex) bekleme süresi */
    METRIC_COND    /* tampon dolu/boş olduğu için bekleme süresi */
} MetricKind;

/* Monotonik saat, nanosaniye */
long long metrics_now_ns(void);

/* who iş parçacığının bloke kaldığı süreyi ekler */
void metrics_block(const char *who, MetricKind kind, long long ns);

/* Elemanın tamponda kalma süresini (şimdi - put_time) buf tamponuna ekler */
void metrics_residence(int buf, const struct timespec *put_time);

/* Toplam bloke süresi (ns); test ve raporlama için */
long long metrics_block_total(MetricKind kind);

/* buf tamponunda ortalama bekleme süresi (ms); hiç eleman yoksa -1 */
double metrics_residence_avg_ms(int buf);

/* Özeti ekrana yazar. csv_path NULL değilse tek satırlık sonucu ona ekler. */
void metrics_report(const char *label, double elapsed_sec, int thread_count,
                    long produced, long consumed, long deadlocks,
                    const char *csv_path);

#endif
