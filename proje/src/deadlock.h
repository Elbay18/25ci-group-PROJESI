/* deadlock.h - Kilitlenme tespiti (bekleme grafiği / wait-for graph) */
#ifndef DEADLOCK_H
#define DEADLOCK_H

#define DL_SCAN_MS 20   /* izleme iş parçacığının tarama aralığı */

/* Tampon kilidi olaylarını kaydeden fonksiyonlar (buffer.c çağırır).
 * who: iş parçacığı kimliği, buf: tampon numarası (0=A, 1=B) */
void dl_note_wait(const char *who, int buf);     /* kilit için beklemeye başladı */
void dl_note_acquire(const char *who, int buf);  /* kilidi aldı */
void dl_note_release(const char *who, int buf);  /* kilidi bıraktı */
int  dl_is_victim(const char *who);              /* kurban seçildi mi? */
void dl_cancel_wait(const char *who);            /* beklemeyi bıraktı */

/* Grafiği bir kez tarar; bulunan yeni kilitlenme sayısını döndürür */
int deadlock_scan(void);

/* Şimdiye kadar tespit edilen toplam kilitlenme sayısı */
long dl_count(void);

/* İzleme iş parçacığı. arg: durdurma bayrağı (atomic_int *) */
void *deadlock_monitor_main(void *arg);

#endif
