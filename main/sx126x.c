#include "sx126x.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "SX126X";

#define BUSY_TIMEOUT_MS 1000

// ============================================================================
// FUNCIONES PRIVADAS DE COMUNICACIÓN SPI
// ============================================================================

void sx126x_wait_on_busy(sx126x_t *dev)
{
    // Pin BUSY reactivado - ahora que los pines están correctos
    uint32_t start = xTaskGetTickCount() * portTICK_PERIOD_MS;
    while (gpio_get_level(dev->pins.busy) == 1) {
        taskYIELD();
        if ((xTaskGetTickCount() * portTICK_PERIOD_MS - start) >= BUSY_TIMEOUT_MS) {
            ESP_LOGW(TAG, "BUSY timeout!");
            return;
        }
    }
}

static esp_err_t sx126x_write_command(sx126x_t *dev, uint8_t cmd, uint8_t *data, uint8_t len)
{
    uint8_t tx_buf[256];
    spi_transaction_t t;
    
    if (len + 1 > 256) return ESP_ERR_INVALID_SIZE;
    
    sx126x_wait_on_busy(dev);
    
    tx_buf[0] = cmd;
    if (data != NULL && len > 0) {
        memcpy(&tx_buf[1], data, len);
    }
    
    memset(&t, 0, sizeof(t));
    t.length = (len + 1) * 8;
    t.tx_buffer = tx_buf;
    esp_err_t ret = spi_device_transmit(dev->spi, &t);
    
    sx126x_wait_on_busy(dev);
    return ret;
}

static esp_err_t sx126x_read_command(sx126x_t *dev, uint8_t cmd, uint8_t *data, uint8_t len)
{
    uint8_t tx_buf[256];
    uint8_t rx_buf[256];
    spi_transaction_t t;
    
    if (len + 2 > 256) return ESP_ERR_INVALID_SIZE;
    
    sx126x_wait_on_busy(dev);
    
    tx_buf[0] = cmd;
    memset(&tx_buf[1], 0x00, len + 1);
    
    memset(&t, 0, sizeof(t));
    t.length = (len + 2) * 8;
    t.tx_buffer = tx_buf;
    t.rx_buffer = rx_buf;
    esp_err_t ret = spi_device_transmit(dev->spi, &t);
    
    if (ret == ESP_OK && data != NULL) {
        memcpy(data, &rx_buf[2], len);
    }
    
    sx126x_wait_on_busy(dev);
    return ret;
}

// ============================================================================
// FUNCIONES PÚBLICAS
// ============================================================================

esp_err_t sx126x_reset(sx126x_t *dev)
{
    gpio_set_level(dev->pins.reset, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(dev->pins.reset, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    sx126x_wait_on_busy(dev);
    return ESP_OK;
}

esp_err_t sx126x_set_standby(sx126x_t *dev, uint8_t mode)
{
    return sx126x_write_command(dev, SX126X_CMD_SET_STANDBY, &mode, 1);
}

esp_err_t sx126x_set_packet_type(sx126x_t *dev, uint8_t packet_type)
{
    return sx126x_write_command(dev, SX126X_CMD_SET_PACKET_TYPE, &packet_type, 1);
}

esp_err_t sx126x_set_rf_frequency(sx126x_t *dev, uint32_t freq)
{
    uint32_t freq_reg = (uint32_t)((double)freq / (double)32000000.0 * (double)33554432.0);
    uint8_t buf[4];
    buf[0] = (freq_reg >> 24) & 0xFF;
    buf[1] = (freq_reg >> 16) & 0xFF;
    buf[2] = (freq_reg >> 8) & 0xFF;
    buf[3] = freq_reg & 0xFF;
    return sx126x_write_command(dev, SX126X_CMD_SET_RF_FREQUENCY, buf, 4);
}

esp_err_t sx126x_set_tx_params(sx126x_t *dev, int8_t power, uint8_t ramp_time)
{
    uint8_t buf[2];
    buf[0] = power;
    buf[1] = ramp_time;
    return sx126x_write_command(dev, SX126X_CMD_SET_TX_PARAMS, buf, 2);
}

esp_err_t sx126x_set_modulation_params_lora(sx126x_t *dev, uint8_t sf, uint8_t bw, uint8_t cr, uint8_t ldro)
{
    uint8_t buf[4];
    buf[0] = sf;
    buf[1] = bw;
    buf[2] = cr;
    buf[3] = ldro;
    return sx126x_write_command(dev, SX126X_CMD_SET_MODULATION_PARAMS, buf, 4);
}

esp_err_t sx126x_set_packet_params_lora(sx126x_t *dev, uint16_t preamble_len, uint8_t header_type, 
                                         uint8_t payload_len, uint8_t crc, uint8_t invert_iq)
{
    uint8_t buf[6];
    buf[0] = (preamble_len >> 8) & 0xFF;
    buf[1] = preamble_len & 0xFF;
    buf[2] = header_type;
    buf[3] = payload_len;
    buf[4] = crc;
    buf[5] = invert_iq;
    return sx126x_write_command(dev, SX126X_CMD_SET_PACKET_PARAMS, buf, 6);
}

esp_err_t sx126x_set_buffer_base_address(sx126x_t *dev, uint8_t tx_base, uint8_t rx_base)
{
    uint8_t buf[2];
    buf[0] = tx_base;
    buf[1] = rx_base;
    return sx126x_write_command(dev, SX126X_CMD_SET_BUFFER_BASE_ADDRESS, buf, 2);
}

esp_err_t sx126x_write_buffer(sx126x_t *dev, uint8_t offset, uint8_t *data, uint8_t len)
{
    uint8_t tx_buf[256];
    spi_transaction_t t;
    
    if (len + 2 > 256) return ESP_ERR_INVALID_SIZE;
    
    sx126x_wait_on_busy(dev);
    
    tx_buf[0] = SX126X_CMD_WRITE_BUFFER;
    tx_buf[1] = offset;
    memcpy(&tx_buf[2], data, len);
    
    memset(&t, 0, sizeof(t));
    t.length = (len + 2) * 8;
    t.tx_buffer = tx_buf;
    esp_err_t ret = spi_device_transmit(dev->spi, &t);
    
    sx126x_wait_on_busy(dev);
    return ret;
}

esp_err_t sx126x_read_buffer(sx126x_t *dev, uint8_t offset, uint8_t *data, uint8_t len)
{
    uint8_t tx_buf[256];
    uint8_t rx_buf[256];
    spi_transaction_t t;
    
    if (len + 3 > 256) return ESP_ERR_INVALID_SIZE;
    
    sx126x_wait_on_busy(dev);
    
    tx_buf[0] = SX126X_CMD_READ_BUFFER;
    tx_buf[1] = offset;
    memset(&tx_buf[2], 0x00, len + 1);
    
    memset(&t, 0, sizeof(t));
    t.length = (len + 3) * 8;
    t.tx_buffer = tx_buf;
    t.rx_buffer = rx_buf;
    esp_err_t ret = spi_device_transmit(dev->spi, &t);
    
    if (ret == ESP_OK && data != NULL) {
        memcpy(data, &rx_buf[3], len);
    }
    
    sx126x_wait_on_busy(dev);
    return ret;
}

esp_err_t sx126x_set_dio_irq_params(sx126x_t *dev, uint16_t irq_mask, uint16_t dio1_mask, 
                                     uint16_t dio2_mask, uint16_t dio3_mask)
{
    uint8_t buf[8];
    buf[0] = (irq_mask >> 8) & 0xFF;
    buf[1] = irq_mask & 0xFF;
    buf[2] = (dio1_mask >> 8) & 0xFF;
    buf[3] = dio1_mask & 0xFF;
    buf[4] = (dio2_mask >> 8) & 0xFF;
    buf[5] = dio2_mask & 0xFF;
    buf[6] = (dio3_mask >> 8) & 0xFF;
    buf[7] = dio3_mask & 0xFF;
    return sx126x_write_command(dev, SX126X_CMD_SET_DIO_IRQ_PARAMS, buf, 8);
}

uint16_t sx126x_get_irq_status(sx126x_t *dev)
{
    // Protocolo Semtech: [CMD] [NOP→Status] [NOP→IRQ_H] [NOP→IRQ_L]
    // Todo en UNA transacción con NSS bajo
    uint8_t tx_buf[4] = {SX126X_CMD_GET_IRQ_STATUS, 0x00, 0x00, 0x00};
    uint8_t rx_buf[4] = {0};
    spi_transaction_t t;
    
    sx126x_wait_on_busy(dev);
    
    memset(&t, 0, sizeof(t));
    t.length = 32;  // 4 bytes = 32 bits
    t.tx_buffer = tx_buf;
    t.rx_buffer = rx_buf;
    spi_device_transmit(dev->spi, &t);
    
    sx126x_wait_on_busy(dev);
    
    // rx_buf[0] = Eco del comando (ignorar)
    // rx_buf[1] = Status byte (ignorar)
    // rx_buf[2] = IRQ high byte
    // rx_buf[3] = IRQ low byte
    uint16_t irq = (rx_buf[2] << 8) | rx_buf[3];
    
    ESP_LOGI("SX126X_IRQ", "IRQ=0x%04X [CMD:%02X Status:%02X H:%02X L:%02X]", 
             irq, rx_buf[0], rx_buf[1], rx_buf[2], rx_buf[3]);
    
    return irq;
}

esp_err_t sx126x_clear_irq_status(sx126x_t *dev, uint16_t clear_mask)
{
    uint8_t buf[2];
    buf[0] = (clear_mask >> 8) & 0xFF;
    buf[1] = clear_mask & 0xFF;
    return sx126x_write_command(dev, SX126X_CMD_CLEAR_IRQ_STATUS, buf, 2);
}

esp_err_t sx126x_set_tx(sx126x_t *dev, uint32_t timeout)
{
    uint8_t buf[3];
    buf[0] = (timeout >> 16) & 0xFF;
    buf[1] = (timeout >> 8) & 0xFF;
    buf[2] = timeout & 0xFF;
    
    ESP_LOGI("SX126X_TX", "Enviando comando SET_TX (timeout: 0x%06X)", timeout);
    
    esp_err_t ret = sx126x_write_command(dev, SX126X_CMD_SET_TX, buf, 3);
    if (ret != ESP_OK) {
        ESP_LOGE("SX126X_TX", "Error enviando SET_TX: %s", esp_err_to_name(ret));
        return ret;
    }
    
    ESP_LOGI("SX126X_TX", "Esperando BUSY después de SET_TX...");
    sx126x_wait_on_busy(dev);  // Esperar PA ramp-up
    ESP_LOGI("SX126X_TX", "BUSY liberado, radio en modo TX");
    
    // Pequeño delay para que los flags de IRQ se estabilicen
    vTaskDelay(pdMS_TO_TICKS(10));
    
    return ret;
}

esp_err_t sx126x_set_rx(sx126x_t *dev, uint32_t timeout)
{
    uint8_t buf[3];
    buf[0] = (timeout >> 16) & 0xFF;
    buf[1] = (timeout >> 8) & 0xFF;
    buf[2] = timeout & 0xFF;
    return sx126x_write_command(dev, SX126X_CMD_SET_RX, buf, 3);
}

esp_err_t sx126x_get_rx_buffer_status(sx126x_t *dev, uint8_t *payload_len, uint8_t *rx_start_ptr)
{
    uint8_t buf[2];
    esp_err_t ret = sx126x_read_command(dev, SX126X_CMD_GET_RX_BUFFER_STATUS, buf, 2);
    if (ret == ESP_OK) {
        *payload_len = buf[0];
        *rx_start_ptr = buf[1];
    }
    return ret;
}

esp_err_t sx126x_calibrate_image(sx126x_t *dev, uint32_t freq)
{
    uint8_t buf[2];
    
    if (freq > 900000000) {
        buf[0] = 0xE1;
        buf[1] = 0xE9;
    } else if (freq > 850000000) {
        buf[0] = 0xD7;
        buf[1] = 0xDB;
    } else if (freq > 770000000) {
        buf[0] = 0xC1;
        buf[1] = 0xC5;
    } else if (freq > 460000000) {
        buf[0] = 0x75;
        buf[1] = 0x81;
    } else if (freq > 425000000) {
        buf[0] = 0x6B;
        buf[1] = 0x6F;
    } else {
        buf[0] = 0x6B;
        buf[1] = 0x6F;
    }
    
    return sx126x_write_command(dev, SX126X_CMD_CALIBRATE_IMAGE, buf, 2);
}

esp_err_t sx126x_set_pa_config(sx126x_t *dev, uint8_t pa_duty_cycle, uint8_t hp_max, 
                                uint8_t device_sel, uint8_t pa_lut)
{
    uint8_t buf[4];
    buf[0] = pa_duty_cycle;
    buf[1] = hp_max;
    buf[2] = device_sel;
    buf[3] = pa_lut;
    return sx126x_write_command(dev, SX126X_CMD_SET_PA_CONFIG, buf, 4);
}

esp_err_t sx126x_set_regulator_mode(sx126x_t *dev, uint8_t mode)
{
    return sx126x_write_command(dev, SX126X_CMD_SET_REGULATOR_MODE, &mode, 1);
}

esp_err_t sx126x_set_dio2_as_rf_switch(sx126x_t *dev, uint8_t enable)
{
    return sx126x_write_command(dev, SX126X_CMD_SET_DIO2_AS_RF_SWITCH_CTRL, &enable, 1);
}

esp_err_t sx126x_set_dio3_as_tcxo_ctrl(sx126x_t *dev, uint8_t voltage, uint32_t delay)
{
    uint8_t buf[4];
    buf[0] = voltage;
    buf[1] = (delay >> 16) & 0xFF;
    buf[2] = (delay >> 8) & 0xFF;
    buf[3] = delay & 0xFF;
    return sx126x_write_command(dev, SX126X_CMD_SET_DIO3_AS_TCXO_CTRL, buf, 4);
}

esp_err_t sx126x_calibrate(sx126x_t *dev, uint8_t calib_param)
{
    return sx126x_write_command(dev, SX126X_CMD_CALIBRATE, &calib_param, 1);
}

esp_err_t sx126x_write_register(sx126x_t *dev, uint16_t addr, uint8_t *data, uint8_t len)
{
    uint8_t tx_buf[256];
    spi_transaction_t t;
    
    if (len + 3 > 256) return ESP_ERR_INVALID_SIZE;
    
    sx126x_wait_on_busy(dev);
    
    tx_buf[0] = SX126X_CMD_WRITE_REGISTER;
    tx_buf[1] = (addr >> 8) & 0xFF;
    tx_buf[2] = addr & 0xFF;
    memcpy(&tx_buf[3], data, len);
    
    memset(&t, 0, sizeof(t));
    t.length = (len + 3) * 8;
    t.tx_buffer = tx_buf;
    esp_err_t ret = spi_device_transmit(dev->spi, &t);
    
    sx126x_wait_on_busy(dev);
    return ret;
}

esp_err_t sx126x_read_register(sx126x_t *dev, uint16_t addr, uint8_t *data, uint8_t len)
{
    uint8_t tx_buf[256];
    uint8_t rx_buf[256];
    spi_transaction_t t;
    
    if (len + 4 > 256) return ESP_ERR_INVALID_SIZE;
    
    sx126x_wait_on_busy(dev);
    
    tx_buf[0] = SX126X_CMD_READ_REGISTER;
    tx_buf[1] = (addr >> 8) & 0xFF;
    tx_buf[2] = addr & 0xFF;
    memset(&tx_buf[3], 0x00, len + 1);
    
    memset(&t, 0, sizeof(t));
    t.length = (len + 4) * 8;
    t.tx_buffer = tx_buf;
    t.rx_buffer = rx_buf;
    esp_err_t ret = spi_device_transmit(dev->spi, &t);
    
    if (ret == ESP_OK && data != NULL) {
        memcpy(data, &rx_buf[4], len);
    }
    
    sx126x_wait_on_busy(dev);
    return ret;
}

// ============================================================================
// INICIALIZACIÓN COMPLETA - CONFIGURACIÓN Wio-SX1262
// ============================================================================

esp_err_t sx126x_init(sx126x_t *dev, sx126x_pins_t *pins, spi_device_handle_t spi_handle)
{
    esp_err_t ret;
    
    dev->spi = spi_handle;
    dev->pins = *pins;
    
    // Configurar pines GPIO
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << pins->busy),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);
    
    gpio_set_direction(pins->reset, GPIO_MODE_OUTPUT);
    gpio_set_level(pins->reset, 1);
    
    if (pins->dio1 != GPIO_NUM_NC) {
        io_conf.pin_bit_mask = (1ULL << pins->dio1);
        gpio_config(&io_conf);
    }
    
    // ========================================================================
    // SECUENCIA COMPLETA DE INICIALIZACIÓN - Wio-SX1262
    // ========================================================================
    
    ESP_LOGI(TAG, "Iniciando secuencia completa de inicialización...");
    
    // PASO 1: Reset físico
    ESP_LOGI(TAG, "1. Reset físico");
    ret = sx126x_reset(dev);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Reset falló");
        return ret;
    }
    
    // PASO 2: Configurar TCXO (Wio-SX1262 usa 1.8V)
    ESP_LOGI(TAG, "2. Configurando TCXO (1.8V - Wio-SX1262)");
    ret = sx126x_set_dio3_as_tcxo_ctrl(dev, 0x02, 0x00000040);  // 0x02 = 1.8V, delay ~1ms
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "TCXO setup falló");
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    
    // PASO 3: Standby
    ESP_LOGI(TAG, "3. Modo Standby RC");
    ret = sx126x_set_standby(dev, SX126X_STANDBY_RC);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Standby falló");
        return ret;
    }
    
    // PASO 4: Configurar regulador (DC-DC recomendado)
    ESP_LOGI(TAG, "4. Configurando regulador DC-DC");
    ret = sx126x_set_regulator_mode(dev, SX126X_REGULATOR_DC_DC);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Set regulator falló");
        return ret;
    }
    
    // PASO 5: Calibrar TODO
    ESP_LOGI(TAG, "5. Calibrando módulo (ALL)");
    ret = sx126x_calibrate(dev, SX126X_CALIBRATE_ALL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Calibrate falló");
        return ret;
    }
    sx126x_wait_on_busy(dev);
    
    // PASO 6: CRÍTICO - DIO2 como RF Switch
    //ESP_LOGI(TAG, "6. Configurando DIO2 como RF Switch (escritura directa permanente)");
    //uint8_t dio2_val = 0x01;
    //ret = sx126x_write_register(dev, 0x0580, &dio2_val, 1);
    //if (ret != ESP_OK) {
    //    ESP_LOGE(TAG, "DIO2 RF switch falló");
    //    return ret;
    //}
    //vTaskDelay(pdMS_TO_TICKS(5)); // Espera para que tome efecto

    // Verificar que se escribió correctamente
    //uint8_t dio2_read = 0;
    //sx126x_read_register(dev, 0x0580, &dio2_read, 1);
    //ESP_LOGI(TAG, "   DIO2 configurado: 0x%02X %s", dio2_read, 
    //        (dio2_read == 0x01) ? "✓" : "✗ ERROR");
    
    // PASO 7: Tipo de paquete LoRa
    ESP_LOGI(TAG, "7. Set packet type: LoRa");
    ret = sx126x_set_packet_type(dev, SX126X_PACKET_TYPE_LORA);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Set packet type falló");
        return ret;
    }
    

    // Verificar
    uint8_t sync_read[2];
    sx126x_read_register(dev, 0x0740, sync_read, 2);
    ESP_LOGI(TAG, "Test 2 - Registro 0x0740 (SyncWord):");
    ESP_LOGI(TAG, "  Bytes leídos: [0x%02X, 0x%02X]", sync_read[0], sync_read[1]);

    // PASO 8: Calibrar imagen para 915MHz
    ESP_LOGI(TAG, "8. Calibrar imagen (915MHz)");
    ret = sx126x_calibrate_image(dev, 915000000);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Calibrate image falló");
        return ret;
    }
    
    // PASO 9: Configurar PA (SX1262 high power)
    ESP_LOGI(TAG, "9. Configurando PA");
    ret = sx126x_set_pa_config(dev, 0x04, 0x07, 0x00, 0x01);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "PA config falló");
        return ret;
    }
    
    // PASO 10: OCP (Over Current Protection) - 140mA
    ESP_LOGI(TAG, "10. Configurando OCP (140mA)");
    uint8_t ocp = 0x38;
    ret = sx126x_write_register(dev, 0x08E7, &ocp, 1);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "OCP config falló");
        return ret;
    }
    
    // PASO 11: Configuración LoRa por defecto
    ESP_LOGI(TAG, "11. Configuración LoRa por defecto");
    
    // Frecuencia 915MHz
    ret = sx126x_set_rf_frequency(dev, 915000000);
    if (ret != ESP_OK) return ret;
    
    // Modulación: SF7, BW125, CR 4/5, LDRO off
    ret = sx126x_set_modulation_params_lora(dev, 
                                             SX126X_LORA_SF7,
                                             SX126X_LORA_BW_125,
                                             SX126X_LORA_CR_4_5,
                                             0x00);
    if (ret != ESP_OK) return ret;
    
    // Potencia TX: 14dBm, ramp 200us
    ret = sx126x_set_tx_params(dev, 14, 0x04);
    if (ret != ESP_OK) return ret;
    
    // Buffer base addresses
    ret = sx126x_set_buffer_base_address(dev, 0x00, 0x00);
    if (ret != ESP_OK) return ret;
    
    // PRUEBA DIAGNÓSTICA: Verificar lectura SPI
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "=== PRUEBA DE LECTURA SPI ===");
    
    // Test 1: Comando GET_STATUS (0xC0) - lectura más simple
    uint8_t cmd = 0xC0;  // GET_STATUS
    uint8_t status = 0;
    spi_transaction_t t_status;
    memset(&t_status, 0, sizeof(t_status));
    t_status.length = 16;  // 2 bytes
    t_status.tx_buffer = &cmd;
    t_status.rx_buffer = &status;
    
    spi_device_transmit(dev->spi, &t_status);
    ESP_LOGI(TAG, "Test 1 - GET_STATUS (0xC0):");
    ESP_LOGI(TAG, "  Byte recibido: 0x%02X", status);
    ESP_LOGI(TAG, "  Bits 6-4 (mode): %d (esperado: 2=STDBY_RC o 3=STDBY_XOSC)", (status >> 4) & 0x07);
    
    // Test 2: Leer registro 0x0740 (SyncWord) - debería ser 0x1424 para LoRaWAN
    uint8_t sync_word[2];
    ret = sx126x_read_register(dev, 0x0740, sync_word, 2);
    ESP_LOGI(TAG, "Test 2 - Registro 0x0740 (SyncWord):");
    ESP_LOGI(TAG, "  Bytes leídos: [0x%02X, 0x%02X]", sync_word[0], sync_word[1]);
    ESP_LOGI(TAG, "  Valor esperado: [0x14, 0x24] (LoRaWAN)");
    
    // Diagnóstico
    if (sync_word[0] == 0x14 && sync_word[1] == 0x24) {
        ESP_LOGI(TAG, "  ✓ Lectura SPI CORRECTA - MISO funciona");
    } else if (sync_word[0] == sync_word[1]) {
        ESP_LOGE(TAG, "  ✗ ERROR: Bytes idénticos [0x%02X, 0x%02X]", sync_word[0], sync_word[1]);
        ESP_LOGE(TAG, "  ✗ Problema: MISO (GPIO 8) mal conectado o flotante");
    } else {
        ESP_LOGW(TAG, "  ? Valor inesperado pero bytes diferentes");
        ESP_LOGW(TAG, "  ? Puede ser timing o configuración SPI");
    }
    
    ESP_LOGI(TAG, "================================");
    ESP_LOGI(TAG, "");
    
    ESP_LOGI(TAG, "✓ SX126x inicializado correctamente (Wio-SX1262)");
    return ESP_OK;
}