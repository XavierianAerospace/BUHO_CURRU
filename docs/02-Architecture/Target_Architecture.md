# Documento 11 — Arquitectura objetivo (TO-BE) — **PROPUESTA**

> **Etapa 7 (2026-12-02):** lo implementado está descrito, con vistas AS-IS, en el [SAD](SAD.md). Este documento se conserva como la propuesta de la auditoría; sus diagramas siguen rotulados PROPUESTA y no se actualizan.

> Todo este documento es una **propuesta sujeta a aprobación** (Momento B). Se deriva de los hallazgos del [registro](../01-Audit/Findings_Register.md) y de los componentes que existen hoy; no introduce funciones nuevas salvo las necesarias para corregir defectos (estado real, configuración, diagnóstico).

## 1. Requisitos arquitectónicamente significativos

| ID | Requisito | Origen |
|---|---|---|
| RAS-01 | Ninguna muestra recibida se pierde ni se altera de forma irreversible; la limpieza es reproducible y trazable | DAT-01…12, encargo §8.3 |
| RAS-02 | La GUI no se bloquea por adquisición, E/S o red (frame time p95 < 16 ms a 50 Hz de telemetría y 4×30 fps de video) | ARQ-01, REN-01/05 |
| RAS-03 | Un mismo código produce el ejecutable de Windows (sin Docker) y la modalidad Docker | Encargo §2.1 |
| RAS-04 | El usuario no instala Python/Node/Qt manualmente para la operación normal | Encargo §2.1, DEP-01 |
| RAS-05 | Servicios no expuestos a la red por defecto; mínimo privilegio | SEG-01/03 |
| RAS-06 | Estado real visible (enlace, recepción, grabación, video, mapa); fallos nunca silenciosos | UI-01/02 |
| RAS-07 | Contratos de comunicación versionados y probados | COM-03 |
| RAS-08 | Arranque y apagado ordenados; sin procesos residuales | ARQ-07, COM-07/10 |
| RAS-09 | Testabilidad: núcleo sin GUI con pruebas unitarias | PRU-01 |
| RAS-10 | Distribución legalmente posible (licencias resueltas) | SEG-02 |

## 2. Comparación de arquitecturas candidatas (Fase IX)

Escala: ★ bajo … ★★★★★ alto.

| Arquitectura | Ventajas | Desventajas | Complejidad | Coste de migración | Escalabilidad | Aplicabilidad a BUHO_CURRU |
|---|---|---|---|---|---|---|
| **Monolito modular** | Un proceso (baja latencia, despliegue simple), límites claros por biblioteca CMake | Requiere disciplina de dependencias | ★★ | ★★ | ★★★ (vertical, suficiente para 1 estación) | **Alta**: base de la propuesta |
| Clean Architecture | Dominio independiente de frameworks, testabilidad | Riesgo de capas ceremoniales (DTOs y *use cases* triviales) | ★★★ | ★★★ | ★★★ | Media: aplicar sus **reglas de dependencia**, no todas sus capas |
| **Hexagonal (puertos y adaptadores)** | Sustituir serie/replay/simulador, CSV/SQLite, TCP/WebSocket, FFmpeg lib/CLI sin tocar el núcleo | Interfaces adicionales | ★★ | ★★ | ★★★ | **Alta**: hay ≥ 3 adaptadores reales por puerto |
| Por capas clásica | Familiar | Tiende a acoplar dominio con infraestructura | ★★ | ★★ | ★★ | Media: se usa dentro del módulo GUI (vista → ViewModel → servicio) |
| **Orientada a eventos (en proceso)** | Encaja con el flujo de telemetría y con señales Qt; desacopla productores/consumidores | Depuración de flujos asíncronos; riesgo de colas sin límite | ★★★ | ★★ | ★★★★ | **Alta**: bus tipado interno (evoluciona `DataTopic`) |
| Plugins dinámicos (`QPluginLoader`) | Módulos intercambiables en caliente | ABI, versionado, empaquetado más complejo | ★★★★ | ★★★ | ★★★★ | Baja hoy: usar **módulos estáticos registrados** (plugin "en compilación") |
| MVC | Conocido | En Qt Widgets el controlador se mezcla con la vista | ★★ | ★ | — | Media |
| MVP | Vistas pasivas testeables | Mucho código de presentador | ★★★ | ★★ | — | Media |
| **MVVM-lite** (ViewModel `QObject` con propiedades/señales) | Testeable sin GUI, encaja con señales Qt y con una futura migración parcial a QML | Requiere enlaces manuales en Widgets | ★★ | ★★ | — | **Alta** para paneles |
| **Inyección de dependencias por constructor + raíz de composición** | Ownership explícito, elimina singletons | Cableado manual en `main.cpp` | ★ | ★★ | — | **Alta** (sin contenedor DI) |
| **Repository + Service** | Sesiones sustituibles (CSV/SQLite); casos de uso independientes de vistas | — | ★★ | ★★ | — | **Alta** |
| Microservicios / distribuida | Escala horizontal, aislamiento de fallos | Latencia, despliegue y operación desproporcionados para un puesto; empeora RAS-04 | ★★★★★ | ★★★★★ | ★★★★★ | **Baja**: no justificada |

## 3. Arquitectura recomendada

**Monolito modular con núcleo hexagonal, bus de eventos interno tipado, MVVM-lite en la GUI y *sidecars* supervisados solo para lo que hoy no puede integrarse sin riesgo (mapa).**

1. **Por qué es adecuada:** un solo operador, un solo equipo, latencia baja, despliegue Windows sencillo (RAS-03/04); los puertos y adaptadores reflejan variaciones **reales** ya presentes (serie vs replay vs simulador; libav vs CLI; CSV vs futuro SQLite; Python vs nativo).
2. **Problemas que resuelve:** GUI bloqueada (hilos por adaptador), acoplamiento vista-funcionalidad (servicios de aplicación), duplicación de parsers (dominio único), datos destruidos (pipeline con capas), procesos huérfanos (supervisor), exposición de red (bind configurable), distribución (instalador desde CMake).
3. **Problemas que no resuelve:** calidad del enlace de radio/video, especificación del firmware, licencias (decisión institucional), hardware de baja potencia (no se ha medido en equipos de campo).
4. **Patrones a implementar:** Ports & Adapters; Observer/pub-sub tipado; Strategy (validadores, filtros, backends de video); máquina de estados (enlace, adquisición, grabación, servicios); Repository; Service/Use case; Producer–consumer con colas acotadas (descarte "último gana" en video); Supervisor; Builder (manifiesto de sesión); raíz de composición con DI por constructor; MVVM-lite.
5. **Patrones a evitar:** singletons globales; contenedores DI genéricos; microservicios; plugins dinámicos (por ahora); *generic repository*; jerarquías profundas de herencia de widgets; reescritura completa a QML de una sola vez.
6. **Módulos a reorganizar:** ver §5 (estructura) y [Doc 12](../11-Roadmap/Modernization_Plan.md).
7. **Componentes que se mantienen independientes:** mapa Cesium como *sidecar* (transitorio), TileServer-GL **solo en Docker/CI** para pre-renderizar teselas, simulador y herramientas de diagnóstico, receptores FFmpeg CLI si se mantiene ese backend.
8. **Compatibilidad `main`/`develop`:** el núcleo y la GUI son idénticos; los perfiles `desktop`/`docker` cambian solo configuración; `packaging/windows` y `deployment/docker` son hojas del árbol que nadie más importa ([Doc 10](../01-Audit/Branch_Comparison_and_Strategy.md), ADR-0002).

## 4. Vistas arquitectónicas (PROPUESTA)

### 4.1 Contexto (PROPUESTA)

```mermaid
flowchart LR
    OP(["Operador"]) <--> APP["BUHO_CURRU Ground Station<br/>(un ejecutable + sidecars supervisados)"]
    FC["Computador de vuelo"] -- "serie / (futuro: UDP)" --> APP
    CAM["Transmisores de video"] -- "UDP (interfaz configurable)" --> APP
    APP -- "contrato v1 (127.0.0.1)" --> EXT["Clientes locales opcionales<br/>(scripts de análisis)"]
    APP --> DATA[("Sesiones en %LOCALAPPDATA%<br/>raw + samples + manifest")]
    TILES[("Teselas raster del área de operación<br/>(pre-renderizadas)")] --> APP
```

### 4.2 Contenedores (PROPUESTA, modalidad `main`)

```mermaid
flowchart TB
    subgraph PC["PC Windows (instalación por usuario)"]
        GS["BUHO_CURRU.exe<br/>Qt 6 · C++<br/>núcleo + GUI"]
        SUP["ProcessSupervisor<br/>(dentro de GS, Job Object)"]
        MAPS["map-sidecar (transitorio)<br/>Python congelado onedir:<br/>Flask/servidor de teselas raster + Cesium"]
        FF["ffmpeg (opcional, backend CLI)"]
        ST[("Sesiones / logs / config<br/>%LOCALAPPDATA% · %APPDATA%")]
        TL[("tiles.mbtiles raster<br/>área de operación")]
    end
    GS --> SUP
    SUP -- "inicia, vigila, detiene" --> MAPS
    SUP -- "inicia, vigila, detiene" --> FF
    GS --> ST
    MAPS --> TL
    GS -- "QWebEngineView → http://127.0.0.1:<puerto dinámico>" --> MAPS
```

Meta de la Etapa 6+ (ADR-0005): servir las teselas raster desde el propio ejecutable (manejador de esquema de QtWebEngine o servidor HTTP local en C++) y retirar el sidecar Python.

### 4.3 Componentes (PROPUESTA)

```mermaid
flowchart TB
    subgraph UI["app/ (Qt Widgets)"]
        SH["Shell (QMainWindow, NavRail, StatusBar)"]
        MOD["Módulos: Operación · Cámaras · Trayectoria · Actitud · Mapa · Sesiones · Configuración · Diagnóstico"]
        VM["ViewModels (QObject)"]
        TH["Theme (tokens → QSS)"]
    end
    subgraph CORE["core/ (QtCore, sin GUI)"]
        TEL["telemetry: TelemetrySample, FrameParserV1, Schema"]
        QUA["quality: RuleSet, Validators, Flagger, DisplayFilters"]
        SES["session: SessionService, Recorder, ReplayClock, Manifest"]
        ACQ["acquisition: AcquisitionService (máquina de estados)"]
        BUS["bus: TelemetryBus (señales tipadas, colas acotadas)"]
        CFG["config: AppConfig + perfiles + esquema"]
        PORTS["Puertos: ITelemetrySource · ISessionRepository · IPublisher · IVideoSource · IProcessHost · IClock"]
    end
    subgraph INFRA["infrastructure/ (adaptadores)"]
        SER["SerialSource (hilo)"]
        REP["ReplaySource"]
        SIM["SimulatedSource"]
        CSVW["CsvSessionRepository (escritor en hilo)"]
        PUB["LocalPublisher v1 (WS/JSONL, 127.0.0.1)"]
        VID["FfmpegVideoSource (lib | cli)"]
        PROC["ProcessSupervisor (Job Object)"]
        LOG["Logging (archivo rotado)"]
    end
    MOD --> VM --> ACQ & SES & BUS & CFG
    ACQ --> PORTS
    SES --> PORTS
    SER & REP & SIM -. "implementan" .-> PORTS
    CSVW & PUB & VID & PROC -. "implementan" .-> PORTS
    ACQ --> TEL --> QUA --> BUS
```

Regla de dependencias: `app → core ← infrastructure`; `core` no incluye nada de `QtWidgets`, `QtNetwork` ni FFmpeg. `main.cpp` es la raíz de composición (crea adaptadores, los inyecta en servicios, define el orden de arranque/apagado).

### 4.4 Procesos e hilos (PROPUESTA)

```mermaid
flowchart LR
    subgraph P["BUHO_CURRU.exe"]
        G["Hilo GUI<br/>solo render y UI"]
        A["Hilo adquisición<br/>serie → parser → calidad → bus"]
        W["Hilo escritor<br/>raw.log + samples.csv (flush ≤1 s)"]
        N["Hilo red<br/>publicador v1 (colas por cliente)"]
        V1["Hilos video ×4<br/>buzón último-frame"]
    end
    A -- "TelemetrySample (cola acotada)" --> G
    A --> W
    A --> N
    V1 -- "último frame" --> G
    P -. "Job Object" .-> S1["map-sidecar"]
    P -. "Job Object" .-> S2["ffmpeg (si CLI)"]
```

### 4.5 Despliegue `main` (PROPUESTA)

```mermaid
flowchart TB
    INS["Instalador BUHO_CURRU-x.y.z-setup.exe<br/>(Inno Setup vía CPack, por usuario)"] --> PF["%LOCALAPPDATA%\\Programs\\BUHO_CURRU\\<br/>BUHO_CURRU.exe + Qt DLL + plugins<br/>map-sidecar\\ (onedir) · ffmpeg\\ (si aplica)<br/>THIRD_PARTY_NOTICES · LICENSE"]
    INS --> CFG["%APPDATA%\\BUHO_CURRU\\config.json"]
    PF --> DATA["%LOCALAPPDATA%\\BUHO_CURRU\\sessions · logs · tiles"]
    ZIP["BUHO_CURRU-x.y.z-portable.zip"] --> PF2["Carpeta portable (mismo contenido)"]
```

### 4.6 Despliegue `develop` / Docker (PROPUESTA)

```mermaid
flowchart LR
    subgraph HOST["Host de desarrollo (Windows con Docker Desktop o Linux)"]
        GUI["BUHO_CURRU (nativo)<br/>perfil docker"]
        subgraph COMPOSE["docker compose (perfiles)"]
            TS["tileserver (pinned)<br/>:8080 → 127.0.0.1"]
            WEB["map-web<br/>:5001 → 127.0.0.1"]
            SIMC["telemetry-sim<br/>TCP/serie virtual"]
            BR["bridge (Linux)<br/>núcleo headless + serie passthrough"]
            CI["builder/test<br/>Qt 6.7.3 Linux + pruebas"]
        end
    end
    GUI -- "HTTP" --> WEB --> TS
    SIMC -- "tramas" --> GUI
    BR -- "contrato v1" --> GUI
```

### 4.7 Comunicaciones (PROPUESTA)

| Enlace | AS-IS | TO-BE |
|---|---|---|
| Firmware → app | Serie, sin estado de enlace | Serie con máquina de estados, reconexión, contadores; `IFrameSource` admite UDP/TCP futuro |
| App → clientes | TCP 0.0.0.0:5000 CSV | Contrato v1 JSON (WS/JSONL) en 127.0.0.1, puerto configurable, heartbeat, `seq`, colas acotadas |
| Video | UDP 5600–5603 fijos, todas las interfaces | Puertos e interfaz por configuración; buzón de último frame |
| App → mapa | Ninguno (mapa manual) | `QWebEngineView` + `QWebChannel` (o HTTP local) hacia el sidecar/servidor de teselas |
| Python ↔ C++ | Formato posicional | Solo contrato v1 (si se mantiene Python) |

### 4.8 Secuencia de inicialización (PROPUESTA)

```mermaid
sequenceDiagram
    participant M as main() (raíz de composición)
    participant C as AppConfig
    participant L as Logging
    participant B as TelemetryBus
    participant S as SessionService
    participant A as AcquisitionService
    participant P as ProcessSupervisor
    participant UI as Shell
    M->>C: cargar defaults + perfil + archivo usuario (validar esquema)
    M->>L: iniciar logs rotados
    M->>B: crear bus
    M->>S: crear (repositorio CSV en hilo)
    M->>A: crear (fuente según config, no abre puertos aún)
    M->>P: registrar sidecars (mapa, ffmpeg) con health checks
    M->>UI: crear shell + módulos (inyectados)
    UI->>A: usuario pulsa "Iniciar adquisición"
    A->>S: abrir sesión (manifest + raw.log)
    A->>A: abrir fuente en hilo → estado Streaming
    P->>P: arrancar sidecars bajo demanda (puerto dinámico)
    Note over M,UI: aboutToQuit → A.stop → S.close(flush, renombrar .partial) → P.stopAll (Job Object) → hilos join
```

### 4.9 Ciclo de vida de servicios (PROPUESTA)

```mermaid
stateDiagram-v2
    [*] --> Stopped
    Stopped --> Starting: start()
    Starting --> Running: health OK
    Starting --> Failed: timeout / exit
    Running --> Degraded: health falla (n veces)
    Degraded --> Running: recuperado
    Degraded --> Restarting: política de reinicio
    Restarting --> Starting: backoff exponencial
    Failed --> Restarting: si reintentos < máx
    Failed --> Stopped: reintentos agotados (notificación al operador)
    Running --> Stopping: stop() / aboutToQuit
    Degraded --> Stopping: stop()
    Stopping --> Stopped: terminado (o kill tras gracia)
```

### 4.10 Flujo de información y arquitectura de datos (PROPUESTA)

Ver [Data_Audit §4](../04-Data/Data_Audit.md#4-propuesta-de-arquitectura-de-datos-to-be): capa 0 cruda inmutable → capa 1 parseada → capa 2 validada con banderas → capa 3 derivada solo para visualización; sesión = `manifest.json` + `raw.log` + `samples.csv` + `events.jsonl`.

## 5. Estructura del repositorio propuesta (Fase XI)

Derivada de los componentes reales (no se crean carpetas vacías: cada una se crea cuando recibe código en la etapa indicada).

```
BUHO_CURRU/
├── CMakeLists.txt                 # proyecto raíz; opciones BUHO_BUILD_TESTS, BUHO_VIDEO_BACKEND, BUHO_PACKAGE_WINDOWS   (E2)
├── CMakePresets.json              # windows-release, windows-debug, linux-ci                                         (E0)
├── src/
│   ├── core/                      # lib buho_core (QtCore): telemetry/, quality/, session/, acquisition/, bus/, config/ (E2)
│   ├── infrastructure/            # serial/, storage/, publish/, video/, process/, logging/                           (E2)
│   ├── app/                       # shell/, modules/{operation,cameras,trajectory,attitude,map,sessions,settings,diagnostics}/, theme/ (E2–E4)
│   └── main.cpp                   # raíz de composición                                                               (E2)
├── resources/                     # resources.qrc, iconos SVG, logo, gif, modelo 3D                                   (E1)
├── services/
│   └── map/                       # sidecar del mapa (hoy Source_Files/PyWindow) con requirements lock               (E2)
├── tools/                         # simulador serie, verify_topic, mock_telemetry, conversores de sesiones legacy     (E0)
├── config/
│   ├── defaults.json              # valores por defecto + esquema                                                     (E2)
│   └── profiles/{desktop,docker}.json                                                                                  (E2)
├── packaging/windows/             # CPack/Inno Setup, notices, iconos de instalador                                   (E6)
├── deployment/docker/             # Dockerfiles, compose.yaml, .env.example                                           (E6, PoC en E2)
├── tests/
│   ├── unit/  integration/  ui/  regression/fixtures/  performance/                                                    (E0+)
├── docs/                          # este paquete documental                                                           (E0+)
├── .github/workflows/             # ci-windows.yml, ci-linux-docker.yml, release.yml                                  (E0)
├── LICENSE · THIRD_PARTY_NOTICES.md · CHANGELOG.md · README.md                                                       (E0–E1)
└── .gitignore · .gitattributes · .editorconfig · .clang-format                                                       (E0)
```

Mapeo desde el árbol actual:

| Actual | Destino |
|---|---|
| `Source_Files/*.cpp`, `Header_Files/*.h` (vistas) | `src/app/...` (divididas) |
| `Source_Files/data/*`, `Header_Files/data/*` | `src/core/telemetry`, `src/core/quality`, `src/infrastructure/storage` |
| `SerialReader`, `DataTopic` | `src/infrastructure/serial`, `src/infrastructure/publish` |
| `Video*`, `CameraWidget` | `src/infrastructure/video`, `src/app/modules/cameras` |
| `Source_Files/PyWindow` (sin `MapViewer/`) | `services/map` |
| `Source_Py/client_viewer.py` | Retirado tras migrar Actitud/Mapa (archivado en tag) |
| `Others/simulador_serial.py`, `verify_topic.py`, `mock_telemetry.py` | `tools/` |
| `assets/`, `resources.qrc` | `resources/` |
| `src/`, `include/` (prototipo), `ventana_extra.py`, `client_viewer2.py`, `stl_rotator_pyglet.py`, `MapViewer/`, `Map/Map.*` | Archivados (tag `archive/legacy-2026-11`) y retirados |
| `build/`, `*.user`, `.qtcreator`, `.idea`, `__pycache__`, logs | Ignorados |
