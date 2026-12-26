# Referencia de configuración

> **Generado** por `tools/gen_config_doc.py` desde `config/config.schema.json`, `config/defaults.json` y
> `src/core/config/AppConfig.cpp`. No se edita a mano: se regenera, y la prueba `test_docs.py` falla si
> está desactualizado.

## Cómo se aplica

Cada capa sobrescribe a la anterior (ADR-0008):

1. Valores por defecto (`config/defaults.json`, compilados en la aplicación).
2. Perfil: `--profile <nombre>` lee `config/profiles/<nombre>.json` junto al ejecutable.
3. Archivo del usuario: `%APPDATA%\BUHO_CURRU\config.json` (o `--config <ruta>`, o la variable `BUHO_CONFIG`). Solo hace falta escribir las claves que cambian.
4. Variables de entorno (columna «Variable» de las tablas).
5. Argumentos `--set clave=valor` (se pueden repetir).

Una clave desconocida, de otro tipo o fuera de sus límites se ignora con un aviso (en el registro y, desde la Etapa 4, en el centro de notificaciones) y se usa el valor de la capa anterior. Los visores Python leen el mismo archivo del usuario.

Esquema: Esquema de config/defaults.json, que debe cumplirlo completo. Los perfiles y el archivo del usuario (%APPDATA%\BUHO_CURRU\config.json o BUHO_CONFIG) son parciales: solo contienen las claves que cambian, con estos mismos tipos y límites. La aplicación ignora con un aviso cualquier clave desconocida, de otro tipo o fuera de rango.

## `version`

Versión del formato. Un archivo con otra versión se ignora entero.

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `version` | integer | `1` | — | — | |

## `serial`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `serial.port` | string | `""` (vacío) | — | `BUHO_SERIAL_PORT` | Puerto serie al iniciar. Vacío: COM3 en Windows y /dev/pts/3 en otros sistemas. El diálogo «Configurar COM» guarda aquí la elección del usuario. |
| `serial.baud` | integer | `115200` | ≥ 1; ≤ 4000000 | — | Velocidad en baudios (8N1). |

## `topic`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `topic.bind` | string | `"127.0.0.1"` | — | `BUHO_TOPIC_BIND` | Dirección de escucha de la telemetría TCP. Otra distinta de 127.0.0.1 la expone en la red sin autenticación. Variable: BUHO_TOPIC_BIND. |
| `topic.port` | integer | `5000` | ≥ 0; ≤ 65535 | `BUHO_TOPIC_PORT` | Puerto de la telemetría TCP; también lo leen los visores Python. 0 = lo asigna el sistema. Variable: BUHO_TOPIC_PORT. |
| `topic.v1Port` | integer | `5010` | ≥ 0; ≤ 65535 | — | Puerto del contrato de telemetría v1 (JSON por línea, ICD §5; misma dirección de escucha). 0 = lo asigna el sistema. |

## `video`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `video.ports` | array | `[5600, 5601, 5602, 5603]` | — | — | Puertos UDP de las cámaras 1 a 4. |
| `video.bind` | string | `"127.0.0.1"` | — | — | Dirección en la que se reciben las cámaras (UDP). 127.0.0.1, el valor de siempre, solo acepta vídeo enviado desde este mismo equipo; para cámaras en la red, la IP de la interfaz que las recibe o 0.0.0.0 (todas las interfaces: cualquier equipo de la red puede enviar vídeo; SEG-03). Una dirección que no es de este equipo deja las cámaras sin vídeo. |
| `video.ffmpegPath` | string | `""` (vacío) | — | `FRECCIA_FFMPEG_PATH` | Ruta de ffmpeg.exe. Vacío: se busca en el PATH, junto al ejecutable y en C:/ffmpeg/bin. Variable: FRECCIA_FFMPEG_PATH. |
| `video.record` | boolean | `true` | — | — | Graba también las cámaras conectadas mientras se graba (REC): un archivo .ts por cámara junto al CSV, sin recodificar. |

## `viewer`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `viewer.path` | string | `""` (vacío) | — | `BUHO_VIEWER_PATH` | Ruta del visor XAE_003_Visor.exe. Vacío: junto al ejecutable, en viewers/XAE_003_Visor (paquete) y en Source_Py/dist; también con su nombre anterior, FRECCIA_XAE. Variable: BUHO_VIEWER_PATH. |

## `map`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `map.python` | string | `""` (vacío) | — | — | Intérprete de Python para el mapa offline. Vacío: python del PATH. |
| `map.script` | string | `""` (vacío) | — | — | Ruta de PyWindow/main.py. Vacío: junto al ejecutable o en el árbol de fuentes. |
| `map.mbtiles` | string | `""` (vacío) | — | — | Archivo .mbtiles del mapa. Vacío: la aplicación lo busca en el Escritorio (primero maptiler-osm-2020-02-10-v3.11-planet.mbtiles, si no el primer .mbtiles) y, si no hay ninguno, el mapa en su carpeta maps/. Variable del mapa: FRECCIA_MBTILES_PATH. |
| `map.url` | string | `""` (vacío) | — | — | Dirección de un servidor del mapa 3D ya en marcha, que el visor muestra (p. ej. los contenedores de deployment/docker: http://127.0.0.1:5001/). Vacío: la aplicación arranca el suyo, sin ventana, al abrir el visor. |

## `data`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `data.dir` | string | `""` (vacío) | — | `BUHO_DATA_DIR` | Carpeta raíz de los datos. Vacío: %LOCALAPPDATA%\BUHO_CURRU. Variable: BUHO_DATA_DIR. |

## `alerts`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `alerts.pressure.warn` | array | `[800, 1200]` | [mín, máx] con mín ≤ máx | `BUHO_PRESSURE_WARN` | Rango normal de presión [mín, máx] en hPa; fuera de él, aviso. Ejemplo para Bogotá, a validar con el equipo: [700, 800]. Variable: BUHO_PRESSURE_WARN="mín,máx". |
| `alerts.pressure.crit` | array | `[700, 1300]` | [mín, máx] con mín ≤ máx | `BUHO_PRESSURE_CRIT` | Rango [mín, máx] en hPa fuera del cual la presión es crítica. Variable: BUHO_PRESSURE_CRIT. |

## `session`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `session.signalTimeoutS` | integer | `30` | ≥ 1; ≤ 3600 | — | Segundos sin datos tras los que el cronómetro de sesión se detiene y muestra «Señal perdida». |
| `session.operator` | string | `""` (vacío) | — | — | Nombre del operador, que se guarda en el manifest.json de cada sesión (Etapa 3). Vacío: null. |

## `ui`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `ui.shell` | boolean | `false` | — | — | Ventana principal con navegación por módulos, cabecera y barra de estado (Etapas 2 y 4, pendiente de la prueba con operadores). false: ventanas separadas, como hasta ahora. |
| `ui.theme` | string | `"dark"` | `dark` · `light` | — | Tema de la interfaz (Etapa 4): dark (por defecto, estación de tierra) o light. Se cambia también desde la interfaz y se guarda en el archivo del usuario. |
| `ui.showCalibration` | boolean | `false` | — | — | Muestra las acciones «Calibrar acelerómetro/giroscopio» del menú. No hacen nada hasta que exista el protocolo de comandos hacia el firmware [PENDIENTE]; por eso están ocultas por defecto. |
| `ui.language` | string | `"es"` | `es` · `en` | — | Idioma de la interfaz: es (español) o en (inglés). Se aplica al reiniciar. |

## `flight`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `flight.liftoffHeightM` | number | `15` | ≥ 2; ≤ 1000 | — | Altura sobre la rampa, en m, que confirma el despegue (con al menos 5 m/s de subida). |
| `flight.apogeeDropM` | number | `5` | ≥ 1; ≤ 1000 | — | Caída desde la altura máxima, en m, que confirma el apogeo (o el 0,5 % del máximo, si es mayor). |
| `flight.maxTiltDeg` | number | `30` | ≥ 0; ≤ 180 | — | Inclinación respecto a la rampa, en grados, que avisa durante el ascenso; con 1,5 veces este valor es crítica. 0: sin alarma. |
| `flight.maxDescentMps` | number | `30` | ≥ 0; ≤ 1000 | — | Velocidad de caída, en m/s, que dispara la alarma «descenso muy rápido». 0: sin alarma. |
| `flight.signalLostS` | number | `3` | ≥ 1; ≤ 60 | — | Segundos sin datos en vuelo que disparan la alarma «señal perdida». |
| `flight.minBatteryV` | number | `0` | ≥ 0; ≤ 100 | — | Tensión mínima de la batería de aviónica, en V; por debajo, alarma. Solo con la trama ampliada. 0: sin alarma. |
| `flight.minDiskGb` | number | `2` | ≥ 0; ≤ 10000 | — | Espacio libre mínimo en la carpeta de datos, en GB, para la lista previa al lanzamiento. |
| `flight.voice` | boolean | `true` | — | — | Avisos hablados del modo vuelo (voz de Windows). Se cambia también desde la ventana. |
| `flight.expectedApogeeM` | number | `0` | ≥ 0; ≤ 30000 | — | Apogeo esperado, en m sobre la rampa: permite estimar la caída antes de despegar. 0: sin estimación en la rampa. |
| `flight.descentRateMps` | number | `6` | ≥ 0.5; ≤ 200 | — | Velocidad de descenso con paracaídas, en m/s, para estimar la caída antes de medirla. |
| `flight.windSpeedMps` | number | `0` | ≥ 0; ≤ 100 | — | Velocidad del viento, en m/s, para estimar la caída. |
| `flight.windFromDeg` | number | `0` | ≥ 0; ≤ 360 | — | Rumbo de donde viene el viento, en grados desde el norte. |
| `flight.checklist` | string | `""` (vacío) | — | — | Comprobaciones manuales de la lista previa, separadas por «\|». Ejemplo: "Radio probada\|Zona despejada". Vacío: solo las automáticas. |

## `mobile`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `mobile.bind` | string | `"0.0.0.0"` | — | — | Dirección en la que escucha la vista de solo lectura para el celular. Solo se abre al pulsar «Vista en el celular» y exige la clave de su código QR. 0.0.0.0: todas las interfaces de la red local. |
| `mobile.port` | integer | `8088` | ≥ 1; ≤ 65535 | — | Puerto HTTP de la vista para el celular. |

## `commands`

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `commands.enabled` | boolean | `false` | — | — | Permite enviar a la aviónica las órdenes PING y calibrar sensores (ICD §2.4). Requiere un firmware que las entienda: hasta confirmarlo con aviónica, desactivado. Nunca hay órdenes de ignición ni de paracaídas. |

## `quality`

Reglas de calidad (Etapa 3, ADR-0004). Solo MARCAN los valores: ninguno se sustituye. Fuera de rango = inválido (se guarda, no se publica); tasa excesiva, pico o posición sin fix = dudoso (se guarda y se publica marcado). Los valores por defecto son límites físicos generosos pendientes de validar con datos reales de vuelo o de banco. Cada sesión guarda en manifest.json las reglas aplicadas y su SHA-256.

| Clave | Tipo | Por defecto | Límites | Variable | Descripción |
|---|---|---|---|---|---|
| `quality.rateMinDtS` | number | `0.02` | ≥ 0.001; ≤ 10 | — | Δt mínimo, en segundos, para calcular la tasa. Las líneas llegan en ráfagas por USB: dos muestras recibidas en el mismo milisegundo se comparan como si estuvieran a esta distancia. |
| `quality.spike.window` | integer | `21` | ≥ 3; ≤ 501 | — | Filtro de Hampel: número de valores crudos válidos anteriores con que se calcula la mediana. Hasta llenarlo no se marca ningún pico. |
| `quality.spike.k` | number | `4` | ≥ 0.5; ≤ 100 | — | Filtro de Hampel: un valor es pico si \|x − mediana\| > k · máx(1,4826 · MAD, spikeFloor). |
| `quality.fix.minSats` | integer | `4` | ≥ 0; ≤ 100 | — | Con menos satélites, latitud y longitud se marcan no_fix (se publican marcadas). 0 = sin regla. |

### `quality.fields.<campo>`

- `range`: Rango físico [mín, máx], cerrado. Fuera de él el valor es inválido: se guarda con su marca y no se publica.
- `maxRate`: Tasa máxima \|Δx\|/Δt en unidades del campo por segundo; por encima, rate_exceeded. 0 = sin regla.
- `spikeFloor`: Escala mínima del filtro de Hampel, en unidades del campo (evita que un valor constante convierta cualquier cambio en pico). 0 = sin detección de picos.

| Campo | `range` | `maxRate` | `spikeFloor` |
|---|---|---|---|
| `lat` | `[-90, 90]` | `0.05` | `1e-05` |
| `lon` | `[-180, 180]` | `0.05` | `1e-05` |
| `sats` | `[0, 100]` | `0` | `0` |
| `hdop` | `[0.01, 1000]` | `0` | `0` |
| `roll` | `[-360, 360]` | `2000` | `0.5` |
| `pitch` | `[-360, 360]` | `2000` | `0.5` |
| `yaw` | `[-360, 360]` | `2000` | `0.5` |
| `servo1` | `[0, 180]` | `0` | `0` |
| `servo2` | `[0, 180]` | `0` | `0` |
| `servo3` | `[0, 180]` | `0` | `0` |
| `servo4` | `[0, 180]` | `0` | `0` |
| `alt_rel_m` | `[-50000, 50000]` | `1000` | `0.5` |
| `press_hpa` | `[0.01, 2000]` | `150` | `0.1` |
| `temp_c` | `[-50, 85]` | `10` | `0.1` |
