/* config.c - Yapılandırma dosyası ayrıştırıcısı */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "config.h"

#define LINE_LEN 256

/* "//" ile başlayan yorumu ve tüm boşlukları siler */
static void clean_line(char *line)
{
    char *comment = strstr(line, "//");
    char *out = line;

    if (comment != NULL)
        *comment = '\0';
    for (const char *in = line; *in != '\0'; in++)
        if (!isspace((unsigned char)*in))
            *out++ = *in;
    *out = '\0';
}

/* 'A' -> 0, 'B' -> 1, diğerleri NO_BUFFER */
static int buffer_index(char c)
{
    return (c >= 'A' && c < 'A' + BUFFER_COUNT) ? c - 'A' : NO_BUFFER;
}

/* Kimlik: P veya C harfi ve ardından en az bir rakam */
static int valid_id(const char *id)
{
    size_t len = strlen(id);

    if (len < 2 || len >= MAX_ID_LEN || (id[0] != 'P' && id[0] != 'C'))
        return 0;
    for (size_t i = 1; i < len; i++)
        if (!isdigit((unsigned char)id[i]))
            return 0;
    return 1;
}

/* Kimliğe ait kaydı bulur, yoksa oluşturur. Yer yoksa NULL döndürür. */
static ThreadConfig *get_thread(Config *cfg, const char *id)
{
    for (int i = 0; i < cfg->thread_count; i++)
        if (strcmp(cfg->threads[i].id, id) == 0)
            return &cfg->threads[i];

    if (cfg->thread_count >= MAX_THREADS)
        return NULL;

    ThreadConfig *t = &cfg->threads[cfg->thread_count++];
    strcpy(t->id, id);   /* uzunluk valid_id ile kontrol edildi */
    t->type = (id[0] == 'P') ? THREAD_PRODUCER : THREAD_CONSUMER;
    t->input = NO_BUFFER;
    t->output = NO_BUFFER;
    t->period_ms = 0;    /* 0: henüz verilmedi */
    return t;
}

/* "A[22]" biçimindeki tampon tanımı */
static const char *parse_buffer(const char *s, Config *cfg)
{
    int idx = buffer_index(s[0]);
    int size, end = 0;

    if (idx == NO_BUFFER)
        return "bilinmeyen tampon (yalnızca A ve B)";
    if (sscanf(s + 1, "[%d]%n", &size, &end) != 1 || end == 0 || s[1 + end] != '\0')
        return "tampon tanımı A[boyut] biçiminde olmalı";
    if (size < 1 || size > MAX_BUFFER_SIZE)
        return "geçersiz tampon boyutu";
    if (cfg->buffer_size[idx] != 0)
        return "tampon iki kez tanımlanmış";
    cfg->buffer_size[idx] = size;
    return NULL;
}

/* "t:20", "P1:2" veya "C1:2" biçimindeki süre tanımı */
static const char *parse_time(char *s, Config *cfg)
{
    char *colon = strchr(s, ':');
    int value, end = 0;

    *colon = '\0';
    if (sscanf(colon + 1, "%d%n", &value, &end) != 1 || colon[1 + end] != '\0')
        return "süre tam sayı olmalı";

    /* deadlock:1 -> kilitlenmeyi yapay olarak oluşturan iç içe kilit modu */
    if (strcmp(s, "deadlock") == 0) {
        if (value < 0 || value > 1)
            return "deadlock değeri 0 veya 1 olmalı";
        cfg->nested_locks = value;
        return NULL;
    }

    if (strcmp(s, "t") == 0) {
        if (value < 1 || value > MAX_RUNTIME_SEC)
            return "geçersiz çalışma süresi";
        if (cfg->runtime_sec != 0)
            return "t iki kez tanımlanmış";
        cfg->runtime_sec = value;
        return NULL;
    }

    if (!valid_id(s))
        return "geçersiz iş parçacığı kimliği";
    if (value < 1 || value > MAX_PERIOD_MS)
        return "geçersiz aralık/süre";

    ThreadConfig *t = get_thread(cfg, s);
    if (t == NULL)
        return "çok fazla iş parçacığı";
    if (t->period_ms != 0)
        return "süre iki kez tanımlanmış";
    t->period_ms = value;
    return NULL;
}

/* "P1>A", "A>C1" veya "B>C3>A" biçimindeki bağlantı */
static const char *parse_link(char *s, Config *cfg)
{
    char *part[3];
    int n = 0;
    char *start = s;

    /* Satırı '>' karakterlerinden en fazla 3 parçaya böl */
    for (;;) {
        char *gt = strchr(start, '>');
        if (n == 3)
            return "geçersiz bağlantı";
        part[n++] = start;
        if (gt == NULL)
            break;
        *gt = '\0';
        start = gt + 1;
    }

    const char *id;
    int input = NO_BUFFER, output = NO_BUFFER;

    if (part[0][0] == 'P') {            /* üretici: P1>A */
        if (n != 2 || strlen(part[1]) != 1)
            return "üretici bağlantısı P1>A biçiminde olmalı";
        id = part[0];
        output = buffer_index(part[1][0]);
        if (output == NO_BUFFER)
            return "bilinmeyen tampon";
    } else {                            /* tüketici: A>C1 veya B>C3>A */
        if (strlen(part[0]) != 1 || (n == 3 && strlen(part[2]) != 1))
            return "tüketici bağlantısı A>C1 veya B>C1>A biçiminde olmalı";
        id = part[1];
        input = buffer_index(part[0][0]);
        if (input == NO_BUFFER)
            return "bilinmeyen tampon";
        if (n == 3) {
            output = buffer_index(part[2][0]);
            if (output == NO_BUFFER)
                return "bilinmeyen tampon";
        }
        if (id[0] != 'C')
            return "tüketici kimliği C ile başlamalı";
    }

    if (!valid_id(id))
        return "geçersiz iş parçacığı kimliği";

    ThreadConfig *t = get_thread(cfg, id);
    if (t == NULL)
        return "çok fazla iş parçacığı";
    if (t->input != NO_BUFFER || t->output != NO_BUFFER)
        return "iş parçacığının bağlantısı iki kez tanımlanmış";
    t->input = input;
    t->output = output;
    return NULL;
}

/* Tüm dosya okunduktan sonraki tutarlılık kontrolleri */
static int validate(const char *path, Config *cfg)
{
    if (cfg->runtime_sec == 0) {
        fprintf(stderr, "%s: hata: t (çalışma süresi) tanımlanmamış\n", path);
        return -1;
    }
    if (cfg->thread_count < MIN_THREADS) {
        fprintf(stderr, "%s: hata: en az %d iş parçacığı gerekli\n", path, MIN_THREADS);
        return -1;
    }
    for (int i = 0; i < cfg->thread_count; i++) {
        ThreadConfig *t = &cfg->threads[i];
        int links[2] = { t->input, t->output };

        if (t->input == NO_BUFFER && t->output == NO_BUFFER) {
            fprintf(stderr, "%s: hata: %s için bağlantı yok\n", path, t->id);
            return -1;
        }
        for (int k = 0; k < 2; k++) {
            if (links[k] != NO_BUFFER && cfg->buffer_size[links[k]] == 0) {
                fprintf(stderr, "%s: hata: %s tanımsız %c tamponunu kullanıyor\n",
                        path, t->id, 'A' + links[k]);
                return -1;
            }
        }
        if (t->period_ms == 0) {
            fprintf(stderr, "%s: uyarı: %s için süre yok, %d ms kabul edildi\n",
                    path, t->id, DEFAULT_PERIOD_MS);
            t->period_ms = DEFAULT_PERIOD_MS;
        }
    }
    return 0;
}

int config_load(const char *path, Config *cfg)
{
    FILE *fp = fopen(path, "r");
    char line[LINE_LEN];
    int line_no = 0;

    if (fp == NULL) {
        perror(path);
        return -1;
    }
    memset(cfg, 0, sizeof(*cfg));

    while (fgets(line, sizeof(line), fp) != NULL) {
        const char *error;

        line_no++;
        if (strchr(line, '\n') == NULL && !feof(fp)) {
            error = "satır çok uzun";
        } else {
            char *s = line;

            /* Windows editörlerinin eklediği UTF-8 BOM işaretini atla */
            if (line_no == 1 && strncmp(s, "\xEF\xBB\xBF", 3) == 0)
                s += 3;
            clean_line(s);

            if (*s == '\0')
                continue;
            if (strchr(s, '[') != NULL)
                error = parse_buffer(s, cfg);
            else if (strchr(s, ':') != NULL)
                error = parse_time(s, cfg);
            else if (strchr(s, '>') != NULL)
                error = parse_link(s, cfg);
            else
                error = "tanınmayan satır";
        }
        if (error != NULL) {
            fprintf(stderr, "%s:%d: hata: %s\n", path, line_no, error);
            fclose(fp);
            return -1;
        }
    }

    if (ferror(fp)) {
        perror(path);
        fclose(fp);
        return -1;
    }
    fclose(fp);
    return validate(path, cfg);
}

/* Tampon adını döndürür, bağlantı yoksa "-" */
static const char *buffer_name(int idx)
{
    static const char *names[BUFFER_COUNT] = { "A", "B" };
    return idx == NO_BUFFER ? "-" : names[idx];
}

void config_print(const Config *cfg)
{
    printf("Tamponlar: A=%d B=%d (0: kullanılmıyor)\n",
           cfg->buffer_size[0], cfg->buffer_size[1]);
    printf("Süre: %d sn, iş parçacığı sayısı: %d, iç içe kilit: %s\n",
           cfg->runtime_sec, cfg->thread_count, cfg->nested_locks ? "açık" : "kapalı");
    for (int i = 0; i < cfg->thread_count; i++) {
        const ThreadConfig *t = &cfg->threads[i];
        printf("  %-4s %s  giriş=%s  çıkış=%s  süre=%d ms\n", t->id,
               t->type == THREAD_PRODUCER ? "üretici " : "tüketici",
               buffer_name(t->input), buffer_name(t->output), t->period_ms);
    }
}
