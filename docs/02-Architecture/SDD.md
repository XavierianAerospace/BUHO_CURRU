# SDD — Descripción del diseño del software

> Rama `feature/modernizacion` tras las Etapas 0–6 (2026-12-02). Guía: IEEE 1016, como estructura y no como
> norma de cumplimiento. Describe el código **tal como está** (AS-IS); la visión de arquitectura y las
> decisiones están en el [SAD](SAD.md) y en las [ADR](ADRs.md). El inventario de clases (§7) se genera desde
> el código.

## 1. Bibliotecas y dependencias

| Biblioteca | Contenido | Depende de |
|---|---|---|
| `buho_core` | Telemetría (`SensorData`, `TelemetryParser`, `LineFramer`, `TelemetryV1`), calidad (`QualityRules`, `DataCleaner`, `SamplePipeline`, `RangeChecker`), bus (`TelemetryBus`), sesión (`SessionClock`, `Timeline`), configuración (`AppConfig`) y vista (`SeriesBuffer`, `TrajectoryBuffer`) | Qt Core |
| `buho_storage` | `DataPaths`, `SessionWriter`, `TelemetryCsv`, `SessionTools`, `ReplaySource` | `buho_core` |
| `buho_serial` | `SerialReader` (puerto serie) | `buho_core`, Qt SerialPort |
| `buho_publish` | `DataTopic` (TCP: CSV y contrato v1) | `buho_core`, Qt Network |
| `buho_logging` | `AppLog` y `LogFiles` (registros con rotación) | Qt Core |
| `buho_process` | `ProcessSupervisor` (procesos externos, Job Object) | `buho_logging`, Qt Core |
| `buho_app` | Interfaz, coordinación (`WindowManager`, `SensorManager`, `AcquisitionWorker`), video, autodiagnóstico | todo lo anterior salvo `buho_serial` y `buho_publish`, Qt Widgets, Charts, Data Visualization, OpenGL |
| `XAE_003_Telemetry` | `main.cpp`: raíz de composición | `buho_app`, `buho_serial`, `buho_publish`, `buho_logging` |
| `buho_data` | Herramienta de línea de órdenes (reproceso, conversión, exportación) | `buho_storage` |

La regla de dependencias del núcleo (solo biblioteca estándar, QtCore y el propio núcleo) la comprueba
`tests/check_core_dependencies.cmake` en cada `ctest`. `buho_app` no enlaza `buho_serial` ni `buho_publish`
para que las pruebas sustituyan el puerto serie y el TCP por dobles (`tests/cpp/fakes`).

## 2. Hilos

| Hilo | Qué corre | Comunicación |
|---|---|---|
| Principal (interfaz) | Ventanas, `WindowManager`, `TelemetryBus` (señales), `DataTopic`, `ProcessSupervisor`, grabación (`SessionWriter` de REC) | Recibe muestras por conexiones encoladas |
| Adquisición (`SensorManager` → `AcquisitionWorker`) | `SerialReader`, `LineFramer`, `SamplePipeline`, `SessionWriter` de la sesión, `ReplaySource` | `TelemetryBus::publish` desde este hilo; órdenes desde la interfaz con `postToWorker` |
| Uno por cámara (`VideoSubsystem`) | `VideoManager` (ffmpeg o libav) y `VideoDecoder` | `FrameMailbox`: un frame pendiente por cámara y un aviso encolado |
| Procesos externos | Visor XAE_003_Visor, mapa offline, ffmpeg | TCP 127.0.0.1 (5000, 5010), UDP (video); el Job Object de Windows los termina con la aplicación |

## 3. Flujos principales

### 3.1 Adquisición en vivo

```mermaid
flowchart LR
    SR["SerialReader<br/>(hilo de adquisición)"] --> LF["LineFramer<br/>(líneas ≤ 1.024 B)"]
    LF --> SP["SamplePipeline::validateLine<br/>(TelemetryParser + DataCleaner)"]
    SP --> SW["SessionWriter<br/>raw.log · samples.csv · events.jsonl · manifest.json"]
    SP -->|muestra aceptada| BUS["TelemetryBus::publish"]
    BUS -->|encolada| W["Widget (ventana 2D)<br/>DashboardViewModel → ChartPanel/SeriesBuffer"]
    BUS -->|encolada| G3["Graph3DWindow<br/>TrajectoryBuffer"]
    BUS --> AV["AttitudeView · DiagnosticsView · MainShell"]
    BUS --> DT["DataTopic<br/>TCP 5000 (CSV) · 5010 (v1)"]
    DT --> PY["Visores Python"]
    SM["SensorManager::sampleProcessed"] --> REC["WindowManager<br/>grabación REC (SessionWriter)"]
```

Cada línea recibida va a `raw.log` con su estado (`ok`, `empty`, `incomplete`, `parse_error`, `ignored`,
`overlong`); cada muestra aceptada, a `samples.csv` con sus marcas de calidad, y solo las válidas se publican
(DAT-04). Las vistas descartan las muestras de la otra línea de tiempo (`replayed` frente a modo archivo).

### 3.2 Reproducción («Ver antiguos»)

`SensorManager::loadFromCsv` abre el archivo con `TelemetryCsv::Reader` y `ReplaySource` lo publica desde el
hilo de adquisición, a su velocidad (0,5×–10× o «Máx») y con pausa. Con control de flujo, cada lote espera a
que la interfaz confirme el anterior (`acknowledge(lote)`): con 1 h de datos ningún evento de la interfaz
espera más de 16 ms (R-95). Las muestras llevan `replayed = true` y `t_rx_utc` nulo.

### 3.3 Refresco de la ventana 2D

`Widget::onSample` solo guarda: cada `ChartPanel` mete la muestra en su `SeriesBuffer`. `Widget::refreshNow`
actualiza gráficas y etiquetas como mucho cada 25 ms: al llegar una muestra si ya pasó el periodo, o con un
temporizador. `ChartPanel::refresh` carga en la serie el intervalo visible reducido al ancho de la gráfica
(R-123…R-126).

### 3.4 Cierre

`QCoreApplication::aboutToQuit` → `WindowManager::detenerGrabacion` → `SensorManager` vacía y cierra la sesión
(`manifest.json` con `state: closed`) y espera a su hilo → `ProcessSupervisor::stopAll` → al destruirse,
`VideoSubsystem` detiene los canales (≤ 5 s cada uno). Si la aplicación termina de golpe, el Job Object mata a
los procesos hijos y el manifiesto queda en `state: open`.

## 4. Algoritmos

| Algoritmo | Dónde | Resumen | Pruebas |
|---|---|---|---|
| Entramado de líneas | `LineFramer` | Reensambla por `\n`; una línea de más de 1.024 bytes se descarta hasta el siguiente `\n` y se registra como `overlong` | `tst_lineframer` |
| Parser estricto | `TelemetryParser` | 17 campos; un campo vacío o no numérico invalida ese campo, nunca se sustituye por 0 (DAT-08) | `tst_parser` |
| Rango | `DataCleaner` + `QualityRules` | Fuera de `[mín, máx]` → `out_of_range`: se guarda y no se publica | `tst_quality_rules` |
| Tasa | ídem | `|Δx|/Δt` con Δt ≥ `rateMinDtS`; diferencia circular para roll, pitch y yaw sin trigonometría | ídem |
| Picos (Hampel) | ídem | Mediana y MAD (×1,4826) de los `window` valores válidos anteriores; pico si `|x − mediana| > k·max(MAD·1,4826, spikeFloor)` | ídem, `tst_datacleaner` |
| Sin fix | ídem | Posición marcada si los satélites son menos que `minSats` | ídem |
| Eje de tiempo | `Timeline` | Segundos desde la primera muestra según `t_rx_mono_ns`; nunca retrocede | `tst_dashboard_viewmodel` |
| Reducción para dibujar | `SeriesBuffer` | Recientes a resolución completa y resumen por segundo (mínimo y máximo reales); mínimo y máximo por columna de píxeles | `tst_view_buffers` |
| Trayectoria acotada | `TrajectoryBuffer` | Uno de cada `stride` (potencia de dos) al llenarse | ídem |
| Buzón de video | `FrameMailbox` | El último frame reemplaza al pendiente y se cuenta como descartado | `tst_video_mailbox` |

Las reglas de calidad se describen en el [Diccionario de datos §1.2](../04-Data/Data_Dictionary.md#12-reglas-de-calidad-desde-la-etapa-3-qualityrules-datacleaner);
el contrato v1, en el [ICD §5](../05-Communication/ICD.md#5-contrato-v1).

## 5. Errores y avisos

Los fallos que el operador debe ver van al `NotificationCenter` (franja de avisos, cabecera y Diagnóstico) y
al registro; la lista completa, con qué hacer en cada caso, está en
[Solución de problemas](../10-Maintenance/Troubleshooting.md). El código C++ no tiene `catch(...)` (R-80).

## 6. Patrones

- **Raíz de composición** (`main.cpp`): cada objeto con su propietario e inyectado; sin singletons (lo comprueba `no_singletons`).
- **Modelo-vista**: `DashboardViewModel` calcula y `Widget`/`ChartPanel` dibujan; lo mismo `AttitudeView` con `AttitudeIndicator`.
- **Publicación/suscripción**: `TelemetryBus` con muestras tipadas.
- **Adaptadores sustituibles**: `SerialReader` y `DataTopic` en bibliotecas aparte, con dobles en las pruebas.
- **Supervisor de procesos**: `ProcessSupervisor` con reinicio y Job Object (ADR-0007).

## 7. Inventario de clases

<!-- clases:inicio -->

> Tabla **generada** por `tools/gen_class_index.py` desde los comentarios de las cabeceras.

### Núcleo (`buho_core`): solo QtCore, sin interfaz ni E/S (ADR-0001)

| Clase | Hereda de | Cabecera | Responsabilidad (comentario del código) |
|---|---|---|---|
| `TelemetryBus` | QObject | [TelemetryBus.h](../../src/core/bus/TelemetryBus.h) | Bus de telemetría tipado (Etapa 2, ADR-0003; REN-04). Antes cada consumidor recibía el texto de DataTopic (QString) y lo volvía a parsear: tres parseos de la misma muestra en C++, con 2 decimales en los float. |
| `AppConfig` | — | [AppConfig.h](../../src/core/config/AppConfig.h) | Configuración centralizada (Etapa 2, ADR-0008; COM-05, COM-06, COM-09, COD-07, DAT-17). Capas, de menor a mayor prioridad: 1. valores por defecto: config/defaults.json, compilado en buho_core (única fuente de esos valores); 2. |
| `FlightRules` | — | [FlightTracker.h](../../src/core/flight/FlightTracker.h) | Umbrales (AppConfig: flight.*). |
| `FlightState` | — | [FlightTracker.h](../../src/core/flight/FlightTracker.h) | *(sin descripción en el código)* |
| `FlightEvent` | — | [FlightTracker.h](../../src/core/flight/FlightTracker.h) | *(sin descripción en el código)* |
| `FlightTracker` | — | [FlightTracker.h](../../src/core/flight/FlightTracker.h) | *(sin descripción en el código)* |
| `Point` | — | [GeoMath.h](../../src/core/flight/GeoMath.h) | *(sin descripción en el código)* |
| `LandingInputs` | — | [LandingPredictor.h](../../src/core/flight/LandingPredictor.h) | Estimación del punto de caída con lo medido en vuelo. Es una cuenta sencilla y así se presenta en la interfaz: descenso a velocidad vertical constante, arrastrado por el viento, sin modelo aerodinámico ni cambio de paracaídas a mitad del descenso. |
| `LandingEstimate` | — | [LandingPredictor.h](../../src/core/flight/LandingPredictor.h) | *(sin descripción en el código)* |
| `Context` | — | [PhaseAlerts.h](../../src/core/flight/PhaseAlerts.h) | *(sin descripción en el código)* |
| `QrCode` | — | [QrCode.h](../../src/core/flight/QrCode.h) | Código QR (ISO/IEC 18004) para llevar la última posición o la dirección de la vista móvil al teléfono sin escribirla. Implementación mínima propia para no añadir una dependencia: modo byte, corrección M (15 %) y versiones 1 a 10 (hasta 213 bytes). |
| `DataCleaner` | — | [DataCleaner.h](../../src/core/quality/DataCleaner.h) | Control de calidad de la telemetría: MARCA, nunca sustituye (Etapa 1: DAT-01, DAT-04, DAT-05, DAT-06). |
| `FieldRule` | — | [QualityRules.h](../../src/core/quality/QualityRules.h) | Reglas de calidad de la telemetría (Etapa 3, ADR-0004; DAT-15). Antes los límites estaban escritos en DataCleaner.cpp. Ahora vienen de la sección «quality» de la configuración (config/defaults.json, y se pueden cambiar por perfil). |
| `QualityRules` | — | [QualityRules.h](../../src/core/quality/QualityRules.h) | Reglas de calidad de una sesión (sección `quality`): rangos, tasas, filtro de Hampel y mínimo de satélites; con su SHA-256 para el manifiesto. |
| `RangeChecker` | — | [RangeChecker.h](../../src/core/quality/RangeChecker.h) | Umbrales de alerta de los indicadores. Etapa 2 (ARQ-06): las reglas se indexan por campo de la trama (SensorField) y no por el texto de la interfaz ("Presión", "Satélites"): cambiar un rótulo ya no desactiva una alerta. Los umbrales no cambian. |
| `PipelineResult` | — | [SamplePipeline.h](../../src/core/quality/SamplePipeline.h) | Capas 1 y 2 del pipeline de datos (ADR-0004): una línea recibida -> muestra parseada -> muestra validada (con sus marcas de calidad). |
| `CrcPolicy` | — | [SamplePipeline.h](../../src/core/quality/SamplePipeline.h) | `payload` es la línea sin el '\n' final. `sample` ya lleva seq y tiempos de recepción; si la línea es válida se rellenan sus campos y sus marcas. `crc` (estado de la sesión): cuando llega una trama con un CRC válido, las que no lo traen se rechazan. |
| `SessionClock` | QObject | [SessionClock.h](../../src/core/session/SessionClock.h) | Cronómetro de la sesión de adquisición (Etapa 2, ARQ-02). Antes vivía en la ventana 2D: con solo la ventana 3D abierta el cronómetro no avanzaba ni se detectaba la pérdida de señal. |
| `Timeline` | — | [Timeline.h](../../src/core/session/Timeline.h) | Eje de tiempo de las vistas (Etapa 3, DAT-13). Antes el eje X de las gráficas era el número de muestra, aunque se rotulaba «Tiempo (s)»: con el simulador a 5 Hz, la ventana de «5 s» mostraba 1 s. |
| `Reply` | — | [CommandLink.h](../../src/core/telemetry/CommandLink.h) | *(sin descripción en el código)* |
| `LineFramer` | — | [LineFramer.h](../../src/core/telemetry/LineFramer.h) | Troceado de un flujo de bytes en líneas terminadas en '\n' (Etapa 2, COM-13). Antes SerialReader acumulaba bytes sin límite si no llegaba '\n' (por ejemplo, con los baudios equivocados la memoria crecía sin fin). |
| `PacketCounter` | — | [PacketCounter.h](../../src/core/telemetry/PacketCounter.h) | Tramas perdidas según el contador de la trama ampliada (ICD §2.3). |
| `LinkData` | — | [SensorData.h](../../src/core/telemetry/SensorData.h) | Estado del enlace y de la aviónica, de la trama ampliada de 21 campos (ICD §2.3). No son mediciones de vuelo: no pasan por las reglas de calidad ni van en la trama CSV del puerto 5000. Un valor que el firmware no envía queda «sin dato». |
| `SensorData` | — | [SensorData.h](../../src/core/telemetry/SensorData.h) | Una muestra de telemetría. Desde la Etapa 1 los valores recibidos NUNCA se sustituyen (DAT-01/04/05/06): - un valor ausente o desconocido es NaN (satélites: negativo); en texto, campo vacío; - un valor imposible se conserva y se marca en invalidMask; - un atíp… |
| `ParseResult` | — | [TelemetryParser.h](../../src/core/telemetry/TelemetryParser.h) | Resultado de interpretar una línea: estado y, si falló, el primer campo ilegible. |
| `LocalTangentPlane` | — | [LocalTangentPlane.h](../../src/core/view/LocalTangentPlane.h) | Coordenadas locales Este-Norte-Arriba (ENU) en metros para la vista de trayectoria (Documento 8 §5.3). |
| `HorizontalRanges` | — | [LocalTangentPlane.h](../../src/core/view/LocalTangentPlane.h) | Rangos de los ejes horizontales con la MISMA escala en Este y Norte, para que un metro hacia el este mida en pantalla lo mismo que uno hacia el norte (antes cada eje se ajustaba por separado y deformaba el recorrido). |
| `RocketMesh` | — | [RocketMesh.h](../../src/core/view/RocketMesh.h) | Modelo CAD del cohete (assets/model/CoheteGUI.STL, el mismo del visor de ángulo de ataque) preparado para dibujarlo en la trayectoria 3D: con la PUNTA en el origen y el cuerpo hacia +Y hasta la COLA en y = 1 (longitud 1), para colocarlo con la punta en la últi… |
| `SeriesBuffer` | — | [SeriesBuffer.h](../../src/core/view/SeriesBuffer.h) | Historial de una gráfica con memoria acotada y reducción para dibujar (Etapa 5, REN-02; capa 3 «vista» de ADR-0004). |
| `TrajectoryBuffer` | — | [TrajectoryBuffer.h](../../src/core/view/TrajectoryBuffer.h) | Trayectoria de la vista 3D con memoria y coste acotados (Etapa 5, REN-03). Antes, con cada muestra se reconstruía la serie 3D entera: O(n) por muestra y O(n²) en la sesión. |

### Infraestructura (`buho_storage`, `buho_serial`, `buho_publish`, `buho_process`)

| Clase | Hereda de | Cabecera | Responsabilidad (comentario del código) |
|---|---|---|---|
| `AppLog` | — | [AppLog.h](../../src/infrastructure/logging/AppLog.h) | Registro de la aplicación: lo que se escribe con qDebug, qInfo, qWarning y qCritical va también a un archivo (antes no quedaba en ningún sitio: la aplicación no tiene consola). |
| `ProcessSupervisor` | QObject | [ProcessSupervisor.h](../../src/infrastructure/process/ProcessSupervisor.h) | Supervisor de procesos externos (Etapa 2, ADR-0007; COM-07, COM-10, COM-12). Antes el visor se lanzaba con waitForStarted() en el hilo de la interfaz, sin argumentos ni supervisión, y nadie lo detenía: quedaba huérfano al cerrar la aplicación. |
| `DataTopic` | QObject | [DataTopic.h](../../src/infrastructure/publish/DataTopic.h) | Publicador TCP de telemetría para los visores Python: una línea de texto (SensorData::serialize) por muestra. |
| `MobileServer` | QObject | [MobileServer.h](../../src/infrastructure/publish/MobileServer.h) | Vista de solo lectura para el celular: una página y su estado por HTTP en la red local. Se abre solo cuando el operador la pide y se cierra con la aplicación. |
| `SerialReader` | QObject | [SerialReader.h](../../src/infrastructure/serial/SerialReader.h) | Adaptador del puerto serie: abre el puerto (8N1) y entrega una señal por línea completa. Solo lectura, salvo que se permitan las órdenes a la aviónica (setWritable, commands.enabled). |
| `FlightAnalysis` | — | [FlightAnalysis.h](../../src/infrastructure/storage/FlightAnalysis.h) | Análisis de un vuelo guardado: informe PDF, exportación a KML y comparación. Pasa el archivo por el mismo FlightTracker que el modo vuelo en vivo, así que da las mismas fases y máximos. No modifica nada. |
| `ReplaySource` | QObject | [ReplaySource.h](../../src/infrastructure/storage/ReplaySource.h) | Fuente de reproducción de una sesión o grabación guardada (Etapa 3, REN-06, DAT-16). Antes «Ver antiguos» leía el archivo entero y publicaba todas sus filas de golpe: la interfaz recibía miles de muestras a la vez y se congelaba. |
| `RawLine` | — | [SessionTools.h](../../src/infrastructure/storage/SessionTools.h) | Una fila de raw.log. |
| `RawLogReader` | — | [SessionTools.h](../../src/infrastructure/storage/SessionTools.h) | raw.log fila a fila, sin cargarlo entero. |
| `Result` | — | [SessionTools.h](../../src/infrastructure/storage/SessionTools.h) | Resultado de reprocesar, convertir o exportar: éxito, error, avisos y recuentos. |
| `SessionWriter` | — | [SessionWriter.h](../../src/infrastructure/storage/SessionWriter.h) | Escritura de una sesión o de una grabación (Etapa 1: DAT-02, DAT-03, DAT-07, DAT-09, DAT-11, REN-01, ARQ-04; Etapa 3: DAT-18). |
| `ReadResult` | — | [TelemetryCsv.h](../../src/infrastructure/storage/TelemetryCsv.h) | Contenido leído de un CSV de telemetría: formato detectado, filas y líneas descartadas. |
| `Reader` | — | [TelemetryCsv.h](../../src/infrastructure/storage/TelemetryCsv.h) | Lo mismo fila a fila, sin cargar el archivo (Etapa 3: reproducción de sesiones largas, conversor y exportación). readFile() lo usa. |

### Aplicación (`buho_app`): interfaz, coordinación y video

| Clase | Hereda de | Cabecera | Responsabilidad (comentario del código) |
|---|---|---|---|
| `AcquisitionWorker` | QObject | [AcquisitionWorker.h](../../Header_Files/AcquisitionWorker.h) | Adquisición: puerto serie -> parser estricto -> calidad -> persistencia -> publicación. Cada línea recibida (válida o no) queda en raw.log; cada muestra aceptada, en samples.csv con precisión completa, y se publica en el TelemetryBus. |
| `AlertBanner` | QFrame | [AlertBanner.h](../../Header_Files/AlertBanner.h) | Franja de aviso (Etapa 4, UI-02, UI-06): muestra la notificación sin reconocer más grave, con icono, nivel, origen, texto y acción sugerida, y un botón para reconocerla. Oculta cuando no hay avisos ni críticos pendientes. |
| `AttitudeIndicator` | QWidget | [AttitudeView.h](../../Header_Files/AttitudeView.h) | Horizonte artificial (Etapa 4, COD-02, ADR-0012: módulo Actitud nativo). Antes la actitud solo se veía en el visor Python (pyqtgraph), que hasta la Etapa 1 aplicaba los ángulos en el orden equivocado. |
| `AttitudeView` | QWidget | [AttitudeView.h](../../Header_Files/AttitudeView.h) | Módulo Actitud: el indicador y los valores de roll, pitch y yaw (rumbo). |
| `CameraWidget` | QWidget | [CameraWidget.h](../../Header_Files/CameraWidget.h) | Tarjeta de una cámara en el módulo Trayectoria: la imagen (VideoRenderer, OpenGL; la textura se sube solo con un frame nuevo), el estado de la conexión, los fps y la resolución medidos de los frames recibidos, y un vigilante que muestra «✖ SIN VIDEO» si dejan… |
| `ChartPanel` | HoverChartView | [ChartPanel.h](../../Header_Files/ChartPanel.h) | Una gráfica de la ventana 2D (Etapa 2, COD-01): serie, ejes, leyenda con el valor y el overlay del ratón (línea, punto y valor del punto más cercano). Antes era un lambda de unas 160 líneas dentro del constructor de Widget, repetido para las 10 gráficas. |
| `CompareView` | QWidget | [CompareView.h](../../Header_Files/CompareView.h) | Compara dos vuelos, alineados por el despegue: dos sesiones, o una sesión y una simulación exportada de OpenRocket. Superpone altura y velocidad vertical y resume las diferencias. Ventana aparte: no toca la adquisición en curso. |
| `ChartSpec` | — | [DashboardViewModel.h](../../Header_Files/DashboardViewModel.h) | Una gráfica de la ventana 2D: campo, textos, posición en la rejilla, familia (color) y decimales. |
| `DashboardViewModel` | — | [DashboardViewModel.h](../../Header_Files/DashboardViewModel.h) | Modelo de la ventana 2D (ver arriba): de cada muestra, qué se dibuja y qué se escribe. Sin widgets. |
| `Item` | — | [DeploymentCheck.h](../../Header_Files/DeploymentCheck.h) | Una comprobación del autodiagnóstico: nombre, resultado y detalle. |
| `DiagnosticsView` | QWidget | [DiagnosticsView.h](../../Header_Files/DiagnosticsView.h) | Módulo Diagnóstico (Etapa 4, Documento 8 §5.5; UI-02). - Adquisición: puerto, estado del enlace y detalle, líneas aceptadas y descartadas, sesión abierta, último error. - Telemetría: tramas por segundo, edad de la última muestra, clientes TCP. |
| `OfflineMap` | — | [ExternalViewers.h](../../Header_Files/ExternalViewers.h) | Cómo lanzar el mapa offline (o por qué no se puede). |
| `ViewerLaunch` | — | [ExternalViewers.h](../../Header_Files/ExternalViewers.h) | Cómo abrir el visor con su mapa 3D: con map.url, ese servidor; si no, el servidor del mapa sin ventana en puertos libres; si tampoco se puede, el visor se abre igual y explica por qué no hay mapa. |
| `FitScrollArea` | QScrollArea | [FitScrollArea.h](../../Header_Files/FitScrollArea.h) | Zona desplazable que solo se desplaza si el contenido no cabe en su tamaño MÍNIMO. |
| `FlightMonitor` | QObject | [FlightMonitor.h](../../Header_Files/FlightMonitor.h) | Modo vuelo (2026-12-25): sigue la fase del vuelo con las muestras de la línea de tiempo que se está viendo (en vivo o archivo), avisa al operador y publica el estado para el mapa. Lo crea WindowManager; las vistas lo leen. |
| `FlightReport` | — | [FlightReport.h](../../Header_Files/FlightReport.h) | Informe del vuelo en PDF (A4): resumen, eventos, calidad de los datos y gráficas. Solo dice lo que está en el archivo: lo que falta es «—» y los datos inválidos se cuentan, no se esconden. |
| `FlightView` | QWidget | [FlightView.h](../../Header_Files/FlightView.h) | Ventana «Modo vuelo» (2026-12-25): lo que hace falta durante un lanzamiento, en grande y en un solo sitio. |
| `FrameMailbox` | — | [FrameMailbox.h](../../Header_Files/FrameMailbox.h) | Buzón de video «el último frame gana» (Etapa 5, REN-05; ADR-0011). Antes cada frame (640×360 RGB, unos 691 KB) viajaba en su propia señal encolada hacia la interfaz: si la interfaz se retrasaba, la cola crecía sin límite. |
| `GeoAxisFormatter` | QValue3DAxisFormatter | [GeoAxisFormatter.h](../../Header_Files/GeoAxisFormatter.h) | Rótulos en grados de longitud o de latitud para un eje de la trayectoria 3D que, por dentro, está en metros desde el origen (así Este y Norte tienen la misma escala y el recorrido no se deforma). |
| `PiPContainer` | QFrame | [Graph3DWindow.h](../../Header_Files/Graph3DWindow.h) | Contenedor flotante de las miniaturas de cámara (imagen en imagen): se arrastra con el ratón, también desde una miniatura (un clic sin arrastrar sigue cambiando de cámara), no sale del área de la ventana y el clic derecho ofrece posiciones rápidas. |
| `Graph3DWindow` | QWidget | [Graph3DWindow.h](../../Header_Files/Graph3DWindow.h) | Módulo Trayectoria («Pantalla 3D»): las cuatro cámaras (rejilla 2×2, modo foco e imagen en imagen) a la izquierda y la trayectoria 3D a la derecha (Q3DScatter): longitud, latitud y altura (AltDiff). |
| `HoverChartView` | QChartView | [HoverChartView.h](../../Header_Files/HoverChartView.h) | Vista de gráfica con seguimiento automático, arrastre, aviso por color y señal de hover. Etapa 2 (COD-01): sale de widget.h sin cambios para que la use ChartPanel. |
| `InicioWindow` | QWidget | [InicioWindow.h](../../Header_Files/InicioWindow.h) | Ventana de inicio: qué abrir. Desde la Etapa 2 no lanza procesos: comprueba que los visores elegidos existen y entrega la selección a la raíz de composición, que los arranca supervisados (ADR-0007) cuando ya escucha la telemetría. |
| `MainShell` | QMainWindow | [MainShell.h](../../Header_Files/MainShell.h) | Ventana principal (Etapa 2: «shell» con las vistas en pestañas; Etapa 4: navegación por módulos, Documento 8 §4). Opcional con ui.shell (por defecto no) hasta la prueba con operadores. |
| `MobileDialog` | QDialog | [MobileDialog.h](../../Header_Files/MobileDialog.h) | «Vista en el celular»: enciende y apaga el servidor de solo lectura y muestra su dirección en un código QR. La vista sigue en marcha al cerrar el diálogo. |
| `Notification` | — | [NotificationCenter.h](../../Header_Files/NotificationCenter.h) | Centro de notificaciones (Etapa 4, UI-02, UI-06). Antes los fallos de servicios, archivos y enlace solo llegaban a qDebug o a la consola: el operador no se enteraba. |
| `NotificationCenter` | QObject | [NotificationCenter.h](../../Header_Files/NotificationCenter.h) | Centro de notificaciones (Etapa 4, UI-02): guarda los avisos de toda la aplicación, agrupa los repetidos y lleva su reconocimiento. Lo muestran la franja de avisos, la cabecera y el módulo Diagnóstico. |
| `PreflightChecks` | — | [PreflightChecks.h](../../Header_Files/PreflightChecks.h) | Lista previa al lanzamiento: lo que la aplicación puede comprobar sola. Es una ayuda al operador, no un sistema de seguridad: la decisión de lanzar es del responsable del lanzamiento. |
| `PublicView` | QWidget | [PublicView.h](../../Header_Files/PublicView.h) | Pantalla para el público o la transmisión: fase, T+, altura y velocidad, muy grandes y sin controles. A pantalla completa en el segundo monitor si hay uno. Esc o doble clic la cierra; F11 alterna la pantalla completa. |
| `QrLabel` | QWidget | [QrLabel.h](../../Header_Files/QrLabel.h) | Código QR dibujado a tamaño entero de módulo, siempre negro sobre blanco con su margen (en el tema oscuro también: así lo leen los teléfonos). |
| `SensorManager` | QObject | [SensorManager.h](../../Header_Files/SensorManager.h) | Servicio de adquisición para la interfaz (Etapa 2, ARQ-01). La adquisición (serie -> parser -> calidad -> sesión -> bus) corre en un hilo propio dentro de AcquisitionWorker. |
| `Result` | — | [SerialConfigDialog.h](../../Header_Files/SerialConfigDialog.h) | Lo que eligió el usuario en el diálogo del puerto serie y si el puerto abrió. |
| `PortEntry` | — | [SerialConfigDialog.h](../../Header_Files/SerialConfigDialog.h) | Puerto serie conectado: nombre (COM5, /dev/ttyUSB0) y texto para mostrar («COM5 — USB-SERIAL CH340»). Etapa 4, UI-12. |
| `SessionsView` | QWidget | [SessionsView.h](../../Header_Files/SessionsView.h) | Módulo Sesiones (Etapa 4, Documento 8 §5.5): las sesiones y grabaciones guardadas en la carpeta de datos, con su manifiesto (Etapa 3). - Tabla: inicio, tipo, estado (cerrada o interrumpida), duración, muestras, tamaño y carpeta. |
| `SettingsView` | QWidget | [SettingsView.h](../../Header_Files/SettingsView.h) | Módulo Configuración (Etapa 4, Documento 8 §5.5): las claves de uso habitual sin editar el JSON a mano. - Puerto serie y baudios: se aplican al momento (como «Configurar COM»). - Operador (manifiesto de la sesión siguiente) y tema: al momento. |
| `Palette` | — | [Theme.h](../../Header_Files/Theme.h) | Tokens de color de un tema (docs/07-UX-UI/Design_System.md). |
| `TopToolbar` | QWidget | [TopToolbar.h](../../Header_Files/TopToolbar.h) | Barra superior de las ventanas clásicas (2D y 3D). Etapa 4: estilos del tema (variantes primario/peligro/fantasma), textos en español (UI-11), la pantalla actual marcada en el menú en lugar de deshabilitada y pintada de verde (UI-07), calibraciones ocultas has… |
| `VideoDecoder` | QObject | [VideoDecoder.h](../../Header_Files/VideoDecoder.h) | Decodificador libav de una cámara (modo biblioteca, solo con HAS_FFMPEG): convierte paquetes en QImage dentro del hilo receptor. |
| `TsClock` | — | [VideoManager.h](../../Header_Files/VideoManager.h) | Reloj del emisor (PCR de MPEG-TS), con los datagramas cortados de cualquier forma. |
| `VideoManager` | QObject | [VideoManager.h](../../Header_Files/VideoManager.h) | *(sin descripción en el código)* |
| `VideoSubsystem` | QObject | [VideoSubsystem.h](../../Header_Files/VideoSubsystem.h) | Recepción de las 4 cámaras (un hilo por canal). Etapa 2 (ARQ-07): ya no es un singleton que nunca se destruía. |
| `ViewersPanel` | QWidget | [ViewersPanel.h](../../Header_Files/ViewersPanel.h) | Módulo Visores (Etapa 4; Documento 8 §5.4): el visor XAE_003_Visor (mapa 3D Cesium y ángulo de ataque con su modelo .stl) y el servidor del mapa 3D, sin ventana, procesos externos supervisados (ADR-0007). |
| `VoiceAnnouncer` | QObject | [VoiceAnnouncer.h](../../Header_Files/VoiceAnnouncer.h) | Avisos hablados del modo vuelo: quien mira al cielo no mira la pantalla. En Windows usa la voz del sistema (SAPI, sin dependencias ni red), en el idioma de la interfaz si está instalado; las alarmas van precedidas de un tono. |
| `WindowManager` | QObject | [WindowManager.h](../../Header_Files/WindowManager.h) | Coordinación de la aplicación: estado de sesión (grabación, cronómetro, modo archivo, recepción) y registro de ventanas. Etapa 2 (ARQ-02, ARQ-07): ya no es un singleton. |
| `Widget` | QWidget | [widget.h](../../Header_Files/widget.h) | Ventana de gráficas 2D («Operación»): 10 gráficas, servos, indicadores y paquete recibido. Etapa 2 (COD-01): la lógica de presentación está en DashboardViewModel (probada sin interfaz) y cada gráfica es un ChartPanel. |

88 clases y estructuras de primer nivel; 8 sin comentario: `VideoManager` (Header_Files/VideoManager.h), `FlightState` (src/core/flight/FlightTracker.h), `FlightEvent` (src/core/flight/FlightTracker.h), `FlightTracker` (src/core/flight/FlightTracker.h), `Point` (src/core/flight/GeoMath.h), `LandingEstimate` (src/core/flight/LandingPredictor.h), `Context` (src/core/flight/PhaseAlerts.h), `Reply` (src/core/telemetry/CommandLink.h) (estructuras de resultado cuyos campos sí están comentados).

<!-- clases:fin -->
