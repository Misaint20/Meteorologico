# Sensores de la estación meteorológica

Especificaciones tomadas del firmware (`central/main/sensors/*`, `main.c`, `Kconfig.projbuild`) y de las hojas de datos de cada componente.

- Placa: ESP32 clásico (3.3 V, sin PSRAM), ESP-IDF 5.x.
- Todos los GPIO son de **3.3 V**: no son tolerantes a 5 V. Los módulos que admiten 5 V deben alimentarse a 3.3 V para que su salida lógica quede en ese nivel.
- Muestreo: una lectura completa cada **2 s** (`PERIODO_MUESTREO_MS 2000`), publicada por Wi-Fi y por el panel web.
- Nombres de pin: en este documento y en el código se usa el número de **GPIO**. La serigrafía `D#` de las placas DevKit de 30 pines (DOIT DevKit v1, NodeMCU-32S) es un alias del mismo número (`D4` = GPIO 4, `D21` = GPIO 21). En ESP32-S2/S3/C3 la serigrafía puede no coincidir: guíate por la tabla impresa en tu placa.
- Conexión en caliente: en cada muestra (2 s) el ESP32 pregunta por la dirección I2C de BMP280 y BH1750 y arranca el que conteste (ACK); el suelo y el anemómetro se evalúan en esa misma muestra.

## Resumen de pines y direcciones

| Sensor | Interfaz | Pines | Dirección / canal |
| --- | --- | --- | --- |
| BMP280 (presión y temperatura) | I2C | SDA 21 (D21), SCL 22 (D22) | `0x76` |
| DHT11 (humedad del aire) | one-wire propio | GPIO 4 (D4), configurable | — |
| BH1750 (luminosidad) | I2C | SDA 21 (D21), SCL 22 (D22) | `0x23` |
| Suelo (resistivo) | ADC | señal GPIO 34 (D34), VCC conmutado GPIO 13 (D13) | ADC1_CH6 |
| Anemómetro (reed) | pulso digital | GPIO 25 (D25) | — |

Bus I2C común: `I2C_NUM_0`, 100 kHz, pull-ups internos habilitados (los módulos suelen traer 4.7 kΩ propios).

## Bits de la máscara `sensores`

El campo `sensores` del JSON indica qué respondió en la última muestra:

| Bit | Valor | Sensor |
| --- | --- | --- |
| 0 | 1 | BMP280 |
| 1 | 2 | DHT11 |
| 2 | 4 | BH1750 |
| 3 | 8 | Suelo |
| 4 | 16 | Anemómetro |

Con los cinco sensores conectados el campo vale `31`.

---

## 1. BMP280 — presión y temperatura

| Dato | Valor |
| --- | --- |
| Magnitudes | Presión barométrica y temperatura del aire |
| Alimentación | 1.71–3.6 V (módulos con regulador: 3.3 V recomendado) |
| Consumo | ~1 µA en reposo; del orden de 0.1–0.7 mA según sobremuestreo y módulo |
| Rango de presión | 300–1100 hPa |
| Rango de temperatura | −40 a +85 °C |
| Precisión | ±1 hPa típica (±0.12 hPa relativa), ±1 °C |
| Unidades que publica | `presion` en **hPa**, `temp` en **°C** |
| Interfaz | I2C (hasta 400 kHz); en la placa corre a 100 kHz |
| Dirección | `0x76` con SDO a GND (`0x77` si SDO a 3V3) |

**Configuración en el firmware** (`bmp280.c`)

- Se comprueba el chip ID (`0x58` o `0x60`) y se leen los 24 bytes de calibración; si son inválidos el sensor no se marca como presente.
- `config`: standby 500 ms, filtro IIR ×16.
- `ctrl_meas`: modo normal, presión ×16 (ultra high resolution), temperatura ×2.
- Compensación según la hoja de datos (punto flotante); se descartan valores `0x80000` (medida no lista).

**Conexión física**

| Módulo | ESP32 |
| --- | --- |
| VIN / VCC | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| CSB | 3V3 (selector I2C) |
| SDO | GND (`0x76`) o 3V3 (`0x77`) |

**Manejo**

- El orificio del encapsulado debe quedar libre (no sellado con silicona ni pintura).
- No sumergir ni exponer a condensación directa; el BMP280 no es un sensor de intemperie.
- Es presión **absoluta**: no compensa altitud. Para comparar con reportes meteorológicos suele aplicarse reducción al nivel del mar.
- El calor del propio ESP32 altera la temperatura: separa el sensor de la placa o ventila la carcasa.

---

## 2. DHT11 — humedad relativa del aire

| Dato | Valor |
| --- | --- |
| Magnitudes | Humedad relativa y temperatura (respaldo) |
| Alimentación | 3.0–5.5 V (se usa 3.3 V) |
| Consumo | ~1 mA durante la medida |
| Rango de humedad | 20–90 % HR, ±5 % HR |
| Rango de temperatura | 0–50 °C, ±2 °C |
| Resolución | 1 % HR / 1 °C (el protocolo envía además una décima) |
| Frecuencia de lectura | máximo 1 vez por segundo; el firmware lee cada 2 s |
| Unidades que publica | `humedad` en **%**, `temp` en **°C** solo si el BMP280 falla |
| Interfaz | one-wire propio (no I2C, no Dallas) |

**Configuración en el firmware** (`dht11.c`)

- El pin es `CONFIG_ESTACION_DHT_GPIO` (menuconfig, por defecto 4). En entrada con pull-up interno; para iniciar la trama se pone como salida y se tira a 0 durante 20 ms.
- La trama completa (respuesta y 40 bits) se lee dentro de una sección crítica, con sondeo del pin sin delays, para que el planificador y el Wi-Fi no alarguen los pulsos.
- Antes de soltar la línea se conduce en alto ~30 us desde el propio ESP32.
- Cada muestra intenta la trama hasta 3 veces antes de darse por vencida. El fallo se registra con su motivo (`ESP_ERR_TIMEOUT` o `ESP_ERR_INVALID_CRC`) al primer fallo y luego cada 30 fallos (~1 min).
- Se valida el checksum; si no coincide se descarta la muestra y ese ciclo queda sin humedad.
- El BMP280 tiene prioridad para la temperatura; el DHT11 solo la aporta si el BMP280 no responde.

**Conexión física**

| Módulo | ESP32 |
| --- | --- |
| VCC (+) | 3V3 |
| DATA / OUT | GPIO 4 (o el que fije `CONFIG_ESTACION_DHT_GPIO`) |
| GND (−) | GND |

Los módulos de 3 pines ya incluyen la resistencia de pull-up de 10 kΩ. Con el sensor suelto de 4 pines hay que añadirla entre VCC y DATA.

**Manejo**

- No leer más de una vez por segundo: el sensor necesita ~1 s entre medidas.
- No sumergir ni usar en condensación; la humedad alta sostenida lo degrada.
- Cable corto (< 1 m) y lejos de fuentes de calor o de la antena Wi-Fi.
- Tras energizarlo conviene esperar ~1 s antes de la primera lectura.
- Es el sensor menos preciso del conjunto: se usa para humedad ambiente, no para control fino.

---

## 3. BH1750 — luminosidad

| Dato | Valor |
| --- | --- |
| Magnitud | Iluminancia |
| Alimentación | 2.4–3.6 V (módulo a 3.3 V) |
| Consumo | ~0.12 mA en medida, ~1 µA en apagado |
| Rango | 1–65 535 lx |
| Resolución | 1 lx en modo continuo de alta resolución |
| Unidades que publica | `lux` en **lx** y `radiacion` en **W/m²** (derivada) |
| Interfaz | I2C |
| Dirección | `0x23` con ADDR a GND (`0x5C` si ADDR a 3V3) |

**Configuración en el firmware** (`bh1750.c`)

- Modo continuo de alta resolución (`0x10`), con 180 ms de espera tras el arranque para la primera integración de ~120 ms.
- Lectura de 2 bytes: `lux = valor / 1.2`.
- La radiación solar se estima como `lux × 0.0079` (`LUX_A_WM2` en `main.c`).

**Conexión física**

| Módulo | ESP32 |
| --- | --- |
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| ADDR | GND (`0x23`) |

**Manejo**

- La ventana difusora debe quedar limpia y sin obstáculos; una gota o polvo alteran la medida.
- No es un piranómetro: responde parecido al ojo humano (no al espectro completo). La conversión a W/m² es **aproximada** y sirve para estimar tendencia, no para medición solar certificada.
- Evitar sombras parciales de la carcasa o del propio mástil.
- Satura a pleno sol directo en algunos módulos (> 65 535 lx); si eso ocurre, el valor se queda en el máximo.

---

## 4. Sensor de humedad de suelo (resistivo)

| Dato | Valor |
| --- | --- |
| Magnitud | Humedad volumétrica relativa del sustrato |
| Alimentación | Módulo 3.3–5 V; el firmware lo alimenta a 3.3 V y de forma conmutada |
| Salida | Analógica 0–3.0 V aproximados (atenuación 12 dB) |
| Consumo | ~5–20 mA solo durante los 15 ms en que la alimentación está encendida |
| Unidades que publica | `suelo` en **%** (0 seco, 100 saturado) |
| Interfaz | ADC1 canal 6 |
| Pines | señal GPIO 34; VCC del electrodo conmutado por GPIO 13 |

**Configuración en el firmware** (`soil.c`, `Kconfig.projbuild`)

- ADC oneshot, `ADC_ATTEN_DB_12`, ancho por defecto (12 bits → 0–4095).
- Detección diferencial: se lee con GPIO 13 apagado (5 ms de asentamiento), se enciende 15 ms y se vuelve a leer, promediando 4 lecturas separadas en cada punto. Con el electrodo puesto la alimentación mueve la lectura; sin nada conectado GPIO 34 flota y ambas lecturas coinciden (y saltan entre muestras), así que el sensor no se marca y `suelo` sale `null`.
- Un suelo muy seco lleva el ADC a su tope (≈4095) y eso **no** es ausencia: se publica como 0 %, que es la lectura real de un sustrato seco.
- Se descarta también la lectura saturada (≥ 4000 cuentas): un pin al aire suele pegarse al fondo de escala.
- Conversión: `pct = (seco − crudo) × 100 / (seco − mojado)`, recortado a 0–100.
- Calibración en `sdkconfig`:
  - `CONFIG_ESTACION_SUELO_SECO=3200` (lectura en aire / sustrato seco)
  - `CONFIG_ESTACION_SUELO_MOJADO=1200` (lectura en agua / saturado)
  - Si `seco <= mojado` el sensor se considera inválido y no se marca el bit.

**Conexión física**

| Módulo | ESP32 |
| --- | --- |
| VCC | GPIO 13 (salida conmutada) |
| GND | GND |
| AO / AOUT | GPIO 34 |
| DO | sin conectar |

Algunos módulos llevan un comparador LM393 y su salida digital; no se usa. La alimentación va al pin del electrodo, no al riel de 3V3, para poder apagarlo entre muestras.

**Manejo**

- GPIO 34 es **solo entrada** y no tiene pull-up: nunca configurarlo como salida.
- Alimentar solo durante la medida (10 ms) evita electrólisis y corrosión del electrodo.
- No dejar el electrodo sumergido permanentemente en agua ni usarlo como sensor de nivel.
- Calibrar con el sustrato real: mide el ADC en seco (al aire, tras secarse) y en saturado (sumergido hasta la marca) y ajusta `SUELO_SECO` / `SUELO_MOJADO`.
- La lectura deriva con la temperatura y la salinidad del sustrato; sirve para riego, no para laboratorio.
- Evitar el ADC2 (GPIO 25/26/27…), porque queda inutilizable cuando Wi-Fi está activo; por eso se usa ADC1.

---

## 5. Anemómetro (reed switch)

| Dato | Valor |
| --- | --- |
| Magnitud | Velocidad del viento y racha |
| Alimentación | 3.3 V (módulos de 5 V también funcionan por ser contacto seco) |
| Salida | Pulsos por contacto reed, uno por media vuelta |
| Unidades que publica | `viento` en **m/s**, `viento_kmh`/`racha` en **km/h** |
| Interfaz | Entrada digital con interrupción |
| Pin | GPIO 25, pull-up interno, flanco de bajada |

**Configuración en el firmware** (`anemometer.c`, `main.c`)

- ISR en IRAM que solo incrementa un contador; el conteo se lee y se reinicia de forma atómica cada muestra.
- 2 pulsos por vuelta: `Hz = pulsos / 2 / 2 s`.
- Conversión: `km/h = Hz × 2.4` (`CONVERSION_KMH_POR_HZ`), es decir **1.2 km/h por pulso** en la ventana de 2 s.
- Racha: máximo de las últimas 5 muestras (10 s).
- El bit del sensor se marca a partir del primer pulso desde el arranque. Con el aire quieto el reed no cierra, así que antes de ese primer pulso `viento` y `racha` salen `null` y el bit queda apagado; es la única forma de no declarar conectado un reed ausente. Una vez confirmado, 0 pulsos se publican como 0.00 y el bit sigue puesto.

**Conexión física**

| Sensor | ESP32 |
| --- | --- |
| VCC (si el módulo lo pide) | 3V3 |
| GND | GND |
| Señal / pulso | GPIO 25 |

**Manejo**

- Montar con las cazoletas libres de obstáculos y el eje vertical; a la intemperie, con el cable hacia abajo para que no entre agua.
- Cable corto o apantallado: los pulsos son cortos y el ruido del motor/relé puede contarlos de más.
- No sopla por encima de ~150 km/h según el rango aceptado por la interfaz; valores mayores se descartan en la web.
- Si marca viento constante con el aire quieto, revisar que el reed no esté pegado o el cable en corto.
- La calibración de 2.4 km/h por Hz corresponde al modelo típico de cazoletas de 2 pulsos/vuelta; si tu anemómetro usa otra constante, se cambia en `main.c`.

---

## Fallos típicos por sensor

Mensajes tal como los escribe el firmware en el monitor serie (`idf.py monitor`). El tag aparece antes de los dos puntos: `bmp280`, `dht11`, `bh1750`, `suelo`, `anemometro`.

### BMP280

| Síntoma / mensaje | Causa probable | Solución |
| --- | --- | --- |
| `bmp280: sin respuesta en 0x76: ESP_ERR_TIMEOUT` | SDA/SCL sin contacto o invertidos, módulo sin alimentación, o el módulo está en `0x77` | Revisar 21/22 y 3V3; probar la otra dirección moviendo SDO a GND o 3V3 |
| `bmp280: chip id inesperado 0x55 (se esperaba 0x58)` | Hay otro chip en el bus (BMP180, BME680, etc.) | Usar un BMP280/BME280; el firmware acepta `0x58` y `0x60` |
| `bmp280: calibración inválida` | Chip clonado o lectura corrupta de los 24 bytes de calibración | Bajar la velocidad del bus, revisar pull-ups y cables cortos; si persiste, cambiar el módulo |
| Lecturas esporádicas y `presion`/`temp` en `—` | `ESP_ERR_INVALID_STATE` porque `bmp280_init` falló, o medida no lista (`0x80000`) | Corregir primero el error de inicialización; el reintento es automático en cada muestra |
| Temperatura varios grados por encima de la ambiente | Calor del ESP32 o de la carcasa cerrada | Separar el sensor de la placa y ventilar |

### DHT11

| Síntoma / mensaje | Causa probable | Solución |
| --- | --- | --- |
| `dht11: checksum 0x3C != 0x2A` (`ESP_ERR_INVALID_CRC`) | Lectura demasiado seguida, cable largo o ruido en la línea | Leer como máximo 1 vez/s (el firmware ya usa 2 s), cable < 1 m y pull-up de 10 kΩ |
| `sin respuesta en GPIO 4 (…)` en el monitor | Falta la resistencia de pull-up, sensor desconectado, alimentado a 5 V sin adaptar la señal o pin dañado | Añadir pull-up a 3.3 V entre VCC y DATA. Si con otro sensor pasa lo mismo, cambia `CONFIG_ESTACION_DHT_GPIO` a otro GPIO libre (por ejemplo 27) y prueba ahí |
| `humedad` en `null` y el bit 2 sin activarse | El módulo no habla el protocolo one-wire del DHT11 (por ejemplo AHT20, SHT31 o SHT21, que son I2C en 0x38/0x44/0x45) | Comprobar la serigrafía del módulo; solo DHT11/DHT22/AM2302 usan este cableado |
| `humedad` fija en un valor alto o en 0 | Sensor saturado por condensación o degradado | Secarlo, evitar niebla directa y sustituirlo si no recupera |
| La temperatura no cambia aunque falle el DHT11 | Es normal: el BMP280 tiene prioridad y el DHT11 solo cubre su ausencia | Nada que corregir |

### BH1750

| Síntoma / mensaje | Causa probable | Solución |
| --- | --- | --- |
| `bh1750: sin respuesta en 0x23: ESP_ERR_TIMEOUT` | ADDR a 3V3 (queda en `0x5C`), cableado o alimentación | Conectar ADDR a GND; revisar 21/22 y 3V3 |
| `lux` siempre en 0 | Ventana tapada, condensación o el init falló y quedó en modo apagado | Limpiar el difusor y reiniciar; comprobar el mensaje de arranque |
| `lux` clavado en ~54 600 | Saturación a pleno sol (65 535 / 1.2) | Sombrear ligeramente o asumir el límite del sensor |
| `radiacion` no coincide con una estación oficial | Es una estimación (`lux × 0.0079`), no un piranómetro | Usar solo como tendencia |

### Suelo

| Síntoma / mensaje | Causa probable | Solución |
| --- | --- | --- |
| `suelo: adc_oneshot_read: ESP_ERR_INVALID_STATE` | La inicialización del ADC falló, así que no hay handle | Reiniciar y revisar el mensaje de `suelo_init`; el bit del sensor queda fuera |
| `suelo` siempre 0 % o siempre 100 % | Calibración mal ajustada para tu sustrato | Medir el ADC en seco y en saturado y actualizar `CONFIG_ESTACION_SUELO_SECO` / `CONFIG_ESTACION_SUELO_MOJADO` |
| `suelo` en `null` con la sonda conectada | El módulo no se alimenta desde GPIO 13 (por ejemplo VCC a 3.3 V), así que la lectura no cambia al conmutar y el ESP32 no puede distinguirlo de un pin al aire; o el AOUT no llega a GPIO 34 | Alimentar VCC del módulo desde D13 (GPIO 13) y GND a GND; comprobar con el log `sin sensor: ... (apagado / alimentado / ruido)` |
| El sensor no aparece en `sensores` y no hay lectura | `seco <= mojado` en la configuración, o el electrodo no cambia la lectura entre apagado y encendido (cable cortado, GPIO 34 sin contacto) | Corregir los valores para que `seco > mojado`; el monitor muestra `suelo: sin sensor: el ADC no responde a la alimentación (a en reposo, b alimentado)` para verlo |
| Lecturas erráticas que suben y bajan | Electrodo corroído, cable largo o masa deficiente | Limpiar/cambiar el electrodo, cable corto y GND común con el ESP32 |
| El pin 34 no responde como salida | GPIO 34 es solo entrada | Usar otro GPIO para cualquier salida |

### Anemómetro

| Síntoma / mensaje | Causa probable | Solución |
| --- | --- | --- |
| `anemometro: gpio_install_isr_service: ESP_ERR_INVALID_STATE` | Otro componente ya instaló el servicio de interrupciones | Es inocuo: el firmware lo tolera y sigue |
| `viento` siempre 0 con cazoletas girando | Reed desconectado, GPIO 25 mal cableado o imán fuera de alcance (mientras no llegue ningún pulso el valor sale `null`, no 0) | Revisar señal y GND; acercar el imán al reed |
| `viento` alto con el aire quieto | Ruido eléctrico, cable en corto o reed pegado | Cable apantallado y corto; probar el reed con un imán |
| Racha menor que la velocidad actual | No debería ocurrir: la racha es el máximo de 5 muestras | Revisar la versión flasheada |
| `viento` y `racha` en `—` con el bit del anemómetro apagado | No ha llegado ningún pulso desde el arranque: el reed no está conectado o el imán no pasa cerca | Revisar GPIO 25, GND y el imán; al primer pulso aparece `anemometro: confirmado con el primer pulso` en el monitor |

### Fallos del bus I2C (afectan a BMP280 y BH1750 a la vez)

| Síntoma / mensaje | Causa probable | Solución |
| --- | --- | --- |
| Los dos sensores I2C dan `sin respuesta` | SDA o SCL en corto, sin pull-ups o bus a 5 V | Revisar continuidad, añadir 4.7 kΩ a 3.3 V si el módulo no los trae |
| Funciona uno solo | Direcciones duplicadas o un módulo mal configurado | BMP280 en `0x76`, BH1750 en `0x23` |
| Lecturas que se corrompen al activar Wi-Fi | Cables largos sin apantallar junto a la antena | Acortar el bus y alejarlo de la antena |

---

## Datos que produce cada lectura

JSON que publica el firmware (cada 2 s) y que consume la web:

| Campo | Unidad | Origen |
| --- | --- | --- |
| `estacion` | — | `CONFIG_ESTACION_ID` |
| `seq` | contador | Secuencia de muestreo |
| `uptime` | s | Tiempo encendido |
| `sensores` | máscara | Bits de sensores que respondieron |
| `temp` | °C | BMP280 (o DHT11 si falla) |
| `presion` | hPa | BMP280 |
| `humedad` | % | DHT11 |
| `lux` | lx | BH1750 |
| `radiacion` | W/m² | BH1750 × 0.0079 |
| `suelo` | % | ADC calibrado |
| `viento` | m/s | Anemómetro |
| `racha` | km/h | Máximo de 5 muestras |
| `rssi` | dBm | Wi-Fi (no es un sensor físico) |

## Puesta en marcha y diagnóstico

1. Conectar I2C (21/22), DHT11 (4), suelo (34 y 13) y anemómetro (25). Con el ESP32 encendido también se detectan: BMP280 y BH1750 contestan su dirección I2C en cada muestra, el suelo se comprueba en cada lectura y el anemómetro al primer pulso.
2. Compilar y flashear; el monitor serie muestra `listo en GPIO …` por cada sensor que inicializa.
3. Si un sensor no aparece, el campo `sensores` pierde su bit y la web muestra ese valor como `—`.
4. Para ver la trama cruda: opciones dev en `http://localhost:3000/?dev=1` o el panel del ESP32 en `http://192.168.4.1/`.
5. Un `ESP_ERR_TIMEOUT` repetido en DHT11 suele ser cable largo o falta de pull-up; `ESP_ERR_INVALID_CRC`, lectura demasiado seguida. El resto de casos está en la tabla de fallos típicos.

Documentos relacionados: [`pines-esp32.txt`](pines-esp32.txt) (mapa de GPIO) y [`acceso-esp32.txt`](acceso-esp32.txt) (red, IP, panel y telemetría).
