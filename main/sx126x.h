#ifndef SX126X_H
#define SX126X_H

#include <stdint.h>
#include "esp_err.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

// Comandos SX126x
#define SX126X_CMD_SET_SLEEP                    0x84
#define SX126X_CMD_SET_STANDBY                  0x80
#define SX126X_CMD_SET_FS                       0xC1
#define SX126X_CMD_SET_TX                       0x83
#define SX126X_CMD_SET_RX                       0x82
#define SX126X_CMD_STOP_TIMER_ON_PREAMBLE       0x9F
#define SX126X_CMD_SET_RX_DUTY_CYCLE            0x94
#define SX126X_CMD_SET_CAD                      0xC5
#define SX126X_CMD_SET_TX_CONTINUOUS_WAVE       0xD1
#define SX126X_CMD_SET_TX_INFINITE_PREAMBLE     0xD2
#define SX126X_CMD_SET_REGULATOR_MODE           0x96
#define SX126X_CMD_CALIBRATE                    0x89
#define SX126X_CMD_CALIBRATE_IMAGE              0x98
#define SX126X_CMD_SET_PA_CONFIG                0x95
#define SX126X_CMD_SET_RX_TX_FALLBACK_MODE      0x93
#define SX126X_CMD_WRITE_REGISTER               0x0D
#define SX126X_CMD_READ_REGISTER                0x1D
#define SX126X_CMD_WRITE_BUFFER                 0x0E
#define SX126X_CMD_READ_BUFFER                  0x1E
#define SX126X_CMD_SET_DIO_IRQ_PARAMS           0x08
#define SX126X_CMD_GET_IRQ_STATUS               0x12
#define SX126X_CMD_CLEAR_IRQ_STATUS             0x02
#define SX126X_CMD_SET_DIO2_AS_RF_SWITCH_CTRL   0x9D
#define SX126X_CMD_SET_DIO3_AS_TCXO_CTRL        0x97
#define SX126X_CMD_SET_RF_FREQUENCY             0x86
#define SX126X_CMD_SET_PACKET_TYPE              0x8A
#define SX126X_CMD_GET_PACKET_TYPE              0x11
#define SX126X_CMD_SET_TX_PARAMS                0x8E
#define SX126X_CMD_SET_MODULATION_PARAMS        0x8B
#define SX126X_CMD_SET_PACKET_PARAMS            0x8C
#define SX126X_CMD_SET_CAD_PARAMS               0x88
#define SX126X_CMD_SET_BUFFER_BASE_ADDRESS      0x8F
#define SX126X_CMD_SET_LORA_SYMB_NUM_TIMEOUT    0xA0
#define SX126X_CMD_GET_STATUS                   0xC0
#define SX126X_CMD_GET_RX_BUFFER_STATUS         0x13
#define SX126X_CMD_GET_PACKET_STATUS            0x14
#define SX126X_CMD_GET_RSSI_INST                0x15
#define SX126X_CMD_GET_STATS                    0x10
#define SX126X_CMD_RESET_STATS                  0x00

// Packet types
#define SX126X_PACKET_TYPE_GFSK                 0x00
#define SX126X_PACKET_TYPE_LORA                 0x01

// IRQ masks
#define SX126X_IRQ_TX_DONE                      0x0001
#define SX126X_IRQ_RX_DONE                      0x0002
#define SX126X_IRQ_PREAMBLE_DETECTED            0x0004
#define SX126X_IRQ_SYNC_WORD_VALID              0x0008
#define SX126X_IRQ_HEADER_VALID                 0x0010
#define SX126X_IRQ_HEADER_ERROR                 0x0020
#define SX126X_IRQ_CRC_ERROR                    0x0040
#define SX126X_IRQ_CAD_DONE                     0x0080
#define SX126X_IRQ_CAD_DETECTED                 0x0100
#define SX126X_IRQ_TIMEOUT                      0x0200
#define SX126X_IRQ_ALL                          0xFFFF

// LoRa bandwidth
#define SX126X_LORA_BW_125                      0x04
#define SX126X_LORA_BW_250                      0x05
#define SX126X_LORA_BW_500                      0x06

// LoRa spreading factor
#define SX126X_LORA_SF7                         0x07
#define SX126X_LORA_SF8                         0x08
#define SX126X_LORA_SF9                         0x09
#define SX126X_LORA_SF10                        0x0A
#define SX126X_LORA_SF11                        0x0B
#define SX126X_LORA_SF12                        0x0C

// LoRa coding rate
#define SX126X_LORA_CR_4_5                      0x01
#define SX126X_LORA_CR_4_6                      0x02
#define SX126X_LORA_CR_4_7                      0x03
#define SX126X_LORA_CR_4_8                      0x04

// Calibration
#define SX126X_CALIBRATE_ALL                    0x7F

// Regulator mode
#define SX126X_REGULATOR_LDO                    0x00
#define SX126X_REGULATOR_DC_DC                  0x01

// Standby modes
#define SX126X_STANDBY_RC                       0x00
#define SX126X_STANDBY_XOSC                     0x01

// Structures
typedef struct {
    gpio_num_t reset;
    gpio_num_t busy;
    gpio_num_t dio1;
} sx126x_pins_t;

typedef struct {
    spi_device_handle_t spi;
    sx126x_pins_t pins;
} sx126x_t;

// Function declarations
esp_err_t sx126x_init(sx126x_t *dev, sx126x_pins_t *pins, spi_device_handle_t spi_handle);
esp_err_t sx126x_reset(sx126x_t *dev);
esp_err_t sx126x_set_standby(sx126x_t *dev, uint8_t mode);
esp_err_t sx126x_set_packet_type(sx126x_t *dev, uint8_t packet_type);
esp_err_t sx126x_set_rf_frequency(sx126x_t *dev, uint32_t freq);
esp_err_t sx126x_set_tx_params(sx126x_t *dev, int8_t power, uint8_t ramp_time);
esp_err_t sx126x_set_modulation_params_lora(sx126x_t *dev, uint8_t sf, uint8_t bw, uint8_t cr, uint8_t ldro);
esp_err_t sx126x_set_packet_params_lora(sx126x_t *dev, uint16_t preamble_len, uint8_t header_type, uint8_t payload_len, uint8_t crc, uint8_t invert_iq);
esp_err_t sx126x_set_buffer_base_address(sx126x_t *dev, uint8_t tx_base, uint8_t rx_base);
esp_err_t sx126x_write_buffer(sx126x_t *dev, uint8_t offset, uint8_t *data, uint8_t len);
esp_err_t sx126x_read_buffer(sx126x_t *dev, uint8_t offset, uint8_t *data, uint8_t len);
esp_err_t sx126x_set_dio_irq_params(sx126x_t *dev, uint16_t irq_mask, uint16_t dio1_mask, uint16_t dio2_mask, uint16_t dio3_mask);
uint16_t sx126x_get_irq_status(sx126x_t *dev);
esp_err_t sx126x_clear_irq_status(sx126x_t *dev, uint16_t clear_mask);
esp_err_t sx126x_set_tx(sx126x_t *dev, uint32_t timeout);
esp_err_t sx126x_set_rx(sx126x_t *dev, uint32_t timeout);
esp_err_t sx126x_get_rx_buffer_status(sx126x_t *dev, uint8_t *payload_len, uint8_t *rx_start_ptr);
esp_err_t sx126x_calibrate_image(sx126x_t *dev, uint32_t freq);
esp_err_t sx126x_set_pa_config(sx126x_t *dev, uint8_t pa_duty_cycle, uint8_t hp_max, uint8_t device_sel, uint8_t pa_lut);
esp_err_t sx126x_set_regulator_mode(sx126x_t *dev, uint8_t mode);
esp_err_t sx126x_set_dio2_as_rf_switch(sx126x_t *dev, uint8_t enable);
esp_err_t sx126x_set_dio3_as_tcxo_ctrl(sx126x_t *dev, uint8_t voltage, uint32_t delay);
esp_err_t sx126x_calibrate(sx126x_t *dev, uint8_t calib_param);
esp_err_t sx126x_write_register(sx126x_t *dev, uint16_t addr, uint8_t *data, uint8_t len);
esp_err_t sx126x_read_register(sx126x_t *dev, uint16_t addr, uint8_t *data, uint8_t len);
void sx126x_wait_on_busy(sx126x_t *dev);

#ifdef __cplusplus
}
#endif

#endif // SX126X_H