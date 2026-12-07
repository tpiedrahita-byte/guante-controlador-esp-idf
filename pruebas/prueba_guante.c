#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "guante.h"

enum { MEDIO = 2, INDICE = 3 };

static void probar_limites(void)
{
    guante_t guante = {0};
    bool contacto[GUANTE_NUM_DEDOS] = {false};
    contacto[INDICE] = true;
    for (unsigned muestra = 1; muestra < GUANTE_UMBRAL_CIERRE; ++muestra) {
        assert(!guante_filtrar(&guante, contacto));
    }
    assert(guante_filtrar(&guante, contacto) && guante.cerrado[INDICE] == 1);

    for (unsigned muestra = GUANTE_UMBRAL_CIERRE; muestra < GUANTE_CUENTA_MAX + 3; ++muestra) {
        assert(!guante_filtrar(&guante, contacto));
    }
    assert(guante.cuenta[INDICE] == GUANTE_CUENTA_MAX);
    contacto[INDICE] = false;
    for (unsigned muestra = 1; muestra < GUANTE_CUENTA_MAX; ++muestra) {
        assert(!guante_filtrar(&guante, contacto));
    }
    assert(guante_filtrar(&guante, contacto) && guante.cerrado[INDICE] == 0);
    assert(!guante_filtrar(&guante, contacto) && guante.cuenta[INDICE] == 0);
    puts("OK filtro: cierra en la muestra 16 y abre tras 40 lecturas desde saturación");
}

static void probar_dos_dedos(void)
{
    guante_t guante = {0};
    bool contacto[GUANTE_NUM_DEDOS] = {false, false, true, true, false};
    const uint8_t ambos[GUANTE_NUM_DEDOS] = {0, 0, 1, 1, 0};
    const uint8_t indice_solo[GUANTE_NUM_DEDOS] = {0, 0, 0, 1, 0};
    const uint8_t abiertos[GUANTE_NUM_DEDOS] = {0};
    for (unsigned muestra = 0; muestra < GUANTE_UMBRAL_CIERRE; ++muestra) {
        guante_filtrar(&guante, contacto);
    }
    assert(memcmp(guante.cerrado, ambos, sizeof ambos) == 0);

    contacto[MEDIO] = false;
    for (unsigned muestra = 0; muestra < GUANTE_UMBRAL_CIERRE; ++muestra) {
        guante_filtrar(&guante, contacto);
    }
    assert(memcmp(guante.cerrado, indice_solo, sizeof indice_solo) == 0);

    contacto[INDICE] = false;
    for (unsigned muestra = 0; muestra < GUANTE_CUENTA_MAX; ++muestra) {
        guante_filtrar(&guante, contacto);
    }
    assert(memcmp(guante.cerrado, abiertos, sizeof abiertos) == 0);
    puts("OK dedos independientes: 00110, 00010, 00000");
}

static void probar_trama(void)
{
    guante_t guante = {0};
    guante.cerrado[INDICE] = 1;
    uint8_t trama[GUANTE_TRAMA_BYTES];
    const uint8_t esperada[] = {0xAA, 0x55, 0x05, 0, 0, 0, 0x64, 0, 0x2C};
    guante_trama(&guante, trama);
    assert(sizeof esperada == sizeof trama && memcmp(trama, esperada, sizeof trama) == 0);
    puts("OK UART2: AA 55 05 00 00 00 64 00 2C");
}

int main(void)
{
    probar_limites();
    probar_dos_dedos();
    probar_trama();
    return 0;
}

