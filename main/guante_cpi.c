#include "guante_cpi.h"

#include <inttypes.h>
#include <stdio.h>

#include "esp_cpu.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "xtensa/xt_perf_consts.h"
#include "xtensa_perfmon_access.h"

enum {
    CONTADOR_CICLOS = 0,
    CONTADOR_INSTRUCCIONES = 1,
    MUESTRAS_POR_INFORME = 200,
};

static portMUX_TYPE seccion_medicion = portMUX_INITIALIZER_UNLOCKED;
static bool habilitado;
static uint64_t ciclos_total;
static uint64_t instrucciones_total;
static unsigned muestras;

void guante_cpi_iniciar(void)
{
    xtensa_perfmon_stop();
    habilitado =
        xtensa_perfmon_init(CONTADOR_CICLOS, XTPERF_CNT_CYCLES,
                            XTPERF_MASK_CYCLES, 0, -1) == ESP_OK &&
        xtensa_perfmon_init(CONTADOR_INSTRUCCIONES, XTPERF_CNT_INSN,
                            XTPERF_MASK_INSN_ALL, 0, -1) == ESP_OK;
    if (!habilitado) {
        ESP_LOGW("guante_cpi", "No se pudieron inicializar los dos contadores PMU");
    }
}

bool guante_filtrar_medido(guante_t *guante, const bool contacto[GUANTE_NUM_DEDOS])
{
    if (!habilitado) {
        return guante_filtrar(guante, contacto);
    }

    /* La tarea principal está fijada a un núcleo. La ventana mide solo el filtro. */
    portENTER_CRITICAL(&seccion_medicion);
    xtensa_perfmon_reset(CONTADOR_CICLOS);
    xtensa_perfmon_reset(CONTADOR_INSTRUCCIONES);
    xtensa_perfmon_start();
    const bool cambio = guante_filtrar(guante, contacto);
    xtensa_perfmon_stop();
    portEXIT_CRITICAL(&seccion_medicion);

    const uint32_t ciclos = xtensa_perfmon_value(CONTADOR_CICLOS);
    const uint32_t instrucciones = xtensa_perfmon_value(CONTADOR_INSTRUCCIONES);
    if (ciclos > 0 && instrucciones > 0 &&
        xtensa_perfmon_overflow(CONTADOR_CICLOS) == ESP_OK &&
        xtensa_perfmon_overflow(CONTADOR_INSTRUCCIONES) == ESP_OK) {
        ciclos_total += ciclos;
        instrucciones_total += instrucciones;
        ++muestras;
    } else {
        ESP_LOGW("guante_cpi", "Lectura inválida de PMU. Se suspende el perfilado");
        habilitado = false;
    }
    return cambio;
}

void guante_cpi_publicar(void)
{
    if (muestras < MUESTRAS_POR_INFORME) {
        return;
    }
    const double cpi = (double)ciclos_total / (double)instrucciones_total;
    printf("CPI filtro nucleo=%d muestras=%u ciclos=%" PRIu64
           " instrucciones=%" PRIu64 " CPI=%.3f\n",
           esp_cpu_get_core_id(), muestras, ciclos_total, instrucciones_total, cpi);
    ciclos_total = 0;
    instrucciones_total = 0;
    muestras = 0;
}

