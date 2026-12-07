#include "guante.h"

#include <stddef.h>

bool guante_filtrar(guante_t *guante, const bool contacto[GUANTE_NUM_DEDOS])
{
    bool cambio = false;
    for (size_t dedo = 0; dedo < GUANTE_NUM_DEDOS; ++dedo) {
        uint8_t cuenta = guante->cuenta[dedo];
        if (contacto[dedo] && cuenta < GUANTE_CUENTA_MAX) {
            ++cuenta;
        } else if (!contacto[dedo] && cuenta > 0) {
            --cuenta;
        }
        guante->cuenta[dedo] = cuenta;

        if (!guante->cerrado[dedo] && cuenta >= GUANTE_UMBRAL_CIERRE) {
            guante->cerrado[dedo] = 1;
            cambio = true;
        } else if (guante->cerrado[dedo] && cuenta == 0) {
            guante->cerrado[dedo] = 0;
            cambio = true;
        }
    }
    return cambio;
}

static uint8_t crc8(const uint8_t *datos, size_t longitud)
{
    uint8_t crc = 0;
    for (size_t i = 0; i < longitud; ++i) {
        crc ^= datos[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            const uint8_t polinomio = (crc & 0x80) ? 0x07 : 0;
            crc = (uint8_t)((crc << 1) ^ polinomio);
        }
    }
    return crc;
}

void guante_trama(const guante_t *guante, uint8_t trama[GUANTE_TRAMA_BYTES])
{
    trama[0] = 0xAA;
    trama[1] = 0x55;
    trama[2] = GUANTE_NUM_DEDOS;
    for (size_t dedo = 0; dedo < GUANTE_NUM_DEDOS; ++dedo) {
        trama[3 + dedo] = guante->cerrado[dedo] ? 100 : 0;
    }
    trama[GUANTE_TRAMA_BYTES - 1] = crc8(&trama[2], 1 + GUANTE_NUM_DEDOS);
}

