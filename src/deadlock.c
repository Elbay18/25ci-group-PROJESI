/* deadlock.c - Kilitlenme tespiti (bekleme grafiği / wait-for graph)
 *
 * Düğümler iş parçacıklarıdır. T iş parçacığı U'nun tuttuğu bir kilidi
 * bekliyorsa T -> U kenarı vardır. Grafikte döngü varsa kilitlenme vardır.
 * Her iş parçacığı aynı anda en fazla bir kilit beklediği için her düğümün
 * en fazla bir çıkış kenarı vardır; yine de genel bir DFS kullanılmıştır. */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "deadlock.h"
#include "logger.h"
#include "common/utils.h"

typedef struct {
    char id[MAX_ID_LEN];
    int waiting;   /* beklenen tampon, -1: beklemiyor */
    int victim;    /* 1: kurban seçildi, kilitlerini bırakmalı */
} Node;

static pthread_mutex_t reg_lock = PTHREAD_MUTEX_INITIALIZER; /* kayıt defterini korur */
static Node nodes[MAX_THREADS];
static int node_count;
static int owner[BUFFER_COUNT] = { -1, -1 };  /* kilidi tutan düğüm, -1: boş */
static long total_deadlocks;

/* Kimliğe ait düğümü bulur, yoksa ekler. reg_lock altında çağrılmalı. */
static int find_node(const char *id)
{
    for (int i = 0; i < node_count; i++)
        if (strcmp(nodes[i].id, id) == 0)
            return i;
    if (node_count >= MAX_THREADS)
        return -1;
    strncpy(nodes[node_count].id, id, MAX_ID_LEN - 1);
    nodes[node_count].waiting = -1;
    return node_count++;
}

void dl_note_wait(const char *who, int buf)
{
    pthread_mutex_lock(&reg_lock);
    int n = find_node(who);
    if (n >= 0)
        nodes[n].waiting = buf;
    pthread_mutex_unlock(&reg_lock);
}

void dl_note_acquire(const char *who, int buf)
{
    pthread_mutex_lock(&reg_lock);
    int n = find_node(who);
    if (n >= 0) {
        owner[buf] = n;
        nodes[n].waiting = -1;
        nodes[n].victim = 0;   /* kilidi aldıysa döngü zaten bozulmuştur */
    }
    pthread_mutex_unlock(&reg_lock);
}

void dl_note_release(const char *who, int buf)
{
    pthread_mutex_lock(&reg_lock);
    int n = find_node(who);
    if (n >= 0 && owner[buf] == n)
        owner[buf] = -1;
    pthread_mutex_unlock(&reg_lock);
}

int dl_is_victim(const char *who)
{
    pthread_mutex_lock(&reg_lock);
    int n = find_node(who);
    int v = (n >= 0) && nodes[n].victim;
    pthread_mutex_unlock(&reg_lock);
    return v;
}

void dl_cancel_wait(const char *who)
{
    pthread_mutex_lock(&reg_lock);
    int n = find_node(who);
    if (n >= 0) {
        nodes[n].waiting = -1;
        nodes[n].victim = 0;
    }
    pthread_mutex_unlock(&reg_lock);
}

long dl_count(void)
{
    pthread_mutex_lock(&reg_lock);
    long c = total_deadlocks;
    pthread_mutex_unlock(&reg_lock);
    return c;
}

/* DFS: u'dan başlayıp döngü arar. Bulursa 1 döndürür; döngü path[cycle_start..len)
 * aralığındadır. color: 0=ziyaret edilmedi, 1=yolda, 2=bitti */
static int dfs(int u, const int *next, int *color, int *path, int *len, int *cycle_start)
{
    color[u] = 1;
    path[(*len)++] = u;

    int v = next[u];
    if (v >= 0) {
        if (color[v] == 1) {                 /* yoldaki bir düğüme döndük: döngü */
            for (int i = 0; i < *len; i++)
                if (path[i] == v)
                    *cycle_start = i;
            return 1;
        }
        if (color[v] == 0 && dfs(v, next, color, path, len, cycle_start))
            return 1;
    }
    color[u] = 2;
    (*len)--;
    return 0;
}

/* Bulunan döngüyü, bloke iş parçacıklarını ve kaynak çekişmesini günlüğe yazar.
 * reg_lock altında çağrılır. */
static void report_cycle(const int *cyc, int n)
{
    char line[200];
    size_t pos = 0;

    total_deadlocks++;
    for (int i = 0; i <= n && pos < sizeof(line); i++)
        pos += (size_t)snprintf(line + pos, sizeof(line) - pos, "%s%s",
                                nodes[cyc[i % n]].id, i < n ? " -> " : "");
    log_event(LOG_DEADLOCK, "KİLİTLENME #%ld tespit edildi (döngüsel bekleme): %s",
              total_deadlocks, line);

    for (int i = 0; i < n; i++) {
        int held = -1;
        for (int b = 0; b < BUFFER_COUNT; b++)
            if (owner[b] == cyc[i])
                held = b;
        log_event(LOG_DEADLOCK, "  %s: %c kilidini tutuyor, %c kilidini bekliyor",
                  nodes[cyc[i]].id, held >= 0 ? 'A' + held : '?',
                  'A' + nodes[cyc[i]].waiting);
    }

    /* Bloke olan tüm iş parçacıkları ve kaynak çekişmesi */
    for (int b = 0; b < BUFFER_COUNT; b++) {
        char waiters[120] = "";
        size_t wp = 0;
        int cnt = 0;

        for (int i = 0; i < node_count; i++) {
            if (nodes[i].waiting == b) {
                if (wp < sizeof(waiters))
                    wp += (size_t)snprintf(waiters + wp, sizeof(waiters) - wp, " %s", nodes[i].id);
                cnt++;
            }
        }
        if (cnt > 0)
            log_event(LOG_DEADLOCK, "  Kaynak çekişmesi: %c tutan=%s bekleyen(%d):%s",
                      'A' + b, owner[b] >= 0 ? nodes[owner[b]].id : "-", cnt, waiters);
    }

    /* Kurtarma: döngüdeki son iş parçacığı kurban olur ve kilitlerini bırakır */
    nodes[cyc[n - 1]].victim = 1;
    log_event(LOG_DEADLOCK, "  Kurban: %s (kilitlerini bırakacak)", nodes[cyc[n - 1]].id);
}

int deadlock_scan(void)
{
    int next[MAX_THREADS], color[MAX_THREADS], path[MAX_THREADS];
    int found = 0;

    pthread_mutex_lock(&reg_lock);

    /* Bekleme grafiğini kur: T -> kilidini beklediği tamponun sahibi */
    for (int i = 0; i < node_count; i++) {
        int w = nodes[i].waiting;

        next[i] = (w >= 0 && owner[w] >= 0 && owner[w] != i) ? owner[w] : -1;
        color[i] = 0;
    }

    for (int s = 0; s < node_count; s++) {
        int len = 0, cs = 0;

        if (color[s] != 0 || !dfs(s, next, color, path, &len, &cs))
            continue;

        /* Döngüdeki biri zaten kurban seçildiyse çözülmesi bekleniyor */
        int pending = 0;
        for (int i = cs; i < len; i++)
            if (nodes[path[i]].victim)
                pending = 1;
        if (!pending) {
            report_cycle(path + cs, len - cs);
            found++;
        }
        for (int i = 0; i < len; i++)
            color[path[i]] = 2;
    }

    pthread_mutex_unlock(&reg_lock);
    return found;
}

void *deadlock_monitor_main(void *arg)
{
    atomic_int *stop = arg;

    while (!atomic_load(stop)) {
        sleep_ms(DL_SCAN_MS);
        deadlock_scan();
    }
    return NULL;
}
