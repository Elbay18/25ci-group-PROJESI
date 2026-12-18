/* main.c - Programın giriş noktası */
#include <stdio.h>
#include <stdlib.h>
#include "config.h"

int main(int argc, char *argv[])
{
    /* Yapılandırma dosyası komut satırından alınır */
    if (argc != 2) {
        fprintf(stderr, "Kullanım: %s <yapilandirma_dosyasi>\n", argv[0]);
        return EXIT_FAILURE;
    }

    Config cfg;
    if (config_load(argv[1], &cfg) != 0)
        return EXIT_FAILURE;

    config_print(&cfg);
    return EXIT_SUCCESS;
}
