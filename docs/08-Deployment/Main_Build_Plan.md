# Documento 13 — Plan de compilación y distribución de `main` (Fase XII)

> **Estado (Etapa 6, 2026-12-02):** empaquetado implementado en la rama `feature/modernizacion` (BLD-01): instalador Inno Setup por usuario y ZIP portable con su SHA-256, SBOM y avisos de terceros; ver [Test_Results §9](../09-Testing/Test_Results.md#9-etapa-6--distribución-2026-12-02). **Los paquetes son internos: la licencia (ADR-0010) no está decidida.**
>
> ```powershell
> # Paquetes (con el visor congelado; las dependencias se instalan desde su bloqueo con hashes)
> powershell -File tools/package_windows.ps1 -WithViewer
> # Verificación: instala por usuario, compara con el SBOM, autodiagnóstico con PATH mínimo, desinstala
> powershell -File packaging/windows/verify_install.ps1 -Installer out/package/BUHO_CURRU_XAE_003-2.0.0-win64.exe
> ```
>
> Requisitos: Qt 6.7.3 MinGW en `C:\Qt` (o el preset `ci-package` con las rutas de la CI), Inno Setup 6, Python 3.13 y, con `-WithViewer`, acceso a PyPI o `-FindLinks` con las ruedas. **Límite:** la raíz del repositorio no puede pasar de unos 55 caracteres (Inno Setup y MAX_PATH; el script lo comprueba). La aplicación instalada se comprueba con `GUI_FRECCIA --self-test=<archivo>`.
>
> Diferencias con lo que se planificó abajo: `windeployqt` en `install(CODE)` en lugar de `qt_generate_deploy_app_script` (mismas opciones que se midieron); el mapa offline no va en el paquete; ffmpeg tampoco (licencia de cada compilación); sin firma Authenticode.
>
> Lo que sigue es el plan original de la auditoría.

## 1. Inventario de dependencias de ejecución

| Dependencia | Necesaria en ejecución | Evidencia | Cómo se distribuye (propuesta) |
|---|---|---|---|
| Runtime MinGW (`libgcc_s_seh-1`, `libstdc++-6`, `libwinpthread-1`) | Sí | `windeployqt --compiler-runtime` | Junto al ejecutable |
| Qt6 Core, Gui, Widgets, Network, SerialPort, OpenGL, OpenGLWidgets, Charts, DataVisualization | Sí | Lista desplegada (35 archivos) | `qt_generate_deploy_app_script` / `windeployqt` |
| Plugins Qt: `platforms/qwindows`, `styles`, `imageformats` (gif/png), `tls` si se usa red segura | Sí (gif para `Inicio.gif`) | Despliegue | Ídem, excluyendo los no usados (`qpdf`) |
| `opengl32sw.dll` (render por software) | Solo en equipos sin OpenGL ≥ 2.1 | Tamaño 20,6 MB | Decidir tras prueba en equipo de campo |
| Qt 3D (6 módulos) | **No** (0 DLL desplegadas) | `windeployqt` | Retirar de CMake (ARQ-09) |
| FFmpeg | Sí para video: `ffmpeg.exe` (CLI, build actual) o DLL libav (modo lib) | CMakeCache: FFmpeg no encontrado → CLI | Carpeta `ffmpeg/` con build **LGPL** y licencia, o DLL libav LGPL (ADR-0011) |
| Python 3.13 + PyQt6/WebEngine + pyqtgraph + numpy + trimesh/numpy-stl | Sí para el visor heredado | `client_viewer.py` | Transitorio: PyInstaller *onedir*; meta: eliminar (ADR-0005/0012) |
| Python + Flask | Sí para el mapa 3D | `PyWindow/main.py --headless` (sin pywebview desde el 2026-12-05: el mapa lo muestra el visor) | Transitorio: sidecar *onedir*; meta: eliminar |
| Node.js + TileServer-GL | Hoy sí (mapa) | `main.py` | **No distribuir**: usar solo en Docker/CI para pre-renderizar teselas raster |
| MBTiles vectorial planetario (~70 GB) | Hoy sí (mapa) | README_MAPA | Sustituir por MBTiles raster regional (tamaño a medir en PoC) |
| Recursos (`logo_xae.png`, `Inicio.gif`, `Menu.png`, `CoheteGUI.STL`) | Sí | Rutas relativas | Compilados en `.qrc` |
| Configuración | Hoy no existe | — | `config/defaults.json` embebido + archivo de usuario |
| Bases de datos | Solo MBTiles | — | Carpeta de datos |
| Visual C++ Redistributable | No (toolchain MinGW) | — | — (si se migra a MSVC, incluir *merge module* o instalador VC) |

## 2. Estrategias de empaquetado evaluadas

| Opción | Estabilidad | Mantenibilidad | Rendimiento | Facilidad de distribución | Compatibilidad / licencias | Veredicto |
|---|---|---|---|---|---|---|
| 1. Archivo único (autoextraíble, Enigma/boxing, PyInstaller `--onefile`) | Media-baja: extracción a `%TEMP%`, falsos positivos de antivirus, rutas temporales (ya causa DAT-12) | Baja | Arranque lento | Alta en apariencia | LGPL exige poder reemplazar DLL → complicado | Rechazada |
| 2. Ejecutable + bibliotecas + recursos (ZIP portable) | Alta | Alta | Óptimo | Media (descomprimir) | Cumple LGPL | **Sí** (artefacto secundario) |
| 3. Instalador (Inno Setup/NSIS/WiX) | Alta | Alta | Óptimo | Alta (accesos directos, desinstalación, asociaciones) | Cumple; permite incluir licencias | **Sí** (artefacto principal) |
| 4. Ejecutable principal + servicios internos gestionados | Alta si hay supervisor | Media | Bueno | Alta dentro del instalador | — | **Sí, combinada con 3** mientras existan sidecars |

**Recomendación:** opción **3 + 4** (instalador por usuario que incluye sidecars supervisados) y opción **2** como ZIP portable generado del mismo *staging*.

### Herramientas

| Herramienta | Uso | Compatibilidad verificada |
|---|---|---|
| CMake `install()` + `qt_generate_deploy_app_script` (Qt ≥ 6.3) | *Staging* reproducible | Qt 6.7.3 instalado |
| `windeployqt` | Alternativa/diagnóstico | Ejecutado con éxito (69 MB, 35 archivos) |
| CPack generadores `INNOSETUP` y `ZIP` | Instalador y portable | Disponibles en CMake 3.30.5 instalado (`cpack --help`) |
| PyInstaller *onedir* | Sidecars Python (transitorio) | Ya usado por el proyecto (en modo `--onefile`, a cambiar) |
| Nuitka | Alternativa a PyInstaller | Evaluar solo si el arranque del sidecar es problemático |
| Firma Authenticode (`signtool`) | SmartScreen; Smart App Control bloquea el instalador sin firmar (R-171) | Opcional en `package_windows.ps1` (`BUHO_SIGN_THUMBPRINT` o `BUHO_SIGN_PFX`); requiere un certificado de la institución, sin probar |

## 3. Gestión de servicios internos

| Requisito | Diseño (ADR-0007) |
|---|---|
| Inicio automático | El `ProcessSupervisor` arranca el sidecar al abrir el módulo Mapa o al iniciar adquisición si está configurado |
| Supervisión | *Health check* HTTP/heartbeat cada 1 s; estado visible en Diagnóstico |
| Detención | `stop()` con gracia (señal/terminación HTTP) y `kill` tras 3 s |
| Reinicio | *Backoff* exponencial (1, 2, 4, 8 s; máx. 5 intentos) y notificación |
| Comunicación local | Puerto asignado por el SO, pasado por argumento; solo 127.0.0.1 |
| Manejo de errores | Código de salida y última línea de log en la notificación |
| Detección de procesos | Handle propio (no búsqueda por nombre) |
| Liberación de puertos | Job Object `KILL_ON_JOB_CLOSE` garantiza cierre aunque la app falle |
| Cierre seguro | Orden: adquisición → escritor de sesión (flush/rename) → publicador → sidecars → hilos |
| Registro de eventos | `logs/sidecar-<nombre>.log` rotado |

## 4. Requisitos del ejecutable

| Requisito | Implementación |
|---|---|
| Instalarse | Inno Setup por usuario (`PrivilegesRequired=lowest`) en `%LOCALAPPDATA%\Programs\BUHO_CURRU` |
| Ejecutarse e iniciarse | Raíz de composición con validación de configuración y mensajes claros |
| Localizar recursos | `.qrc` + rutas relativas a `QCoreApplication::applicationDirPath()` |
| Configuración | `%APPDATA%\BUHO_CURRU\config.json` (se crea con valores por defecto) |
| Directorios de trabajo | `%LOCALAPPDATA%\BUHO_CURRU\{sessions,logs,tiles}` (`QStandardPaths`) |
| Logs | Rotación por tamaño (p. ej. 5 × 10 MB) |
| Iniciar/cerrar servicios | `ProcessSupervisor` |
| Recuperarse de errores | Reconexión serie, reinicio de sidecars, sesión `.partial` recuperable al siguiente arranque |
| Desinstalarse sin residuos | `[UninstallRun]` cierra la app; Job Object evita hijos huérfanos; los datos del usuario se conservan salvo elección explícita |

## 5. Procedimiento reproducible de compilación (referencia; se automatiza en la Etapa 0/6)

Prerrequisitos verificados en la máquina auditada: Qt 6.7.3 (`mingw_64`), MinGW 11.2 (Qt Tools), CMake 3.30.5, Ninja.

```powershell
# 1) Configurar (Release)
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" -S . -B out\build\win-release -G Ninja `
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.7.3/mingw_64 `
  -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1120_64/bin/g++.exe -DCMAKE_MAKE_PROGRAM=C:/Qt/Tools/Ninja/ninja.exe

# 2) Compilar
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" --build out\build\win-release -j 8

# 3) Desplegar (equivalente actual; en la Etapa 6 lo hará `cmake --install` + script de deploy de Qt)
New-Item -ItemType Directory -Force out\stage | Out-Null
Copy-Item out\build\win-release\BUHO_CURRU_XAE_003.exe out\stage\
& "C:\Qt\6.7.3\mingw_64\bin\windeployqt.exe" --release --no-translations --compiler-runtime out\stage\BUHO_CURRU_XAE_003.exe

# 4) (Etapa 6) Empaquetar
# & "C:\Qt\Tools\CMake_64\bin\cpack.exe" --config out\build\win-release\CPackConfig.cmake -G "INNOSETUP;ZIP"
```

Notas: el `PATH` de la sesión debe tener primero `C:\Qt\Tools\mingw1120_64\bin` para no mezclar otras toolchains (en la máquina auditada hay un `g++` de Strawberry Perl en el `PATH`). En la Etapa 0 esto se encapsula en `CMakePresets.json`.

## 6. Seguridad y licenciamiento de la distribución

| Control | Acción |
|---|---|
| Licencias | ✅ ADR-0010 resuelto (GPL-3.0-or-later); `LICENSE`, `THIRD_PARTY_NOTICES.md` (Qt, FFmpeg, Cesium Apache-2.0 + NOTICE, Leaflet, Python y paquetes) |
| Integridad | SHA-256 de cada artefacto publicado en el release |
| Versiones fijadas | Qt, FFmpeg, Python, paquetes (lock con hashes) |
| Dependencias vulnerables | `pip-audit`, revisión de avisos de FFmpeg y Qt en cada release |
| Firma | Authenticode si se obtiene certificado; si no, documentar la advertencia de SmartScreen y el bloqueo de Smart App Control |
| Configuración sensible | No hay secretos; si el modo LAN usa token, guardarlo con DPAPI (Windows) |
| Actualización | Instalador sobrescribe binarios; migración de configuración por versión de esquema |

## 7. Prueba en equipo limpio

Entorno: Windows Sandbox con `tools/sandbox_verify.ps1`, que genera la configuración en `out/sandbox/` y ejecuta `packaging/windows/verify_install.ps1` dentro (correcto el 2026-12-03, Test_Results R-167; con `-Ui`, también la interfaz con un usuario normal, R-171), o una VM sin Qt/Python/Node/FFmpeg en `PATH`. Checklist en [Test_Strategy §8](../09-Testing/Test_Strategy.md#8-pruebas-de-distribución).

## 8. Solución de problemas (build y despliegue)

| Síntoma | Causa probable | Solución |
|---|---|---|
| `Could not find a package configuration file provided by "Qt6Charts"/"Qt6DataVisualization"` | Kit Qt sin esos módulos (p. ej. el 6.10.2 instalado en la máquina auditada) | Usar Qt 6.7.3 o instalar los módulos con el Maintenance Tool |
| Se enlaza con el `g++` equivocado | Otra toolchain en `PATH` | `-DCMAKE_CXX_COMPILER` explícito / presets |
| `FFmpeg not found via PkgConfig` | No hay `pkg-config` ni FFmpeg de desarrollo | Esperado: se compila el backend CLI; instalar `ffmpeg.exe` o definir `FRECCIA_FFMPEG_PATH` |
| Cámaras "DESCONECTADO" | `ffmpeg.exe` ausente o puertos ocupados | Ver logs; comprobar puertos UDP libres |
| Iconos o GIF ausentes | Ejecución con CWD distinto (recursos fuera de `.qrc`) | Etapa 1 (ARQ-08) |
| La app no arranca en equipo limpio | Falta un plugin Qt (`platforms/qwindows.dll`) | Re-ejecutar el despliegue; no copiar el exe solo |
| El mapa no aparece | Sidecar o teselas ausentes | Diagnóstico → estado del servicio de mapa |
