# Guía de desarrollo y contribución

> Rama `feature/modernizacion` (2026-12-02). Para usar la aplicación: [manual de usuario](../12-User/User_Manual.md);
> para instalarla: [manual de instalación](../08-Deployment/Main_Executable.md). La arquitectura está en el
> [SAD](../02-Architecture/SAD.md) y el diseño de módulos y clases en el [SDD](../02-Architecture/SDD.md).

## 1. Entorno

| Herramienta | Versión verificada | Nota |
|---|---|---|
| Qt | 6.7.3 MinGW 64 bits, con Charts, Data Visualization y SerialPort | Rutas por defecto `C:\Qt`; otras con un `CMakeUserPresets.json` que herede de `windows-mingw-base` |
| Compilador | MinGW 11.2 de Qt (`C:\Qt\Tools\mingw1120_64`) | Póngalo primero en el `PATH`: en el equipo auditado hay otro `g++` (Strawberry Perl) |
| CMake / Ninja | 3.30.5 (de Qt) | Los presets necesitan ≥ 3.25 |
| Python | 3.13 | Visores, herramientas y pruebas Python |
| Inno Setup | 6.7.3 | Solo para generar el instalador |
| Node.js | — | Solo para el mapa offline (TileServer-GL) y la prueba `test_cesium_render.py` |

No hay configuración de formato automático (`.clang-format`, `ruff`): siga el estilo del archivo que edite.

## 2. Compilar y probar

```powershell
$env:PATH = "C:\Qt\Tools\CMake_64\bin;$env:PATH"
cmake --preset win-release
cmake --build --preset win-release
ctest --preset win-release
python -m pip install -r tests/python/requirements.txt
python -m pytest tests/python
```

| Preset | Uso |
|---|---|
| `win-debug`, `win-release` | Desarrollo, con pruebas |
| `ci-windows` | CI: avisos como errores (`BUHO_WARNINGS_AS_ERRORS`) |
| `win-package`, `ci-package` | Paquetes: sin pruebas, sin la ruta del árbol de fuentes, reproducible |

Pruebas opcionales (se omiten sin su variable): `BUHO_GUI_BENCH=1` (tiempo de cuadro, coste según la duración,
latencia), `BUHO_SOAK_MINUTES=<n>` (soak en tiempo real), `BUHO_VIDEO_BENCH=1` (4 cámaras con ffmpeg),
`BUHO_MAP_SMOKE=1` (mapa offline real). Las largas necesitan `QTEST_FUNCTION_TIMEOUT`. Con Qt Test en Windows,
la salida de texto puede no llegar a la consola: use `-o archivo.txt,txt` o `-o -,tap`. Qué cubre cada prueba:
[tests/README](../../tests/README.md).

## 3. Estructura

| Carpeta | Contenido |
|---|---|
| `src/core` | Núcleo sin interfaz ni E/S (`buho_core`): solo puede incluir la biblioteca estándar, QtCore y el propio núcleo |
| `src/infrastructure` | Almacenamiento, puerto serie, publicación TCP y procesos externos |
| `src/tools` | `buho_data` (línea de órdenes) |
| `Source_Files`, `Header_Files` | Aplicación (`buho_app`): ventanas, módulos, coordinación, video |
| `Source_Py`, `Source_Files/PyWindow` | Visor XAE_003_Telemetry_Visor (antes FRECCIA_XAE) y mapa offline (Python) |
| `config` | `defaults.json` (compilado en la aplicación) y su esquema |
| `tests` | `cpp` (Qt Test), `python` (pytest), `fixtures` (sesiones de referencia) |
| `tools` | Herramientas de datos, de prueba, de empaquetado y de documentación |
| `cmake`, `packaging`, `deployment` | Paquetes de Windows y servicios Docker |
| `docs` | Documentación ([índice](../README.md)) |

## 4. Tareas habituales

| Tarea | Pasos |
|---|---|
| Añadir una clave de configuración | `config/defaults.json` + `config/config.schema.json` (con `description` y límites) + acceso en `AppConfig`; si lleva variable de entorno, la tabla de `AppConfig.cpp`. Regenere `python tools/gen_config_doc.py`. Lo comprueban `tst_appconfig` y `test_config_contract.py` |
| Añadir un módulo a la ventana principal | Valor en `MainShell::Module`, fila en `kModules` (icono, título, descripción) y su página en `MainShell::ensurePage`. El atajo `Ctrl+N` sale del orden. Añada el módulo a `tst_main_shell` (tabla de equivalencias y navegación) |
| Cambiar colores o tipografía | `Source_Files/Theme.cpp` / `Theme.h`. `tst_theme` comprueba el contraste WCAG; regenere `python tools/gen_design_system.py` |
| Cambiar una regla de calidad | Sección `quality` de la configuración (o un perfil). Cambiar el algoritmo exige subir `QualityRules::kAlgorithmVersion` y actualizar las sesiones de referencia (`tests/fixtures/session_v1`) |
| Cambiar el formato de sesión o el contrato v1 | Esquemas en `docs/04-Data/schemas` o `docs/05-Communication/schemas`, el [Diccionario](../04-Data/Data_Dictionary.md) o el [ICD](../05-Communication/ICD.md), y las pruebas de contrato (`test_session_schema.py`, `test_contract_v1.py`) |
| Avisar al operador de un fallo | `WindowManager::notifications()->post(nivel, origen, texto, acción)`. Un origen nuevo necesita su apartado en [Solución de problemas](Troubleshooting.md) (lo comprueba `test_docs.py`) |
| Añadir o cambiar una clase | Un comentario de responsabilidad justo encima de la clase; regenere `python tools/gen_class_index.py` |
| Cambiar dependencias Python de los visores | `requirements.txt` del componente, `pip download` y `python tools/lock_requirements.py` (ver su ayuda) |

## 5. Paquetes de Windows

```powershell
powershell -File tools/package_windows.ps1 -WithViewer
powershell -File packaging/windows/verify_install.ps1 -Installer out/package/XAE_003_Telemetry-2.0.0-win64.exe
```

El primero genera el instalador, el ZIP y `SHA256SUMS.txt` en `out/package/`; el segundo instala, comprueba
contra el SBOM, ejecuta el autodiagnóstico con un PATH mínimo y desinstala. La raíz del repositorio no puede pasar
de unos 55 caracteres (Inno Setup y MAX_PATH). La versión sale de `project()` en `CMakeLists.txt`. Detalle:
[Documento 13](../08-Deployment/Main_Build_Plan.md).

### Firma (opcional)

Sin firma la aplicación funciona igual, pero no se instala en todos los equipos: Windows SmartScreen avisa al abrir
el instalador y **Smart App Control lo bloquea** en los equipos que lo tienen activado ([Test_Results R-171](../09-Testing/Test_Results.md#12-licencia-versión-200-firma-docker-y-trivy-2026-12-03)).
Con un certificado de
firma de código (de una autoridad de certificación o de la institución; uno autofirmado no quita el aviso en otros
equipos) y `signtool.exe` del Windows SDK, el script firma `XAE_003_Telemetry.exe`, `buho_data.exe` y el visor antes
de empaquetar, y después el instalador, con sello de tiempo, y comprueba cada firma:

```powershell
$env:BUHO_SIGN_THUMBPRINT = "<huella SHA-1 del certificado en el almacén del usuario>"
powershell -File tools/package_windows.ps1 -WithViewer
```

Con un `.pfx`: `BUHO_SIGN_PFX` (ruta) y, si tiene, `BUHO_SIGN_PFX_PASSWORD`. La contraseña no se acepta como
parámetro para que no quede en el historial. Un paquete firmado no es idéntico bit a bit al de otro clon. El
desinstalador que genera Inno Setup no se firma. **Sin probar con un certificado real** (no hay ninguno).

### Equipo limpio (Windows Sandbox)

```powershell
powershell -File tools/sandbox_verify.ps1 -Installer out/package/XAE_003_Telemetry-2.0.0-win64.exe
```

Ejecuta `verify_install.ps1` en un Windows desechable sin red, sin Qt, Python ni FFmpeg; el resultado queda en
`out/sandbox/verify.log` y tarda menos de un minuto. Requiere activar Windows Sandbox una vez, como administrador, y
reiniciar: `Enable-WindowsOptionalFeature -Online -FeatureName Containers-DisposableClientVM -All`, o «Espacio aislado de
Windows» en «Activar o desactivar las características de Windows». Con la CLI `wsb` (Windows 11 24H2 y posteriores) el
Sandbox arranca sin ventana y la verificación corre como SYSTEM: no comprueba los accesos directos del menú Inicio ni
abre la interfaz. Probado el 2026-12-03 ([Test_Results R-167](../09-Testing/Test_Results.md#12-licencia-versión-200-firma-docker-y-trivy-2026-12-03)).

```powershell
powershell -File tools/sandbox_verify.ps1 -Installer out/package/XAE_003_Telemetry-2.0.0-win64.exe -Ui
```

Con `-Ui`, además, abre la ventana del Sandbox (sin vGPU, que impide iniciar sesión) y ejecuta
`packaging/windows/verify_ui.ps1` con el usuario del Sandbox: instalación por defecto, acceso del menú Inicio, modo
clásico y ventana única (marca «Gráficas 2D» y pulsa «Iniciar adquisición» por UI Automation), visor y
desinstalación, con capturas en `out/sandbox/ui`. Unos 4 minutos. Antes comprueba si Smart App Control deja ejecutar
el instalador (`out/sandbox/sac.txt`); sin firmar no lo deja, y entonces lo apaga **solo dentro del Sandbox** para
poder seguir y lo informa como aviso ([Test_Results R-171](../09-Testing/Test_Results.md#12-licencia-versión-200-firma-docker-y-trivy-2026-12-03)).
Sin `wsb`, el script recurre a un `.wsb` con `LogonCommand`, **sin probar**: en este equipo la sesión del Sandbox no
llegó a iniciarse y el comando no corrió.

### Auditoría de dependencias Python

```powershell
python -m pip install pip-audit
python -m pip_audit -r Source_Py/requirements.lock.txt --no-deps --disable-pip
```

Igual con `Source_Files/PyWindow/requirements.lock.txt` y `deployment/docker/map-web/requirements.lock.txt`
(bloqueos con todas las dependencias); `release-windows.yml` lo hace antes de empaquetar y se detiene si hay
vulnerabilidades conocidas. No cubre Qt, MinGW, CesiumJS ni Leaflet. Las imágenes de `deployment/docker` se revisaron
con trivy como contenedor ([Test_Results R-165](../09-Testing/Test_Results.md#12-licencia-versión-200-firma-docker-y-trivy-2026-12-03)).

## 6. Documentación

- Toda modificación de comportamiento actualiza el documento afectado ([Documento 16 §3](../11-Roadmap/Documentation_Plan.md#3-reglas-de-mantenimiento)).
- Se **generan** desde el código y no se editan a mano: [Configuración](../08-Deployment/Configuration.md),
  [Sistema de diseño](../07-UX-UI/Design_System.md) y el inventario de clases del [SDD](../02-Architecture/SDD.md#7-inventario-de-clases).
- `python tools/check_docs.py` revisa que lo citado en los documentos exista (enlaces, rutas, claves, variables,
  presets y pruebas); `tests/python/test_docs.py` lo ejecuta junto con los `--check` de los generadores.

## 7. Git

- Trabajo en ramas `feature/...`; `main` y `develop` no se tocan sin revisión (decisión del encargo).
- Mensajes con el estilo del historial reciente: `tipo(ámbito): resumen` en español (`feat`, `fix`, `perf`,
  `refactor`, `build`, `docs`, `test`), un commit por incremento con sus pruebas.
- La CI (`.github/workflows/ci-windows.yml`) compila, ejecuta las pruebas C++ y Python y comprueba que no haya
  artefactos versionados; `ci-linux.yml` hace lo mismo en Ubuntu con Qt 6.7.3 gcc_64 (R-180). En verde en GitHub desde la publicación de la rama ([ejecución](https://github.com/XavierianAerospace/BUHO_CURRU/actions/runs/47061936203), R-169).
  `release-windows.yml` genera los paquetes como artefactos; se lanza a mano o con una etiqueta `v*` y **aún no se ha
  ejecutado en GitHub**.
- No se reescribe el historial (sin `rebase`, `reset` ni `push --force`).

## 8. Versiones

La aplicación sigue [versionado semántico](https://semver.org/lang/es/) `MAYOR.MENOR.PARCHE`, a partir de **2.0.0**
(la segunda versión de la aplicación; la 0.6.0 fue preliminar, R-162):

| Sube | Cuándo | Ejemplos |
|---|---|---|
| MAYOR | Cambia algo que obliga a otros a adaptarse: la trama serie o los contratos TCP (ICD), el formato de sesión, claves de configuración que se renombran o eliminan, o lo que el operador hace en pantalla de forma incompatible | Nueva trama del computador de vuelo; sesión v2 |
| MENOR | Funcionalidad nueva compatible: una clave de configuración nueva con valor por defecto, una vista, un campo opcional en el contrato v1 | `map.url`; el visor con el mapa 3D |
| PARCHE | Correcciones sin cambio de comportamiento esperado | Un recorte de la ventana de inicio; un fallo al cerrar el visor |

- **Una sola fuente**: `project(BUHO_CURRU VERSION …)` en `CMakeLists.txt`. De ahí salen el ejecutable
  (`--self-test` la muestra), el instalador, el ZIP y el SBOM.
- **Formatos con su propia versión**, independiente de la de la aplicación: configuración (`"version": 1`), sesión
  (`manifest.json`, v1) y contrato TCP v1. Solo se suben cuando su formato cambia de forma incompatible, y la
  aplicación sigue leyendo la versión anterior mientras se pueda.
- **Publicar** una versión: subir la versión en `CMakeLists.txt`, cerrar su sección en `CHANGELOG.md` (con fecha),
  fusionar en `main` y crear la etiqueta `vMAYOR.MENOR.PARCHE` sobre ese commit; la etiqueta lanza
  `release-windows.yml`. Mientras la rama no se fusione, la sección del CHANGELOG dice «sin publicar».
- Las pruebas comprueban que la versión del paquete coincide con la de CMake (`tests/python/test_license.py`).

