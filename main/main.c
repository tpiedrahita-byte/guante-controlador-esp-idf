#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_cpu.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#include "guante.h"
#include "guante_cpi.h"
#include "guante_spp.h"

enum {
    PERIODO_MUESTRA_US = 5000,
    PERIODO_UART_US = 50000,
    PERIODO_SPP_US = 200000,
    PERIODO_LED_US = 500000,
    UART_BAUD = 115200,
    UART_BUFFER_BYTES = 256,
};

static const char *const TAG = "guante";
static const gpio_num_t PIN_DEDO[GUANTE_NUM_DEDOS] = {
    GPIO_NUM_13, GPIO_NUM_14, GPIO_NUM_27, GPIO_NUM_26, GPIO_NUM_25
};
static const gpio_num_t PIN_LED = GPIO_NUM_2;

static void configurar_gpio(void)
{
    uint64_t mascara_dedos = 0;
    for (size_t dedo = 0; dedo < GUANTE_NUM_DEDOS; ++dedo) {
        mascara_dedos |= UINT64_C(1) << PIN_DEDO[dedo];
    }
    const gpio_config_t entradas = {
        .pin_bit_mask = mascara_dedos,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&entradas));
    const gpio_config_t salida = {
        .pin_bit_mask = UINT64_C(1) << PIN_LED,
        .mode = GPIO_MODE_OUTPUT,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&salida));
    ESP_ERROR_CHECK(gpio_set_level(PIN_LED, 0));
}

static void iniciar_uart2(void)
{
    const uart_config_t configuracion = {
        .baud_rate = UART_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_2, &configuracion));
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM_2, GPIO_NUM_17, GPIO_NUM_16,
                                UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_2, UART_BUFFER_BYTES, 0, 0, NULL, 0));
}

static bool enviar_uart2(const guante_t *guante)
{
    /* El transmisor vacío permite escribir la trama entera de una vez en el FIFO. */
    if (uart_wait_tx_done(UART_NUM_2, 0) != ESP_OK) {
        return false;
    }
    uint8_t trama[GUANTE_TRAMA_BYTES];
    guante_trama(guante, trama);
    return uart_tx_chars(UART_NUM_2, (const char *)trama, sizeof trama) == GUANTE_TRAMA_BYTES;
}

static void imprimir_dedos(const guante_t *guante)
{
    printf("dedos (men anu med ind pul): %u %u %u %u %u\n",
           (unsigned)guante->cerrado[0], (unsigned)guante->cerrado[1],
           (unsigned)guante->cerrado[2], (unsigned)guante->cerrado[3],
           (unsigned)guante->cerrado[4]);
}

void app_main(void)
{
    configurar_gpio();
    iniciar_uart2();

    esp_err_t spp = nvs_flash_init();
    if (spp == ESP_OK) {
        spp = guante_spp_iniciar();
    }
    if (spp != ESP_OK) {
        ESP_LOGW(TAG, "Bluetooth no disponible: %s", esp_err_to_name(spp));
    }

    guante_cpi_iniciar();
    printf("Guante listo (ESP-IDF, CPU configurada=%d MHz, nucleo=%d)\n",
           CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ, esp_cpu_get_core_id());

    guante_t guante = {0};
    bool led = false;
    bool pendiente_uart = false;
    bool pendiente_spp = false;
    int64_t ahora = esp_timer_get_time();
    int64_t ultima_muestra = ahora - PERIODO_MUESTRA_US;
    int64_t ultima_uart = ahora;
    int64_t ultimo_spp = ahora;
    int64_t ultimo_led = ahora;

    for (;;) {
        ahora = esp_timer_get_time();
        if (ahora - ultima_muestra >= PERIODO_MUESTRA_US) {
            ultima_muestra = ahora;
            bool contacto[GUANTE_NUM_DEDOS];
            for (size_t dedo = 0; dedo < GUANTE_NUM_DEDOS; ++dedo) {
                contacto[dedo] = gpio_get_level(PIN_DEDO[dedo]) == 0;
            }
            if (guante_filtrar_medido(&guante, contacto)) {
                imprimir_dedos(&guante);
                pendiente_uart = true;
                pendiente_spp = true;
            }
            guante_cpi_publicar();
        }

        if ((pendiente_uart || ahora - ultima_uart >= PERIODO_UART_US) &&
            enviar_uart2(&guante)) {
            ultima_uart = ahora;
            pendiente_uart = false;
        }
        if (spp == ESP_OK && (pendiente_spp || ahora - ultimo_spp >= PERIODO_SPP_US)) {
            if (guante_spp_enviar(&guante)) {
                ultimo_spp = ahora;
                pendiente_spp = false;
            }
        }
        if (ahora - ultimo_led >= PERIODO_LED_US) {
            ultimo_led = ahora;
            led = !led;
            gpio_set_level(PIN_LED, led);
        }
        vTaskDelay(1);  /* Cede hasta el próximo tick de FreeRTOS (1 ms nominal). */
    }
}

