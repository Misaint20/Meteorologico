# Documentación · Estación meteorológica

Todo lo que hay en esta carpeta describe el hardware, el acceso al ESP32 y la interfaz web.

El ESP32 toma las lecturas cada 2 s, las publica por Wi-Fi al endpoint de la web (`POST /api/weather` con la clave compartida) y también las sirve en su propio panel; la interfaz TanStack (`interfaz/`) las consume por SSE cuando la fuente es `servidor` o por polling directo a `http://<ip>/api/weather` cuando la fuente es `directo`.

## Contenido

| Documento | Qué encontrarás |
| --- | --- |
| [`SENSORES.md`](SENSORES.md) | Especificaciones de los cinco sensores: voltaje, rangos, unidades, configuración en el firmware, manejo y conexión física; además del JSON de telemetría y el diagnóstico. |
| [`pines-esp32.txt`](pines-esp32.txt) | Mapa de pines/GPIO que usa cada sensor y el bus I2C. |
| [`acceso-esp32.txt`](acceso-esp32.txt) | Red `Meteo-XXXX`, contraseña, IP `192.168.4.1`, rutas del panel, modo STA, opciones dev y datos de telemetría. |
| [`WEB.md`](WEB.md) | Los dos modos de fuente, el contrato de `useFlujoClima`, las claves de almacenamiento, el mapa de componentes y los atajos de la interfaz. |
| [`API.md`](API.md) | Contrato completo de los endpoints web (`/api/weather`, `/api/weather-stream`, `/api/descubrir`, `/api/proxy`) y del ESP32, con métodos, cuerpos, códigos de error y ejemplos. |

## Por dónde empezar

- **Voy a cablear o revisar el hardware** → [`pines-esp32.txt`](pines-esp32.txt) para los GPIO y luego [`SENSORES.md`](SENSORES.md) para voltajes, pull-ups y precauciones.
- **Un sensor mide mal o no aparece** → directamente a [`Fallos típicos por sensor`](SENSORES.md#fallos-típicos-por-sensor) y, si hace falta el detalle, a la sección de ese sensor.
- **Necesito entrar al panel o a los datos** → [`acceso-esp32.txt`](acceso-esp32.txt) (red del ESP32, IP y rutas; también la IP en modo STA).
- **Voy a integrar otro cliente o depurar una petición** → [`API.md`](API.md): endpoints, cabeceras, cuerpos y errores de la web y del ESP32.
- **Quiero ver los datos en la web** → [`WEB.md`](WEB.md) para los modos de fuente y la arquitectura, y [`acceso-esp32.txt`](acceso-esp32.txt), apartado 3, para abrirla con `?dev=1`.
- **Voy a cambiar la calibración del suelo o la constante del viento** → [`SENSORES.md`](SENSORES.md), secciones 4 y 5.
