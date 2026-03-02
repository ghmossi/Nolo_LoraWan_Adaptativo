# Guía Rápida de Inicio - LoRaWAN ESP32-S3

## 🚀 Inicio Rápido (5 minutos)

### 1️⃣ Preparar Hardware

Conecta tu ESP32-S3 y SX1262 según este diagrama:

```
ESP32-S3      SX1262
--------      ------
GPIO 41  -->  NSS
GPIO 42  -->  RESET
GPIO 39  -->  DIO1
GPIO 40  -->  BUSY
GPIO 7   -->  SCK
GPIO 8   -->  MISO
GPIO 9   -->  MOSI
3.3V     -->  VCC
GND      -->  GND
```

### 2️⃣ Configurar Credenciales

Abre `main/main.c` y actualiza con tus credenciales de The Things Network:

```c
// Línea 24: Cambia tu DevEUI
static uint8_t dev_eui[8] = {0x0A, 0xF5, 0xC8, 0x09, 0x1B, 0x57, 0x10, 0x94};

// Línea 25: Cambia tu JoinEUI (AppEUI)
static uint8_t join_eui[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// Líneas 26-30: Cambia tu AppKey
static uint8_t app_key[16] = {
    0x4E, 0x8C, 0x13, 0x0C, 0x48, 0x11, 0xC2, 0xCF,
    0xA5, 0x0B, 0x0B, 0xBE, 0x2E, 0x61, 0xD7, 0xDD
};
```

### 3️⃣ Compilar y Flashear

**En Visual Studio Code:**
1. `Ctrl+Shift+P` → "ESP-IDF: Set Espressif device target" → `esp32s3`
2. `Ctrl+Shift+P` → "ESP-IDF: Build your project"
3. Conecta el ESP32-S3 por USB
4. `Ctrl+Shift+P` → "ESP-IDF: Flash your project"
5. `Ctrl+Shift+P` → "ESP-IDF: Monitor your device"

**En Terminal:**
```bash
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

### 4️⃣ Verificar Funcionamiento

Deberías ver en el monitor serial:

```
I (345) SX126X: SX126x inicializado correctamente
I (347) LoRaWAN: LoRaWAN inicializado - Región: 0
I (456) LoRaWAN: TX Done!
I (457) MAIN: ✓ Unido a la red LoRaWAN exitosamente!
I (566) MAIN: ✓ Mensaje enviado correctamente
```

## 📝 Modificaciones Comunes

### Cambiar Intervalo de Envío

En `main/main.c` línea 18:
```c
#define SEND_INTERVAL_MS  30000  // 30 segundos
```

### Cambiar Región LoRaWAN

En `main/main.c` línea 86, cambia `LORAWAN_REGION_EU868` a:
- `LORAWAN_REGION_US915` para USA
- `LORAWAN_REGION_AU915` para Australia
- `LORAWAN_REGION_AS923` para Asia

⚠️ También actualiza las frecuencias en `lorawan.c`

### Cambiar Mensaje

En `main/main.c` línea 100:
```c
snprintf(message, sizeof(message), "Tu mensaje aquí #%lu", message_count);
```

## 🔧 Solución de Problemas

### "mbedtls/cmac.h: No such file"
```bash
idf.py menuconfig
# Component config → mbedTLS → [*] Enable CMAC
```

### "Permission denied" en Linux
```bash
sudo usermod -a -G dialout $USER
# Cerrar sesión y volver a entrar
```

### No aparece en el Gateway
- ✅ Verifica las conexiones con multímetro
- ✅ Confirma que el Gateway está en la misma región (EU868)
- ✅ Revisa las credenciales en TTN Console
- ✅ Acércate al Gateway (< 50m para pruebas)

### TX Timeout
- ✅ Verifica alimentación de 3.3V estable
- ✅ Revisa conexión BUSY (crítica)
- ✅ Prueba con otro módulo SX1262

## 📚 Próximos Pasos

1. **Implementar RX de Join Accept** - Ver `lorawan.c` línea 200
2. **Añadir downlinks** - Implementar ventanas RX1 y RX2
3. **Sensores** - Agregar lectura de temperatura, humedad, etc.
4. **Sleep mode** - Reducir consumo de energía
5. **Confirmed uplinks** - Recibir ACKs del servidor

## 🆘 Soporte

- **Documentación ESP-IDF**: https://docs.espressif.com/projects/esp-idf/
- **TTN Community**: https://www.thethingsnetwork.org/forum
- **SX1262 Datasheet**: https://www.semtech.com/products/wireless-rf/lora-core/sx1262

---

**¡Listo para empezar! 🎉**
