# Avisos de terceros — XAE_003_Telemetry (BUHO_CURRU)

> **Borrador técnico, sin validación jurídica (SEG-02).** El propio proyecto se
> distribuye bajo **GPL-3.0-or-later** (`LICENSE`, ADR-0010; Copyright (C) 2026
> Semillero XavierianAerospace); el paquete lleva el texto en `LICENSE.txt`. Este inventario sale de los
> archivos de licencia de las herramientas instaladas y de los metadatos de cada
> paquete; el inventario exacto de cada paquete generado, con versiones y
> SHA-256, está en `licenses/sbom.cdx.json` (CycloneDX).

## 1. Aplicación (`XAE_003_Telemetry.exe`, `buho_data.exe`)

| Componente | Versión | Licencia | Origen del dato | Texto en el paquete |
|---|---|---|---|---|
| Qt: Core, Gui, Widgets, Network, SerialPort, OpenGL, OpenGLWidgets y los plugins `qwindows`, `qmodernwindowsstyle`, `qgif` | 6.7.3 | LGPL-3.0 o GPL-3.0 (o licencia comercial de The Qt Company) | `C:/Qt/Licenses/LICENSE` de la instalación | `licenses/qt/LICENSE` |
| Qt Charts | 6.7.3 | **GPL-3.0** o licencia comercial (no LGPL) | Hallazgo SEG-02 de la auditoría | ídem |
| Qt Data Visualization | 6.7.3 | **GPL-3.0** o licencia comercial (no LGPL) | Hallazgo SEG-02 | ídem |
| `opengl32sw.dll` (OpenGL por software de Qt, Mesa llvmpipe) | la de Qt 6.7.3 | MIT (Mesa) | Documentación de Qt para Windows **[PENDIENTE: verificar el archivo de licencia que acompaña al binario]** | — |
| Runtime de GCC (`libgcc_s_seh-1.dll`, `libstdc++-6.dll`) | MinGW 11.2.0 de Qt | GPL-3.0 con la excepción de bibliotecas de ejecución de GCC | `C:/Qt/Tools/mingw1120_64/licenses/gcc/COPYING3`, `COPYING.RUNTIME` | `licenses/mingw/gcc/` |
| `libwinpthread-1.dll` | MinGW 11.2.0 de Qt | MIT | `C:/Qt/Tools/mingw1120_64/licenses/winpthreads/COPYING` | `licenses/mingw/winpthreads/` |

Consecuencia práctica (a confirmar con asesoría jurídica): al enlazar Qt Charts y
Qt Data Visualization, que no están bajo LGPL, distribuir la aplicación exige o
bien una licencia compatible con la GPL-3.0 para el proyecto, o bien una
licencia comercial de Qt, o bien sustituir esos módulos (DEP-03 propone Qt
Graphs). ADR-0010 eligió la primera: el proyecto es GPL-3.0-or-later, compatible
con la GPL-3.0 de esos módulos.

## 2. Visor XAE_003_Visor congelado (`viewers/XAE_003_Visor`, opcional)

Solo si el paquete se generó con el visor (`BUHO_VIEWER_DIST_DIR`). Versiones
fijadas en `Source_Py/requirements.lock.txt`; licencias leídas de los metadatos
de cada paquete instalado (campos `License-Expression`, `License` o
clasificadores).

| Componente | Versión | Licencia (metadatos) |
|---|---|---|
| CPython (`python313.dll` y biblioteca estándar) | 3.13 | PSF-2.0 |
| Cargador de PyInstaller | 6.22.3 | GPL-2.0-or-later con excepción para el cargador |
| PyQt6, PyQt6-WebEngine | 6.11.0 | GPL-3.0-only |
| PyQt6-Qt6, PyQt6-WebEngine-Qt6 (Qt 6.11.1 con Chromium) | 6.11.1 | LGPL-3.0 (Chromium incluye componentes con otras licencias) |
| PyQt6-sip | 13.13.1 | BSD-2-Clause |
| numpy | 2.4.6 | BSD-3-Clause AND 0BSD AND MIT AND Zlib AND CC0-1.0 |
| pyqtgraph | 0.14.0 | MIT |
| PyOpenGL | 3.1.10 | BSD |
| trimesh | 4.12.2 | MIT |
| numpy-stl | 3.2.0 | BSD |
| python-utils | 4.2.2 | BSD-3-Clause |
| typing-extensions | 4.16.0 | PSF-2.0 |
| colorama | 0.4.6 | BSD |

Los archivos de licencia que traen los paquetes Python se copian en
`viewers/XAE_003_Visor/licenses/` al generar el visor
(`tools/package_windows.ps1`).

## 3. Servidor del mapa 3D (`PyWindow/`, desde el 2026-12-06)

| Componente | Versión | Licencia | Texto en el paquete |
|---|---|---|---|
| CesiumJS | 1.141.0 | Apache-2.0, Copyright 2011-2022 Cesium Contributors | `Source_Files/PyWindow/cesium_app/static/Cesium/LICENSE-Apache-2.0.txt` (en el paquete, la misma ruta desde la carpeta PyWindow) |

El resto de `PyWindow/` es código de este proyecto. CesiumJS incluye a su vez componentes de terceros que enumera
su `LICENSE.md`; falta añadirlo **[PENDIENTE: revisión jurídica, SEG-02]**. Los datos del mapa no van en el paquete;
su atribución (© MapTiler © OpenMapTiles © OpenStreetMap contributors) se ve en el propio mapa.

## 4. Lo que el paquete NO incluye

| Componente | Motivo |
|---|---|
| FFmpeg | Hay compilaciones LGPL y GPL con obligaciones distintas; la aplicación usa el `ffmpeg.exe` que se le indique (`video.ffmpegPath`, `FRECCIA_FFMPEG_PATH` o el `PATH`). Para distribuirlo, elegir una compilación LGPL (ADR-0011) |
| Flask, waitress, TileServer-GL y el `.mbtiles` del mapa 3D | Los usa el servidor del mapa; se instalan en el equipo (ADR-0005). El `.mbtiles` pesa decenas de GB |
| Python, Node.js | Solo los necesita el servidor del mapa; la aplicación no, y el visor congelado lleva su propio Python |
