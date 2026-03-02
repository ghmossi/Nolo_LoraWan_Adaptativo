# Nodo LoRaWAN ESP32-S3 + SX1262 - "Hola Mundo"

Proyecto de ejemplo que implementa un nodo LoRaWAN usando ESP32-S3 y módulo SX1262, enviando "Hola Mundo" cada 30 segundos.

## Hardware Requerido

- **Microcontrolador**: ESP32-S3
- **Módulo LoRa**: SX1262
- **Conexiones**:

```
ESP32-S3    →    SX1262
GPIO 41     →    NSS (Chip Select)
GPIO 42     →    RESET
GPIO 39     →    DIO1
GPIO 40     →    BUSY
GPIO 7      →    SCK
GPIO 8      →    MISO
GPIO 9      →    MOSI
3.3V        →    VCC
GND         →    GND
```

## Configuración de Software

### Requisitos Previos

1. **ESP-IDF** versión 5.0 o superior instalado
2. **Visual Studio Code** con extensión ESP-IDF
3. Drivers USB para ESP32-S3 instalados

### Configurar Credenciales LoRaWAN

Edita el archivo `main/main.c` y actualiza las credenciales OTAA con las de tu red:

```c
// DevEUI (8 bytes)
static uint8_t dev_eui[8] = {0x0A, 0xF5, 0xC8, 0x09, 0x1B, 0x57, 0x10, 0x94};

// JoinEUI o AppEUI (8 bytes)
static uint8_t join_eui[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// Network Key (16 bytes)
static uint8_t nwk_key[16] = {
    0x4E, 0x8C, 0x13, 0x0C, 0x48, 0x11, 0xC2, 0xCF,
    0xA5, 0x0B, 0x0B, 0xBE, 0x2E, 0x61, 0xD7, 0xDD
};

// Application Key (16 bytes)
static uint8_t app_key[16] = {
    0x4E, 0x8C, 0x13, 0x0C, 0x48, 0x11, 0xC2, 0xCF,
    0xA5, 0x0B, 0x0B, 0xBE, 0x2E, 0x61, 0xD7, 0xDD
};
```

## Compilación y Flash

### Desde Visual Studio Code (Recomendado)

1. Abrir el proyecto en VS Code
2. Presionar `F1` y seleccionar: `ESP-IDF: Set Espressif device target`
3. Seleccionar: `esp32s3`
4. Presionar `F1` y seleccionar: `ESP-IDF: Build your project`
5. Conectar el ESP32-S3 via USB
6. Presionar `F1` y seleccionar: `ESP-IDF: Flash your project`
7. Presionar `F1` y seleccionar: `ESP-IDF: Monitor your device`

### Desde Terminal

```bash
# Configurar target
idf.py set-target esp32s3

# Compilar
idf.py build

# Flash y monitor
idf.py -p /dev/ttyUSB0 flash monitor
```

*(Cambiar `/dev/ttyUSB0` por tu puerto COM en Windows, ej: `COM3`)*

## Uso

Una vez flasheado, el dispositivo:

1. Inicializa el módulo SX1262
2. Intenta unirse a la red LoRaWAN mediante OTAA
3. Envía "Hola Mundo #N" cada 30 segundos en el puerto 1

### Salida Esperada en Monitor Serial

```
I (312) MAIN: ===========================================
I (313) MAIN:   Nodo LoRaWAN - Hola Mundo
I (314) MAIN:   ESP32-S3 + SX1262
I (315) MAIN: ===========================================
I (316) MAIN: Inicializando SX1262...
I (345) SX126X: SX126x inicializado correctamente
I (345) MAIN: ✓ SX1262 inicializado correctamente
I (346) MAIN: Inicializando stack LoRaWAN...
I (347) LoRaWAN: LoRaWAN inicializado - Región: 0
DevEUI: 0A F5 C8 09 1B 57 10 94
JoinEUI: 00 00 00 00 00 00 00 00
I (348) MAIN: ✓ Stack LoRaWAN inicializado
I (349) MAIN: 
I (350) MAIN: Intentando Join OTAA...
I (351) LoRaWAN: Iniciando Join OTAA...
I (352) LoRaWAN: Join Request construido:
  Payload: 00 00 00 00 00 00 00 00 00 94 10 57 1B 09 C8 F5 0A XX XX XX XX XX XX
I (353) LoRaWAN: Transmitiendo Join Request...
I (456) LoRaWAN: TX Done!
I (457) MAIN: ✓ Unido a la red LoRaWAN exitosamente!
I (458) MAIN: 
I (459) MAIN: Iniciando envío periódico de mensajes...
I (460) MAIN: 
I (461) MAIN: ────────────────────────────────────────
I (462) MAIN: Enviando mensaje #1: "Hola Mundo #1"
I (565) LoRaWAN: ✓ TX Done! FCnt: 0
I (566) MAIN: ✓ Mensaje enviado correctamente
I (567) MAIN: Esperando 30 segundos hasta el próximo envío...
```

## Configuración de Red LoRaWAN

### The Things Network (TTN)

1. Crear una aplicación en TTN Console
2. Registrar el dispositivo con:
   - **DevEUI**: El que configuraste en el código
   - **AppEUI/JoinEUI**: 0000000000000000 (o el de tu aplicación)
   - **AppKey**: La clave que configuraste
3. Activar "Join Server"
4. El dispositivo aparecerá como "activo" tras el primer Join

### ChirpStack

Similar a TTN, crear el dispositivo con las credenciales correspondientes.

## Modificar Intervalo de Envío

Edita en `main/main.c`:

```c
#define SEND_INTERVAL_MS  30000  // Cambiar a los milisegundos deseados
```

## Estructura del Proyecto

```
lorawan_esp32s3/
├── CMakeLists.txt          # Configuración CMake principal
├── sdkconfig.defaults      # Configuración por defecto de ESP-IDF
├── main/
│   ├── CMakeLists.txt      # Configuración CMake del componente
│   ├── main.c              # Aplicación principal
│   ├── sx126x.h            # Header del driver SX126x
│   ├── sx126x.c            # Implementación del driver SX126x
│   ├── lorawan.h           # Header del stack LoRaWAN
│   └── lorawan.c           # Implementación del stack LoRaWAN
└── README.md               # Este archivo
```

## Características Implementadas

- ✅ Driver completo SX1262 sobre SPI
- ✅ Stack LoRaWAN 1.0.3
- ✅ OTAA (Over-The-Air Activation)
- ✅ Envío de datos no confirmados (unconfirmed uplink)
- ✅ Cifrado AES-128 de payload
- ✅ Cálculo de MIC con AES-CMAC
- ✅ Región EU868
- ⚠️  Join Accept RX (simulado - requiere implementación completa)
- ❌ Confirmación de mensajes (confirmed uplink con ACK)
- ❌ Downlinks
- ❌ ADR (Adaptive Data Rate)
- ❌ Otras regiones (US915, AU915, etc.)

## Notas Importantes

### Join Accept (Limitación Actual)

⚠️ **IMPORTANTE**: La recepción del Join Accept no está completamente implementada. El código simula un Join exitoso para permitir las transmisiones de prueba. Para producción, es necesario implementar:

1. Recepción RX1 y RX2 después del Join Request
2. Decodificación del Join Accept
3. Derivación de las claves de sesión (NwkSKey y AppSKey)
4. Extracción del DevAddr asignado

### Seguridad

Las claves están hardcodeadas en el código. Para producción:
- Usar NVS (Non-Volatile Storage) para almacenar credenciales
- Implementar secure boot
- Proteger las claves en memoria flash cifrada

## Troubleshooting

### Error al compilar

```
ERROR: mbedtls/cmac.h: No such file or directory
```
**Solución**: Ejecutar `idf.py menuconfig` → Component config → mbedTLS → Enable CMAC

### No se ve en el Gateway

- Verificar que el Gateway esté cerca (< 100m en interiores)
- Verificar frecuencia (EU868 = 868MHz)
- Revisar las credenciales en TTN/ChirpStack
- Verificar las conexiones SPI

### TX Timeout

- Revisar conexiones, especialmente BUSY y NSS
- Verificar alimentación del SX1262 (debe ser 3.3V estable)

## Referencias

- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/)
- [SX1262 Datasheet](https://www.semtech.com/products/wireless-rf/lora-core/sx1262)
- [LoRaWAN Specification 1.0.3](https://lora-alliance.org/resource_hub/lorawan-specification-v1-0-3/)
- [The Things Network](https://www.thethingsnetwork.org/)

## Licencia

Este proyecto es de código abierto y está disponible bajo la licencia MIT.

## Autor

Proyecto de ejemplo para ESP-IDF + LoRaWAN
