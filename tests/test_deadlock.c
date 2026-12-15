/* test_deadlock.c - Bekleme grafiği ile kilitlenme tespiti testleri */
#include <stdio.h>
#include <stdlib.h>
#include "../src/deadlock.h"
#include "../src/logger.h"

#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("BAŞARISIZ: %s\n", msg); exit(EXIT_FAILURE); } \
    printf("TAMAM: %s\n", msg); } while (0)

int main(void)
{
    log_init("/dev/null", 0);

    /* T1 A'yı tutuyor ve B'yi bekliyor; T2 B'yi tutmuyor: döngü yok */
    dl_note_acquire("T1", 0);
    dl_note_wait("T1", 1);
    CHECK(deadlock_scan() == 0, "döngü yokken kilitlenme bildirilmedi");

    /* T2 B'yi alıp A'yı beklerse T1 -> T2 -> T1 döngüsü oluşur */
    dl_note_acquire("T2", 1);
    dl_note_wait("T2", 0);
    CHECK(deadlock_scan() == 1, "T1-T2 kilitlenmesi tespit edildi");
    CHECK(dl_count() == 1, "kilitlenme sayacı 1");
    CHECK(deadlock_scan() == 0, "aynı kilitlenme tekrar sayılmadı (kurban bekleniyor)");

    /* Kurban beklemeyi bırakıp kilidini serbest bırakınca çözülür */
    int victim = dl_is_victim("T2") ? 2 : 1;
    CHECK(dl_is_victim("T1") != dl_is_victim("T2"), "tam olarak bir kurban seçildi");
    if (victim == 2) { dl_cancel_wait("T2"); dl_note_release("T2", 1); }
    else             { dl_cancel_wait("T1"); dl_note_release("T1", 0); }
    CHECK(deadlock_scan() == 0, "çözümden sonra kilitlenme yok");
    return EXIT_SUCCESS;
}
