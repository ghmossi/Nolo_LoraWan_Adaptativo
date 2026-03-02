/**
 * @file lorawan.h
 * @brief Stack LoRaWAN simplificado para ESP32-S3
 */

#ifndef LORAWAN_H
#define LORAWAN_H

#include <stdint.h>
#include <stdbool.h>
#include "sx126x.h"

// Regiones LoRaWAN
#define LORAWAN_REGION_EU868    0
#define LORAWAN_REGION_US915    1
#define LORAWAN_REGION_AU915    2
#define LORAWAN_REGION_AS923    3

// Frecuencias EU868
#define EU868_FREQ_1    868100000
#define EU868_FREQ_2    868300000
#define EU868_FREQ_3    868500000

// LoRaWAN versiones
#define LORAWAN_VERSION_1_0_3   0x01000300
#define LORAWAN_VERSION_1_1_0   0x01010000

// Tipos de mensaje
#define MTYPE_JOIN_REQUEST      0x00
#define MTYPE_JOIN_ACCEPT       0x01
#define MTYPE_UNCONFIRMED_UP    0x02
#define MTYPE_UNCONFIRMED_DOWN  0x03
#define MTYPE_CONFIRMED_UP      0x04
#define MTYPE_CONFIRMED_DOWN    0x05

// Tamaños
#define LORAWAN_MAX_PAYLOAD     242
#define LORAWAN_MIC_SIZE        4
#define LORAWAN_FHDR_MAX_SIZE   22

// Estructura de credenciales OTAA
typedef struct {
    uint8_t dev_eui[8];
    uint8_t join_eui[8];
    uint8_t app_key[16];
    uint8_t nwk_key[16];
} lorawan_credentials_t;

// Estructura de sesión
typedef struct {
    uint32_t dev_addr;
    uint8_t nwk_s_key[16];
    uint8_t app_s_key[16];
    uint16_t fcnt_up;
    uint16_t fcnt_down;
    bool joined;
} lorawan_session_t;

// Estructura de configuración
typedef struct {
    sx126x_t *radio;
    lorawan_credentials_t credentials;
    lorawan_session_t session;
    uint8_t region;
    uint32_t rx1_delay;  // ms
    uint32_t rx2_delay;  // ms
    uint32_t rx2_freq;
    uint8_t rx2_dr;
} lorawan_t;

// Funciones públicas
esp_err_t lorawan_init(lorawan_t *lw, sx126x_t *radio, lorawan_credentials_t *creds, uint8_t region);
esp_err_t lorawan_join_otaa(lorawan_t *lw);
esp_err_t lorawan_send_unconfirmed(lorawan_t *lw, uint8_t port, uint8_t *payload, uint8_t len);
esp_err_t lorawan_send_confirmed(lorawan_t *lw, uint8_t port, uint8_t *payload, uint8_t len);
bool lorawan_is_joined(lorawan_t *lw);

// Funciones auxiliares
void lorawan_print_hex(const char *label, uint8_t *data, uint8_t len);

#endif // LORAWAN_H
