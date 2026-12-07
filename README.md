# Guante de control para una mano robótica

Thomas Piedrahita Jaramillo  
Estructuras Computacionales, Universidad Nacional de Colombia, sede Manizales

El ESP32 lee cinco contactos de aluminio y comunica el estado de cada dedo. Un programa en el computador transforma el estado recibido por Bluetooth en comandos para la NUCLEO-L476RG de Sebastián Montoya Bedoya, que acciona la mano robótica.

## Conexiones

| Contacto | GPIO | Posición |
|---|---:|---:|
| Meñique | 13 | 1 |
| Anular | 14 | 2 |
| Medio | 27 | 3 |
| Índice | 26 | 4 |
| Pulgar | 25 | 5 |
| Franja común de la palma | GND | |

`gpio_config()` habilita las resistencias internas de subida y `gpio_get_level()` lee los contactos. La entrada baja a cero cuando la yema toca la palma. El filtro sube o baja un contador por dedo entre 0 y 40. Confirma el cierre en 16 y la apertura en 0.

## Compilar y cargar

Placa ESP32 clásica con Bluetooth BR/EDR y USB a serie. El entorno `esp32dev` usa PlatformIO Espressif32 6.12.0 con ESP-IDF 5.5.0. Abre la carpeta que contiene `platformio.ini` en VS Code y ejecuta Build y Upload desde PlatformIO. Desde su terminal son equivalentes estos comandos.

```text
pio run -e esp32dev
pio run -e esp32dev -t upload
pio device monitor -b 115200
```

El proyecto también tiene estructura nativa de ESP-IDF. Con el entorno IDF 5.5.0 activado, los comandos son `idf.py set-target esp32`, `idf.py build` e `idf.py -p COM6 flash monitor`. Sustituye COM6 por el puerto actual del ESP32. Pulsa EN con el monitor abierto para observar el mensaje de arranque.

## Firmware y tiempos

| Recurso | Implementación | Cadencia nominal |
|---|---|---:|
| GPIO de los dedos | Lectura y filtro | 5 ms |
| UART0 | Consola USB a 115 200 baudios | Al cambiar |
| UART2 | Enlace alternativo, TX GPIO17, 115 200 baudios, 8N1 | 50 ms y al cambiar |
| Bluetooth SPP | `Guante_Sebas`, línea con cinco consignas | 200 ms y al cambiar |
| GPIO2 | LED de actividad | Conmuta cada 500 ms |

`app_main()` configura los periféricos y ejecuta un bucle cooperativo con `esp_timer_get_time()`. Cede al planificador en cada vuelta con `vTaskDelay(1)` y temporiza cada actividad con su propio sello de tiempo. El envío SPP respeta los eventos de escritura y congestión de Bluedroid. Cuando coinciden cambios con congestión, la siguiente transmisión incluye el estado más reciente.

UART2 conserva los nueve bytes del protocolo. Los dos primeros identifican el inicio, el tercero indica la longitud, siguen cinco consignas de 0 o 100 y al final va CRC-8 con polinomio 0x07 sobre la longitud y las consignas. GPIO16 queda asignado a RX2 y el guante usa TX2 para publicar. El montaje con el computador usa Bluetooth SPP.

## Medición del CPI

El módulo `guante_cpi.c` ajusta dos contadores del monitor de rendimiento Xtensa del mismo núcleo. Un contador suma ciclos y el otro instrucciones completadas. La ventana abarca la llamada al filtro y el costo de acotar la medición. La lectura de GPIO, la espera y los envíos se hacen fuera de esa ventana. El monitor imprime las dos sumas de 200 muestras válidas y su cociente.

```text
CPI filtro nucleo=<n> muestras=200 ciclos=<total> instrucciones=<total> CPI=<razón>
```

Para obtener evidencia de placa, guarda una línea real con la mano abierta y otra mientras alternas medio e índice. Conserva los valores crudos y el núcleo. La lectura física del CPI y la prueba completa del firmware ESP-IDF se registran al ejecutarlo en la placa.

## Integración con la mano

Empareja `Guante_Sebas` y usa su puerto COM Bluetooth saliente. Conecta la NUCLEO por el puerto USB del ST-LINK con el firmware de Sebastián cargado. En el computador instala PySerial y ejecuta el puente con los dos puertos correspondientes.

```text
python -m pip install -r requirements.txt
python puente_guante.py COM_BLUETOOTH COM_STLINK
```

El ESP32 envía `G,0,0,0,100,0` al cerrar el índice y el puente escribe `d 4 100`. La consola USB del ESP32 ofrece la secuencia de estados por separado.

## Prueba reproducible en computador

```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic -Imain main/guante.c pruebas/prueba_guante.c -o /tmp/prueba_guante
/tmp/prueba_guante
```

La prueba usa las mismas funciones C que ejecuta el firmware y valida los umbrales del filtro, la independencia de los dedos y el formato de la trama con un CRC de referencia. El informe describe la evidencia física de la versión sustentada el 3 de diciembre de 2026.

La compilación de la versión ESP-IDF para `esp32dev` terminó con 50 300 bytes de RAM estática reportada y 885 077 bytes de la partición de aplicación. Las tres comprobaciones con el compilador de computador finalizaron correctamente.

## Referencias técnicas

- [Espressif. GPIO en ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32/api-reference/peripherals/gpio.html)
- [Espressif. SPP y control de congestión](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32/api-reference/bluetooth/esp_spp.html)
- [Espressif. Monitor de rendimiento](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32/api-reference/system/perfmon.html)

