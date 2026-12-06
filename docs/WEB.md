# La interfaz web

Aplicación TanStack Start (React 19, Tailwind v4) en `interfaz/`. Muestra las lecturas reales del ESP32; no hay datos de relleno: sin estación, las tarjetas quedan en `—`.

```bash
cd interfaz
pnpm install
pnpm dev      # http://localhost:3000
pnpm build    # salida Nitro en .output/
pnpm check    # Biome
```

## 1. Modos de fuente

La fuente se elige en el panel dev y se guarda en el navegador. El tipo es `ModoFuente = "servidor" | "directo"`; por defecto `directo` con IP `192.168.4.1`.

### `servidor` — «Red actual»

```
ESP32 --POST /api/weather--> servidor (store en memoria) --SSE--> navegador
```

- El navegador abre `EventSource("/api/weather-stream")`.
- Eventos: `instantanea` (`{ ultima, historial }` al conectar) y `lectura` (una muestra nueva); el servidor manda un comentario de latido cada 15 s.
- El histórico del servidor vive en memoria (`MAX_HISTORIAL = 90`) y se pierde al reiniciarlo; el navegador conserva su propia copia en IndexedDB.
- `latencia` siempre es `null` en este modo: el dato no viaja del navegador al ESP32.

### `directo` — «ESP32 directo»

```
navegador --HTTP /api/weather--> ESP32
navegador --/api/proxy?ip=...--> servidor --HTTP--> ESP32   (respaldo)
```

- Sondeo cada 2 s mediante `pedirEstacion()` (`cliente-esp32.ts`).
- Se intenta primero `http://<ip>/api/weather` con corte de 2,5 s. Si falla (HTTPS, otra red, CORS), se repite contra `/api/proxy?ip=<ip>&ruta=/api/weather` y se recuerda el proxy mientras dure la página.
- Si la página se sirve por HTTPS se usa el proxy desde el primer intento (evita contenido mixto).
- El proxy del servidor solo acepta IPs privadas, rutas `/api/weather`, `/api/estado` y `/api/scan`, y corta a los 5 s.
- `recibidoEn` conserva la hora de la primera vez que se vio una `seq`; si el ESP32 reenvía la misma muestra no se cuenta como dato nuevo.

### Frescura y avisos

- Una lectura es obsoleta a los **10 s** sin datos nuevos (`frescura.ts`).
- Con datos frescos: cabecera y barra en «en vivo» / «En vivo» (verde).
- Con enlace abierto pero sin datos: «sin datos» / «Sin datos» (ámbar).
- Sin enlace: «sin enlace» / «Reconectando» (gris).
- El aviso flotante de la esquina inferior aparece a los 2,5 s si nunca hubo lectura, o al instante cuando la lectura existente vence. Se despliega al pulsarlo.

## 2. Contrato de `useFlujoClima`

`useFlujoClima(fuente: ConfigFuente): EstadoFlujo` (`use-flujo-clima.ts`).

```ts
interface ConfigFuente {
  modo: "servidor" | "directo";
  ip: string; // solo se usa en modo directo
}

interface EstadoFlujo {
  ultima: Lectura | null;
  historial: Lectura[];
  conectado: boolean;
  latencia: number | null; // ms; solo en modo directo
}
```

Comportamiento:

- Dependencias `[modo, ip]`: al cambiar de fuente o de IP se descarta el estado y se vuelve a empezar.
- Al montar (y tras cada cambio) carga el historial de IndexedDB y lo fusiona con lo que llegue.
- En `servidor` abre el SSE y cierra el `EventSource` al desmontar; en `directo` arranca un `setInterval` de 2 s y lo limpia al desmontar (marca `activo = false` para descartar respuestas tardías).
- `conectado` describe el transporte (SSE abierto o última consulta correcta), **no** la frescura: usa `esObsoleta(ultima, ahora)` para eso.
- `ultima` es `null` hasta que llega una lectura en vivo; el historial guardado no se presenta como dato actual.
- `historial` está ordenado por `recibidoEn`, deduplicado y limitado a `MAX_HISTORIAL = 240` muestras.
- Cada muestra recibida se persiste en IndexedDB (fallo silencioso si no hay almacenamiento).
- El ESP32 reenvía la misma `seq` hasta tener una nueva; `mismaMuestra()` la identifica por `estacion + recibidoEn` o `estacion + seq + uptime`, y `agregarLectura()` la reemplaza en su sitio.

Tipos del payload en `schema.ts`: `payloadSchema` (Zod, con límites por magnitud), `normalizarLectura()` y `Lectura`, que añade `recibidoEn` y `origen: "esp32"`.

## 3. Claves de almacenamiento

| Almacén | Clave / nombre | Contenido |
| --- | --- | --- |
| `localStorage` | `meteo.fuente` | JSON `{"modo":"directo","ip":"192.168.4.1"}`. Se valida al leer; si está corrupto se ignora y queda el valor inicial. |
| IndexedDB | base `meteo`, versión 1 | Historial persistido del navegador. |
| IndexedDB | almacén `lecturas` | Registros `Lectura` + `clave` (`estacion:seq:uptime`) como clave primaria; índice `momento` sobre `recibidoEn`. Se poda a 240. |

- La configuración es por navegador y por origen; no se sincroniza con el servidor ni con el ESP32.
- No se guardan credenciales ni la clave de la estación en el navegador.
- En modo privado o con la cuota llena, IndexedDB falla en silencio y la app funciona solo en memoria.
- El servidor guarda su propio histórico en memoria (`globalThis.__estacionMeteoReal`), sin persistencia.

## 4. Mapa de componentes

```
routes/index.tsx
└─ PanelEstacion                     components/weather-shell.tsx
   ├─ header: título + badge "ESP32 directo" + estado (en vivo / sin datos / sin enlace)
   ├─ AvisoSinEnlace                components/no-connection-notice.tsx  (flotante, esquina inferior)
   ├─ TarjetaActual                 components/current-conditions.tsx     (temp., condición, sensación, extremos)
   ├─ TarjetaViento                 components/wind-card.tsx
   ├─ TarjetaRadiacion              components/radiation-card.tsx
   ├─ RejillaMetricas               components/metric-grid.tsx → metric-card.tsx
   ├─ GraficoHistorico              components/history-chart.tsx          (temp., aire, suelo, viento, solar)
   ├─ BarraEstado                   components/status-bar.tsx             (muestra, señal, uptime, chips de sensores)
   └─ PanelDev                      components/dev-panel.tsx              (fuente, IP, detección, JSON crudo)
```

| Archivo | Rol |
| --- | --- |
| `weather-shell.tsx` | Composición, reloj de frescura, atajos de teclado/toques y apertura del panel dev. |
| `panel.tsx` | `Panel` y `TituloPanel`: superficie de vidrio común a todas las tarjetas. |
| `icons.tsx` | Iconos SVG con color; sin emojis ni librería externa. |
| `status-bar.tsx` | Estado del enlace y desglose de la máscara `sensores` (bits 1, 2, 4, 8, 16). |
| `no-connection-notice.tsx` | Píldora flotante colapsable con instrucciones y accesos a opciones dev. |
| `dev-panel.tsx` | Cambio de fuente, IP manual, «Probar», detección automática (`/api/descubrir`) y JSON crudo. |
| `fuente.ts` | `ModoFuente`, `FUENTE_INICIAL`, `urlBaseDirecta()` y `useFuenteDatos()` (persistencia). |
| `cliente-esp32.ts` | `pedirEstacion()`: lectura directa con respaldo por `/api/proxy`. |
| `use-flujo-clima.ts` | SSE o sondeo, deduplicación, persistencia y estado del flujo. |
| `use-ahora.ts` | Reloj de 1 s compartido para recalcular antigüedad. |
| `frescura.ts` | `UMBRAL_OBSOLETO_MS` (10 s) y `esObsoleta()`. |
| `historial.ts` | `MAX_HISTORIAL`, `mismaMuestra()`, `agregarLectura()`, `combinarHistorial()`. |
| `historial-local.ts` | IndexedDB: `cargarHistorial()`, `guardarLecturas()` y poda. |
| `schema.ts` | Validación Zod, `Lectura`, `normalizarLectura()`, tipos de eventos. |
| `format.ts` | Formateo (`numero`, `haceCuanto`, `uptimeLegible`) y derivados (sensación térmica, categoría de viento, condición de cielo). |
| `index.ts` | Exporta `PanelEstacion` y el esquema. |

Rutas del servidor: `/` (página), `api/weather`, `api/weather-stream`, `api/descubrir`, `api/proxy`. Los campos del JSON y sus unidades están en [`SENSORES.md`](SENSORES.md); las rutas del panel del ESP32, en [`acceso-esp32.txt`](acceso-esp32.txt).

## 5. Atajos y gestos

| Atajo | Efecto |
| --- | --- |
| `?dev=1` en la URL | Abre el panel dev al cargar. |
| 5 toques sobre «Estación Meteorológica» en menos de 2,5 s | Abre el panel dev. |
| Clic en la píldora flotante | Despliega el aviso con pasos y botones. |
| «Abrir opciones dev» en el aviso | Abre el panel dev sin recargar. |
| Tabs del gráfico («Temp.», «Aire», «Suelo», «Viento», «Solar») | Cambian la serie dibujada. |
| «Probar» en el panel dev | Consulta `/api/estado` con corte de 5 s e indica si respondió vía servidor. |
| «Buscar en la LAN» | Escanea desde el servidor (`/api/descubrir`); rellena la IP, no cambia la fuente. |
| «Usar esta IP como fuente» | Cambia a `directo` con la IP escrita y lo guarda en `localStorage`. |
| «Abrir panel del ESP32» | Abre `http://<ip>/` en otra pestaña. |

Nota: si la web se sirve por HTTPS, el panel del ESP32 sigue abriéndose por navegación, pero las lecturas se piden siempre a través del proxy.
