# SAD — Descripción de la arquitectura del software

> Rama `feature/modernizacion` tras las Etapas 0–6 (2026-12-02), **sin fusionar** en `develop` ni en `main`.
> Estructura inspirada en ISO/IEC/IEEE 42010 (partes interesadas, intereses, vistas y decisiones). Las vistas son
> **AS-IS de la rama**: describen el código que existe. La propuesta de la auditoría queda como antecedente en la
> [Arquitectura objetivo](Target_Architecture.md); las decisiones, en las [ADR](ADRs.md); el detalle de módulos y
> clases, en el [SDD](SDD.md).

## 1. Propósito y alcance

Estación de tierra de escritorio (Windows) para el cohete del proyecto FRECCIA: recibe la telemetría por radio
(puerto serie), la valida y la guarda sin perder nada, la muestra en tiempo real (gráficas, trayectoria, actitud,
cámaras) y la publica por TCP local para los visores externos. Fuera de alcance: el firmware del cohete, el
enlace de radio y el control del vuelo (no hay comandos hacia el cohete).

## 2. Partes interesadas e intereses

| Parte interesada | Intereses | Dónde se atienden |
|---|---|---|
| Operador en campo | Ver el estado real sin congelarse; no perder datos; saber cuándo algo falla | §5.2, §5.4, RAS-01/02/06 |
| Analista de datos | Sesiones completas, trazables y reproducibles; formatos documentados | §5.5, [Diccionario de datos](../04-Data/Data_Dictionary.md) |
| Equipo de desarrollo | Código probado, módulos separados, compilación reproducible | §5.3, [SDD](SDD.md), [Guía de desarrollo](../10-Maintenance/Development.md) |
| Responsable de distribución | Instalar sin dependencias manuales; licencias en regla | §5.6, RAS-04/10 |
| Institución | Licencia y uso de los datos | ADR-0010 (GPL-3.0-or-later; validación jurídica pendiente) |

## 3. Requisitos significativos y su trazabilidad

| ID | Requisito | Decisión | Componentes | Evidencia | Estado |
|---|---|---|---|---|---|
| RAS-01 | Ninguna muestra se pierde ni se altera de forma irreversible | ADR-0004 | `SessionWriter` (`raw.log`), `DataCleaner` (marca, no corrige), `SessionTools` (reproceso) | R-38, R-91, R-93 | ✅ |
| RAS-02 | La interfaz no se bloquea (p95 < 16 ms a 50 Hz y 4×30 fps) | ADR-0001, ADR-0011 | Hilo de adquisición, `SeriesBuffer`, `FrameMailbox`, `ReplaySource` | R-95, R-125, R-127, R-129 | ⚠️ medido offscreen, sin las cámaras dibujándose |
| RAS-03 | Un mismo código para Windows y Docker | ADR-0002 | `cmake/BuhoPackaging.cmake`, `deployment/docker` | R-137, R-144 | ⚠️ Docker sin arrancar |
| RAS-04 | Sin instalar Python, Node ni Qt para operar | ADR-0006 | Instalador con el visor congelado | R-140 | ⚠️ ffmpeg y mapa offline siguen fuera |
| RAS-05 | Nada expuesto a la red por defecto; mínimo privilegio | — | `DataTopic` en 127.0.0.1, instalación por usuario | R-45, R-140 | ✅ también el video (127.0.0.1 por defecto, `video.bind`) |
| RAS-06 | Estado real visible; fallos nunca silenciosos | — | `NotificationCenter`, barra de estado, Diagnóstico | R-112, R-115 | ✅ (fallos internos de los visores Python, no) |
| RAS-07 | Contratos versionados y probados | ADR-0003 | `TelemetryV1`, esquemas | R-98, R-99 | ✅ |
| RAS-08 | Arranque y apagado ordenados, sin procesos residuales | ADR-0007 | `ProcessSupervisor`, Job Object, `VideoSubsystem::stopAll` | R-72, R-140 | ✅ |
| RAS-09 | Núcleo sin interfaz con pruebas unitarias | ADR-0001 | `buho_core` | R-104 (97,1 %), `core_dependencies` | ✅ |
| RAS-10 | Distribución legalmente posible | ADR-0010 | `THIRD_PARTY_NOTICES.md`, SBOM | R-137 | ✅ GPL-3.0-or-later en `LICENSE` y en el instalador; ⏳ validación jurídica |

## 4. Decisiones

| ADR | Decisión | Estado en la rama |
|---|---|---|
| 0001 | Monolito modular con núcleo hexagonal | Implementada: `buho_core` con regla de dependencias comprobada en `ctest` |
| 0002 | Un solo código para el ejecutable y Docker | Implementada para el ejecutable; Docker solo con los servicios del mapa, validado sin arrancar |
| 0003 | Bus tipado y contrato v1 versionado | Implementada (`TelemetryBus`, `TelemetryV1`, puerto 5010) |
| 0004 | Pipeline no destructivo con bitácora cruda y banderas | Implementada (Etapas 1 y 3) |
| 0005 | Estrategia del mapa offline | Parcial: sidecar actual sin Docker (decisión del usuario para la PoC); teselas raster y mapa embebido pendientes |
| 0006 | Instalador por usuario + ZIP | Implementada (Etapa 6) |
| 0007 | `ProcessSupervisor` con Job Objects y puertos dinámicos | Implementada |
| 0008 | Configuración con esquema y perfiles | Implementada |
| 0009 | Alcance de Docker | Parcial: TileServer-GL y backend del mapa |
| 0010 | Licencia | **Pendiente**: decisión institucional y jurídica |
| 0011 | Backend de video | Parcial: buzón de último frame; libav/Qt Multimedia y render moderno pendientes |
| 0012 | Actitud nativa | Parcial: horizonte artificial nativo; el modelo 3D sigue en el visor Python |

## 5. Vistas (AS-IS de la rama)

### 5.1 Contexto

```mermaid
flowchart LR
    COH["Cohete<br/>(computador de vuelo)"] -->|radio, trama de 17 campos| RAD["Radio USB-serie"]
    RAD -->|COMx, 115200 8N1| APP["XAE_003_Telemetry<br/>(XAE_003_Telemetry.exe)"]
    CAM["4 cámaras"] -->|UDP 5600–5603<br/>MPEG-TS| APP
    OP["Operador"] <--> APP
    APP -->|sesiones y grabaciones| FS[("Disco<br/>%LOCALAPPDATA%\BUHO_CURRU")]
    AN["Analista"] -->|buho_data, Python| FS
    APP -->|TCP 127.0.0.1| VIS["Visores externos<br/>(XAE_003_Telemetry_Visor, mapa offline)"]
```

### 5.2 Contenedores (procesos)

```mermaid
flowchart TB
    subgraph PC["Equipo de operación (Windows)"]
        APP["XAE_003_Telemetry.exe (Qt 6.7.3)<br/>adquisición · sesión · interfaz · video"]
        FF["ffmpeg.exe ×4<br/>(uno por cámara)"]
        VIS["XAE_003_Telemetry_Visor.exe<br/>(Python congelado)"]
        MAP["Mapa offline<br/>python main.py + TileServer-GL (Node)"]
        DATA[("sessions · recordings · logs")]
    end
    APP -- "lanza y supervisa (Job Object)" --> FF
    APP -- "lanza y supervisa" --> VIS
    APP -- "lanza y supervisa" --> MAP
    FF -- "RGB 640×360 por stdout" --> APP
    APP -- "TCP 5000 (CSV)" --> VIS
    APP -- "TCP 5000 (CSV)" --> MAP
    APP -. "TCP 5010 (contrato v1)<br/>sin consumidor todavía" .-> X["clientes v1"]
    APP --> DATA
```

Los puertos TCP escuchan en 127.0.0.1 (`topic.bind`) con un máximo de 8 clientes. El mapa offline recibe puertos
libres del sistema para Flask y TileServer-GL. Los visores Python todavía leen el CSV del puerto 5000; el contrato
v1 (5010) está publicado y probado, sin consumidor en la aplicación (COD-04 parcial).

### 5.3 Desarrollo (bibliotecas)

```mermaid
flowchart BT
    CORE["buho_core<br/>(QtCore)"]
    STO["buho_storage"] --> CORE
    SER["buho_serial<br/>(SerialPort)"] --> CORE
    PUB["buho_publish<br/>(Network)"] --> CORE
    LOG["buho_logging"]
    PROC["buho_process"] --> LOG
    APPL["buho_app<br/>(Widgets, Charts, DataVis, OpenGL)"] --> STO
    APPL --> PROC
    APPL --> CORE
    EXE["XAE_003_Telemetry"] --> APPL
    EXE --> SER
    EXE --> PUB
    EXE --> LOG
    DATA["buho_data"] --> STO
```

`buho_app` no depende de `buho_serial` ni de `buho_publish`: las pruebas enlazan dobles en su lugar. Detalle en el
[SDD §1](SDD.md#1-bibliotecas-y-dependencias).

### 5.4 Procesos e hilos

Hilo de la interfaz, hilo de adquisición (puerto serie, validación, sesión, reproducción) y un hilo por cámara;
los consumidores reciben las muestras por conexiones encoladas y el video por un buzón de un frame por cámara.
Detalle en el [SDD §2](SDD.md#2-hilos). Medido: con la interfaz bloqueada 5 s, la memoria del video sube 4 MB
(R-129); con 1 h de datos reproducidos, ningún evento espera más de 16 ms (R-95).

### 5.5 Datos

| Elemento | Formato | Referencia |
|---|---|---|
| Trama de entrada | CSV de 17 campos por línea, ≤ 1.024 bytes | [ICD §2](../05-Communication/ICD.md#2-if-ser--trama-serie) |
| Sesión | `raw.log`, `samples.csv` (con `quality`), `manifest.json`, `events.jsonl` | [Diccionario §3.2](../04-Data/Data_Dictionary.md#32-sesión-v1-desde-la-etapa-3-dat-14-dat-15-dat-18), esquemas en `docs/04-Data/schemas` |
| Publicación | CSV (puerto 5000) y contrato v1 JSON por línea (5010) | [ICD §3 y §5](../05-Communication/ICD.md#5-contrato-v1) |
| Configuración | JSON por capas con esquema | [Configuración](../08-Deployment/Configuration.md) |

### 5.6 Despliegue

| Modalidad | Contenido | Estado |
|---|---|---|
| Instalador Windows (por usuario) y ZIP | Aplicación, DLL de Qt y MinGW, visor congelado, licencias y SBOM | ✅ generado y verificado en este equipo ([manual](../08-Deployment/Main_Executable.md)); sin firma Authenticode; sin publicar como release |
| Docker (desarrollo) | TileServer-GL y backend del mapa (waitress) | ⚠️ validado con `docker compose config`, sin arrancar ([Documento 14](../08-Deployment/Develop_Docker_Plan.md)) |

### 5.7 Seguridad

| Superficie | Control | Riesgo residual |
|---|---|---|
| TCP de telemetría | 127.0.0.1 por defecto, 8 clientes como máximo | Con `topic.bind` en otra dirección, sin autenticación (el modo LAN con token no existe) |
| UDP de video | 127.0.0.1 por defecto (`video.bind`), medido | Para cámaras en la red hay que abrir una interfaz: cualquier equipo de ella puede enviar video |
| Procesos externos | Supervisados, terminan con la aplicación (Job Object); ffmpeg y TileServer-GL de la configuración o de su carpeta antes que del `PATH` | Python del mapa se busca en el `PATH` si `map.python` está vacío |
| Instalación | Por usuario, sin elevación | Sin firma Authenticode |
| Dependencias | Bloqueos con hashes de los visores, SBOM | Sin `pip-audit` ni `trivy` |

Detalle en la [Auditoría de seguridad](../06-Security/Security_Audit.md) (AS-IS de la auditoría) y el
[registro de hallazgos](../01-Audit/Findings_Register.md#seguimiento-de-la-modernización).

## 6. Calidad medida

| Atributo | Medida | Referencia |
|---|---|---|
| Coste por muestra en adquisición | 11,9–14,2 µs | R-58, R-102 |
| Tiempo de cuadro (redibujado completo, offscreen) | p95 7,3–8,6 ms a 50 Hz | R-125 |
| Latencia serie → gráfica | p95 77–82 ms | R-126 |
| Memoria en 2 h a 50 Hz | +21,9 MB, 0 muestras perdidas | R-127 |
| Cobertura de líneas del núcleo | 97,1 % | R-104 |
| Pruebas | 362 casos C++ y 119 Python | R-146 |

## 7. Riesgos y pendientes

La lista viva está en [Deuda técnica y pendientes](../11-Roadmap/Technical_Debt.md). Los de mayor impacto:
licencia sin decidir (bloquea distribuir), validación con operadores y en el equipo real con GPU y cámaras,
reglas de calidad sin contrastar con datos de vuelo, y la CI de GitHub sin ejecutar.
