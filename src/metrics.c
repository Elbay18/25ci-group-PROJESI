/* metrics.c - Performans ölçümleri */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include "config.h"
#include "deadlock.h"
#include "metrics.h"

typedef struct {
    char id[MAX_ID_LEN];
    long long block_ns[2];    /* METRIC_LOCK, METRIC_COND */
    long block_events[2];
} ThreadStat;

static pthread_mutex_t stat_lock = PTHREAD_MUTEX_INITIALIZER;  /* aşağıdakileri korur */
static ThreadStat stats[MAX_THREADS];
static int stat_count;
static long long res_ns[BUFFER_COUNT];
static long res_count[BUFFER_COUNT];

long long metrics_now_ns(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

/* Kimliğe ait kaydı bulur, yoksa ekler. stat_lock altında çağrılmalı. */
static ThreadStat *find_stat(const char *id)
{
    for (int i = 0; i < stat_count; i++)
        if (strcmp(stats[i].id, id) == 0)
            return &stats[i];
    if (stat_count >= MAX_THREADS)
        return NULL;
    strncpy(stats[stat_count].id, id, MAX_ID_LEN - 1);
    return &stats[stat_count++];
}

void metrics_block(const char *who, MetricKind kind, long long ns)
{
    pthread_mutex_lock(&stat_lock);
    ThreadStat *s = find_stat(who);
    if (s != NULL) {
        s->block_ns[kind] += ns;
        s->block_events[kind]++;
    }
    pthread_mutex_unlock(&stat_lock);
}

void metrics_residence(int buf, const struct timespec *put_time)
{
    long long put = put_time->tv_sec * 1000000000LL + put_time->tv_nsec;
    long long d = metrics_now_ns() - put;

    pthread_mutex_lock(&stat_lock);
    res_ns[buf] += d;
    res_count[buf]++;
    pthread_mutex_unlock(&stat_lock);
}

long long metrics_block_total(MetricKind kind)
{
    long long total = 0;

    pthread_mutex_lock(&stat_lock);
    for (int i = 0; i < stat_count; i++)
        total += stats[i].block_ns[kind];
    pthread_mutex_unlock(&stat_lock);
    return total;
}

double metrics_residence_avg_ms(int buf)
{
    pthread_mutex_lock(&stat_lock);
    double avg = res_count[buf] ? res_ns[buf] / 1e6 / res_count[buf] : -1.0;
    pthread_mutex_unlock(&stat_lock);
    return avg;
}

/* Programın şimdiye kadar kullandığı CPU süresi (sn) ve yüzdesi */
static void cpu_usage(double elapsed, double *user, double *sys, double *percent)
{
    struct rusage ru;

    getrusage(RUSAGE_SELF, &ru);
    *user = ru.ru_utime.tv_sec + ru.ru_utime.tv_usec / 1e6;
    *sys = ru.ru_stime.tv_sec + ru.ru_stime.tv_usec / 1e6;
    *percent = elapsed > 0 ? (*user + *sys) / elapsed * 100.0 : 0.0;
}

void metrics_report(const char *label, double elapsed_sec, int thread_count,
                    long produced, long consumed, long deadlocks,
                    const char *csv_path)
{
    double user, sys, cpu_pct;
    double throughput = elapsed_sec > 0 ? consumed / elapsed_sec : 0.0;
    double dl_per_min = elapsed_sec > 0 ? deadlocks * 60.0 / elapsed_sec : 0.0;
    long long lock_ns = 0, cond_ns = 0, total_res_ns = 0;
    long total_res_cnt = 0;

    cpu_usage(elapsed_sec, &user, &sys, &cpu_pct);

    pthread_mutex_lock(&stat_lock);
    printf("\n===== PERFORMANS ÖZETİ (%s) =====\n", label);
    printf("Çalışma süresi            : %.2f sn\n", elapsed_sec);
    printf("Üretilen (P iş parçacığı) : %ld  (%.1f eleman/sn)\n",
           produced, elapsed_sec > 0 ? produced / elapsed_sec : 0.0);
    printf("Tüketilen (tüm tüketici)  : %ld\n", consumed);
    printf("Verim (throughput)        : %.1f eleman/sn\n", throughput);

    for (int b = 0; b < BUFFER_COUNT; b++) {
        if (res_count[b] == 0)
            continue;
        printf("Ort. bekleme, tampon %c    : %.3f ms (%ld eleman)\n",
               'A' + b, res_ns[b] / 1e6 / res_count[b], res_count[b]);
        total_res_ns += res_ns[b];
        total_res_cnt += res_count[b];
    }
    double avg_wait = total_res_cnt ? total_res_ns / 1e6 / total_res_cnt : 0.0;

    printf("Ort. bekleme (genel)      : %.3f ms (elemanın tamponda kaldığı süre)\n", avg_wait);

    printf("\nİş parçacığı bloke süreleri (ms):\n");
    printf("  %-5s %12s %12s\n", "ID", "kilit", "tampon(d/b)");
    for (int i = 0; i < stat_count; i++) {
        printf("  %-5s %12.1f %12.1f\n", stats[i].id,
               stats[i].block_ns[METRIC_LOCK] / 1e6, stats[i].block_ns[METRIC_COND] / 1e6);
        lock_ns += stats[i].block_ns[METRIC_LOCK];
        cond_ns += stats[i].block_ns[METRIC_COND];
    }
    pthread_mutex_unlock(&stat_lock);

    int n = thread_count > 0 ? thread_count : 1;
    printf("  Ortalama (iş parçacığı başına): kilit %.1f ms, tampon %.1f ms\n",
           lock_ns / 1e6 / n, cond_ns / 1e6 / n);

    printf("\nKilitlenme sayısı         : %ld (%.2f / dakika)\n", deadlocks, dl_per_min);
    printf("CPU                       : kullanıcı %.2f sn, sistem %.2f sn, toplam %%%.1f\n",
           user, sys, cpu_pct);
    printf("  (%%100 = bir çekirdeğin tamamı; çok çekirdekte 100'ü aşabilir)\n");

    if (csv_path != NULL) {
        FILE *fp = fopen(csv_path, "a");

        if (fp == NULL) {
            perror(csv_path);
            return;
        }
        if (ftell(fp) == 0)
            fprintf(fp, "deney,sure_sn,uretilen,tuketilen,verim_eleman_sn,ort_bekleme_ms,"
                        "ort_kilit_bloke_ms,ort_tampon_bloke_ms,kilitlenme,kilitlenme_dk,cpu_yuzde\n");
        fprintf(fp, "%s,%.2f,%ld,%ld,%.2f,%.3f,%.1f,%.1f,%ld,%.2f,%.1f\n", label,
                elapsed_sec, produced, consumed, throughput, avg_wait,
                lock_ns / 1e6 / n, cond_ns / 1e6 / n, deadlocks, dl_per_min, cpu_pct);
        fclose(fp);
        printf("Sonuç satırı eklendi: %s\n", csv_path);
    }
}
