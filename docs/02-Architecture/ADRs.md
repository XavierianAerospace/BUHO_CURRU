# Architecture Decision Records (ADR)

Formato: Identificador · Título · Estado · Contexto · Problema · Alternativas · Decisión · Justificación · Consecuencias.
Estados: **Propuesto** (pendiente de aprobación) · Aceptado · Reemplazado · Rechazado. Desde la Etapa 7 cada ADR indica además su **implementación** en la rama `feature/modernizacion`; el resumen está en el [SAD §4](SAD.md#4-decisiones). Todas las ADR de este documento están en estado **Propuesto**. ADR-0001 y ADR-0003 están implementadas en parte en la rama `feature/modernizacion` (ver su línea **Implementación**); su aceptación formal queda para la revisión de esa rama.

---

## ADR-0001

**Título:** Monolito modular con núcleo hexagonal en lugar de microservicios
**Estado:** Propuesto
**Implementación (Etapa 7, 2026-12-02):** Implementada en la rama: `buho_core` con regla de dependencias comprobada en cada `ctest`.
**Contexto:** Un ejecutable Qt concentra adquisición, limpieza, persistencia, red, video y UI en el hilo GUI (ARQ-01/02). Hay procesos Python/Node satélite acoplados por puertos fijos.
**Problema:** Cómo modularizar para testear, desacoplar y no bloquear la GUI sin complicar el despliegue de un puesto único.
**Alternativas:** (a) mantener; (b) microservicios (adquisición, persistencia, mapa, video como servicios); (c) Clean Architecture completa; (d) monolito modular + hexagonal.
**Decisión:** (d) Bibliotecas CMake `buho_core` (QtCore), `buho_infra` (adaptadores), `buho_app` (GUI); puertos para fuente, repositorio, publicador, video, procesos y reloj; DI por constructor en `main.cpp`.
**Justificación:** Variaciones reales por puerto (serie/replay/simulador, libav/CLI, CSV/SQLite); un proceso minimiza latencia y simplifica la distribución (RAS-03/04). Microservicios añadirían red, orquestación y fallos parciales sin beneficio para un operador.
**Consecuencias:** + testabilidad y sustitución de tecnología; + elimina singletons. − Refactor incremental de 4–6 semanas (Etapa 2); − disciplina de dependencias (verificada en CI con un test de *include graph*).
**Implementación (Etapa 2, sin fusionar):** `buho_core` (QtCore), tres adaptadores en lugar de un `buho_infra` (`buho_storage`, `buho_serial`, `buho_publish`) y `buho_app`; DI por constructor en `main.cpp`; prueba `core_dependencies` en CTest. Diferencias con la decisión: en las pruebas el puerto serie se sustituye en el enlace (un doble con la misma interfaz), no con una interfaz abstracta; aún no hay puertos para video, procesos ni reloj.

## ADR-0002

**Título:** Un solo código para `main` (instalador Windows) y `develop` (Docker); diferencias solo en `packaging/`, `deployment/` y perfiles
**Estado:** Propuesto
**Implementación (Etapa 7, 2026-12-02):** Implementada para el ejecutable; Docker solo con los servicios del mapa, validado sin arrancar.
**Contexto:** El encargo exige que ambas ramas conserven la misma lógica; hoy difieren en funcionalidad y no hay Docker (GIT-02, DKR-01).
**Problema:** Evitar divergencia y que Docker se vuelva requisito del ejecutable.
**Alternativas:** ramas con contenido distinto; cherry-pick; un árbol con directorios por modalidad.
**Decisión:** Un árbol. `develop` = integración; `main` = releases por PR. Ambas modalidades se construyen en CI desde el mismo commit; el job de Windows corre sin Docker.
**Justificación:** Git no puede excluir de forma fiable directorios en merges; los perfiles de configuración cubren las diferencias de entorno.
**Consecuencias:** + merges triviales; − los archivos Docker existen también en `main` (inertes para su build).

## ADR-0003

**Título:** Bus interno tipado y contrato externo de telemetría v1 versionado
**Estado:** Propuesto
**Implementación (Etapa 7, 2026-12-02):** Implementada en la rama: `TelemetryBus` y contrato v1 (puerto 5010) con pruebas de contrato.
**Contexto:** Se publica un `QString` CSV que cada consumidor re-parsea; 4 parsers distintos; sin versión, secuencia ni heartbeat (COM-03, COD-04, REN-04).
**Problema:** Desacoplar productores/consumidores con un formato estable y verificable.
**Alternativas:** mantener CSV posicional; Protocol Buffers/gRPC; JSON Lines o WebSocket con JSON; MQTT.
**Decisión:** Internamente, `TelemetrySample` registrado como metatipo y distribuido por `TelemetryBus` (señales encoladas, colas acotadas). Externamente, JSON v1 (WebSocket o JSONL/TCP) en 127.0.0.1 con `v`, `session`, `seq`, `t_rx_*`, `mode`, `quality`, mensajes `hello`/`heartbeat`.
**Justificación:** JSON es legible y trivial en Python/JS; el volumen (~decenas de Hz) no justifica binario; MQTT añadiría un broker.
**Consecuencias:** + pruebas de contrato en ambos lenguajes; − los clientes actuales deben migrar (se mantiene un adaptador CSV legacy durante una versión).
**Implementación (Etapa 2, sin fusionar):** bus interno: `TelemetryBus` publica `SensorData` tipado y con precisión completa; las vistas y `DataTopic` se suscriben y ningún consumidor C++ reparsea el texto (REN-04). Contrato externo v1 (COM-03): JSON por línea sobre TCP en `topic.v1Port`, con esquema y pruebas de contrato en C++ y Python (ICD §5, con sus diferencias). TCP 5000 sigue con el CSV de la Etapa 1 hasta que los visores pasen a v1.

## ADR-0004

**Título:** Pipeline de datos no destructivo: bitácora cruda inmutable + banderas de calidad
**Estado:** Propuesto
**Implementación (Etapa 7, 2026-12-02):** Implementada en la rama (Etapas 1 y 3).
**Contexto:** La limpieza actual imputa, fabrica valores y congela tendencias (DAT-01…06, medido); no hay copia cruda (DAT-07).
**Problema:** Conservar la limpieza como capacidad sin destruir información.
**Alternativas:** ajustar umbrales del 3σ; filtro de Kalman en tiempo real sobre datos persistidos; capas raw/parsed/validated/derived con banderas.
**Decisión:** Capas 0–3; persistir capa 0 (bytes + tiempos + seq) y capa 2 (valor original + banderas + motivo); filtros (Hampel, límites de tasa, ángulos circulares) solo marcan o alimentan la visualización.
**Justificación:** Requisito explícito de conservar originales y reproducibilidad; permite reprocesar con nuevas reglas.
**Consecuencias:** + trazabilidad y reproceso; − ~2× espacio en disco por sesión (orden de MB/h, despreciable).
**Implementación (Etapas 1 y 3, sin fusionar):** capas 0 y 2 persistidas (`raw.log`, `samples.csv` con columna `quality` de motivos), reglas configurables en la sección `quality` (rango, tasa, Hampel con ventana 21 y k = 4, sin fix), `manifest.json` con las reglas y su SHA-256, `events.jsonl`, reproceso determinista verificado por prueba (`buho_data reprocess`), conversor de formatos anteriores, exportación al CSV de 17 columnas y esquemas publicados en `docs/04-Data/schemas`. Diferencias: estado `open`/`closed` en el manifiesto en lugar de carpeta `.partial`; sin Parquet (dependencia nueva, pendiente de autorización); los valores por defecto de las reglas siguen pendientes de validar con datos reales.

## ADR-0005

**Título:** Estrategia del mapa offline
**Estado:** Propuesto (requiere PoC en Etapa 2)
**Implementación:** El visor muestra Cesium y la aplicación supervisa el servidor local. El servidor lee MBTiles raster directamente y admite MBTiles vectoriales con TileServer-GL. El paquete con visor incluye Python y Waitress. La generación regional de teselas en CI sigue pendiente.
**Contexto:** El mapa Cesium funciona manualmente con Flask + pywebview + TileServer-GL (Node) + MBTiles vectorial planetario (~70 GB). La app lanza otro visor (Leaflet online) (ARQ-03, DEP-01).
**Problema:** Integrar el mapa offline en el ejecutable sin exigir Python/Node/70 GB al usuario.
**Alternativas:** (a) empaquetar Python + Node + TileServer-GL + MBTiles vectorial; (b) sidecar Python supervisado con teselas raster pre-renderizadas; (c) Cesium embebido en `QWebEngineView` con teselas raster servidas por la propia app; (d) QtLocation nativo.
**Decisión:** Transición (b) → (c). Pre-renderizar con TileServer-GL **en Docker/CI** un MBTiles **raster** del área de operación (p. ej. Colombia z0–14) y servirlo: primero con el sidecar (reutilizando `backend/mbtiles_server.py`), luego desde C++. (a) se descarta.
**Justificación:** Node con módulos nativos de renderizado es frágil de distribuir; un MBTiles raster regional es órdenes de magnitud menor que el planetario vectorial (tamaño exacto a medir en la PoC).
**Consecuencias:** + elimina Node del runtime; − proceso de generación de teselas en el pipeline; − si se requiere cobertura global se necesitará más espacio.
**Decisión del equipo (2026-12-05):** el mapa 3D va **dentro del visor FRECCIA_XAE**, en 2/3 de su ventana, con el ángulo de ataque en el tercio restante; el mapa 2D (Leaflet) sale de la aplicación y las cámaras quedan en «Trayectoria 3D y cámaras». Implementado: el visor muestra la página Cesium en un `QWebEngineView` y le envía la telemetría; la aplicación arranca el sidecar con `--headless` (sin pywebview) en puertos libres y le pasa su dirección (`BUHO_MAP_URL`), o usa `map.url` (Test_Results R-172). Sigue pendiente la fase de teselas raster.
**Implementación (Etapa 2, sin fusionar):** para la PoC el usuario eligió (2026-11-22) el sidecar actual sin Docker. La app lanza y supervisa `Source_Files/PyWindow/main.py` (Flask + pywebview + TileServer-GL con el MBTiles vectorial), con la telemetría real y puertos dinámicos. Probado con `--headless` (Test_Results R-73). La fase de teselas raster y el mapa embebido no se han iniciado; la decisión final sigue en estado Propuesto.

## ADR-0006

**Título:** Distribución de `main`: instalador por usuario + ZIP portable (no ejecutable de archivo único)
**Estado:** Propuesto
**Implementación (Etapa 7, 2026-12-02):** Implementada en la rama (Etapa 6).
**Contexto:** No existe empaquetado (BLD-01). El despliegue `windeployqt` funciona con `PATH` limpio (69 MB, medido).
**Alternativas:** archivo único (autoextraíble o *bundler*); carpeta portable; instalador; instalador + servicios.
**Decisión:** CMake `install` + `qt_generate_deploy_app_script` + CPack con generadores **INNOSETUP** (disponible en CMake 3.30.5 instalado) y **ZIP**; instalación por usuario sin elevación; sidecars incluidos como carpetas *onedir*.
**Justificación:** El archivo único extrae a temporales (falsos positivos de antivirus, arranque lento, pérdida de datos como en DAT-12) y complica el cumplimiento LGPL (DLL reemplazables).
**Consecuencias:** + actualizaciones y desinstalación limpias; − el usuario ve una carpeta con DLL (irrelevante para la operación).

## ADR-0007

**Título:** `ProcessSupervisor` con Job Objects y puertos dinámicos para procesos externos
**Estado:** Propuesto
**Implementación (Etapa 7, 2026-12-02):** Implementada en la rama (Etapa 2).
**Contexto:** `QProcess` sin padre ni parada (COM-10); `ffmpeg`/`node` posiblemente huérfanos (COM-07/12, hipótesis).
**Decisión:** Supervisor en `buho_infra`: arranque bajo demanda, *health check* (puerto/heartbeat), reinicio con *backoff*, logs a archivo, `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` en Windows (procesos hijos mueren con la app incluso si esta falla), puertos asignados por el SO y pasados por argumento.
**Consecuencias:** + 0 procesos residuales (criterio verificable); − código específico de Windows aislado tras una interfaz.
**Implementación (Etapa 2, sin fusionar):** `ProcessSupervisor` (biblioteca `buho_process`): arranque sin bloquear, reinicio con espera creciente, parada con gracia y muerte del árbol, registro en `<datos>/logs`. La aplicación entra en un Job Object con `KILL_ON_JOB_CLOSE` y cada proceso supervisado en el suyo, con una búsqueda adicional por proceso padre para los hijos que escapan del Job Object (medido con el Python de Microsoft Store). Puertos dinámicos para los servidores del mapa, por variables de entorno. Sin *health check* por puerto: la salud es que el proceso siga vivo.

## ADR-0008

**Título:** Configuración centralizada con esquema y perfiles
**Estado:** Propuesto
**Implementación (Etapa 7, 2026-12-02):** Implementada en la rama (Etapa 2).
**Contexto:** Puertos, rutas, umbrales y timeouts dispersos y compilados (COD-07, COM-09, DAT-17).
**Decisión:** `config/defaults.json` (+ JSON Schema) → perfil (`desktop`/`docker`) → archivo de usuario (`%APPDATA%\BUHO_CURRU\config.json`) → variables `BUHO_*` → argumentos CLI. Rutas de datos con `QStandardPaths`. El mismo archivo lo leen C++ y Python.
**Consecuencias:** + documentación generada desde la configuración (evita DOC-02); − migración de constantes.
**Implementación (Etapa 2, sin fusionar):** `AppConfig` (`src/core/config`). Capas: `config/defaults.json` compilado en el núcleo, perfil, `%APPDATA%\BUHO_CURRU\config.json` (o `BUHO_CONFIG`), variables `BUHO_*` y `--set clave=valor`. Esquema en `config/config.schema.json`, con una prueba que exige que coincida con los valores por defecto y con las validaciones del código. Los visores Python leen el mismo archivo. Diferencias: el mecanismo de perfiles existe, pero no se publica ninguno todavía, y la documentación aún no se genera desde la configuración.

## ADR-0009

**Título:** Alcance de Docker en `develop`
**Estado:** Propuesto
**Implementación (Etapa 7, 2026-12-02):** Parcial: TileServer-GL y backend del mapa en `deployment/docker`, sin arrancar.
**Contexto:** No hay Docker (DKR-01). La GUI es una app Qt de escritorio para Windows; el paso de puertos serie USB a contenedores no es nativo en Docker Desktop para Windows.
**Decisión:** Docker para: servicios de mapa (tileserver, map-web), generación de teselas, simulador de telemetría, *bridge* headless (Linux con `--device`), imagen de build/pruebas para CI. **La GUI del operador no se dockeriza.**
**Justificación:** Valor real (reproducibilidad de servicios y CI) sin forzar X11/WSLg ni passthrough USB al operador.
**Consecuencias:** + entorno reproducible para desarrollo y CI; − dos guías de ejecución (nativa y compose), compartiendo configuración.

## ADR-0010

**Título:** Licencia del proyecto
**Estado:** Aceptado por el equipo (2026-12-03) — **validación jurídica pendiente**
**Implementación (2026-12-03):** `LICENSE` (texto de la GPLv3) en la raíz y como `LICENSE.txt` en el paquete, página de licencia en el instalador, SBOM con `GPL-3.0-or-later` y el titular, `THIRD_PARTY_NOTICES.md` y atribución del mapa visible (`test_license.py`, `test_cesium_render.py`).
**Contexto:** Sin `LICENSE`; dependencias GPLv3 (Qt Charts, Qt Data Visualization, PyQt6) (SEG-02).
**Alternativas:** GPLv3; licencias comerciales de Qt/PyQt; sustituir módulos (QCustomPlot es GPL/comercial; PySide6 LGPL sustituye a PyQt6; Qt Graphs también requiere verificar licencia).
**Decisión:** GPL-3.0-or-later para el proyecto, titular «Semillero XavierianAerospace», con `THIRD_PARTY_NOTICES.md` y SBOM en cada paquete. PyQt6 (GPL-3.0) es compatible con esta licencia, así que el cambio a PySide6 deja de ser necesario por licencia (no se hizo).
**Consecuencias:** + distribución sin costo de licencias; − quien reciba un binario tiene derecho al código fuente correspondiente (el commit va en el SBOM), y las obras derivadas que se distribuyan también son GPL.

## ADR-0011

**Título:** Backend de video
**Estado:** Propuesto (PoC en Etapa 5). En la Etapa 5 se implementó el buzón de último frame (`FrameMailbox`) sobre el backend CLI actual y la textura se sube solo con frame nuevo ([Test_Results R-129, R-130](../09-Testing/Test_Results.md#8-etapa-5--optimización-2026-12-02)). Siguen sin hacer la interfaz `IVideoSource`, la evaluación de libav en proceso y de Qt Multimedia (instalado) y el render sin OpenGL inmediato
**Implementación (Etapa 7, 2026-12-02):** Parcial (ver el estado de arriba).
**Contexto:** Dos backends (libav en proceso / `ffmpeg.exe` CLI); el build actual usa CLI; frames sin contrapresión (REN-05); OpenGL inmediato.
**Alternativas:** libav en proceso con `AVIOInterruptCB`; CLI supervisado; Qt Multimedia (backend FFmpeg de Qt 6) con `QVideoSink`.
**Decisión propuesta:** Interfaz `IVideoSource` con libav como principal (FFmpeg LGPL compilado sin GPL) y CLI como respaldo; buzón de último frame; render con `QOpenGLWidget` moderno o `QVideoWidget`. Evaluar Qt Multimedia en la PoC (latencia con `udp://`).
**Consecuencias:** + memoria acotada, cierre limpio; − compilar/obtener FFmpeg LGPL para la distribución.

## ADR-0013

**Título:** Modo vuelo deducido en la estación, no en el firmware
**Estado:** Aceptado (2026-12-26), a petición del equipo
**Contexto:** El firmware envía mediciones, no fases. Durante un lanzamiento hacen falta fase, apogeo, alarmas y última posición.
**Alternativas:** esperar a que la aviónica envíe la fase; un programa aparte; calcularla en cada vista.
**Decisión:** `FlightTracker` (núcleo, sin interfaz) deduce las fases de `AltDiff`, GPS y hora de recepción; `FlightMonitor` lo une a avisos, voz, eventos y contrato v1. El informe, el KML y la comparación pasan el archivo por el mismo código, así que coinciden con lo visto en vivo. La voz usa SAPI y el código QR es propio: sin dependencias nuevas. La estimación de caída no lleva modelo aerodinámico y lo dice.
**Consecuencias:** + funciona con el firmware actual; − depende de que `AltDiff` sea altura en metros (referencia por confirmar) y no sirve para decisiones de seguridad.

## ADR-0012

**Título:** Vista de actitud y modelo 3D nativos
**Estado:** Propuesto (PoC en Etapa 4)
**Implementación (Etapa 7, 2026-12-02):** Parcial: horizonte artificial nativo (Etapa 4); el modelo 3D sigue en el visor Python.
**Contexto:** La actitud se muestra en el visor Python con el orden de Euler invertido (COD-02); Qt 3D está enlazado sin uso (ARQ-09).
**Alternativas:** mantener pyqtgraph en sidecar; Qt 3D; Qt Quick 3D en `QQuickWidget`; render 2D (horizonte artificial) + 3D simple.
**Decisión propuesta:** Módulo Actitud en C++: horizonte artificial (QPainter) + modelo con Qt Quick 3D (convertir STL a un formato soportado en build), matrices ZYX probadas contra referencia.
**Consecuencias:** + elimina PyQt6/pyqtgraph del runtime; − la PoC debe validar el rendimiento junto a 4 videos.
