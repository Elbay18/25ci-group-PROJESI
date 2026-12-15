/* producer.h - Üretici iş parçacığı */
#ifndef PRODUCER_H
#define PRODUCER_H

/* pthread_create için giriş fonksiyonu; arg: ThreadArgs* */
void *producer_main(void *arg);

#endif
