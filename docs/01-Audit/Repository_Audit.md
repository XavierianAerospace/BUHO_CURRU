# Documento 2 — Inventario técnico y auditoría del repositorio (Fase I)

## 1. Estado de Git

### 1.1 Referencias auditadas

| Ref | Commit | Fecha | Comentario |
|---|---|---|---|
| `develop` = `origin/develop` | `5b9843f078ff…` | 2026-07-20 | Rama de trabajo; 71 commits. |
| `origin/main` (= `origin/HEAD`) | `2cceb50f6c4f…` | 2026-07-20 | 49 commits; merge del PR #14 (mapa Cesium). |
| `main` local | `c5bd8d1cb345…` | 2026-11-20 | Merge local de `origin/main` sobre `develop` — **24 commits por delante de `origin/main`, no publicado**. |
| Merge-base `develop`/`origin/main` | `b723d07` "Mapa 3D Local" | 2026-07-20 | |

- Sin tags ni releases. Sin CI (`.github/` inexistente). Sin `.gitignore` raíz (solo `Others/.idea/.gitignore`).
- Remoto verificado con `git ls-remote`: `develop → 5b9843f`, `main → 2cceb50`.
- Identidades de autor: dos identidades humanas (51 y 21 commits) y `google-labs-jules[bot]` (1). Varias ramas de feature fueron generadas por el asistente Jules (nombres `jules-…`, `feature/…-<id>`).
- Historial desde 2025-07-08; el repositorio proviene de `XaverianAerospace/Freccia_Proyect` (merge `2adc8ea`).

### 1.2 Divergencia entre ramas

| Conjunto | Commits |
|---|---|
| En `origin/main` y no en `develop` | 1 (`2cceb50`, merge del PR #14) |
| En `develop` y no en `origin/main` | 23 |
| En `main` local y no en `develop` | 2 (`2cceb50`, `c5bd8d1`) — sin cambios de contenido |
| `git diff develop main` | **vacío** |

Diferencias de **contenido** `origin/main` → `develop` (excluyendo `build/`): 19 archivos, +1.577/−1.283.

| Archivo | Cambio | Naturaleza |
|---|---|---|
| `Header_Files/{CameraWidget,VideoDecoder,VideoManager,VideoSubsystem}.h`, `Source_Files/{…}.cpp` | Añadidos en `develop` | **Funcional**: subsistema de 4 cámaras. |
| `Graph3DWindow.{h,cpp}` | Reescritos | `origin/main` tiene gráfica 2D "Datos Generales" + scatter 3D; `develop` sustituye la 2D por cámaras con modo PiP. |
| `CMakeLists.txt` | +OpenGLWidgets, OpenGL, FFmpeg | Funcional/infra. |
| `SensorManager.cpp` | Ruta raw `../data/raw_data.csv` → `../Source_Py/raw_telemetry.csv` + nuevo `processed_telemetry.csv` | Funcional (datos). |
| `Source_Py/client_viewer.py` | +4 placeholders de cámara, +CSV propios | Funcional. |
| `Instrucciones.txt` | +comandos ffmpeg por puerto | Documentación. |
| `main.cpp` | +include | Trivial. |
| `CMakeLists.txt.user`, `.qtcreator/…`, `tileserver-gl.log`, `.pyc` | Cambian | **Ruido** (no deberían versionarse). |

**Conclusión:** la diferencia entre ramas **no es de infraestructura** (no hay Docker en ninguna) sino de **funcionalidad**: `origin/main` es una versión anterior. La premisa "main = ejecutable, develop = Docker" no se refleja en el repositorio (DKR-01, GIT-02). Detalle y estrategia en [Doc 10](Branch_Comparison_and_Strategy.md).

### 1.3 Historia funcional (resumen)

| Periodo | Hito | Commits/PR |
|---|---|---|
| 2025-07 → 2025-10 | Gráficas 2D/3D, puerto/baud configurable, CSV, "ver antiguos", tercera pantalla (actitud + mapa Python) | `a31a31e` … `bedcaa9` |
| 2026-05-12 | Refactor a *publisher-subscriber* (`DataTopic`) + servidor TCP 5000 | PR #9 |
| 2026-05-18 | Limpieza estadística (3σ), mejoras 2D (paneo, alertas) | PR #11, #12, #13 |
| 2026-05-19 | Barra superior unificada, `WindowManager` | PR #15 |
| 2026-05-19 → 07-20 | Mapa Cesium offline (pywebview + Flask + TileServer-GL) | PR #14 (→main), PR #24 (→develop) |
| 2026-05-20 → 06-08 | Video: 2 → 4 cámaras, FFmpeg/OpenGL, PiP, logging | PR #17, #18, #22, #23 |
| 2026-07-20 | "Correcciones finales Pre Verificacion" | `5b9843f` |

Observación: el commit `114b093` "Eliminar artefactos de build del repo y agregarlos a .gitignore" **añadió** artefactos y no creó `.gitignore` (GIT-01).

## 2. Inventario de tecnologías

| Capa | Tecnología | Versión observada | Dónde | Uso real |
|---|---|---|---|---|
| Lenguaje principal | C++17 (CMake `qt_standard_project_setup`) | — | `Source_Files`, `Header_Files` | App principal |
| Framework GUI | Qt 6 Widgets, Charts, Data Visualization, SerialPort, Network, OpenGLWidgets | 6.7.3 (kits MinGW 11.2 y llvm-mingw 17) | `CMakeLists.txt` | Sí |
| Qt 3D (6 módulos) | 3DCore/Extras/Render/Input/Logic/Animation | 6.7.3 | `CMakeLists.txt` | **No** (solo enlazado) |
| Video | FFmpeg (libav* si `HAS_FFMPEG`; si no, `ffmpeg.exe` por `QProcess`) | ffmpeg 8.1.1 en la máquina auditada | `VideoManager.cpp` | Modo CLI en los builds versionados (FFmpeg no encontrado en CMakeCache) |
| Build | CMake ≥ 3.16, Ninja, Qt Creator | CMake 3.30.5 (Qt Tools) | raíz | Sí |
| Python (visor heredado) | PyQt6 + QtWebEngine, pyqtgraph.opengl, numpy, trimesh / numpy-stl, Leaflet 1.9.4 | Python 3.13 (pyc) | `Source_Py/client_viewer.py` | Lanzado por C++ como `FRECCIA_XAE.exe` |
| Python (mapa offline) | Flask 3.x, pywebview 6.x, CesiumJS 1.141.0 | — | `Source_Files/PyWindow` | Manual |
| Node.js | TileServer-GL (global npm) | v5.6.0 en el log versionado de `main` | `PyWindow/main.py` | Manual |
| Empaquetado Python | PyInstaller (2 `.spec`) | — | `Source_Py/*.spec` | Manual |
| Datos | CSV (6 formatos), MBTiles (SQLite) | — | `../data`, `../Source_Py`, `maps/` | Sí |
| Simulación | pyserial (`Others/simulador_serial.py`), socket (`mock_telemetry.py`), `verify_topic.py` | — | — | Manual |
| Prototipos | PySide2 (`ventana_extra.py`), PyVista (`client_viewer2.py`), pyglet (`stl_rotator_pyglet.py`), QML MapViewer (ejemplo de Qt) | — | — | No usados |

## 3. Puntos de entrada

| Punto de entrada | Tipo | Lanzado por | Evidencia |
|---|---|---|---|
| `Source_Files/main.cpp` → `GUI_FRECCIA.exe` | Ejecutable Qt (subsistema WIN32) | Usuario | `CMakeLists.txt:74,136-140` |
| `Source_Py/client_viewer.py` → `Source_Py/dist/FRECCIA_XAE.exe` | Proceso PyQt6 | `InicioWindow.cpp:41` (si se marca "Graficas Map") | `FRECCIA_XAE.spec` |
| `Source_Files/PyWindow/main.py` (`--headless`) | Proceso Python (Flask + pywebview + TileServer-GL) | Manual (`python main.py`) | `README_MAPA.md` |
| `Source_Files/PyWindow/client_viewer.py` | Visor de actitud sin mapa | Manual | — |
| `Others/simulador_serial.py` | Simulador de trama serie (COM5, 5 Hz) | Manual | — |
| `Source_Files/PyWindow/mock_telemetry.py` | Servidor TCP falso en 5000 | Manual (incompatible con la app activa) | — |
| `verify_topic.py` | Cliente de diagnóstico TCP 5000 | Manual | — |
| `src/main.cpp` | Prototipo GPS "Atenea" | Ninguno (no está en CMake) | — |
| `build.sh` | Script de build Linux | Manual | — |
| `start_tileserver.bat`, `run_pywindow.sh` | Scripts auxiliares | Manual | — |

## 4. Clasificación de archivos

Totales: **2.718** archivos versionados en `develop` (2.662 en `origin/main`). **2.200 (81 %) bajo `build/`**; 438 en `Source_Files/PyWindow` (392 son el bundle de Cesium).

Leyenda: **E** esencial · **O** opcional · **D** duplicado · **Ob** obsoleto · **SR** sin referencias · **NU** no utilizado · **X** experimental · **T** temporal · **G** generado · **IDE** configuración de IDE.

### 4.1 C++ (compilado en `GUI_FRECCIA`)

| Archivo | Líneas | Responsabilidad | Clase |
|---|---:|---|---|
| `Source_Files/main.cpp` | 35 | Arranque, creación de `SensorManager` y ventanas | E |
| `Source_Files/widget.cpp` + `Header_Files/widget.h` | 760 + 241 | Ventana 2D (10 gráficas, servos, estado, diálogo serie, cronómetro) + `HoverChartView` | E (refactorizar) |
| `Source_Files/Graph3DWindow.cpp` + `.h` | 315 + 156 | Ventana 4 cámaras + scatter 3D + `PiPContainer` | E |
| `Source_Files/InicioWindow.cpp` + `.h` | 161 + 37 | Lanzador (checkbox 2D/3D/Py) | E (rediseñar) |
| `Source_Files/TopToolbar.cpp` + `.h` | 286 + 55 | Barra superior compartida, menú | E |
| `Source_Files/WindowManager.cpp` + `.h` | 135 + 91 | Singleton: grabación REC, sesión, modo archivo, registro de ventanas | E |
| `Source_Files/SensorManager.cpp` + `.h` | 176 + 53 | Parseo serie, limpieza, persistencia, publicación, carga CSV | E |
| `Source_Files/SerialReader.cpp` + `.h` | 44 + 30 | `QSerialPort` + ensamblado de líneas | E |
| `Source_Files/data/DataCleaner.cpp` + `.h` | 175 + 40 | Validación, corrección, 3σ, sesión CSV | E (rediseñar) |
| `Source_Files/data/FileHelper.cpp` + `.h` | 205 + 57 | Escritura CSV raw/clean/error/REC/sesión | E (rediseñar) |
| `Source_Files/data/DataTopic.cpp` + `.h` | 58 + 32 | Singleton pub/sub + servidor TCP 5000 | E |
| `Header_Files/data/SensorData.h` | 77 | Modelo + serialización CSV | E |
| `Header_Files/data/RangeChecker.h` | 64 | Umbrales de alerta | E |
| `Source_Files/CameraWidget.cpp` + `.h` | 174 + 64 | Widget de cámara + renderer OpenGL | E |
| `Source_Files/VideoSubsystem.cpp` + `.h` | 69 + 37 | Singleton: canales de video por hilo | E |
| `Source_Files/VideoManager.cpp` + `.h` | 240 + 41 | Recepción UDP (libav o CLI) | E |
| `Source_Files/VideoDecoder.cpp` + `.h` | 134 + 44 | Decodificación H.264 (libav) + generador de frames simulados | E (`decodeRawPacket` NU) |

### 4.2 Python, web y QML

| Archivo | Líneas | Clase | Evidencia |
|---|---:|---|---|
| `Source_Py/client_viewer.py` | 1.266 | E (heredado; reemplazable) | Lanzado por C++ |
| `Source_Py/client_viewer2.py` | 249 | Ob/X (PyVista) | 0 referencias; `pyvista` no instalado |
| `Source_Py/stl_rotator_pyglet.py` | 44 | X | 0 referencias |
| `Source_Py/Map/assets/leaflet.{js,css}`, `Icon.png`, `logo_xae.png` | — | E (los usa el visor por glob) | `client_viewer.py:873-879` |
| `Source_Py/Map/Map.{html,js,css}` | 36/218/161 | NU | Solo se referencian entre sí |
| `Source_Py/FRECCIA_XAE.spec`, `build.spec` | 39/59 | D (dos specs incompatibles: consola sí/no, datos distintos) | — |
| `Source_Py/CoheteGUI.STL` | — | D de `assets/model/CoheteGUI.STL` (mismo blob) | Hash git |
| `Source_Py/Instrucciones.txt` | 74 | O (inexacto, DEP-02) | — |
| `Source_Files/PyWindow/main.py` | 469 | E (mapa offline) | — |
| `Source_Files/PyWindow/backend/server.py` | 27 | E | — |
| `Source_Files/PyWindow/backend/mbtiles_server.py` | 61 | SR (reutilizable para teselas raster, ver ADR-0005) | Solo citado en README |
| `Source_Files/PyWindow/cesium_app/**` | 392 archivos, ~23 MB | E (vendor) | — |
| `Source_Files/PyWindow/client_viewer.py` | 438 | X (visor de actitud sin mapa) | No lanzado por nada |
| `Source_Files/PyWindow/mock_telemetry.py` | 38 | O (herramienta) | — |
| `Source_Files/PyWindow/MapViewer/**`, `mapviewer.pyproject` | 27 archivos | Ob/NU (copia del ejemplo *mapviewer* de Qt, © The Qt Company) | No cargado por `main.py` |
| `Source_Files/PyWindow/__pycache__/*.pyc`, `backend/__pycache__/*.pyc` | — | G | Versionados por error |
| `Source_Files/PyWindow/tileserver-gl.log` | 0 (626 en `main`) | T | Contiene ruta del Escritorio en `main` |
| `Source_Files/PyWindow/mapviewer.pyproject.user`, `run_pywindow.sh`, `start_tileserver.bat` | — | IDE / O | — |
| `Source_Files/ventana_extra.py` | 18 | Ob (PySide2) | 0 referencias |

### 4.3 Herramientas, datos y otros

| Archivo | Clase | Nota |
|---|---|---|
| `Others/simulador_serial.py` | O (herramienta valiosa) | COM5 fijo |
| `Others/tempCodeRunnerFile.py` | T/D | Archivo temporal de Code Runner (versión antigua del simulador) |
| `Others/.idea/**` | IDE | PyCharm |
| `verify_topic.py` | O (herramienta) | — |
| `src/*`, `include/*`, `data/gps_log.csv` | Ob | Prototipo "Atenea" (COD-09) |
| `data/datos_raw.csv` | T | Vacío |
| `assets/logo_xae.png`, `Inicio.gif`, `Menu.png`, `model/CoheteGUI.STL` | E | Cargados por ruta relativa |
| `resources.qrc` | NU | No compilado (ARQ-08) |
| `README.md`, `Instrucciones.txt` | O | Insuficiente / inexacto |
| `build.sh` | O | Solo Linux |
| `CMakeLists.txt` | E | — |
| `CMakeLists.txt.user` (+4 variantes), `.qtcreator/**` | IDE | Rutas personales |
| `build/**` (2.200) | G | Árbol de Qt Creator × 2 kits, índice clangd (1.513), `.obj`, `CMakeCache.txt`, binario ELF `build/Atenea`, CSV de simulador |

## 5. Inventario de componentes en ejecución

| Componente | Proceso | Hilos | Puertos/recursos | Se inicia | Se detiene |
|---|---|---|---|---|---|
| GUI + adquisición + limpieza + persistencia + pub/sub | `GUI_FRECCIA.exe` | Principal | COMx / `/dev/tty*`; TCP 5000 | Usuario | Cierre de ventanas (sin apagado ordenado) |
| Canales de video ×4 | `GUI_FRECCIA.exe` | 4 `QThread` | UDP 5600–5603 | Al crear la ventana 3D | Nunca |
| Receptores FFmpeg ×4 (modo CLI) | `ffmpeg.exe` | — | UDP 5600–5603 | Por cada canal | Con el bucle (no al salir) |
| Visor heredado | `FRECCIA_XAE.exe` | Principal + hilo TCP | TCP cliente → 5000; HTTPS a proveedores de teselas | `InicioWindow` | Nunca por la app |
| Mapa offline | `python main.py` | Principal (pywebview) + Flask + TCP | 5001, cliente 5000 | Manual | Manual |
| TileServer-GL | `node.exe` (vía `.cmd`/`npx`) | — | 8080 | `PyWindow/main.py` | `terminate()` del wrapper |

## 6. Inventario de funcionalidades

| Funcionalidad | Estado | Observación |
|---|---|---|
| Lectura serie configurable (puerto/baudios) | Funciona | Diálogo solo desde la ventana 2D |
| 10 gráficas 2D con hover, paneo, ventana temporal | Funciona con defectos | Eje X en muestras (DAT-13) |
| Alertas por rango | Funciona con defectos | Presión siempre en aviso a 2.600 m (DAT-17) |
| Servos 1–4 | Funciona | Servos 5–6 nunca se actualizan |
| Estado del sistema | **Simulado** | Valores fijos (UI-01) |
| Limpieza de datos | **Defectuosa** | DAT-01…06 |
| CSV raw/processed/sesión/errores | Funciona con pérdida | DAT-02, 03, 07, 09 |
| Grabación REC | Parcial | Requiere ventana 2D; no reproducible (DAT-11) |
| Ver antiguos (replay) | Parcial | Solo `clean_session_*`; deja la recepción deshabilitada (UI-04) |
| Reiniciar | Funciona con efecto colateral | Publica registro en ceros (DAT-10) |
| Trayectoria 3D (lon, índice, lat) | Funciona | Visualización poco informativa (ver Doc 8) |
| 4 cámaras + PiP + maximizar | Funciona | Calidad simulada (UI-01) |
| Servidor TCP de telemetría | Funciona | Expuesto en LAN (SEG-01) |
| Mapa online + actitud STL (visor heredado) | Funciona con defectos | COM-01/02, COD-02, DAT-12 |
| Mapa 3D offline Cesium | Funciona manualmente | No integrado (ARQ-03) |
| Calibrar acelerómetro/giroscopio | **No implementado** | Menú sin acción |
