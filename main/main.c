#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"

#include "lorawan.h"

static const char *TAG = "MAIN";

// ============================================================================
// CONFIGURACIÓN DE PINES (IDÉNTICOS A ARDUINO)
// ============================================================================

#define LORA_SCK   7
#define LORA_MISO  8
#define LORA_MOSI  9
#define LORA_NSS   41  // ← NOTA: En Arduino es 41, no 10
#define LORA_RST   42
#define LORA_BUSY  40  // ← NOTA: En Arduino es 40, no 41
#define LORA_DIO1  39  // ← NOTA: En Arduino es 39, not 40

// ============================================================================
// TAREA PRINCIPAL LORAWAN
// ============================================================================

void lorawan_task(void *pvParameters)
{
    esp_err_t ret;
    
    ESP_LOGI(TAG, "===========================================");
    ESP_LOGI(TAG, "  Nodo LoRaWAN - Test SPI Fix");
    ESP_LOGI(TAG, "  ESP32-S3 + SX1262");
    ESP_LOGI(TAG, "===========================================");
    
    // ------------------------------------------------------------------------
    // PRUEBA 1: Configuración SPI más conservadora
    // ------------------------------------------------------------------------
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "Configurando SPI (velocidad baja, modo compatible)...");
    
    spi_bus_config_t buscfg = {
        .miso_io_num = LORA_MISO,
        .mosi_io_num = LORA_MOSI,
        .sclk_io_num = LORA_SCK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 256,
    };
    
    ret = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error inicializando SPI bus: %s", esp_err_to_name(ret));
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "✓ SPI Bus inicializado");
    
    // ------------------------------------------------------------------------
    // CONFIGURACIÓN DE DISPOSITIVO SPI - VERSIÓN CONSERVADORA
    // ------------------------------------------------------------------------
    
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 500 * 1000,  // 500 kHz (más lento, más confiable)
        .mode = 0,                     // SPI Mode 0 (CPOL=0, CPHA=0)
        .spics_io_num = LORA_NSS,
        .queue_size = 7,
        .flags = 0,
        .pre_cb = NULL,
        .post_cb = NULL,
        .command_bits = 0,
        .address_bits = 0,
        .dummy_bits = 0,
        .cs_ena_pretrans = 2,         // 2 ciclos de pre-transmisión
        .cs_ena_posttrans = 2,        // 2 ciclos de post-transmisión
        .input_delay_ns = 50,         // 50ns delay en muestreo de MISO
    };
    
    spi_device_handle_t spi;
    ret = spi_bus_add_device(SPI2_HOST, &devcfg, &spi);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error añadiendo dispositivo SPI: %s", esp_err_to_name(ret));
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "✓ Dispositivo SPI configurado (500 kHz, Mode 0)");
    
    // ------------------------------------------------------------------------
    // INICIALIZAR SX1262 CON PINES CORRECTOS
    // ------------------------------------------------------------------------
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "Inicializando SX1262...");
    
    sx126x_t radio;
    sx126x_pins_t pins = {
        .reset = LORA_RST,
        .busy = LORA_BUSY,
        .dio1 = LORA_DIO1
    };
    
    ret = sx126x_init(&radio, &pins, spi);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error inicializando SX1262: %s", esp_err_to_name(ret));
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "✓ SX1262 inicializado");
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "Si ves '✓ Lectura SPI CORRECTA' arriba, el problema está resuelto!");
    ESP_LOGI(TAG, "");
    
    // ------------------------------------------------------------------------
    // INICIALIZAR STACK LORAWAN CON CREDENCIALES
    // ------------------------------------------------------------------------
    
    ESP_LOGI(TAG, "Inicializando stack LoRaWAN...");
    
    // Credenciales del código Arduino
    lorawan_credentials_t creds = {
        .dev_eui  = {0x70, 0xB3, 0xD5, 0x7E, 0xD0, 0x06, 0x5A, 0x2F},
        .join_eui = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        .app_key  = {0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6, 0x07, 0x18,
                    0x29, 0x3A, 0x4B, 0x5C, 0x6D, 0x7E, 0x8F, 0x90},
        .nwk_key  = {0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6, 0x07, 0x18,
                    0x29, 0x3A, 0x4B, 0x5C, 0x6D, 0x7E, 0x8F, 0x90}
    };
    
    lorawan_t lw;
    ret = lorawan_init(&lw, &radio, &creds, LORAWAN_REGION_US915);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error inicializando LoRaWAN: %s", esp_err_to_name(ret));
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "✓ Stack LoRaWAN inicializado");
    
    // ------------------------------------------------------------------------
    // JOIN OTAA
    // ------------------------------------------------------------------------
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "Intentando Join OTAA...");
    
    ret = lorawan_join_otaa(&lw);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error en Join OTAA: %s", esp_err_to_name(ret));
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "✓ Join exitoso!");
    
    // ------------------------------------------------------------------------
    // ENVIAR MENSAJE
    // ------------------------------------------------------------------------
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "Esperando 5 segundos antes de enviar uplink...");
    vTaskDelay(pdMS_TO_TICKS(5000));  
    ESP_LOGI(TAG, "Enviando mensaje de prueba...");
    
    uint8_t data[] = "Hola Mundo";
    ret = lorawan_send_unconfirmed(&lw, 1, data, sizeof(data) - 1);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error enviando mensaje: %s", esp_err_to_name(ret));
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "✓ Mensaje enviado exitosamente");
    
    // ------------------------------------------------------------------------
    // LOOP - ENVIAR CADA 30 SEGUNDOS
    // ------------------------------------------------------------------------
    
    uint32_t counter = 1;
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(30000));
        
        char msg[32];
        snprintf(msg, sizeof(msg), "Counter: %lu", counter++);
        
        ESP_LOGI(TAG, "Enviando: %s", msg);
        ret = lorawan_send_unconfirmed(&lw, 1, (uint8_t*)msg, strlen(msg));
        
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "✓ Mensaje #%lu enviado", counter - 1);
        } else {
            ESP_LOGE(TAG, "✗ Error enviando mensaje #%lu", counter - 1);
        }
    }
    
    vTaskDelete(NULL);
}

// ============================================================================
// APP MAIN
// ============================================================================

void app_main(void)
{
    // Inicializar NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // Crear tarea LoRaWAN
    xTaskCreate(lorawan_task, "lorawan_task", 8192, NULL, 5, NULL);
}