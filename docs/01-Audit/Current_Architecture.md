# Documento 3 — Auditoría arquitectónica: arquitectura actual (AS-IS)

> **Histórico:** describe `develop @ 5b9843f` (2026-11-20). La arquitectura de la rama `feature/modernizacion` está en el [SAD](../02-Architecture/SAD.md).

> Todos los diagramas de este documento describen la **implementación real** de `develop @ 5b9843f`. Las diferencias de `origin/main` se indican explícitamente. Los diagramas de la propuesta están en [Target_Architecture.md](../02-Architecture/Target_Architecture.md) y están rotulados como **PROPUESTA**.

## 1. Clasificación de la arquitectura

| Modelo | ¿Presente? | Evidencia |
|---|---|---|
| Monolito | **Sí (núcleo)** | Un solo ejecutable C++ contiene adquisición, limpieza, persistencia, publicación, video y UI (`CMakeLists.txt:74-109`). |
| Monolito modular | **No** | No hay bibliotecas internas, ni límites de módulo, ni interfaces; las clases se incluyen entre sí libremente (§8). |
| Arquitectura por capas | **No** | La vista (`Widget`) parsea datos (`widget.cpp:459`), evalúa reglas (`:476`) y dispara persistencia (`:550`). |
| Basada en eventos | **Parcial, en proceso** | Señales Qt: `DataTopic::dataPublished`, `VideoSubsystem::frameReady`, señales de `WindowManager`. Sin eventos de dominio tipados (se publica un `QString`). |
| Cliente-servidor | **Sí** | `DataTopic` es servidor TCP 5000; los visores Python son clientes (`DataTopic.cpp:17`, `client_viewer.py:1180`). |
| Procesos independientes | **Sí** | `FRECCIA_XAE.exe`, `python main.py`, `node` (TileServer-GL), `ffmpeg.exe` ×4. |
| Basada en servicios / distribuida | **No** (solo localhost, salvo exposiciones accidentales) | Puertos fijos, sin descubrimiento, sin contratos. |

**Veredicto:** *monolito no modular con procesos satélite acoplados por puertos fijos y rutas relativas*. El *pub/sub* (`DataTopic`) introducido en el PR #9 es un buen primer paso, pero transporta texto y no desacopla las responsabilidades.

## 2. Análisis del monolito

| Pregunta | Respuesta con evidencia |
|---|---|
| Componentes centralizados | `WindowManager` (grabación, sesión, modo archivo, registro de ventanas, proceso del mapa), `DataTopic` (bus + TCP), `VideoSubsystem` (canales de video): tres *singletons* globales nunca destruidos. |
| Módulos con demasiadas funciones | `Widget` (UI + parseo + alertas + cronómetro + diálogo serie: `widget.cpp:44-758`); `SensorManager` (parseo + limpieza + 2 archivos + publicación + replay: `SensorManager.cpp:48-174`); `FileHelper` (4 formatos + REC + sesión). |
| Archivos que mezclan UI, procesamiento y comunicaciones | `widget.cpp` (UI+parseo+persistencia vía `WindowManager::procesarDatos`), `Graph3DWindow.cpp` (UI+parseo+arranque del video en puertos fijos), `InicioWindow.cpp` (UI+gestión de procesos). |
| Servicios en el mismo proceso | Adquisición serie, servidor TCP, escritura de archivos, recepción/decodificación de 4 videos, renderizado. |
| Componentes que dependen de otros activos | REC, cronómetro, timeout de señal y diálogo serie dependen de que exista `Widget` (ARQ-02); el visor Python depende de que exista `DataTopic`, que se crea de forma perezosa. |
| Dependencias que impiden sustituir tecnología | Parseo y reglas acoplados a textos de UI (ARQ-06); formato CSV posicional compartido por 4 parsers (COD-04); rutas relativas al CWD (ARQ-04). |

**¿Es un problema el monolito?** No en sí mismo: una estación de tierra de un solo puesto se beneficia de un único proceso (latencia, despliegue, depuración). El problema es la **falta de modularidad interna** y que todo corre en el hilo de la GUI. La recomendación es transformarlo en **monolito modular** (ADR-0001), no en microservicios.

## 3. Diagrama de contexto (AS-IS)

```mermaid
flowchart LR
    OP(["Operador de estación de tierra"])
    FC["Computador de vuelo<br/>(trama CSV por radio/USB-serie)"]
    CAM["Transmisores de video<br/>(H.264 / MPEG-TS sobre UDP)"]
    NET["Proveedores de teselas en Internet<br/>(OSM, Carto, Stadia, …) + CDN unpkg"]
    MBT[("MBTiles planetario<br/>~70 GB, fuera del repo")]
    LAN["Otros equipos de la red<br/>(sin autenticación)"]
    SYS["BUHO_CURRU<br/>(GUI_FRECCIA + procesos Python/Node)"]

    FC -- "serie 115200 8N1" --> SYS
    CAM -- "UDP 5600-5603" --> SYS
    OP <-- "Qt Widgets / ventanas web" --> SYS
    SYS -- "HTTPS (visor heredado)" --> NET
    MBT --> SYS
    LAN -. "TCP 5000 (expuesto)" .-> SYS
```

## 4. Diagrama de contenedores (AS-IS)

```mermaid
flowchart TB
    subgraph PC["PC Windows del operador"]
        GUI["GUI_FRECCIA.exe<br/>C++17 / Qt 6.7"]
        LEG["FRECCIA_XAE.exe<br/>PyQt6 + WebEngine + pyqtgraph<br/>(Source_Py/client_viewer.py)"]
        MAP["python PyWindow/main.py<br/>Flask :5001 + pywebview + CesiumJS"]
        TS["TileServer-GL<br/>Node.js :8080"]
        FF["ffmpeg.exe x4<br/>(modo CLI)"]
        CSV[("CSV en ../data y ../Source_Py<br/>(relativos al CWD)")]
        PYCSV[("CSV del visor<br/>(junto a __file__)")]
        MBT[("maps/*.mbtiles<br/>o Escritorio")]
    end
    SER["Puerto serie"] --> GUI
    UDP["UDP 5600-5603"] --> FF --> GUI
    GUI -- "QProcess (sin args)" --> LEG
    GUI -- "TCP 5000 texto" --> LEG
    GUI -- "TCP 5000 texto" --> MAP
    GUI --> CSV
    LEG --> PYCSV
    LEG -- "HTTPS" --> INET["Internet"]
    MAP -- "subprocess" --> TS
    TS --> MBT
    MAP -- "HTTP 8080 (teselas PNG)" --> TS
```

`MAP` y `TS` **no** son iniciados por la app (arranque manual). En `origin/main` no existe la rama de video (`FF`, cámaras).

## 5. Diagrama de componentes de `GUI_FRECCIA` (AS-IS)

```mermaid
flowchart TB
    main["main.cpp"] --> Inicio["InicioWindow"]
    main --> SM["SensorManager"]
    main --> W["Widget (2D)"]
    main --> G3["Graph3DWindow"]
    Inicio -- "QProcess" --> EXE["FRECCIA_XAE.exe"]
    Inicio --> WM
    SM --> SR["SerialReader<br/>QSerialPort"]
    SM --> DC["DataCleaner"]
    DC --> FHs["FileHelper (sesión)"]
    SM --> FH["FileHelper (estático raw/clean/error)"]
    SM --> DT["DataTopic «singleton»<br/>QTcpServer :5000"]
    W --> TB1["TopToolbar"]
    G3 --> TB2["TopToolbar"]
    W --> RC["RangeChecker (static)"]
    W -- "subscribe (Queued)" --> DT
    G3 -- "subscribe (Direct)" --> DT
    W --> WM["WindowManager «singleton»"]
    G3 --> WM
    TB1 --> WM
    TB2 --> WM
    WM --> FHr["FileHelper (REC)"]
    WM --> SM
    G3 --> VS["VideoSubsystem «singleton»"]
    VS --> VM["VideoManager x4 (QThread)"]
    VS --> VD["VideoDecoder x4"]
    VM -- "QProcess" --> FF["ffmpeg.exe"]
    G3 --> CW["CameraWidget x4<br/>(VideoRenderer OpenGL)"]
```

## 6. Diagrama de paquetes (estructura de carpetas real)

```mermaid
flowchart LR
    subgraph root["BUHO_CURRU/"]
        HF["Header_Files/ (+data/)"]
        SF["Source_Files/ (+data/)"]
        PW["Source_Files/PyWindow/<br/>mapa Cesium + MapViewer QML (sin uso)"]
        SP["Source_Py/<br/>visor heredado + Map/ + specs"]
        AS["assets/"]
        OT["Others/<br/>simulador + temporales + .idea"]
        LG["src/ + include/ + data/<br/>prototipo Atenea (no compilado)"]
        BD["build/<br/>2.200 artefactos"]
    end
    SF --> HF
    SF -. "rutas relativas" .-> AS
    SF -. "lanza dist/ por ruta relativa" .-> SP
    SF -. "escribe ../Source_Py/*.csv" .-> SP
```

## 7. Diagrama de procesos e hilos (AS-IS)

```mermaid
flowchart TB
    subgraph P1["Proceso GUI_FRECCIA.exe"]
        T0["Hilo principal (GUI)<br/>event loop + QSerialPort + parseo + 3σ<br/>+ escritura CSV + QTcpServer + Charts/3D + render"]
        T1["QThread cam1: VideoManager bucle bloqueante"]
        T2["QThread cam2"]
        T3["QThread cam3"]
        T4["QThread cam4"]
        T1 & T2 & T3 & T4 -- "frameReady (QImage, cola sin límite)" --> T0
    end
    subgraph P2["ffmpeg.exe x4 (hijos de los QThread)"]
    end
    subgraph P3["FRECCIA_XAE.exe"]
        V0["Hilo GUI PyQt6"]
        V1["Hilo daemon TCP"] -- "pyqtSignal" --> V0
    end
    subgraph P4["python main.py (manual)"]
        M0["Hilo pywebview"]
        M1["Hilo Flask"]
        M2["Hilo TCP"] -- "evaluate_js" --> M0
    end
    subgraph P5["node TileServer-GL"]
    end
    T1 -.-> P2
    T0 -- "QProcess" --> P3
    P4 -- "subprocess" --> P5
```

Los bucles de `VideoManager` ocupan el hilo de forma permanente (`VideoManager.cpp:45-108,165-239`): el *event loop* del hilo nunca corre; funciona porque `VideoDecoder` vive en el mismo hilo y la conexión resulta directa.

## 8. Diagrama de dependencias (includes reales)

```mermaid
flowchart LR
    widget --> SensorManager & FileHelper & WindowManager & TopToolbar & Graph3DWindow & RangeChecker & DataTopic
    Graph3DWindow --> SensorManager & TopToolbar & CameraWidget & DataTopic & WindowManager & VideoSubsystem
    TopToolbar --> WindowManager & widget & Graph3DWindow
    WindowManager --> SensorManager & FileHelper & widget & Graph3DWindow
    SensorManager --> SerialReader & DataCleaner & SensorData & FileHelper & DataTopic
    DataCleaner --> FileHelper & SensorData
    VideoSubsystem --> VideoManager & VideoDecoder
    InicioWindow --> WindowManager
```

**Ciclos detectados:** `widget ↔ TopToolbar`, `widget ↔ WindowManager`, `Graph3DWindow ↔ TopToolbar`, `Graph3DWindow ↔ WindowManager` (resueltos con *forward declarations*, pero son ciclos lógicos: la barra conoce las ventanas que la contienen).

### Qué ocurre cuando falla una dependencia

| Dependencia | Falla | Efecto actual | Detección |
|---|---|---|---|
| Puerto serie (COM3 por defecto) | No existe / ocupado | Sin datos; etiqueta "COM3 (error)" solo si se reconfigura | Parcial |
| Cable USB | Se desconecta en vuelo | Puerto queda "abierto" sin datos; a los 30 s "Señal perdida" (solo con ventana 2D) | Tardía |
| `ffmpeg.exe` | No está en PATH | Cámaras "DESCONECTADO"; aviso solo en `qWarning` | No visible |
| `FRECCIA_XAE.exe` | No existe | Mensaje solo en `qDebug` | No visible |
| Puerto TCP 5000 | Ocupado | `qWarning`; los visores no reciben datos | No visible |
| Disco / permisos | Escritura falla | Pérdida silenciosa (no se verifica el stream) | No |
| TileServer-GL / MBTiles | Ausente | `main.py` aborta, o globo azul sin mapa | Consola |
| Internet (visor heredado) | Sin conexión | Rotación automática entre 5 proveedores con errores | Parcial |

## 9. Diagrama de comunicaciones (AS-IS)

```mermaid
flowchart LR
    FW["Firmware"] -- "Serie COMx 115200 8N1<br/>CSV 15/17 campos" --> GUI["GUI_FRECCIA"]
    TX["Cámaras"] -- "UDP 5600..5603<br/>MPEG-TS/H.264" --> GUI
    GUI -- "TCP 0.0.0.0:5000<br/>CSV 17 campos + LF" --> LEG["FRECCIA_XAE.exe"]
    GUI -- "TCP :5000" --> PY["PyWindow/main.py"]
    GUI -- "TCP :5000" --> VT["verify_topic.py"]
    PY -- "evaluate_js(JSON)" --> CES["Cesium (pywebview)"]
    CES -- "HTTP 127.0.0.1:5001" --> FL["Flask"]
    CES -- "HTTP 127.0.0.1:8080 PNG" --> TS["TileServer-GL"]
    LEG -- "runJavaScript" --> LF["Leaflet (file://)"]
    LF -- "HTTPS 443" --> INET["Proveedores de teselas"]
    GUI -- "archivos CSV" --> FS[("Disco")]
```

Detalle de puertos, protocolos y riesgos en [Communications_Audit.md](../05-Communication/Communications_Audit.md) e [ICD.md](../05-Communication/ICD.md).

## 10. Secuencia de inicialización (AS-IS)

```mermaid
sequenceDiagram
    actor U as Operador
    participant M as main()
    participant I as InicioWindow
    participant P as FRECCIA_XAE.exe
    participant S as SensorManager
    participant W as Widget
    participant G as Graph3DWindow
    participant T as DataTopic
    participant V as VideoSubsystem
    U->>M: ejecuta GUI_FRECCIA.exe
    M->>I: show() (setFixedSize 600x400)
    U->>I: marca 2D/3D/Map y pulsa "Iniciar Simulación"
    opt Map marcado
        I->>P: QProcess.start("./Source_Py/dist/FRECCIA_XAE.exe") + waitForStarted (bloquea)
        P-->>T: connect 127.0.0.1:5000 (falla si T aún no existe, sin reintento)
    end
    I->>M: emit iniciar(abrir2D, abrir3D)
    M->>S: new SensorManager (singleShot 200 ms → abre COM3)
    opt 2D
        M->>W: new Widget → DataTopic::instance() crea QTcpServer :5000
    end
    opt 3D
        M->>G: new Graph3DWindow → VideoSubsystem.start(1..4, 5600..5603)
        G->>V: 4 QThread + VideoManager (ffmpeg.exe)
    end
    I->>I: close()
    Note over I,M: Si solo se marcó Map: no hay ventanas visibles →<br/>quitOnLastWindowClosed termina la app (UI-03)
```

## 11. Ciclo de vida de servicios (AS-IS)

```mermaid
stateDiagram-v2
    [*] --> Creado: new (sin padre)
    Creado --> Activo: start / listen / open
    Activo --> Activo: errores ignorados (sin reconexión)
    Activo --> [*]: fin del proceso (sin stop, sin flush, sin join)
    note right of Activo
      SensorManager, DataTopic, VideoSubsystem,
      FileHelper de sesión y QProcess externos
      nunca se detienen ordenadamente
    end note
```

## 12. Flujo de información (pipeline AS-IS)

```mermaid
flowchart LR
    A["Bytes serie"] --> B["SerialReader<br/>split por LF"]
    B --> C{"≥15 campos?"}
    C -- "no" --> X1["Descartada sin registro"]
    C -- "sí" --> D["toDouble/toFloat sin verificación<br/>(campo inválido → 0)"]
    D --> E["appendRawData<br/>../Source_Py/raw_telemetry.csv<br/>(6 cifras significativas)"]
    D --> F["DataCleaner.clean"]
    F --> F1["isValid → errores_sensores.csv<br/>(solo lat/lon/sats/HDOP)"]
    F --> F2["correctIfNeeded<br/>(constantes fabricadas)"]
    F2 --> F3["statisticalClean 3σ<br/>(imputa media, realimenta)"]
    F3 --> F4["approximateZero<br/>(servo≈0 → 90)"]
    F4 --> F5["clean_session_*.csv<br/>(3 decimales)"]
    F4 --> G["appendCleanData<br/>processed_telemetry.csv (sin encabezado)"]
    F4 --> H["DataTopic.publish(serialize())"]
    H --> I["Widget: deserialize → 10 gráficas<br/>+ REC (rec_*.csv)"]
    H --> J["Graph3DWindow: deserialize → scatter 3D"]
    H --> K["TCP 5000 → visores Python<br/>(raw_telemetry_py.csv = datos ya limpios)"]
```

## 13. Arquitectura de datos (AS-IS)

```mermaid
flowchart TB
    subgraph CWD["Relativo al directorio de trabajo del proceso C++"]
        R1["../Source_Py/raw_telemetry.csv<br/>17 col, encabezado, todas las sesiones"]
        R2["../Source_Py/processed_telemetry.csv<br/>17 col, sin encabezado"]
        R3["../data/clean_session_FECHA_HORA.csv<br/>18 col, Hora duplicada, 3 decimales<br/>← único formato reproducible"]
        R4["../data/rec_Date_…_Time_….csv<br/>línea no-CSV + 17 col"]
        R5["../data/errores_sensores.csv<br/>7 col"]
    end
    subgraph PYD["Junto a client_viewer.py (o _MEI temporal si .exe)"]
        P1["raw_telemetry_py.csv (raw_line)"]
        P2["processed_telemetry_py.csv (lat,lon,roll,pitch,yaw)"]
    end
    subgraph MAPD["PyWindow"]
        M1["maps/*.mbtiles (vectorial, OpenMapTiles)"]
        M2["tileserver-gl.log"]
    end
    R3 -- "Ver antiguos (loadFromCsv)" --> APP["GUI_FRECCIA"]
```

Diccionario completo en [Data_Dictionary.md](../04-Data/Data_Dictionary.md).

## 14. Acoplamientos y oportunidades de desacoplamiento

| Acoplamiento | Tipo | Propuesta |
|---|---|---|
| Vistas ↔ `WindowManager` ↔ vistas | Ciclo lógico + singleton | Casos de uso en capa de aplicación; vistas solo observan estado. |
| Reglas de alerta ↔ textos de UI | Acoplamiento semántico | `FieldId` del esquema. |
| 4 parsers del CSV posicional | Contrato implícito duplicado | Parser único + contrato v1. |
| Grabación ↔ ventana 2D | Funcional | `RecordingService` suscrito al bus. |
| Video ↔ `Graph3DWindow` (arranque en el constructor) | Temporal | `VideoService` iniciado por configuración, independiente de vistas. |
| Ruta del visor Python ↔ CWD | Despliegue | `ProcessSupervisor` con rutas relativas al ejecutable. |
| Python ↔ C++ por puerto 5000 fijo | Configuración | Configuración única + puerto dinámico entregado al hijo. |

## 15. Diferencias arquitectónicas en `origin/main`

`origin/main` comparte la misma arquitectura salvo: no existen `VideoSubsystem`/`VideoManager`/`VideoDecoder`/`CameraWidget`; `Graph3DWindow` contiene una gráfica 2D "Datos Generales" (8 series en un mismo eje) además del scatter 3D; `SensorManager` escribe el raw en `../data/raw_data.csv` y no escribe `processed_telemetry.csv`. No hay diferencias de infraestructura.
