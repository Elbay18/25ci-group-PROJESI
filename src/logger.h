/* logger.h - Olay günlükleme (iş parçacığı güvenli) */
#ifndef LOGGER_H
#define LOGGER_H

/* Olay kategorileri */
typedef enum {
    LOG_SYS,       /* başlama, bitiş */
    LOG_ITEM,      /* öğe üretimi ve tüketimi */
    LOG_LOCK,      /* kilit alma ve bırakma */
    LOG_WAIT,      /* tampon dolu/boş nedeniyle bekleme */
    LOG_DEADLOCK   /* kilitlenme olayları */
} LogCategory;

/* Zaman damgasını sıfırlar ve günlük dosyasını açar.
 * verbose=0 iken ekrana LOG_LOCK ve LOG_WAIT yazılmaz; dosyaya her şey yazılır. */
int log_init(const char *path, int verbose);

/* Dosyayı kapatır */
void log_close(void);

/* printf biçiminde; başına başlangıçtan beri geçen ms ve kategori yazılır */
void log_event(LogCategory cat, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

#endif
