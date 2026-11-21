# Documento 4 — Auditoría de comunicaciones y conexiones (Fase III)

Especificación detallada de cada interfaz en el [ICD (AS-IS)](ICD.md). Hallazgos referenciados al [registro](../01-Audit/Findings_Register.md).

## 1. Inventario de comunicaciones (confirmadas en el código)

| # | Origen → Destino | Mecanismo | Confirmado en | Formato |
|---|---|---|---|---|
| C1 | Firmware → `SerialReader` | **Serie** (`QSerialPort`, 115200 8N1, sin control de flujo) | `SerialReader.cpp:11-28` | Líneas ASCII CSV terminadas en LF |
| C2 | `SerialReader` → `SensorManager` | **Señal/slot** directa (`dataReceived(QByteArray)`) | `SensorManager.cpp:17-18` | Línea cruda |
| C3 | `SensorManager` → `DataTopic` | Llamada directa `publish(QString)` | `SensorManager.cpp:98` | CSV 17 campos (`serialize()`) |
| C4 | `DataTopic` → `Widget` | **Señal/slot encolada** (`Qt::QueuedConnection`) | `widget.cpp:452,551` | `QString` CSV |
| C5 | `DataTopic` → `Graph3DWindow` | Señal/slot **directa** (AutoConnection mismo hilo) | `Graph3DWindow.cpp:128` | `QString` CSV |
| C6 | `DataTopic` → clientes | **TCP** servidor `QHostAddress::Any:5000` | `DataTopic.cpp:17,30-40` | CSV + `\n`, UTF-8 |
| C7 | TCP 5000 → visor heredado | TCP cliente sin reconexión ni buffer de línea | `client_viewer.py:1179-1218` | — |
| C8 | TCP 5000 → `PyWindow/main.py` | TCP cliente con reconexión y buffer | `main.py:344-380` | — |
| C9 | `main.py` → Cesium | **IPC pywebview** `evaluate_js` | `main.py:327-341` | JSON |
| C10 | Cesium → Flask | **HTTP** 127.0.0.1:5001 | `server.py:14-25` | HTML/JS/estáticos |
| C11 | Cesium → TileServer-GL | **HTTP** 127.0.0.1:8080 | `script.js:170-177` | PNG |
| C12 | `main.py` → TileServer-GL | **Proceso hijo** (`subprocess.Popen`) | `main.py:257-269` | Log a archivo |
| C13 | `InicioWindow` → `FRECCIA_XAE.exe` | **Proceso hijo** (`QProcess`, sin argumentos) | `InicioWindow.cpp:48-59` | — |
| C14 | Cámaras → `VideoManager` | **UDP** 5600–5603 (libav `udp://0.0.0.0:p` o `ffmpeg.exe -i udp://127.0.0.1:0?localport=p`) | `VideoManager.cpp:43,155` | MPEG-TS/H.264 |
| C15 | `ffmpeg.exe` → `VideoManager` | **Pipe** stdout (rawvideo RGB24 640×360) | `VideoManager.cpp:169-222` | Bytes |
| C16 | `VideoManager/Decoder` → GUI | Señales encoladas con `QImage` | `VideoSubsystem.cpp:45-51` | Imagen |
| C17 | `WindowManager` → vistas | Señales (`recordingStatusChanged`, `dataResetRequested`, `modoArchivoChanged`, …) | `WindowManager.h:62-69` | — |
| C18 | App ↔ disco | **Archivos compartidos** (CSV) | `FileHelper.cpp` | 6 formatos (ver Diccionario) |
| C19 | Visor heredado → Leaflet | `runJavaScript("updatePosition(lat,lon)")` | `client_viewer.py:1137-1138` | JS |
| C20 | Leaflet → Internet | **HTTPS** a OSM/Carto/OpenTopo/Stadia/CyclOSM + CDN unpkg | `client_viewer.py:532-576,886-889` | PNG/JS |

**No implementado** (confirmado por búsqueda): WebSocket, REST propio, UDP de telemetría, IPC por *named pipes*/memoria compartida, bibliotecas compartidas entre lenguajes. `QUdpSocket`/`QNetworkDatagram` están incluidos en `VideoManager.cpp` pero no se usan.

## 2. Matriz de puertos

| Servicio | Puerto | Protocolo | Origen | Destino | Función | Riesgo |
|---|---|---|---|---|---|---|
| `DataTopic` (GUI_FRECCIA) | **5000/TCP en 0.0.0.0 y ::** | Texto CSV + LF | Visores Python, `verify_topic.py`, **cualquier host de la LAN** | GUI_FRECCIA | Difusión de telemetría limpia | **ALTO** (SEG-01, COM-04) |
| Video cámara 1–4 | **5600, 5601, 5602, 5603/UDP** (todas las interfaces) | MPEG-TS/H.264 | Transmisores / `ffmpeg -f dshow` | GUI_FRECCIA o `ffmpeg.exe` hijo | Video en vivo | MEDIO (SEG-03) |
| Flask (`PyWindow/main.py`) | 5001/TCP en 127.0.0.1 (env `FRECCIA_FLASK_PORT`) | HTTP | pywebview | Flask | Página Cesium + estáticos | BAJO (SEG-10) |
| TileServer-GL | 8080/TCP en 127.0.0.1 (env `FRECCIA_TILESERVER_PORT`) | HTTP | Cesium | node | Teselas raster | BAJO (SEG-09) |
| `mock_telemetry.py` | 5000/TCP en 127.0.0.1 | Texto | Visores | — | Simulador | Conflicto con `DataTopic` |
| Documentado en `Instrucciones.txt` | 5616/UDP | — | ffmpeg | — | "Cámara 4" | **Inconsistente con el código (5603)** (COM-06) |
| Serie | COMx / `/dev/ttyUSB*` / `/dev/pts/*` | UART | Firmware | GUI | Telemetría | MEDIO (COM-05) |
| Proveedores de teselas | 443/TCP saliente | HTTPS | WebEngine (visor heredado) | Internet | Mapa online | MEDIO (SEG-04, licencias) |

Verificación de las referencias preliminares del encargo: **TCP 5000 — vigente**; **Flask 5001 — vigente** (solo en el mapa manual); **5600–5603 — vigentes en código**, pero la documentación usa 5616 para la cuarta cámara.

### Problemas de puertos detectados

| Problema | Detalle |
|---|---|
| Puertos duplicados | `mock_telemetry.py` y `DataTopic` usan 5000: no pueden coexistir. |
| Exposición innecesaria | 5000/TCP en todas las interfaces; Windows Defender Firewall solicita permiso en el primer arranque y un "Permitir" lo expone a la red. |
| Direcciones fijas | `127.0.0.1` y puertos fijos en C++ (`DataTopic.cpp:17`, `Graph3DWindow.cpp:82-85`); en Python son configurables por variables de entorno → desalineación posible (COM-09). |
| Conflictos al ejecutar varios servicios | Segunda instancia de la app: `listen` falla con solo un `qWarning`; los puertos UDP quedan ocupados por la primera. |
| Conexiones que no se cierran | Sockets de clientes se cierran al desconectar (`deleteLater`), pero no hay cierre al salir; `DataTopic` nunca se destruye. |
| Servicios activos tras cerrar | `FRECCIA_XAE.exe` (QProcess sin padre ni parada) — confirmado por código; `ffmpeg.exe` y `node.exe` — **hipótesis** (COM-07, COM-12). Procedimiento de verificación en [Test_Strategy](../09-Testing/Test_Strategy.md#tc-dist-04). |

## 3. Integridad de las comunicaciones

| Aspecto | Serie (C1) | TCP 5000 (C6–C8) | Video UDP (C14) | HTTP mapa (C10–C11) |
|---|---|---|---|---|
| Timeouts | No | Cliente PyWindow 5 s; heredado 5 s solo al conectar | CLI: `-timeout 3000000` (3 s); lib: `stimeout` **ignorado en UDP** (hipótesis COM-08) | Navegador por defecto |
| Reintentos / reconexión | No (`errorOccurred` sin conectar) | PyWindow: sí, cada 2 s; heredado: **no** | Sí (bucle con espera 1–2 s) | TileServer: espera de arranque 120 s |
| Heartbeat | No | No | Watchdog de 3 s en la vista (`CameraWidget.cpp:13-16`) | No |
| Manejo de desconexión | Ninguno visible | Servidor elimina el socket | Overlay "CONNECTION LOST" | Errores en consola |
| Validación de mensajes | ≥15 campos; conversiones sin verificar | ≥15 campos (PyWindow, con `float()` estricto) / ≥10 (heredado) | La valida FFmpeg | — |
| Codificación | Bytes → UTF-8 (`fromUtf8`) | UTF-8 con `errors="ignore"` | Binaria | — |
| Serialización | CSV posicional | CSV posicional 17 campos con decimales fijos | H.264 | JSON en `evaluate_js` (`json.dumps`, seguro frente a inyección) |
| Tamaño de paquete | Línea sin límite (COM-13) | ~150 B por línea | ~1316 B (MPEG-TS) | — |
| Errores | Silenciados (`catch(...)`) | Silenciados (heredado imprime) | `qWarning` | Consola |
| Consistencia de estado | Botones desincronizados (UI-04) | Sin `mode` live/replay (DAT-16) | — | — |
| Concurrencia | Hilo GUI | Python: hilo daemon + señal Qt | 4 hilos, frames a GUI sin contrapresión (REN-05) | Hilos Flask |
| Bloqueos | E/S de disco 7,6 ms/muestra en el mismo hilo (REN-01) | `waitForStarted()` en GUI (COM-10) | Bucle bloqueante dentro del hilo | — |
| Pérdida de información | Líneas descartadas sin registro (DAT-07) | Registros corruptos por framing (COM-01, **medido**) | Frames descartados por FFmpeg (`overrun_nonfatal`) | — |
| Mensajes duplicados | — | No detectables (sin `seq`) | — | — |
| Mensajes incompletos | Truncados producen registro en ceros (DAT-08) | Heredado los emite corruptos | — | — |
| Orden | Garantizado por TCP/serie | Garantizado; sin `seq` no se verifica | — | — |

**Conclusión:** las comunicaciones **no son robustas**. Lo están parcialmente en el código más reciente (`PyWindow/main.py`) pero el camino que usa la aplicación por defecto (visor heredado) tiene defectos medidos.

## 4. Mejoras propuestas (contratos y recuperación)

1. **Contrato de telemetría v1** (detalle en el [ICD, §5](ICD.md#5-propuesta-de-contrato-v1-to-be)):
   - Transporte local: WebSocket o JSON Lines sobre TCP en `127.0.0.1`, puerto configurable/dinámico.
   - Mensaje: `{"v":1,"type":"telemetry","session":"…","seq":1234,"t_rx_utc":"…","t_rx_mono_ns":…,"mode":"live","fields":{…},"quality":{…},"raw":"…"}`.
   - Mensajes de control: `hello` (versión, capacidades), `heartbeat` (1 Hz, con tasa de muestras y edad de la última trama), `session_started/stopped`, `reset`.
   - Identificador de correlación: `session` + `seq`.
2. **Recuperación ante errores:** máquina de estados de enlace serie (`Disconnected → Opening → Streaming → Stale → Error`), reconexión con *backoff*, detección de huecos por `seq`.
3. **Contrapresión:** cola acotada por cliente con política de descarte y contador expuesto en Diagnóstico; video con buzón "último frame gana".
4. **DTO y esquemas:** `TelemetrySample` (C++) ↔ JSON Schema publicado en `docs/05-Communication/schemas/` (Etapa 3) y validado por pruebas de contrato en C++ y Python.
5. **Versionado de protocolo:** `v` obligatorio; los consumidores rechazan versiones mayores desconocidas con mensaje visible.
