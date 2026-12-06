# XAE_003_Telemetry (BUHO_CURRU)

**XAE_003_Telemetry** es la aplicación 003 del Semillero XavierianAerospace (XAE): la estación de tierra de telemetría (repositorio BUHO_CURRU, antes *Atenea_UI*). Aplicación de escritorio Qt 6 / C++17 (`XAE_003_Telemetry.exe`, versión 2.0.0; hasta el 2026-12-06, `BUHO_CURRU_XAE_003.exe`) que:

- lee tramas CSV por puerto serie (115200 8N1),
- las valida y marca los valores dudosos sin corregirlos, guarda cada sesión completa (bitácora cruda y muestras) y las grafica en 2D y 3D,
- recibe 4 cámaras H.264 por UDP (puertos 5600–5603) mediante FFmpeg,
- y re-publica la telemetría por TCP en el puerto 5000 para los visores Python (`XAE_003_Telemetry_Visor`, mapa offline Cesium).

> **Estado:** auditoría integral terminada y modernización (Etapas 0–7) hecha en la rama `feature/modernizacion`, sin fusionar. Empiece por el [informe ejecutivo](docs/00-Overview/Executive_Summary.md) o, según lo que necesite: [manual de usuario](docs/12-User/User_Manual.md), [instalación](docs/08-Deployment/Main_Executable.md), [arquitectura](docs/02-Architecture/SAD.md), [guía de desarrollo](docs/10-Maintenance/Development.md) y [lo que falta](docs/11-Roadmap/Technical_Debt.md). Índice completo en [`docs/`](docs/README.md).

## Requisitos de compilación (Windows)

Verificados en el equipo de la auditoría:

| Herramienta | Versión | Dónde se obtiene |
|---|---|---|
| Qt | 6.7.3 MinGW 64 bits, con los módulos Charts, Data Visualization y Serial Port (Qt 3D ya no es necesario) | Instalador en línea de Qt |
| Compilador | MinGW 11.2 (`C:\Qt\Tools\mingw1120_64`) | Instalador de Qt (Tools) |
| CMake | ≥ 3.25 (la que trae Qt: 3.30.5) | Instalador de Qt (Tools) |
| Ninja | la que trae Qt | Instalador de Qt (Tools) |

## Compilar

Desde la raíz del repositorio, con `C:\Qt\Tools\CMake_64\bin` en el `PATH`:

```powershell
cmake --preset win-release
```

```powershell
cmake --build --preset win-release
```

El ejecutable queda en `out\build\win-release\XAE_003_Telemetry.exe`. Para depuración use `win-debug`. Los presets fijan el compilador MinGW 11.2 de Qt, así que otro `g++` en el `PATH` no interfiere.

**Qt instalado en otra ruta:** cree un `CMakeUserPresets.json` en la raíz (Git lo ignora):

```json
{
  "version": 6,
  "configurePresets": [
    {
      "name": "mi-equipo",
      "inherits": "win-release",
      "environment": { "BUHO_QT_DIR": "D:/Qt/6.7.3/mingw_64", "BUHO_QT_TOOLS": "D:/Qt/Tools" }
    }
  ]
}
```

**Qt Creator:** abra `CMakeLists.txt`; Qt Creator detecta `CMakePresets.json`. Las carpetas de compilación antiguas (`build/…`) y los archivos `CMakeLists.txt.user*` siguen en su disco, pero ya no se versionan.

## Ejecutar

- **Datos:** cada sesión se guarda en `%LOCALAPPDATA%\BUHO_CURRU\sessions\<inicio UTC>\`, con `manifest.json` (identificador, origen, reglas de calidad aplicadas, recuento), `raw.log` (todo lo recibido, byte a byte), `samples.csv` (muestras con precisión completa, marcas de calidad y su motivo) y `events.jsonl` (conexión, recepción, grabación, reproducción, cierre). Las grabaciones del botón Grabar van a `recordings\`. Formatos y esquemas en [Data_Dictionary §3.2](docs/04-Data/Data_Dictionary.md#32-sesión-v1-desde-la-etapa-3-dat-14-dat-15-dat-18).
- **Ver antiguos:** reproduce una sesión o grabación (y los CSV anteriores) sin congelar la ventana. La barra superior muestra la velocidad («Máx», el archivo entero enseguida; o 0,5× a 10× con su reloj), la pausa y el progreso. Las gráficas usan el tiempo real en segundos y empiezan vacías con cada archivo.
- **Reglas de calidad:** marcan, nunca corrigen: fuera de rango (no se grafica), tasa excesiva, pico (Hampel) y posición sin fix (se grafican marcadas). Están en la sección `quality` de la configuración y se pueden cambiar por perfil (`--profile <nombre>` lee `config/profiles/<nombre>.json` junto al ejecutable) o en el archivo del usuario. Los valores por defecto están pendientes de validar con datos reales ([Data_Dictionary §1.2](docs/04-Data/Data_Dictionary.md#12-reglas-de-calidad-desde-la-etapa-3-qualityrules-datacleaner)).
- **Ventanas:** la de inicio ofrece una opción por ventana: **gráficas 2D**; **trayectoria 3D y cámaras**; y **mapa 3D y ángulo de ataque**, el visor `XAE_003_Telemetry_Visor.exe` (antes `FRECCIA_XAE.exe`; se busca en `viewer.path`/`BUHO_VIEWER_PATH`, junto al ejecutable, en `Source_Py/dist` y en el árbol de fuentes), con el mapa 3D Cesium sin conexión en 2/3 de la ventana y el modelo 3D de actitud en el tercio restante. No hay mapa 2D. Al abrir el visor, la aplicación arranca sin ventana el servidor del mapa (`Source_Files/PyWindow/main.py --headless`: Flask y TileServer-GL con un `.mbtiles`, claves `map.*`) y le pasa su dirección; con `map.url` usa un servidor ya en marcha (p. ej. `deployment/docker`). Los lanza sin bloquearse, los reinicia si fallan, guarda su salida en `<datos>\logs\` y los detiene al salir: en Windows mueren con ella aunque se cierre de forma anómala.
- **Contrato de telemetría v1:** además del texto del puerto 5000, la aplicación publica cada muestra en JSON por línea en el puerto 5010 (`topic.v1Port`), con versión, secuencia, tiempos y calidad por campo ([ICD §5](docs/05-Communication/ICD.md#5-contrato-v1)). Para verlo: `python tools/telemetry_subscriber.py --v1`.
- **Ventana principal (en prueba):** con `--set ui.shell=true` todo va en una sola ventana con navegación por módulos: Operación (gráficas 2D), Trayectoria (3D y cámaras), Actitud (horizonte artificial), Visores (inicia y detiene el visor y el servidor del mapa 3D), Sesiones (lista, reproduce y exporta), Configuración y Diagnóstico. La cabecera muestra la grabación, los avisos sin reconocer y el tema; la barra de estado, el enlace serie, la recepción, la grabación, los visores y los clientes TCP. Atajos: `Ctrl+1…7` módulos, `Ctrl+R` grabar, `Ctrl+O` reproducir, `F5` recepción, `F11` pantalla completa, `Ctrl+Q` salir, `F1` lista de atajos y `Espacio` en una gráfica para pausarla. Sigue siendo opcional hasta probarla con los operadores.
- **Tema y avisos:** tema oscuro (por defecto) o claro (`ui.theme`, o el botón de la cabecera, que lo guarda). Los fallos (puerto serie, escritura, reproducción, configuración, procesos) aparecen en una franja de avisos con su acción sugerida y se reconocen allí o en Diagnóstico. Las calibraciones, que aún no hacen nada, solo se muestran con `ui.showCalibration`.
- **Video:** hace falta `ffmpeg.exe`. Se busca en la variable `FRECCIA_FFMPEG_PATH`, en el `PATH`, junto al ejecutable y en `C:/ffmpeg/bin`.
- **Puerto serie:** al pulsar «Iniciar» se intenta abrir el puerto configurado (`serial.port`; por defecto `COM3`). Si no abre, o si el dispositivo se desconecta, se reintenta solo cada 1, 2, 4 y luego 8 s; el indicador COM de la ventana de gráficas muestra «abriendo», «reconectando» o el puerto abierto. El puerto se cambia con la acción de configuración COM de la barra superior, desde cualquier ventana, y la elección se guarda para el próximo arranque. La lectura corre en un hilo propio: la interfaz no la frena.
- **Configuración:** valores por defecto en [`config/defaults.json`](config/defaults.json), descritos en el esquema [`config/config.schema.json`](config/config.schema.json). Cada usuario puede cambiar cualquier clave en `%APPDATA%\BUHO_CURRU\config.json` (solo las que cambian), y la app y los visores Python leen ese mismo archivo. Por orden de prioridad, encima del archivo se aplican las variables de entorno de la tabla y los argumentos `--set clave=valor` (p. ej. `XAE_003_Telemetry.exe --set serial.port=COM5`); `--config <ruta>` usa otro archivo. Una clave desconocida, de otro tipo o fuera de rango se ignora con un aviso en el registro.

Variables de entorno opcionales:

| Variable | Efecto | Por defecto |
|---|---|---|
| `BUHO_CONFIG` | Archivo de configuración del usuario | `%APPDATA%\BUHO_CURRU\config.json` |
| `BUHO_SERIAL_PORT` | Puerto serie inicial (`serial.port`) | `COM3` |
| `BUHO_DATA_DIR` | Carpeta raíz de los datos (`data.dir`) | `%LOCALAPPDATA%\BUHO_CURRU` |
| `BUHO_TOPIC_BIND` | Dirección de escucha de la telemetría TCP (`topic.bind`). Otra que no sea 127.0.0.1 la expone en la red **sin autenticación** | `127.0.0.1` |
| `BUHO_TOPIC_PORT` | Puerto de la telemetría TCP (`topic.port`); también lo usan los visores | `5000` |
| `BUHO_VIEWER_PATH` | Ruta de `XAE_003_Telemetry_Visor.exe` (`viewer.path`) | — |
| `FRECCIA_FFMPEG_PATH` | Ruta de `ffmpeg.exe` (`video.ffmpegPath`) | — |
| `BUHO_PRESSURE_WARN`, `BUHO_PRESSURE_CRIT` | Umbrales de presión `mín,máx` en hPa (`alerts.pressure.warn`/`crit`). Ejemplo para Bogotá, a validar con el equipo: `700,800` y `650,850` | `800,1200` y `700,1300` |

## Pruebas

Las pruebas fijan el comportamiento del código. Las de los defectos corregidos (Etapas 1 y 2) exigen el comportamiento correcto; las demás caracterizan el comportamiento actual. Dos comprobaciones de arquitectura hacen cumplir la regla de dependencias del núcleo y la ausencia de singletons. Ver [`tests/README.md`](tests/README.md).

C++ (Qt Test + CTest):

```powershell
ctest --preset win-release
```

Python (pytest), desde la raíz:

```powershell
python -m pip install -r tests/python/requirements.txt
```

```powershell
python -m pytest tests/python
```

La CI de GitHub ([`.github/workflows/ci-windows.yml`](.github/workflows/ci-windows.yml)) compila con el mismo kit y ejecuta ambas suites.

## Paquetes de Windows (Etapa 6)

```powershell
powershell -File tools/package_windows.ps1 -WithViewer
```

Genera en `out/package/` el instalador (Inno Setup, por usuario, sin administrador) y el ZIP portable, con `SHA256SUMS.txt`; cada paquete lleva `licenses/` con los avisos de terceros y el SBOM. Necesita Inno Setup 6 y Python 3.13 (para el visor y el SBOM). `packaging/windows/verify_install.ps1 -Installer <exe>` instala, comprueba y desinstala. `XAE_003_Telemetry --self-test=<archivo>` comprueba una instalación sin abrir ventanas. ffmpeg y el mapa offline no van en el paquete. El instalador muestra la licencia del proyecto antes de instalar. No está firmado: Windows SmartScreen puede avisar la primera vez y, en un Windows 11 con Smart App Control activado, Windows lo bloquea sin opción de continuar ([manual de instalación](docs/08-Deployment/Main_Executable.md)). Los servicios del mapa en contenedores (solo desarrollo) están en `deployment/docker/`.

## Herramientas de datos

`buho_data` (se compila junto a la aplicación; solo QtCore) trabaja sobre sesiones guardadas y nunca modifica la entrada ni sobrescribe una salida:

```powershell
buho_data reprocess "$env:LOCALAPPDATA\BUHO_CURRU\sessions\2026-11-21T153012Z"
```

reprocesa `raw.log` con las reglas de su manifiesto (sale el mismo `samples.csv`) o con otras (`--rules perfil.json`, con la forma `{"quality": {...}}`); `convert <archivo.csv>` convierte un CSV anterior en una sesión v1, y `export <sesión>` lo exporta al CSV de 17 columnas de antes. Ver `buho_data --help`.

Para comprobar que una sesión cumple sus esquemas (solo biblioteca estándar de Python):

```powershell
python tools/validate_session.py "$env:LOCALAPPDATA\BUHO_CURRU\sessions\2026-11-21T153012Z"
```

## Herramientas de prueba

[`tools/`](tools/README.md): un simulador serie, un publicador TCP simulado, un suscriptor TCP y el validador de sesiones, todos parametrizados.

## Estructura

| Carpeta | Contenido |
|---|---|
| `src/core/` | Núcleo `buho_core`: telemetría (parser, troceado de líneas, contrato v1), calidad (reglas configurables, camino línea → muestra validada), bus de telemetría, reloj de sesión y eje de tiempo, configuración. Solo QtCore; la prueba `core_dependencies` lo comprueba |
| `src/infrastructure/` | Adaptadores: persistencia, reproducción y herramientas de sesión (`buho_storage`), puerto serie (`buho_serial`), publicación TCP (`buho_publish`), procesos externos (`buho_process`) |
| `src/tools/` | `buho_data` (reproceso, conversión y exportación de sesiones) |
| `Source_Files/`, `Header_Files/` | Aplicación Qt Widgets (`buho_app`): ventanas, adquisición en su hilo (`AcquisitionWorker` y la fachada `SensorManager`), video. `main.cpp` es la raíz de composición |
| `Source_Files/PyWindow/` | Mapa 3D offline (Flask + CesiumJS + TileServer-GL); con `--headless` sirve la página que muestra el visor |
| `Source_Py/` | Visor (PyQt6): `XAE_003_Telemetry_Visor` en el paquete; `FRECCIA_XAE` si se compila con `Source_Py/FRECCIA_XAE.spec` |
| `assets/` | Recursos gráficos y modelo STL |
| `tests/` | Pruebas C++ y Python, *fixtures* |
| `tools/` | Herramientas de prueba |
| `config/` | Valores por defecto y esquema de la configuración |
| `docs/` | Auditoría, arquitectura objetivo, plan de modernización; esquemas de la sesión en `docs/04-Data/schemas` y del contrato v1 en `docs/05-Communication/schemas` |
| `Others/` | Notas sobre puertos serie virtuales (socat, COM) |

El prototipo «Atenea» (`src/*.cpp`, `include/`, `data/gps_log.csv`), que no se compilaba, se retiró en la Etapa 2 (COD-09); queda archivado en la etiqueta `archive/legacy-2026-11`.

## Ramas

`develop` integra y `main` publica versiones (ver [estrategia de ramas](docs/01-Audit/Branch_Comparison_and_Strategy.md)). La modernización avanza en `feature/modernizacion` y no se fusiona hasta que se revise completa.

## Licencia

Copyright (C) 2026 Semillero XavierianAerospace.

Este programa es software libre: puede redistribuirlo y modificarlo bajo los términos de la Licencia Pública General de GNU, versión 3 o (a su elección) cualquier versión posterior (**GPL-3.0-or-later**), publicada por la Free Software Foundation. Se distribuye SIN NINGUNA GARANTÍA. El texto completo está en [`LICENSE`](LICENSE) y la decisión en [ADR-0010](docs/02-Architecture/ADRs.md#adr-0010). Quien reciba un binario tiene derecho al código fuente correspondiente: el commit de cada paquete va en su SBOM (`licenses/sbom.cdx.json`). Las licencias de terceros (Qt Charts y Data Visualization, PyQt6, CesiumJS y los datos de OpenStreetMap) están en [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md). **Validación jurídica pendiente.**
