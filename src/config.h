/* config.h - Yapılandırma dosyası ayrıştırıcısı */
#ifndef CONFIG_H
#define CONFIG_H

#define BUFFER_COUNT       2       /* A ve B tamponları */
#define NO_BUFFER          (-1)    /* bağlantı yok */
#define MAX_THREADS        64
#define MIN_THREADS        3
#define MAX_ID_LEN         8
#define MAX_BUFFER_SIZE    100000
#define MAX_RUNTIME_SEC    3600
#define MAX_PERIOD_MS      60000
#define DEFAULT_PERIOD_MS  10      /* süresi verilmeyen iş parçacığı için */
#define NESTED_HOLD_MS     5       /* iç içe kilitte ilk kilit tutulurken geçen süre */

typedef enum { THREAD_PRODUCER, THREAD_CONSUMER } ThreadType;

typedef struct {
    char id[MAX_ID_LEN];   /* P1, C3 gibi */
    ThreadType type;
    int input;             /* tükettiği tampon: 0=A, 1=B, NO_BUFFER */
    int output;            /* ürettiği tampon:  0=A, 1=B, NO_BUFFER */
    int period_ms;         /* üretim aralığı / tüketim süresi */
} ThreadConfig;

typedef struct {
    int buffer_size[BUFFER_COUNT];  /* 0 ise tampon tanımlı değil */
    int runtime_sec;
    int nested_locks;               /* 1: zincirleme tüketici iki tamponu iç içe kilitler */
    ThreadConfig threads[MAX_THREADS];
    int thread_count;
} Config;

/* Dosyayı okur ve doğrular. Başarılıysa 0, hata varsa -1 döndürür. */
int config_load(const char *path, Config *cfg);

/* Okunan yapılandırmayı ekrana yazar */
void config_print(const Config *cfg);

#endif
