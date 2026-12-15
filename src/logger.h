/* logger.h - Olay günlükleme (iş parçacığı güvenli) */
#ifndef LOGGER_H
#define LOGGER_H

/* Zaman damgası sıfırlanır; günlük başlar */
void log_init(void);

/* printf biçiminde, başına başlangıçtan beri geçen ms yazılır */
void log_msg(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif
