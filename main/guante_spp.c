#include "guante_spp.h"

#include <stdio.h>

#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_check.h"
#include "esp_gap_bt_api.h"
#include "esp_spp_api.h"
#include "freertos/FreeRTOS.h"

static const char *const TAG = "guante_spp";
static const char *const NOMBRE_BT = "Guante_Sebas";
static portMUX_TYPE lock_spp = portMUX_INITIALIZER_UNLOCKED;
static uint32_t cliente;
static bool envio_activo;
static bool congestionado;

static void evento_gap(esp_bt_gap_cb_event_t evento, esp_bt_gap_cb_param_t *dato)
{
    switch (evento) {
    case ESP_BT_GAP_PIN_REQ_EVT: {
        esp_bt_pin_code_t pin = {'1', '2', '3', '4'};
        const bool aceptar = !dato->pin_req.min_16_digit;
        esp_bt_gap_pin_reply(dato->pin_req.bda, aceptar, aceptar ? 4 : 0, pin);
        break;
    }
    case ESP_BT_GAP_CFM_REQ_EVT:
        esp_bt_gap_ssp_confirm_reply(dato->cfm_req.bda, true);
        break;
    default:
        break;
    }
}

static void evento_spp(esp_spp_cb_event_t evento, esp_spp_cb_param_t *dato)
{
    switch (evento) {
    case ESP_SPP_INIT_EVT:
        if (dato->init.status == ESP_SPP_SUCCESS) {
            esp_spp_start_srv(ESP_SPP_SEC_AUTHENTICATE, ESP_SPP_ROLE_SLAVE, 0, "GuanteSPP");
        } else {
            ESP_LOGW(TAG, "Falló la inicialización SPP: %d", dato->init.status);
        }
        break;
    case ESP_SPP_START_EVT:
        if (dato->start.status == ESP_SPP_SUCCESS) {
            esp_bt_gap_set_device_name(NOMBRE_BT);
            esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);
        } else {
            ESP_LOGW(TAG, "Falló el inicio del servidor SPP: %d", dato->start.status);
        }
        break;
    case ESP_SPP_SRV_OPEN_EVT: {
        if (dato->srv_open.status != ESP_SPP_SUCCESS) {
            break;
        }
        portENTER_CRITICAL(&lock_spp);
        const bool disponible = cliente == 0;
        if (disponible) {
            cliente = dato->srv_open.handle;
            envio_activo = false;
            congestionado = false;
        }
        portEXIT_CRITICAL(&lock_spp);
        if (!disponible) {
            esp_spp_disconnect(dato->srv_open.handle);
        }
        break;
    }
    case ESP_SPP_CLOSE_EVT:
        portENTER_CRITICAL(&lock_spp);
        if (cliente == dato->close.handle) {
            cliente = 0;
            envio_activo = false;
            congestionado = false;
        }
        portEXIT_CRITICAL(&lock_spp);
        break;
    case ESP_SPP_WRITE_EVT:
        portENTER_CRITICAL(&lock_spp);
        if (cliente == dato->write.handle) {
            envio_activo = false;
            congestionado = dato->write.cong;
        }
        portEXIT_CRITICAL(&lock_spp);
        break;
    case ESP_SPP_CONG_EVT:
        portENTER_CRITICAL(&lock_spp);
        if (cliente == dato->cong.handle) {
            congestionado = dato->cong.cong;
        }
        portEXIT_CRITICAL(&lock_spp);
        break;
    default:
        break;
    }
}

esp_err_t guante_spp_iniciar(void)
{
    esp_bt_controller_config_t controlador = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_bt_controller_init(&controlador), TAG, "Controlador");
    ESP_RETURN_ON_ERROR(esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT), TAG, "Modo clásico");
    ESP_RETURN_ON_ERROR(esp_bluedroid_init(), TAG, "Inicio de Bluedroid");
    ESP_RETURN_ON_ERROR(esp_bluedroid_enable(), TAG, "Activación de Bluedroid");
    ESP_RETURN_ON_ERROR(esp_bt_gap_register_callback(evento_gap), TAG, "Callback GAP");
    ESP_RETURN_ON_ERROR(esp_spp_register_callback(evento_spp), TAG, "Callback SPP");

    uint8_t capacidad = ESP_BT_IO_CAP_NONE;
    ESP_RETURN_ON_ERROR(esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE,
                                                     &capacidad, sizeof capacidad),
                        TAG, "Emparejamiento SSP");
    esp_bt_pin_code_t pin = {0};
    ESP_RETURN_ON_ERROR(esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_VARIABLE, 0, pin), TAG, "PIN");

    const esp_spp_cfg_t config_spp = {
        .mode = ESP_SPP_MODE_CB,
        .enable_l2cap_ertm = true,
    };
    return esp_spp_enhanced_init(&config_spp);
}

bool guante_spp_enviar(const guante_t *guante)
{
    portENTER_CRITICAL(&lock_spp);
    const uint32_t destino = cliente;
    const bool listo = destino != 0 && !envio_activo && !congestionado;
    if (listo) {
        envio_activo = true;
    }
    portEXIT_CRITICAL(&lock_spp);
    if (!listo) {
        return false;
    }

    char mensaje[3 + 4 * GUANTE_NUM_DEDOS];
    const int longitud = snprintf(mensaje, sizeof mensaje, "G,%u,%u,%u,%u,%u\n",
                                  guante->cerrado[0] ? 100u : 0u,
                                  guante->cerrado[1] ? 100u : 0u,
                                  guante->cerrado[2] ? 100u : 0u,
                                  guante->cerrado[3] ? 100u : 0u,
                                  guante->cerrado[4] ? 100u : 0u);
    if (esp_spp_write(destino, longitud, (uint8_t *)mensaje) == ESP_OK) {
        return true;
    }

    portENTER_CRITICAL(&lock_spp);
    if (cliente == destino) {
        envio_activo = false;
    }
    portEXIT_CRITICAL(&lock_spp);
    return false;
}

