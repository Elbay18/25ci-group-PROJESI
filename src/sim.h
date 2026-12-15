/* sim.h - İş parçacıklarının ortak kullandığı yapılar */
#ifndef SIM_H
#define SIM_H

#include <stdatomic.h>
#include "buffer.h"
#include "config.h"

typedef struct {
    const ThreadConfig *cfg;  /* bu iş parçacığının yapılandırması */
    Buffer *buffers;          /* BUFFER_COUNT elemanlı dizi (A, B) */
    atomic_int *stop;         /* 1 olunca iş parçacığı çıkar */
    long count;               /* üretilen veya tüketilen eleman sayısı */
    int nested_locks;         /* yapılandırmadaki iç içe kilit seçeneği */
} ThreadArgs;

#endif
