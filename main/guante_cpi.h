#pragma once

#include "guante.h"

void guante_cpi_iniciar(void);
bool guante_filtrar_medido(guante_t *guante, const bool contacto[GUANTE_NUM_DEDOS]);
void guante_cpi_publicar(void);

