#pragma once

#include "esp_err.h"
#include "guante.h"

esp_err_t guante_spp_iniciar(void);
bool guante_spp_enviar(const guante_t *guante);

