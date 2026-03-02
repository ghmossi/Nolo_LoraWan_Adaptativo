/**
 * @file lorawan.c
 * @brief Implementación del stack LoRaWAN (mbedTLS v4 compatible)
 */

#include "lorawan.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "psa/crypto.h"
#include <string.h>

static const char *TAG = "LoRaWAN";

// Parámetros de modulación para AU915 FSB_2
#define LORA_SF10       0x0A    // SF10 para DR2
#define LORA_BW_125     0x04    // 125 kHz
#define LORA_CR_4_5     0x01    // Coding Rate 4/5
#define LORA_LDRO_OFF   0x00

// Frecuencias AU915 - Canales de Join (64-71)
#define AU915_JOIN_CH64  915900000  // 915.9 MHz
#define AU915_JOIN_CH65  917500000  // 917.5 MHz
#define AU915_FSB2_CH3   917600000  // Canal uplink FSB2

/**
 * @brief Imprime datos en formato hexadecimal
 */
void lorawan_print_hex(const char *label, uint8_t *data, uint8_t len)
{
    printf("%s: ", label);
    for (int i = 0; i < len; i++) {
        printf("%02X", data[i]);
        if (i < len - 1) printf(" ");
    }
    printf("\n");
}

/**
 * @brief Calcula el MIC (Message Integrity Code) usando AES-CMAC con PSA Crypto
 */
static void lorawan_calculate_mic(uint8_t *key, uint8_t *message, uint16_t len, uint8_t *mic)
{
    psa_status_t status;
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_key_id_t key_id;
    size_t mac_length;
    uint8_t full_mac[16];
    
    // Configurar atributos de la clave
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE);
    psa_set_key_algorithm(&attributes, PSA_ALG_CMAC);
    psa_set_key_type(&attributes, PSA_KEY_TYPE_AES);
    psa_set_key_bits(&attributes, 128);
    
    // Importar la clave
    status = psa_import_key(&attributes, key, 16, &key_id);
    if (status != PSA_SUCCESS) {
        ESP_LOGE(TAG, "Error importando clave: %d", status);
        return;
    }
    
    // Calcular CMAC
    status = psa_mac_compute(key_id, PSA_ALG_CMAC, message, len, 
                             full_mac, sizeof(full_mac), &mac_length);
    
    // Destruir la clave
    psa_destroy_key(key_id);
    
    if (status == PSA_SUCCESS) {
        memcpy(mic, full_mac, 4);
    } else {
        ESP_LOGE(TAG, "Error calculando CMAC: %d", status);
    }
}

/**
 * @brief Encripta el payload usando AES-128 con PSA Crypto
 */
static void lorawan_encrypt_payload(uint8_t *key, uint32_t dev_addr, uint8_t dir, 
                                     uint32_t fcnt, uint8_t *payload, uint8_t len)
{
    psa_status_t status;
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_key_id_t key_id;
    uint8_t a_block[16];
    uint8_t s_block[16];
    uint8_t block_count = (len + 15) / 16;
    size_t output_length;
    
    // Configurar atributos de la clave
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_ENCRYPT);
    psa_set_key_algorithm(&attributes, PSA_ALG_ECB_NO_PADDING);
    psa_set_key_type(&attributes, PSA_KEY_TYPE_AES);
    psa_set_key_bits(&attributes, 128);
    
    // Importar la clave
    status = psa_import_key(&attributes, key, 16, &key_id);
    if (status != PSA_SUCCESS) {
        ESP_LOGE(TAG, "Error importando clave para cifrado: %d", status);
        return;
    }
    
    for (uint8_t i = 0; i < block_count; i++) {
        memset(a_block, 0, 16);
        a_block[0] = 0x01;
        a_block[5] = dir;
        a_block[6] = (dev_addr >> 0) & 0xFF;
        a_block[7] = (dev_addr >> 8) & 0xFF;
        a_block[8] = (dev_addr >> 16) & 0xFF;
        a_block[9] = (dev_addr >> 24) & 0xFF;
        a_block[10] = (fcnt >> 0) & 0xFF;
        a_block[11] = (fcnt >> 8) & 0xFF;
        a_block[12] = (fcnt >> 16) & 0xFF;
        a_block[13] = (fcnt >> 24) & 0xFF;
        a_block[15] = i + 1;
        
        // Cifrar el bloque
        status = psa_cipher_encrypt(key_id, PSA_ALG_ECB_NO_PADDING, 
                                     a_block, 16, s_block, 16, &output_length);
        
        if (status != PSA_SUCCESS) {
            ESP_LOGE(TAG, "Error cifrando bloque: %d", status);
            psa_destroy_key(key_id);
            return;
        }
        
        for (uint8_t j = 0; j < 16 && (i * 16 + j) < len; j++) {
            payload[i * 16 + j] ^= s_block[j];
        }
    }
    
    psa_destroy_key(key_id);
}

/**
 * @brief Inicializa el stack LoRaWAN
 */
esp_err_t lorawan_init(lorawan_t *lw, sx126x_t *radio, lorawan_credentials_t *creds, uint8_t region)
{
    memset(lw, 0, sizeof(lorawan_t));
    
    // Inicializar PSA Crypto
    psa_status_t status = psa_crypto_init();
    if (status != PSA_SUCCESS) {
        ESP_LOGE(TAG, "Error inicializando PSA Crypto: %d", status);
        return ESP_FAIL;
    }
    
    lw->radio = radio;
    memcpy(&lw->credentials, creds, sizeof(lorawan_credentials_t));
    lw->region = region;
    
    // Configuración de ventanas RX para AU915
    lw->rx1_delay = 1000;  // 1 segundo
    lw->rx2_delay = 2000;  // 2 segundos
    lw->rx2_freq = 923300000;  // RX2 para AU915
    lw->rx2_dr = LORA_SF10;
    
    lw->session.joined = false;
    lw->session.fcnt_up = 0;
    lw->session.fcnt_down = 0;
    
    ESP_LOGI(TAG, "LoRaWAN inicializado - Región: AU915 FSB_2");
    lorawan_print_hex("DevEUI", lw->credentials.dev_eui, 8);
    lorawan_print_hex("JoinEUI", lw->credentials.join_eui, 8);
    
    return ESP_OK;
}

/**
 * @brief Join OTAA (Over-The-Air Activation)
 */
esp_err_t lorawan_join_otaa(lorawan_t *lw)
{
    uint8_t join_request[23];
    uint8_t mic[4];
    uint16_t dev_nonce;
    uint8_t reg_val[4];
    
    ESP_LOGI(TAG, "Iniciando Join OTAA...");
    
    // Generar DevNonce aleatorio
    dev_nonce = esp_random() & 0xFFFF;
    
    // Construir Join Request
    join_request[0] = (MTYPE_JOIN_REQUEST << 5);
    
    for (int i = 0; i < 8; i++) {
        join_request[1 + i] = lw->credentials.join_eui[7 - i];
    }
    
    for (int i = 0; i < 8; i++) {
        join_request[9 + i] = lw->credentials.dev_eui[7 - i];
    }
    
    join_request[17] = dev_nonce & 0xFF;
    join_request[18] = (dev_nonce >> 8) & 0xFF;
    
    lorawan_calculate_mic(lw->credentials.nwk_key, join_request, 19, mic);
    memcpy(&join_request[19], mic, 4);
    
    ESP_LOGI(TAG, "Join Request construido en RAM:");
    lorawan_print_hex("  Payload", join_request, 23);
    ESP_LOGI(TAG, "  MHDR: 0x%02X (MTYPE=%d)", join_request[0], (join_request[0] >> 5) & 0x07);
    
    // Configuración del radio
    sx126x_set_standby(lw->radio, 0x00);
    sx126x_set_packet_type(lw->radio, SX126X_PACKET_TYPE_LORA);
    
    // IMPORTANTE: Usar canal de Join válido AU915
    uint32_t join_freq = AU915_JOIN_CH65;  // 915.9 MHz
    ESP_LOGI(TAG, "Configurando TX: Freq=%u Hz, SF=10, BW=125kHz, CR=4/5", join_freq);

    sx126x_set_rf_frequency(lw->radio, join_freq);
    sx126x_calibrate_image(lw->radio, join_freq);
    
    // CRÍTICO: Configurar Sync Word LoRaWAN público (0x3444)
    ESP_LOGI(TAG, "Configurando Sync Word LoRaWAN público (0x3444)...");
    uint8_t sync_word[2] = {0x34, 0x44};
    sx126x_write_register(lw->radio, 0x0740, sync_word, 2);
    
    sx126x_set_pa_config(lw->radio, 0x04, 0x07, 0x00, 0x01);
    sx126x_set_regulator_mode(lw->radio, 0x00);
    sx126x_set_tx_params(lw->radio, 14, 0x02);
    
    sx126x_set_modulation_params_lora(lw->radio, LORA_SF10, LORA_BW_125, 
                                       LORA_CR_4_5, LORA_LDRO_OFF);
    
    sx126x_set_packet_params_lora(lw->radio, 
        8,      // Preamble: 8 símbolos (LoRaWAN estándar)
        0,      // Header: explicit
        23,     // Payload length (Join Request)
        1,      // CRC: on
        0       // IQ: standard
    );
    
    sx126x_set_buffer_base_address(lw->radio, 0, 0);
    sx126x_write_buffer(lw->radio, 0, join_request, 23);
    
    // === CRÍTICO: VERIFICAR BUFFER DESPUÉS DE ESCRIBIR ===
    uint8_t verify_buffer[23];
    sx126x_read_buffer(lw->radio, 0, verify_buffer, 23);
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "=== VERIFICACIÓN BUFFER TX ===");
    lorawan_print_hex("Buffer leído del SX126x", verify_buffer, 23);
    ESP_LOGI(TAG, "MHDR en buffer: 0x%02X (debe ser 0x00 para Join Request)", verify_buffer[0]);
    
    if (verify_buffer[0] != 0x00) {
        ESP_LOGE(TAG, "✗ ERROR: MHDR incorrecto! Esperado 0x00, recibido 0x%02X", verify_buffer[0]);
        ESP_LOGE(TAG, "✗ Tipo de mensaje: %d", (verify_buffer[0] >> 5) & 0x07);
        return ESP_FAIL;
    } else {
        ESP_LOGI(TAG, "✓ MHDR correcto (Join Request)");
    }
    
    // Verificar JoinEUI (bytes 1-8, little-endian)
    ESP_LOGI(TAG, "JoinEUI en buffer (LE):");
    lorawan_print_hex("  ", &verify_buffer[1], 8);
    
    // Verificar DevEUI (bytes 9-16, little-endian)
    ESP_LOGI(TAG, "DevEUI en buffer (LE):");
    lorawan_print_hex("  ", &verify_buffer[9], 8);
    
    ESP_LOGI(TAG, "DevNonce: 0x%02X%02X", verify_buffer[18], verify_buffer[17]);
    ESP_LOGI(TAG, "MIC: %02X %02X %02X %02X", 
             verify_buffer[19], verify_buffer[20], verify_buffer[21], verify_buffer[22]);
    ESP_LOGI(TAG, "================================");
    ESP_LOGI(TAG, "");
    
    sx126x_set_dio_irq_params(lw->radio, SX126X_IRQ_TX_DONE | SX126X_IRQ_TIMEOUT,
                               SX126X_IRQ_TX_DONE | SX126X_IRQ_TIMEOUT, 0, 0);
    sx126x_clear_irq_status(lw->radio, SX126X_IRQ_ALL);
    
    // === DIAGNÓSTICO PRE-TX ===
    ESP_LOGI(TAG, "=== VERIFICACIÓN PRE-TX ===");
    
    // Sync Word
    uint8_t sw[2];
    sx126x_read_register(lw->radio, 0x0740, sw, 2);
    ESP_LOGI(TAG, "Sync Word: 0x%02X%02X %s", sw[0], sw[1],
             (sw[0] == 0x34 && sw[1] == 0x44) ? "✓ LoRaWAN" : "✗ INCORRECTO");
    
    // Frecuencia actual
    sx126x_read_register(lw->radio, 0x088B, reg_val, 4);
    uint32_t freq_reg = ((uint32_t)reg_val[0] << 24) | ((uint32_t)reg_val[1] << 16) | 
                        ((uint32_t)reg_val[2] << 8) | reg_val[3];
    uint32_t freq_hz = (uint32_t)((double)freq_reg * 32000000.0 / 33554432.0);
    ESP_LOGI(TAG, "Frecuencia: %u Hz %s", freq_hz, 
             (freq_hz == join_freq) ? "✓" : "✗");
    
    // PA Config
    sx126x_read_register(lw->radio, 0x08D8, reg_val, 1);
    ESP_LOGI(TAG, "PA Config: 0x%02X", reg_val[0]);
    
    // TX Power
    sx126x_read_register(lw->radio, 0x0889, reg_val, 1);
    ESP_LOGI(TAG, "TX Power: 0x%02X (14 dBm)", reg_val[0]);
    
    // DIO2
    sx126x_read_register(lw->radio, 0x0580, reg_val, 1);
    ESP_LOGI(TAG, "DIO2: 0x%02X", reg_val[0]);
    
    ESP_LOGI(TAG, "===============================");
    ESP_LOGI(TAG, "");
    
    ESP_LOGI(TAG, "Transmitiendo Join Request...");
    sx126x_set_tx(lw->radio, 0);
    
    uint32_t timeout = 5000;
    while (timeout > 0) {
        uint16_t irq_status = sx126x_get_irq_status(lw->radio);
        if (irq_status & SX126X_IRQ_TX_DONE) {
            ESP_LOGI(TAG, "✓ TX Done!");
            sx126x_clear_irq_status(lw->radio, SX126X_IRQ_ALL);
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
        timeout -= 10;
    }
    
    if (timeout == 0) {
        ESP_LOGE(TAG, "TX Timeout!");
        return ESP_ERR_TIMEOUT;
    }
    
    ESP_LOGW(TAG, "Nota: RX de Join Accept no implementado aún");
    ESP_LOGW(TAG, "Simulando Join exitoso para pruebas...");
    
    lw->session.dev_addr = 0x26011234;
    memset(lw->session.nwk_s_key, 0xAB, 16);
    memset(lw->session.app_s_key, 0xCD, 16);
    lw->session.joined = true;
    lw->session.fcnt_up = 0;
    
    ESP_LOGI(TAG, "Join simulado exitoso - DevAddr: 0x%08X", lw->session.dev_addr);
    
    return ESP_OK;
}

/**
 * @brief Envía datos no confirmados
 */
esp_err_t lorawan_send_unconfirmed(lorawan_t *lw, uint8_t port, uint8_t *payload, uint8_t len)
{
    if (!lw->session.joined) {
        ESP_LOGE(TAG, "No unido a la red!");
        return ESP_ERR_INVALID_STATE;
    }
    
    if (len > LORAWAN_MAX_PAYLOAD) {
        ESP_LOGE(TAG, "Payload demasiado grande!");
        return ESP_ERR_INVALID_SIZE;
    }
    
    uint8_t frame[256];
    uint8_t frame_len = 0;
    uint8_t mic[4];
    
    ESP_LOGI(TAG, "Enviando datos no confirmados (puerto %d, %d bytes)...", port, len);
    
    frame[frame_len++] = (MTYPE_UNCONFIRMED_UP << 5);
    frame[frame_len++] = (lw->session.dev_addr >> 0) & 0xFF;
    frame[frame_len++] = (lw->session.dev_addr >> 8) & 0xFF;
    frame[frame_len++] = (lw->session.dev_addr >> 16) & 0xFF;
    frame[frame_len++] = (lw->session.dev_addr >> 24) & 0xFF;
    frame[frame_len++] = 0x00;
    frame[frame_len++] = (lw->session.fcnt_up >> 0) & 0xFF;
    frame[frame_len++] = (lw->session.fcnt_up >> 8) & 0xFF;
    frame[frame_len++] = port;
    
    uint8_t encrypted_payload[LORAWAN_MAX_PAYLOAD];
    memcpy(encrypted_payload, payload, len);
    lorawan_encrypt_payload(lw->session.app_s_key, lw->session.dev_addr, 0, 
                            lw->session.fcnt_up, encrypted_payload, len);
    
    memcpy(&frame[frame_len], encrypted_payload, len);
    frame_len += len;
    
    uint8_t b0[16];
    memset(b0, 0, 16);
    b0[0] = 0x49;
    b0[5] = 0x00;
    b0[6] = (lw->session.dev_addr >> 0) & 0xFF;
    b0[7] = (lw->session.dev_addr >> 8) & 0xFF;
    b0[8] = (lw->session.dev_addr >> 16) & 0xFF;
    b0[9] = (lw->session.dev_addr >> 24) & 0xFF;
    b0[10] = (lw->session.fcnt_up >> 0) & 0xFF;
    b0[11] = (lw->session.fcnt_up >> 8) & 0xFF;
    b0[15] = frame_len;
    
    uint8_t mic_input[256];
    memcpy(mic_input, b0, 16);
    memcpy(&mic_input[16], frame, frame_len);
    
    lorawan_calculate_mic(lw->session.nwk_s_key, mic_input, 16 + frame_len, mic);
    memcpy(&frame[frame_len], mic, 4);
    frame_len += 4;
    
    ESP_LOGI(TAG, "Frame construido:");
    lorawan_print_hex("  Payload", frame, frame_len);
    
    sx126x_set_standby(lw->radio, 0x00);
    sx126x_set_packet_type(lw->radio, SX126X_PACKET_TYPE_LORA);
    
    uint32_t freq = AU915_FSB2_CH3;
    ESP_LOGI(TAG, "Configurando TX: Freq=%u Hz, SF=10, BW=125kHz", freq);
    sx126x_set_rf_frequency(lw->radio, freq);
    sx126x_calibrate_image(lw->radio, freq);
    
    // Sync Word LoRaWAN
    uint8_t sync_word[2] = {0x34, 0x44};
    sx126x_write_register(lw->radio, 0x0740, sync_word, 2);
    
    sx126x_set_pa_config(lw->radio, 0x04, 0x07, 0x00, 0x01);
    sx126x_set_regulator_mode(lw->radio, 0x00);
    sx126x_set_tx_params(lw->radio, 14, 0x02);
    
    sx126x_set_modulation_params_lora(lw->radio, LORA_SF10, LORA_BW_125, 
                                       LORA_CR_4_5, LORA_LDRO_OFF);
    
    sx126x_set_packet_params_lora(lw->radio, 8, 0, frame_len, 1, 0);
    
    sx126x_set_buffer_base_address(lw->radio, 0, 0);
    sx126x_write_buffer(lw->radio, 0, frame, frame_len);
    
    sx126x_set_dio_irq_params(lw->radio, SX126X_IRQ_TX_DONE | SX126X_IRQ_TIMEOUT,
                               SX126X_IRQ_TX_DONE | SX126X_IRQ_TIMEOUT, 0, 0);
    sx126x_clear_irq_status(lw->radio, SX126X_IRQ_ALL);
    
    ESP_LOGI(TAG, "Transmitiendo uplink...");
    sx126x_set_tx(lw->radio, 0);
    
    uint32_t timeout = 5000;
    while (timeout > 0) {
        uint16_t irq_status = sx126x_get_irq_status(lw->radio);
        if (irq_status & SX126X_IRQ_TX_DONE) {
            ESP_LOGI(TAG, "✓ TX Done! FCnt: %d", lw->session.fcnt_up);
            sx126x_clear_irq_status(lw->radio, SX126X_IRQ_ALL);
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
        timeout -= 10;
    }
    
    if (timeout == 0) {
        ESP_LOGE(TAG, "TX Timeout!");
        return ESP_ERR_TIMEOUT;
    }
    
    lw->session.fcnt_up++;
    
    return ESP_OK;
}

/**
 * @brief Envía datos confirmados (confirmed uplink)
 */
esp_err_t lorawan_send_confirmed(lorawan_t *lw, uint8_t port, uint8_t *payload, uint8_t len)
{
    // Similar a send_unconfirmed pero con MTYPE_CONFIRMED_UP
    // TODO: Implementar espera de ACK
    ESP_LOGW(TAG, "Confirmed uplink no implementado, usando unconfirmed");
    return lorawan_send_unconfirmed(lw, port, payload, len);
}

/**
 * @brief Verifica si está unido a la red
 */
bool lorawan_is_joined(lorawan_t *lw)
{
    return lw->session.joined;
}