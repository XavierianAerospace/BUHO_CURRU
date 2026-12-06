# Documento 1 — Informe ejecutivo

**Proyecto:** XAE_003_Telemetry, aplicación 003 del Semillero XavierianAerospace (XAE); repositorio BUHO_CURRU (binario `XAE_003_Telemetry`, antes `BUHO_CURRU_XAE_003` y `GUI_FRECCIA`; visor `XAE_003_Telemetry_Visor`, antes `FRECCIA_XAE`) — estación de tierra de telemetría para cohete/vehículo de XavierianAerospace.
**Alcance:** ramas `develop` y `main` (remota y local), todo el árbol versionado, historial Git.
**Fecha de la línea base:** 2026-11-20. **Estado:** Momento A (auditoría y diseño) completado. Momento B: dirección aprobada el 2026-11-21; **Etapas 0, 1, 2 y 3 ejecutadas en la rama `feature/modernizacion`** (la 2 y la 3, con pendientes de hardware, de datos reales y de validación con el equipo), sin fusionar en `develop` ni en `main` (ver §5 y [Test_Results §3–§6](../09-Testing/Test_Results.md)).

| Rama | Commit auditado | Nota |
|---|---|---|
| `develop` / `origin/develop` | `5b9843f` "Correcciones finales Pre Verificacion" | Rama más completa. |
| `origin/main` | `2cceb50` "Merge pull request #14 …" | 23 commits detrás de `develop`; **sin el subsistema de video (4 cámaras)**. |
| `main` (local, no publicado) | `c5bd8d1` merge del 2026-11-20 | Árbol **idéntico** a `develop`; no está en GitHub. |

## 1. Qué es el sistema hoy (AS-IS)

Una **aplicación de escritorio Qt 6 / C++17 monolítica** (`GUI_FRECCIA.exe` en la auditoría) que:

1. lee tramas CSV ASCII por **puerto serie** (115200 8N1),
2. las limpia con un filtro estadístico y las guarda en **CSV** (cuatro formatos distintos),
3. las grafica en **10 gráficas 2D** (Qt Charts) y una **trayectoria 3D** (Qt Data Visualization),
4. recibe **4 cámaras H.264 por UDP 5600–5603** vía FFmpeg (en el build actual, procesos `ffmpeg.exe` hijos),
5. re-publica la telemetría limpia por **TCP 5000** (en todas las interfaces) a procesos Python,

más **procesos satélite Python/Node.js** que no forman parte del build:

- `Source_Py/client_viewer.py` → `FRECCIA_XAE.exe` (PyInstaller): mapa Leaflet **online** + modelo 3D STL de actitud. **Es el único que lanza la app C++.**
- `Source_Files/PyWindow/main.py`: mapa 3D **offline** Cesium (Flask 5001 + pywebview) alimentado por **TileServer-GL (Node.js, 8080)** y un MBTiles planetario (~70 GB). **No está integrado**: se arranca a mano.

Arquitectura real: **monolito no modular + procesos independientes acoplados por puertos fijos y rutas relativas**, con *pub/sub* improvisado sobre señales Qt y TCP. No hay capas, ni contratos versionados, ni pruebas, ni CI, ni empaquetado, ni Docker.

## 2. Hallazgos principales

105 hallazgos registrados ([registro completo](../01-Audit/Findings_Register.md)): **3 CRÍTICOS, 32 ALTOS, 47 MEDIOS, 19 BAJOS, 4 INFORMATIVOS**. Los más graves están **medidos** con un arnés que ejecuta el código de producción sin modificar:

| # | Hallazgo | Evidencia |
|---|---|---|
| 1 | **El filtro de limpieza borra el ascenso.** El 3σ con imputación por la media y realimentación congela cualquier tendencia sostenida: con +3 m/muestra solo **1 de 120** muestras pasa; la altitud "limpia" queda ≈ 0 m (DAT-01, CRÍTICO). | Prueba E1/E1b |
| 2 | **El archivo de sesión destruye la posición.** Lat/lon se guardan con 3 decimales (~111 m) en el único formato que la app puede reproducir (DAT-02, CRÍTICO). | Prueba E5 |
| 3 | **Al cerrar la app se pierde la cola de la sesión.** El stream nunca se cierra; una sesión corta queda en **0 bytes** (DAT-03, CRÍTICO). | Prueba `exit-test` |
| 4 | Datos fabricados sin marca: lat/lon inválidos → 0,0 (Null Island), servo 0° → 90°, yaw 2° → 309,98° (DAT-04/05/06). | E2, E3, E4 |
| 5 | El visor Python lanzado por la app corrompe registros cuando una línea TCP llega partida (`lat = 34567.0`) y no se reconecta (COM-01/02). | E8 con sockets reales |
| 6 | La vista de actitud compone las rotaciones en orden inverso: con yaw = 90°, el pitch se ve como roll (COD-02). | Fuente de pyqtgraph + cálculo |
| 7 | La UI muestra indicadores inventados ("Conexión: Estable: 3", calidad de cámara con `rand()`) y oculta los fallos en la consola (UI-01/02). | Código + navegador |
| 8 | Persistencia síncrona en el hilo GUI: **7,4–8,4 ms por muestra** (REN-01). | P1/P1b |
| 9 | Telemetría publicada en `0.0.0.0:5000` sin autenticación; licencias de terceros sin resolver para distribuir (SEG-01/02). | Código |
| 10 | **No existe Docker en ninguna rama ni en el historial** (DKR-01); 2.200 artefactos de build versionados; `main` y `develop` divergentes (GIT-01/02). | Git |

**Puntos positivos verificados:** ambas ramas compilan desde cero sin errores ni warnings por defecto (26 s / 16 s, Qt 6.7.3 + MinGW 11.2); el paquete generado con `windeployqt` (69 MB) arranca con `PATH` limpio; el servidor Flask del mapa resiste *path traversal*; el parser de `PyWindow/main.py` sí reensambla líneas correctamente; la app no necesita privilegios de administrador.

## 3. Arquitectura recomendada (TO-BE)

**Monolito modular con núcleo hexagonal** (puertos y adaptadores), **bus de eventos interno tipado** y **sidecars supervisados solo donde aporten** — no microservicios ([Doc 11](../02-Architecture/Target_Architecture.md)).

- `buho_core` (C++/QtCore, sin GUI): modelo `TelemetrySample` con bandera de calidad, parser versionado, validación por reglas configurables, sesión con bitácora cruda inmutable + manifiesto.
- Adaptadores: serie (hilo propio), escritor de sesión asíncrono, publicador local versionado (127.0.0.1 por defecto), video FFmpeg con contrapresión, `ProcessSupervisor` con Job Objects.
- GUI: un único *shell* `QMainWindow` con módulos (Operación, Cámaras, Trayectoria, Actitud, Mapa, Sesiones, Configuración, Diagnóstico) y un design system.
- **Un solo código fuente para ambas modalidades.** `main` (instalador de Windows) y `develop` (Docker) difieren solo en `packaging/windows` y `deployment/docker`, nunca en lógica ([ADR-0002](../02-Architecture/ADRs.md#adr-0002)).
- Docker se usa donde aporta valor real: servicios de mapa, simulador, *bridge* headless en Linux y CI. **La GUI de operador no se dockeriza** (ver [Doc 14](../08-Deployment/Develop_Docker_Plan.md)).

## 4. Plan de trabajo

| Etapa | Objetivo | Esfuerzo estimado* |
|---|---|---|
| 0 Línea base | Tag, `.gitignore`, red de pruebas de caracterización, CI de build | 1–1,5 semanas |
| 1 Críticos | DAT-01…12, COM-01/02, SEG-01, UI-01/03/04, REN-01 | 2–3 semanas |
| 2 Arquitectura | `buho_core`, bus, config única, supervisor, shell | 4–6 semanas |
| 3 Datos | Bitácora cruda, esquema v1, banderas, reproducción | 2–3 semanas |
| 4 Interfaz | Design system, módulos, accesibilidad | 3–4 semanas |
| 5 Optimización | Gráficas, video, mapa | 1–2 semanas |
| 6 Distribución | Instalador, Docker, pruebas en equipo limpio | 2–3 semanas |
| 7 Documentación | SAD, SDD, ICD v1, manuales | continua + 1 semana |

\* Estimaciones para 1–2 desarrolladores, **no mediciones**. Detalle en [Doc 12](../11-Roadmap/Modernization_Plan.md).

## 5. Decisiones que requieren aprobación antes del Momento B

1. **Dirección arquitectónica** (monolito modular hexagonal) y regla de *un solo código* para `main`/`develop`.
2. **Mapa:** mantener Cesium como *sidecar* supervisado (transitorio) y migrar a teselas raster pre-renderizadas del área de operación servidas sin Node.js ([ADR-0005](../02-Architecture/ADRs.md#adr-0005)).
3. **Licencia del proyecto** (recomendado GPLv3 por las dependencias Qt Charts/Data Visualization/PyQt6) o licencias comerciales.
4. **Ramas:** publicar el merge local de `main` vía PR (o descartarlo) y crear el tag `baseline-2026-11` — no se ha hecho *push* ni modificado ninguna rama.
5. Autorización para retirar del índice Git `build/` y archivos de IDE (`git rm --cached`, sin borrar archivos locales).

**Estado al 2026-11-21:**

| Decisión | Estado |
|---|---|
| 1. Dirección arquitectónica | Aprobada. La modernización avanza en `feature/modernizacion` y no se fusiona hasta revisarla completa |
| 2. Estrategia del mapa | Para la PoC de la Etapa 2, el usuario eligió el sidecar actual sin Docker (2026-11-22). La estrategia final de ADR-0005 (teselas raster y mapa embebido) sigue pendiente |
| 3. Licencia | Decidida (2026-12-03): GPL-3.0-or-later, titular Semillero XavierianAerospace (ADR-0010). Falta la validación jurídica |
| 4. Ramas | Tags de línea base creados en local, sin publicar. El PR de sincronización de `main` queda aplazado: no tocar las ramas principales |
| 5. Retirar artefactos del índice | Hecho en la rama (2.216 archivos; siguen en disco) |
| 6. Exportación a Parquet (Etapa 3) | Pendiente: necesita una dependencia nueva (pyarrow o Apache Arrow) y descargarla. Sin autorización no se añadió; la exportación CSV de 17 columnas sí está |
| 7. Ventana principal por defecto (Etapa 4) | Pendiente: la ventana por módulos está hecha y probada offscreen, pero sigue opcional (`ui.shell`) hasta probarla con los operadores. Decidir si pasa a ser la predeterminada tras esas sesiones |
| 8. Numeración y nombre (Etapa 6) | Decididos (2026-12-03): versión 2.0.0 (la segunda de la aplicación) y ejecutable `BUHO_CURRU_XAE_003.exe` (BUHO_CURRU + XAE, el decodificador, + 003, tercera aplicación del Semillero). **Después** (2026-12-06): la aplicación se llama `XAE_003_Telemetry` (aplicación 003 de XAE) y el visor `XAE_003_Telemetry_Visor`; la carpeta de datos sigue siendo `BUHO_CURRU` |

## 6. Limitaciones de esta auditoría

- No se probó con el hardware real (computador de vuelo, radio, cámaras): el formato de trama y las convenciones de ejes se infieren del código y del simulador.
- No se ejecutó la GUI interactiva ni TileServer-GL (requiere el MBTiles de ~70 GB, no presente en el repo).
- Las mediciones de rendimiento son de una sola máquina Windows 11 (build Release MinGW); las de E/S incluyen el efecto del antivirus en tiempo real.
- Las conclusiones de licenciamiento requieren validación jurídica.
