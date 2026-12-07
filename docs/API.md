# API de la estación

Dos superficies distintas:

- **Web** (`interfaz/`, servidor TanStack/Nitro): recibe las muestras del ESP32, las sirve por HTTP/SSE, descubre estaciones en la LAN y hace de proxy hacia el ESP32.
- **ESP32** (`central/`, `esp_http_server`): panel y API propios en `http://<ip>/`, con CORS abierto.

Todas las respuestas web son JSON salvo el SSE. Las del ESP32 son JSON salvo `/` (HTML). Las horas `recibidoEn` son milisegundos desde la época, puestas por el servidor o por el navegador según el modo.

## Resumen

| Servidor | Método y ruta | Para qué |
| --- | --- | --- |
| Web | `GET /api/weather` | Instantánea: última muestra + historial en memoria. |
| Web | `POST /api/weather` | Ingesta de telemetría del ESP32 (con `x-station-key`). |
| Web | `GET /api/weather-stream` | Flujo SSE con la instantánea y cada lectura nueva. |
| Web | `GET /api/descubrir` | Escaneo de la LAN en busca de estaciones. |
| Web | `GET /api/proxy?ip=&ruta=` | Lectura del ESP32 hecha por el servidor. |
| ESP32 | `GET /` | Panel HTML. |
| ESP32 | `GET /api/weather` | Última lectura del ESP32. |
| ESP32 | `GET /api/estado` | Estado Wi-Fi/AP. |
| ESP32 | `GET /api/scan` | Redes Wi-Fi visibles. |
| ESP32 | `POST /api/wifi` | Guardar credenciales STA y reconectar. |
| ESP32 | `POST /api/ap` | Activar o apagar el punto de acceso. |
| ESP32 | `POST /api/servidor` | Cambiar la URL de telemetría (la web TanStack). |
| ESP32 | `OPTIONS /api/*` | Preflight CORS (`204`). |

## Objeto `Lectura`

Es lo que devuelve la web (nunca el ESP32 tal cual): el payload validado más metadatos.

```json
{
  "estacion": "estacion-01",
  "seq": 42,
  "uptime": 3600,
  "sensores": 31,
  "temp": 21.4,
  "presion": 1012.8,
  "humedad": 45.2,
  "lux": 320.5,
  "radiacion": 2.4,
  "suelo": 33.1,
  "viento": 0.9,
  "racha": 3.2,
  "rssi": -58,
  "recibidoEn": 1764000000000,
  "origen": "esp32"
}
```

- `estacion`, `seq`, `uptime`, `sensores`, `rssi`: enteros (por defecto `"estacion-01"`, `0`, `0`, `0`, `null`).
- `temp`, `presion`, `humedad`, `lux`, `radiacion`, `suelo`, `viento`, `racha`: número o `null` si el sensor no respondió.
- `viento` va en **m/s** y `racha` en **km/h** (así los publica el firmware).
- `recibidoEn`: hora de recepción en el servidor (modo `servidor`) o en el navegador (modo `directo`). En modo directo se conserva la hora de la primera vez que se vio una `seq`.
- `origen`: siempre `"esp32"`.
- `sensores`: máscara de bits — 1 BMP280 (temperatura y presión), 2 DHT11 (humedad), 4 BH1750 (luz), 8 suelo, 16 anemómetro. El anemómetro solo enciende su bit tras el primer pulso desde el arranque; sin él `viento` y `racha` van `null`.

---

# Web

## GET /api/weather

Devuelve la instantánea del store en memoria. No requiere clave ni parámetros. `Cache-Control` no se fija: no hay caché intermedia en el servidor.

**200**

```json
{
  "ultima": { "estacion": "estacion-01", "seq": 42, "...": "..." },
  "historial": [ { "seq": 41, "...": "..." }, { "seq": 42, "...": "..." } ]
}
```

Sin datos desde el arranque del servidor:

```json
{ "ultima": null, "historial": [] }
```

`historial` está ordenado por llegada y se recorta a **90 muestras** (`MAX_HISTORIAL` en `weather-store.ts`); se pierde al reiniciar el proceso.

```bash
curl http://localhost:3000/api/weather
```

## POST /api/weather

Ingesta de telemetría. También emite el evento `lectura` a todos los clientes SSE.

Cabeceras:

| Cabecera | Obligatoria | Valor |
| --- | --- | --- |
| `Content-Type` | recomendada | `application/json` |
| `x-station-key` | solo si el servidor define `ESTACION_API_KEY` | la misma clave del firmware |

Si `ESTACION_API_KEY` no existe en el entorno, el POST queda **abierto**: cualquier cliente de la red puede inyectar lecturas. En producción conviene definirla (`.env`, secreto del hosting o `ESTACION_API_KEY`).

Cuerpo (`payloadSchema`, Zod). Todos los campos son opcionales; los numéricos aceptan `null` y los fuera de rango se rechazan:

| Campo | Tipo y rango | Notas |
| --- | --- | --- |
| `estacion` | string 1–40 | recortado; por defecto `"estacion-01"` |
| `seq` | entero ≥ 0 | por defecto `0` |
| `uptime` | número ≥ 0 | segundos desde el arranque |
| `sensores` | entero ≥ 0 | máscara de bits |
| `temp` | −90…90 | °C |
| `presion` | 300…1200 | hPa |
| `humedad` | 0…100 | % |
| `lux` | 0…200000 | lx |
| `radiacion` | 0…3000 | W/m² |
| `suelo` | 0…100 | % volumétrico |
| `viento` | 0…150 | m/s |
| `racha` | 0…150 | km/h |
| `rssi` | entero −120…0 | dBm |

Ejemplo:

```bash
curl -X POST http://localhost:3000/api/weather \
  -H 'Content-Type: application/json' \
  -H 'x-station-key: cambia-esta-clave' \
  -d '{"estacion":"estacion-01","seq":42,"uptime":3600,"sensores":31,
       "temp":21.4,"presion":1012.8,"humedad":45.2,"lux":320.5,
       "radiacion":2.4,"suelo":33.1,"viento":0.9,"racha":3.2,"rssi":-58}'
```

**200**

```json
{ "ok": true, "seq": 42 }
```

**400** — cuerpo vacío, JSON malformado, raíz que no es objeto o valor fuera de rango:

```json
{ "error": "lectura inválida" }
```

**401** — `ESTACION_API_KEY` definida y cabecera ausente o distinta:

```json
{ "error": "clave de estación inválida" }
```

La comparación es exacta y sensible a mayúsculas. Un `POST` válido con `seq` repetida se archiva igual: el descarte de duplicados es del lado del cliente. Un objeto `{}` es válido (todos los campos son opcionales) y se archiva con los valores por defecto.

## GET /api/weather-stream

`text/event-stream` (SSE). Sin parámetros ni clave.

Cabeceras de respuesta:

```
Content-Type: text/event-stream; charset=utf-8
Cache-Control: no-cache, no-transform
Connection: keep-alive
X-Accel-Buffering: no
```

Al conectar se envía un evento `instantanea` con el mismo cuerpo que `GET /api/weather`, y después un evento `lectura` por cada POST aceptado:

```
event: instantanea
data: {"ultima":null,"historial":[]}

event: lectura
data: {"estacion":"estacion-01","seq":42,"recibidoEn":1764000000000,"origen":"esp32","...":"..."}

```

Cada 15 s se manda un comentario `: latido` para que proxies y navegador no corten el flujo. No hay `retry:` ni id de evento: al reconectar, el cliente recibe otra instantánea y debe fusionarla con su historial local. El flujo dura hasta que el cliente cierra la conexión (`AbortSignal` del request).

```bash
curl -N http://localhost:3000/api/weather-stream
```

## GET /api/descubrir

Escanea desde el servidor (no desde el navegador) y devuelve las estaciones que respondieron.

- Candidatas: `192.168.4.1` más cada host `/24` de las interfaces IPv4 locales no internas (se omiten `169.254.0.0/16`).
- Sonda: `GET http://<ip>/api/estado`, corte de 600 ms, 48 en paralelo.
- Solo cuenta si responde 200 y el JSON trae `ap_activo` y `ssid`; así se descartan otros servidores.
- Resultado ordenado por `rssi` descendente y cacheado **30 s**. Llamadas simultáneas comparten el mismo rastreo.
- Una red con varios `/24` puede tardar unos segundos la primera vez.

**200**

```json
{
  "dispositivos": [
    {
      "ip": "192.168.4.1",
      "estacion": "estacion-01",
      "ssid": "Meteo-3F7A",
      "apActivo": true,
      "rssi": -52
    }
  ]
}
```

Sin estaciones: `{ "dispositivos": [] }`. No hay códigos de error propios: los fallos de red se traducen en listas vacías.

```bash
curl http://localhost:3000/api/descubrir
```

## GET /api/proxy

Reenvía una lectura al ESP32 desde el servidor, útil con la web en HTTPS (contenido mixto) o cuando el navegador está en otra red.

| Parámetro | Obligatorio | Valor |
| --- | --- | --- |
| `ip` | sí | IPv4 privada: `10.x`, `172.16–31.x`, `192.168.x` |
| `ruta` | no | `/api/weather` (por defecto), `/api/estado` o `/api/scan` |

Reglas: se rechazan `127.0.0.1`, `169.254.x`, rangos públicos y cualquier formato que no sea cuatro octetos; no se permiten rutas fuera de la lista (evita SSRF). La petición sale por **HTTP** al puerto 80 con `Accept: application/json`, corte de **5 s** y `redirect: "manual"`. Se devuelve el mismo estado y cuerpo del ESP32 con `Content-Type: application/json; charset=utf-8` y `Cache-Control: no-store`.

```bash
curl 'http://localhost:3000/api/proxy?ip=192.168.4.1&ruta=/api/weather'
```

**200/otro 2xx** — cuerpo del ESP32 sin tocar (por ejemplo la lectura de `/api/weather`).

**400** — IP inválida:

```json
{ "error": "IP inválida: se espera una dirección privada de la LAN" }
```

**400** — ruta no permitida:

```json
{ "error": "ruta no permitida: /api/wifi" }
```

**502** — no se pudo conectar o se agotó el tiempo:

```json
{ "error": "no se pudo alcanzar el ESP32 en 192.168.4.1" }
```

Si el ESP32 responde con un error propio (por ejemplo 500), el proxy lo propaga tal cual. Solo se implementó `GET`.

---

# ESP32

Base: `http://192.168.4.1` en el AP `Meteo-XXXX`, o la IP que muestre `/api/estado` en modo STA. Sin autenticación: cualquiera en esa red puede leer y cambiar la configuración.

Todas las respuestas JSON y el HTML añaden:

```
Access-Control-Allow-Origin: *
Access-Control-Allow-Private-Network: true
Access-Control-Allow-Headers: content-type
Access-Control-Allow-Methods: GET, POST, OPTIONS
```

Los cuerpos `POST` tienen límite estricto: **320 bytes** en `/api/wifi`, **128 bytes** en `/api/ap`; si `Content-Length` es 0 o mayor o igual al buffer, se responde 400 antes de leer.

## GET /

Panel HTML completo (autocontenido, sin archivos externos). `Content-Type: text/html; charset=utf-8`.

```bash
curl http://192.168.4.1/
```

## GET /api/weather

Última lectura almacenada por el firmware, serializada por `telemetria_serializar()`.

**200**

```json
{
  "estacion": "estacion-01",
  "seq": 42,
  "uptime": 3600,
  "sensores": 31,
  "temp": 21.40,
  "presion": 1012.80,
  "humedad": 45.2,
  "lux": 320.5,
  "radiacion": 2.40,
  "suelo": 33.1,
  "viento": 0.90,
  "racha": 3.20,
  "rssi": -58
}
```

Los sensores que no respondieron salen como `null`. Unidades: `viento` en m/s, `racha` en km/h, `radiacion` en W/m², `uptime` en segundos.

**500** — el JSON no cupo en el buffer interno (768 bytes); cuerpo de texto, no JSON:

```
lectura no disponible
```

## GET /api/estado

Estado de red y AP; también es la firma que usa `/api/descubrir` para reconocer una estación.

**200**

```json
{
  "conectado": true,
  "ssid": "MiRed",
  "ip": "192.168.1.57",
  "rssi": -58,
  "ap_activo": true,
  "ap_ssid": "Meteo-3F7A",
  "ap_ip": "192.168.4.1",
  "servidor": "http://192.168.1.100:3000/api/weather",
  "uptime": 3600
}
```

`ssid` y `ap_ssid` van escapados (`"` y `\`). `ap_ip` es la dirección real del punto de acceso (normalmente `192.168.4.1`; si aún no tiene IP se informa ese valor) y `ap_activo` es `true` siempre que el AP esté en uso, incluido el caso sin red guardada, donde no se puede apagar. `servidor` es la URL de telemetría vigente, tal como se cambió desde el panel (o el valor de `CONFIG_ESTACION_SERVER_URL` si nunca se cambió). Sin STA, `conectado` es `false`, `ip` puede ser `0.0.0.0` y `rssi` 0. Nunca devuelve 4xx.

## GET /api/scan

Escaneo Wi-Fi bloqueante. Devuelve hasta `WIFI_MAX_REDES` redes con SSID no vacío (las ocultas se cuentan en `cantidad` pero no se listan).

**200**

```json
{
  "redes": [
    { "ssid": "MiRed", "rssi": -58, "canal": 6, "segura": true },
    { "ssid": "Cafeteria", "rssi": -77, "canal": 11, "segura": false }
  ],
  "cantidad": 7
}
```

## POST /api/wifi

Guarda credenciales STA y reconecta. La aplicación es diferida **400 ms** para que la respuesta salga antes del cambio de red.

Cuerpo:

```json
{ "ssid": "MiRed", "password": "secreto123" }
```

`ssid` es obligatorio (1–32 caracteres útiles), `password` opcional (hasta 64) y puede ir vacío en redes abiertas.

**200**

```json
{ "ok": true }
```

**400** — sin cuerpo, cuerpo ≥ 320 bytes o sin `ssid`; cuerpo de texto, no JSON:

```
cuerpo invalido
```

```
falta ssid
```

Guardar una red no garantiza la conexión: si falla, el AP sigue disponible para reintentar. No hay endpoint para leer la contraseña guardada.

## POST /api/ap

Activa o apaga el AP. Se aplica **500 ms** después de responder (apagarlo corta la conexión del cliente que hizo la petición).

Cuerpo:

```json
{ "activo": false }
```

**200**

```json
{ "ok": true }
```

**400** — sin cuerpo, cuerpo ≥ 128 bytes o falta el booleano; cuerpo de texto, no JSON:

```
cuerpo invalido
```

```
falta activo
```

**400** — se intenta apagar el AP sin una red Wi-Fi guardada; cuerpo de texto:

```
guarda antes una red Wi-Fi
```

Apagar el AP no borra la configuración: al reiniciar vuelve al valor guardado.

## POST /api/servidor

Cambia el destino de la telemetría (la web TanStack) sin recompilar; queda en NVS y se aplica en la siguiente muestra (el contador de fallos se reinicia, así que se envía de inmediato).

Cuerpo:

```json
{ "url": "http://192.168.1.50:3000/api/weather" }
```

La URL admite hasta 127 caracteres y **debe empezar por `http://`**: HTTPS necesitaría el bundle de certificados, que no cabe en la partición de la app.

**200**

```json
{ "ok": true }
```

**400** — sin cuerpo, cuerpo ≥ 192 bytes, sin `url` o esquema distinto de `http://`; cuerpo de texto, no JSON:

```
cuerpo invalido
```

```
falta url
```

```
usa http://IP:puerto/ruta
```

**500** — NVS no aceptó el valor (`no se pudo guardar`). Mientras la URL siga siendo la de ejemplo (`http://192.168.1.100:3000/api/weather`) no se envía telemetría.

## OPTIONS /api/*

Preflight CORS para `POST /api/wifi` y `POST /api/ap` desde el panel o la web. Responde **204** sin cuerpo, con las cabeceras CORS de arriba.

---

## Errores comunes a todo

| Situación | Quién responde | Resultado |
| --- | --- | --- |
| JSON malformado en la ingesta | web | `400 {"error":"lectura inválida"}` |
| Clave de estación incorrecta | web | `401 {"error":"clave de estación inválida"}` |
| IP pública o loopback en el proxy | web | `400 {"error":"IP inválida…"}` |
| Ruta del proxy fuera de la lista | web | `400 {"error":"ruta no permitida…"}` |
| ESP32 apagado o inalcanzable | web | `502 {"error":"no se pudo alcanzar…"}` |
| Cuerpo demasiado grande o campo faltante | ESP32 | `400` con texto plano |
| Sensor caído en una muestra | ESP32 y web | campo `null` + bit apagado en `sensores` |

Las lecturas nunca se inventan: sin POST del ESP32, `GET /api/weather` devuelve `{"ultima":null,"historial":[]}` y el SSE solo manda esa instantánea vacía.
