# ICD — Documento de control de interfaces

| Versión | Estado | Alcance |
|---|---|---|
| 0.1 (AS-IS) | Reconstruido desde el código de `develop @ 5b9843f` | §1–§4 describen lo que **existe hoy**. §5 es una **propuesta** (TO-BE) sujeta a aprobación. |
| 0.2 (Etapa 1) | Implementado en la rama `feature/modernizacion` (sin fusionar) | Cambios en IF-SER, IF-TCP e IF-FILE: [§2.1](#21-cambios-de-la-etapa-1-if-ser) y [§3.1](#31-cambios-de-la-etapa-1-if-tcp). El resto de §1–§4 sigue vigente. |
| 0.4 (Etapa 2, segunda parte) | Implementado en la misma rama (sin fusionar) | Contrato v1 ([§5](#5-contrato-v1)), visores lanzados y supervisados por la app, puertos configurables ([`config/config.schema.json`](../../config/config.schema.json)). |
| 0.3 (Etapa 2) | Implementado en la misma rama (sin fusionar) | Enlace serie en hilo propio, con estados, reintento y límite de línea ([§2.2](#22-cambios-de-la-etapa-2-if-ser)); memoria acotada por cliente TCP ([§3.2](#32-cambios-de-la-etapa-2-if-tcp)); señales internas ([IF-SIG desde la Etapa 2](#if-sig--señales-internas-desde-la-etapa-2)). |
| 0.5 (Etapa 3) | Implementado en la misma rama (sin fusionar) | Contrato v1: `t_rx_utc` puede ser `null` y la reproducción ya no llega de golpe ([§5](#5-contrato-v1)). IF-FILE: sesión v1 con `manifest.json`, `events.jsonl` y columna `quality`, con esquemas publicados ([Diccionario §3.2](../04-Data/Data_Dictionary.md#32-sesión-v1-desde-la-etapa-3-dat-14-dat-15-dat-18)). |

> Donde el código no permite conocer la especificación del emisor (firmware, transmisores de video), el campo se marca **[PENDIENTE: validar con el equipo de aviónica]**.

## 1. Resumen de interfaces

| ID | Interfaz | Productor | Consumidor | Transporte | Dirección |
|---|---|---|---|---|---|
| IF-SER | Trama de telemetría | Computador de vuelo | `SerialReader`/`SensorManager` | UART | Entrada |
| IF-TCP | Difusión de telemetría | `DataTopic` | Visores Python, `verify_topic.py` | TCP | Salida |
| IF-VID-n | Video cámara n (n=1..4) | Transmisor | `VideoManager` n | UDP | Entrada |
| IF-PIPE | Frames decodificados (modo CLI) | `ffmpeg.exe` | `VideoManager` | Pipe stdout | Interna |
| IF-PROC-V | Lanzamiento del visor | `InicioWindow` | `FRECCIA_XAE.exe` | Proceso | Control |
| IF-HTTP-MAP | Página del mapa | Flask | pywebview/Cesium | HTTP | Interna |
| IF-HTTP-TILE | Teselas raster | TileServer-GL | Cesium | HTTP | Interna |
| IF-JS | Puente Python→JS | Visor FRECCIA_XAE (`Source_Py/client_viewer.py`); `PyWindow/main.py` si se abre solo | `script.js` | `QWebEngineView.runJavaScript` (≤ 10 Hz); pywebview `evaluate_js` | Interna |
| IF-FILE-* | Archivos CSV | `FileHelper`, visores | App ("Ver antiguos"), herramientas externas | Sistema de archivos | Salida/Entrada |
| IF-SIG | Señales internas Qt | Varios | Varios | Señal/slot | Interna |

## 2. IF-SER — Trama serie

| Parámetro | Valor | Fuente |
|---|---|---|
| Puerto por defecto | `COM3` (Windows) / `/dev/pts/3` (otros); se abre automáticamente a los 200 ms | `SensorManager.cpp:20-29` |
| Velocidad | 115200 (seleccionable: 9600…460800) | `widget.cpp:669` |
| Formato | 8 bits, sin paridad, 1 stop, sin control de flujo, solo lectura | `SerialReader.cpp:16-22` |
| Delimitador | `\n` (el simulador envía `\r\n`; se aplica `trimmed()`) | `SerialReader.cpp:39`; `simulador_serial.py:78` |
| Codificación | ASCII/UTF-8 | `SensorManager.cpp:51` |
| Frecuencia | No especificada; simulador 5 Hz | `simulador_serial.py:85` — **[PENDIENTE]** |
| Longitud máxima | Sin límite (COM-13) | — |
| Prefijo opcional `#ID:` | **No soportado** por el parser C++ (rompe el campo 0); sí por `widget.cpp:453-457` y `main.py:276-284` | ARQ-06 |

### Campos (orden posicional)

| # | Nombre | Tipo C++ | Unidad | Obligatorio | Observaciones |
|---|---|---|---|---|---|
| 0 | latitude | double | grados decimales | Sí | Datum asumido WGS84 **[PENDIENTE]** |
| 1 | longitude | double | grados decimales | Sí | |
| 2 | date | string | — | Sí | Simulador: `AAAA-MM-DD` **[PENDIENTE formato real]** |
| 3 | utc_time | string | — | Sí | `hh:mm:ss[.zzz]` |
| 4 | secs | float | s | Sí | Semántica no documentada (simulador: `(i·0,1) mod 60`) **[PENDIENTE]** |
| 5 | satellites | int | — | Sí | |
| 6 | hdop | float | adimensional | Sí | La UI lo rotula en "°" (UI-05) |
| 7 | Roll | float | ° | Sí | Convención de ejes **[PENDIENTE]** |
| 8 | Pitch | float | ° | Sí | |
| 9 | Yaw | float | ° | Sí | Simulador en [0, 360) |
| 10–13 | Servo1…Servo4 | float | ° | Sí | Rango 0–180 |
| 14 | AltDiff | float | m | Sí | Altitud relativa — referencia **[PENDIENTE]** |
| 15 | pressure | float | hPa | No (trama de 15 campos) | Si falta → 0 y luego 1013,25 (DAT-04) |
| 16 | temperature | float | °C | No | Si falta → 0 |

Reglas de aceptación actuales: se descarta la línea si tiene < 15 campos; los campos no numéricos se convierten en 0 sin error (DAT-08).

### 2.1 Cambios de la Etapa 1 (IF-SER)

| Aspecto | Antes (0.1) | Etapa 1 (0.2) | Código |
|---|---|---|---|
| Conversión de campos | Sin comprobación: ilegible → 0 | Estricta: un campo ilegible (incluidos `nan`, `inf`, fuera de rango numérico) rechaza la línea con estado `parse_error` | `TelemetryParser.cpp` |
| Satélites | `toInt` (`"9.0"` → 0) | Entero; se acepta `"9.0"`, se rechaza `"9.5"` | ídem |
| Presión/temperatura ausentes (15 o 16 campos) o vacías | 0 y después 1013,25 / 0 | "Sin dato" (NaN) | ídem |
| Líneas descartadas | Sin registro | Todas quedan en `raw.log` con su estado (`empty`, `incomplete`, `parse_error`, `ignored` si la recepción está desactivada) | `SensorManager.cpp` |
| Campos adicionales (> 17) | Ignorados | Ignorados (sin cambio) | — |

El puerto por defecto (`COM3`), la velocidad y el formato 8N1 no cambian en la Etapa 1.

### 2.2 Cambios de la Etapa 2 (IF-SER)

| Aspecto | Antes (0.2) | Etapa 2 (0.3) | Código |
|---|---|---|---|
| Hilo | Lectura, parser, calidad, disco y publicación en el hilo de la interfaz | Hilo propio `adquisicion`. La interfaz usa la fachada `SensorManager` | `AcquisitionWorker.cpp`, `SensorManager.cpp` |
| Apertura | Una vez, 200 ms después de crear `SensorManager`; sin reintento | Al iniciar la adquisición (`start()`). Si falla, reintento con espera 1 → 2 → 4 → 8 s (máximo 8 s) hasta que abra | `AcquisitionWorker::openPort`, `scheduleReconnect` |
| Errores con el puerto abierto | Sin tratar (`errorOccurred` sin conectar) | `ResourceError` (desconexión), `DeviceNotFoundError`, `PermissionError` y `ReadError` cierran el puerto y pasan a «reconectando» con espera desde 1 s. Los demás se notifican sin cerrar | `SerialReader::onErrorOccurred`, `AcquisitionWorker::onLinkError` |
| Estado visible | No | `Closed`, `Opening`, `Open`, `Reconnecting` con detalle (señal `linkStateChanged`): indicador COM de la ventana 2D y su *tooltip* | `widget.cpp` |
| Longitud máxima | Sin límite (COM-13) | 1.024 bytes por línea sin contar el `\n` (el `\r` cuenta). Una línea más larga se descarta hasta el siguiente `\n`, se cuenta como descartada y sus primeros 1.024 bytes quedan en `raw.log` con estado `overlong` | `LineFramer.cpp` |
| Prefijo `#ID:` | El parser C++ no lo admitía | Se quita en el parser si hay `:` antes de la primera `,` | `TelemetryParser.cpp` (ARQ-06) |

El puerto por defecto sigue siendo `COM3` (`/dev/pts/3` fuera de Windows): la configuración persistente del puerto (COM-06/COM-09) está pendiente. La reconexión está probada con un doble del puerto y con el adaptador real sobre un puerto inexistente. **[PENDIENTE: validar con el hardware la desconexión física del USB]**.

### 2.3 Trama ampliada (propuesta, 2026-12-25)

Compatible con el firmware actual: las tramas de 15 y 17 campos no cambian. **Falta que aviónica la confirme**; hoy
solo la envía `tools/serial_simulator.py --fields 21`. Con exactamente 21 campos, los cuatro últimos son:

| Posición | Campo | Tipo | Unidad | Notas |
|---|---|---|---|---|
| 17 | Batería | float | V | 0 a 100; fuera, sin dato |
| 18 | Señal | float | dBm | −200 a 50 |
| 19 | Recuperación | entero | — | 0 seguro, 1 armado, 2 piloto fuera, 3 principal fuera, 4 fallo |
| 20 | Contador | entero | — | Aumenta 1 por trama enviada; un salto son tramas perdidas |

Un campo vacío o ilegible de estos cuatro queda sin dato y no descarta la trama. Cualquier trama (también las de 15 y 17)
puede terminar en `*HHHH`: el CRC-16/CCITT-FALSE (polinomio 0x1021, inicio 0xFFFF; `123456789` → `29B1`), en
hexadecimal, de todo lo anterior al asterisco. Si no coincide, la línea queda en `raw.log` como `crc_error`. Desde la
primera trama con un CRC válido, las que no lo traen se rechazan igual: son tramas cortadas. Tras 10 seguidas sin CRC se
entiende que habla otro transmisor y deja de exigirse.

Lo primero que llega tras abrir el puerto, hasta el primer fin de línea, puede ser una trama empezada: queda en
`raw.log` como `partial` y no se interpreta.

### 2.4 Órdenes a la aviónica (propuesta, desactivada)

Solo con `commands.enabled: true` (el puerto se abre entonces también para escribir) y con un firmware que las entienda.

| | Formato | Ejemplo |
|---|---|---|
| Orden | `$XAE,<id>,<orden>*<CRC>\r\n` | `$XAE,7,PING*A1B2` |
| Respuesta | `#ACK,<id>,<orden>,OK` o `ERR`, y `*<CRC>` | `#ACK,7,PING,OK*C3D4` |

Órdenes: `PING`, `CAL_ACC`, `CAL_GYRO`. La lista es cerrada y **no incluye ignición ni recuperación**: eso necesita un canal
con enclavamientos físicos. Una orden a la vez, 3 s de espera; calibrar pide confirmación y no se envía con el cohete en
vuelo. Quedan en `events.jsonl` (`command`) y las respuestas en `raw.log` (`reply`).

## 3. IF-TCP — Difusión de telemetría (puerto 5000)

| Parámetro | Valor |
|---|---|
| Rol | Servidor `QTcpServer` en `QHostAddress::Any:5000` (IPv4 e IPv6) |
| Autenticación / cifrado | Ninguno |
| Sentido | Solo servidor → cliente; los datos recibidos del cliente se ignoran |
| Framing | Una muestra por línea, terminada en `\n`, UTF-8 |
| Contenido | `SensorData::serialize()` — 17 campos; lat/lon con 8 decimales, resto con 2 |
| Primer mensaje | Ninguno (sin `hello`, sin instantánea) |
| Frecuencia | La de llegada de tramas válidas; también en reproducción CSV (ráfaga) y un registro en ceros al "Reiniciar" (DAT-10) |
| Control de flujo | Ninguno: `write` + `flush` por cliente (COM-04) |
| Errores | Cliente desconectado → eliminado |
| Clientes conocidos | Visor compartido y servidor del mapa en modo manual. Ambos admiten CSV heredado y usan `telemetry_wire.py` |

Ejemplo real de mensaje (generado por `serialize()` con datos del simulador):

```
4.73726000,-69.10080000,2025-06-24,12:34:56,0.10,9,0.82,1.31,0.22,91.14,167.42,83.66,24.30,66.38,3.00,954.33,23.84
```

### 3.1 Cambios de la Etapa 1 (IF-TCP)

| Aspecto | Antes (0.1) | Etapa 1 (0.2) |
|---|---|---|
| Dirección de escucha | `QHostAddress::Any:5000` | `127.0.0.1:5000`. Otra dirección solo con `BUHO_TOPIC_BIND` explícito (se avisa en el registro; sigue sin autenticación) |
| Puerto | Fijo 5000 | `BUHO_TOPIC_PORT` (por defecto 5000). El visor heredado usa la misma variable |
| Clientes simultáneos | Sin límite | 8; los demás se desconectan al aceptarlos |
| Muestra válida | 17 campos, lat/lon 8 decimales, resto 2 | **Sin cambio** (compatibilidad con los visores) |
| Dato ausente o inválido | Valor fabricado (0, 1013,25, 90…) | **Campo vacío** = "sin dato válido". `PyWindow/main.py` rechaza el registro si falta un campo 0–14; el visor heredado actualiza posición y actitud por separado |
| "Reiniciar" | Publicaba un registro en ceros | No publica nada |

### 3.2 Cambios de la Etapa 2 (IF-TCP)

| Aspecto | Antes (0.2) | Etapa 2 (0.3) |
|---|---|---|
| Origen de los datos | `SensorManager` llamaba al singleton `DataTopic` | `DataTopic` se suscribe al `TelemetryBus` y lo crea la raíz de composición (`main.cpp`) al pulsar «Iniciar». Mismo texto por línea |
| Cliente que no lee | La cola de salida crecía sin límite (COM-04) | Con más de 1 MB pendiente para un cliente, sus mensajes se descartan y se cuentan (`droppedMessages`); los demás clientes no se ven afectados |

Ejemplo de la Etapa 1 con presión ausente (trama de 15 campos) y latitud fuera de rango:

```
,-74.06412345,2001-02-03,04:05:06.000,1.00,9,0.90,1.50,-2.25,10.00,45.00,45.00,45.00,45.00,123.45,,
```

## 4. Otras interfaces AS-IS

### IF-VID-n — Video
| Parámetro | Valor |
|---|---|
| Puertos | cam1 5600, cam2 5601, cam3 5602, cam4 5603 (`Graph3DWindow.cpp:82-85`) — la documentación indica 5616 para la cuarta (COM-06) |
| Contenedor/códec esperados | MPEG-TS con H.264 (comando de referencia: `ffmpeg -f dshow … -vcodec libx264 -preset ultrafast -tune zerolatency -g 30 -b:v 2M -f mpegts "udp://127.0.0.1:5600?pkt_size=1316"`, que envía paquetes enteros). Un fotograma clave por segundo (`-g 30`) hace que la imagen aparezca antes al conectar. Otro contenedor puede verse en vivo, pero su grabación no se puede reproducir sincronizada |
| Bind | Modo lib: `udp://0.0.0.0:p`; modo CLI: `udp://127.0.0.1:0?localport=p` (escucha en todas las interfaces) |
| Salida a la UI | Modo CLI: RGB24 640×360 a 30 fps con *letterbox*; modo lib: resolución nativa |
| Timeout | CLI 3 s; lib: ninguno efectivo (COM-08, hipótesis) |
| Watchdog de vista | 3 s sin frames → "DESCONECTADO" |

### IF-PROC-V — Lanzamiento del visor
`QProcess::start("./Source_Py/dist/FRECCIA_XAE.exe")` relativo al CWD, sin argumentos (el visor admite `[host] [port]`), sin variables de entorno, sin supervisión ni parada.

### IF-HTTP-MAP — Flask (127.0.0.1:5001)
| Método y ruta | Respuesta (verificado con `test_client`) |
|---|---|
| `GET /` | 200, `index.html` con `FRECCIA_TILESERVER_BASE_URL` inyectado con `tojson` |
| `GET /tile/<z>/<x>/<y>` | 302 → `http://127.0.0.1:8080/styles/basic-preview/z/x/y.png` |
| `GET /static/Cesium/<path>` | 200 (ruta duplicada con la estática por defecto de Flask) |
| `GET /static/Cesium/../script.js` y variantes codificadas | 404 (protección de *path traversal* correcta) |

### IF-HTTP-TILE — TileServer-GL (127.0.0.1:8080)
`GET /styles/basic-preview/{z}/{x}/{y}.png`, zoom 0–14 solicitado por Cesium. Entrada: MBTiles vectorial (OpenMapTiles). Versión observada en el log versionado de `main`: v5.6.0, con aviso de seguridad "Host header poisoning mitigation is NOT enabled" (mitigado por el bind a 127.0.0.1).

### IF-JS — Puente hacia la página del mapa

Desde el 2026-12-05 lo usa el visor FRECCIA_XAE, que muestra la página en su ventana (`BUHO_MAP_URL`) y envía la última muestra a lo sumo 10 veces por segundo; `PyWindow/main.py` lo sigue usando con pywebview cuando se abre solo.
`window.updateTelemetryFromPython(payload)` con `payload` = JSON `{latitude, longitude, date, utc_time, seconds, satellites, hdop, roll, pitch, yaw, servo1..servo4, altitude, [pressure, temperature]}`; alternativa `window.updatePosition(lat, lon, alt)`. Errores ignorados mientras la página carga.

### IF-FILE — Archivos
Ver [Data_Dictionary §3](../04-Data/Data_Dictionary.md#3-formatos-de-archivo-as-is) y, desde la Etapa 1, [Data_Dictionary §3.1](../04-Data/Data_Dictionary.md#31-formatos-de-archivo-desde-la-etapa-1).

### IF-SIG — Señales internas relevantes
| Señal | Emisor | Receptores | Tipo de conexión |
|---|---|---|---|
| `dataReceived(QByteArray)` | `SerialReader` | `SensorManager::processRawData` | Directa |
| `dataPublished(QString)` | `DataTopic` | `Widget` (encolada), `Graph3DWindow` (directa) | Mixta |
| `frameReady(int, QImage)` | `VideoSubsystem` | `Graph3DWindow` | Encolada |
| `serialReconfigured(QString,int,bool)` | `SensorManager` | `Widget`, `WindowManager` (reemite `serialConfigChanged`, **sin receptores**) | Directa |
| `recordingStatusChanged`, `recordingTimerUpdated`, `sessionTimerUpdated`, `receptionStatusChanged`, `modoArchivoChanged`, `dataResetRequested` | `WindowManager` | `TopToolbar`, `Widget`, `Graph3DWindow` | Directa |
| `connectionStatusChanged(bool)` | `VideoManager` | **ninguno** | — |
| `rawPacketReceived(QByteArray)` | **nunca emitida** | `VideoDecoder::decodeRawPacket` (genera frames simulados) | — |

### IF-SIG — Señales internas desde la Etapa 2

| Señal | Emisor (hilo) | Receptores | Tipo de conexión |
|---|---|---|---|
| `dataReceived(QByteArray)`, `lineTooLong(QByteArray)`, `linkError(QString, bool)` | `SerialReader` (adquisición) | `AcquisitionWorker` | Directa, en el hilo de adquisición |
| `samplePublished(SensorData)` | `TelemetryBus` (adquisición) | `Widget`, `Graph3DWindow`, `DataTopic` (hilo de la interfaz) | Encolada: la muestra viaja tipada y con precisión completa |
| `sampleProcessed`, `sessionCleared`, `linkStateChanged`, `receivingEnabledChanged`, `serialReconfigured` | `AcquisitionWorker` (adquisición) | Fachada `SensorManager`, que las reemite | Encolada; `sessionCleared` llega después de cualquier muestra anterior |
| Las mismas, reemitidas | `SensorManager` (interfaz) | `WindowManager` (grabación, cronómetro, reinicio), `Widget` (indicadores COM y baudios) | Directa |
| `serialConfigChanged` | `WindowManager` | **ninguno** (sin cambio) | — |
| `dataPublished(QString)` | — | — | Retirada: las vistas ya no reparsean el texto TCP (REN-04) |

Las órdenes de la interfaz (`setSerial`, «Reiniciar», recepción, «Ver antiguos», consultas) se ejecutan en el hilo de adquisición y la interfaz espera su resultado (`Qt::BlockingQueuedConnection`). El hilo de adquisición nunca espera a la interfaz, de modo que no hay bloqueo mutuo.

<a id="5-propuesta-de-contrato-v1-to-be"></a>

## 5. Contrato v1

> **2026-12-25:** mensaje `flight` (modo vuelo: fase, máximos, rampa, última posición y caída estimada), como mucho cada
> 500 ms y al cambiar de fase, y objeto `link` en `telemetry` cuando la trama es la ampliada. Son añadidos compatibles: un
> cliente debe ignorar los tipos que no conozca.

> JSON por línea sobre TCP en `topic.v1Port` (5010 por defecto), en la dirección `topic.bind` (127.0.0.1). La aplicación entrega al visor el puerto v1 real de su instancia. Si el puerto configurado está ocupado, abre uno libre. Los ejecutables antiguos y los clientes manuales conservan el puerto CSV. El visor guarda v1 en `visor_tcp_v1.jsonl` y reinicia la trayectoria del mapa con `session_started`. [Esquema del contrato v1](schemas/telemetry-v1.schema.json).
>
> **Etapa 3:** (1) `t_rx_utc` es `null` cuando no se conoce la hora de recepción: la reproducción de un archivo de formato anterior a la Etapa 1, sin tiempos (antes se publicaba 1970-01-01); entonces `t_rx_mono_ns` es el tiempo de reproducción, a 5 Hz. Es un cambio compatible para los consumidores que no usan `t_rx_utc` (el de referencia no lo usa); el esquema y la referencia `tests/fixtures/contract_v1/messages.jsonl` lo recogen. (2) Las reglas de calidad de la Etapa 3 (tasa, pico, sin fix) se publican como `suspect`: el vocabulario del contrato no cambia y el motivo queda en `samples.csv`. (3) «Ver antiguos» publica las filas con el reloj de la reproducción (`mode` = `replay`), no todas de golpe.
>
> **Diferencias con la propuesta original (tabla siguiente):** sin WebSocket ni modo LAN con token. Calidad `ok`, `missing`, `out_of_range` o `suspect`: las líneas ilegibles no se publican, y `rate_exceeded`/`no_fix` se publican como `suspect` (motivo en `samples.csv`). No hay `raw` ni los mensajes `session_stopped`, `reset` y `error`: una sesión nueva se anuncia con `session_started`. La contrapresión es la de `DataTopic`: más de 1 MB pendiente descarta mensajes de ese cliente y el `heartbeat` lleva la cuenta de descartados. `t_gps` repite la fecha y la hora del GPS tal como llegan en la trama.

| Elemento | Especificación |
|---|---|
| Transporte | WebSocket (`ws://127.0.0.1:<puerto>/telemetry`) o JSON Lines sobre TCP; bind 127.0.0.1 por defecto; modo LAN opcional con token |
| Codificación | UTF-8 JSON, un mensaje por *frame*/línea |
| Versionado | Campo `v` (entero). Cambios compatibles añaden campos; incompatibles incrementan `v` |
| Correlación | `session` (UUID) + `seq` (entero monótono por sesión) |
| Tiempo | `t_rx_utc` (ISO-8601 ms), `t_rx_mono_ns` (reloj monótono), `t_gps` (si válido) |
| Calidad | Por campo: `ok`, `missing`, `parse_error`, `out_of_range`, `rate_exceeded`, `suspect` |
| Modo | `live` · `replay` · `simulated` |
| Control | `hello` (versión, capacidades), `heartbeat` (1 Hz: tasa, edad de última trama, clientes), `session_started`, `session_stopped`, `reset` |
| Contrapresión | Cola por cliente acotada (p. ej. 256 mensajes); al desbordar se descartan los más antiguos y se envía `dropped:{count}` |
| Errores | `{"type":"error","code":"…","detail":"…"}` |

Ejemplo:

```json
{"v":1,"type":"telemetry","session":"6f1c…","seq":1834,"mode":"live",
 "t_rx_utc":"2026-11-20T15:00:00.123Z","t_rx_mono_ns":81234567890,"t_gps":"2026-11-20T15:00:00.000Z",
 "fields":{"lat":4.62834567,"lon":-74.06412345,"sats":9,"hdop":0.9,"roll":1.5,"pitch":-2.25,"yaw":10.0,
           "servo":[45,45,45,45],"alt_rel_m":123.45,"press_hpa":752.0,"temp_c":18.0},
 "quality":{"yaw":"ok","press_hpa":"ok"},
 "raw":"4.62834567,-74.06412345,2026-11-20,15:00:00.000,…"}
```
