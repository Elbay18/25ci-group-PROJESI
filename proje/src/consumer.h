/* consumer.h - Tüketici iş parçacığı */
#ifndef CONSUMER_H
#define CONSUMER_H

/* pthread_create için giriş fonksiyonu; arg: ThreadArgs* */
void *consumer_main(void *arg);

#endif
