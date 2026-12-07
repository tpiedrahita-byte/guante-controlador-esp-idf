#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    GUANTE_NUM_DEDOS = 5,
    GUANTE_CUENTA_MAX = 40,
    GUANTE_UMBRAL_CIERRE = 16,
    GUANTE_TRAMA_BYTES = 3 + GUANTE_NUM_DEDOS + 1,
};

typedef struct {
    uint8_t cuenta[GUANTE_NUM_DEDOS];
    uint8_t cerrado[GUANTE_NUM_DEDOS];
} guante_t;

bool guante_filtrar(guante_t *guante, const bool contacto[GUANTE_NUM_DEDOS]);
void guante_trama(const guante_t *guante, uint8_t trama[GUANTE_TRAMA_BYTES]);

