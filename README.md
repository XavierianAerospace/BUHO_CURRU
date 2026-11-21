# BUHO_CURRU

Estación de tierra de telemetría de XavierianAerospace (antes *Atenea_UI*). Aplicación de escritorio Qt 6 / C++17 (`GUI_FRECCIA.exe`) que:

- lee tramas CSV por puerto serie (115200 8N1),
- las limpia, las guarda en CSV y las grafica en 2D y 3D,
- recibe 4 cámaras H.264 por UDP (puertos 5600–5603) mediante FFmpeg,
- y re-publica la telemetría por TCP en el puerto 5000 para los visores Python (`FRECCIA_XAE`, mapa offline Cesium).

> **Estado:** auditoría integral terminada y modernización en curso por etapas. El diagnóstico y el plan están en [`docs/`](docs/README.md). Empiece por el [informe ejecutivo](docs/00-Overview/Executive_Summary.md).

## Requisitos de compilación (Windows)

Verificados en el equipo de la auditoría:

| Herramienta | Versión | Dónde se obtiene |
|---|---|---|
| Qt | 6.7.3 MinGW 64 bits, con los módulos Charts, Data Visualization, Serial Port y Qt 3D | Instalador en línea de Qt |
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

El ejecutable queda en `out\build\win-release\GUI_FRECCIA.exe`. Para depuración use `win-debug`. Los presets fijan el compilador MinGW 11.2 de Qt, así que otro `g++` en el `PATH` no interfiere.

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

Comportamiento actual (la [Etapa 1](docs/11-Roadmap/Modernization_Plan.md) corrige estas dependencias del directorio de trabajo):

- El visor se lanza desde `./Source_Py/dist/FRECCIA_XAE.exe`, relativo al directorio de trabajo.
- Los CSV se escriben en `../data` y `../Source_Py`, también relativos al directorio de trabajo.
- Para el video hace falta `ffmpeg.exe`. Se busca en la variable `FRECCIA_FFMPEG_PATH`, en el `PATH`, junto al ejecutable y en `C:/ffmpeg/bin`.
- Al pulsar «Iniciar» se intenta abrir `COM3` (fijo en el código). El puerto se cambia con la acción de configuración COM de la barra superior, que solo funciona si está abierta la ventana principal de gráficas.

## Pruebas

Las pruebas de caracterización fijan el comportamiento **actual** del código, incluidos los defectos medidos en la auditoría. Ver [`tests/README.md`](tests/README.md).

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

## Herramientas de prueba

[`tools/`](tools/README.md): un simulador serie, un publicador TCP simulado y un suscriptor TCP, todos parametrizados.

## Estructura

| Carpeta | Contenido |
|---|---|
| `Source_Files/`, `Header_Files/` | Aplicación C++ (ventanas, adquisición, datos, video) |
| `Source_Files/PyWindow/` | Mapa offline (Flask + pywebview + CesiumJS) |
| `Source_Py/` | Visor heredado `FRECCIA_XAE` (PyQt6) |
| `assets/` | Recursos gráficos y modelo STL |
| `tests/` | Pruebas de caracterización C++ y Python, *fixtures* |
| `tools/` | Herramientas de prueba |
| `docs/` | Auditoría, arquitectura objetivo, plan de modernización |
| `Others/`, `src/`, `include/` | Prototipos y utilidades anteriores (sin cambios) |

## Ramas

`develop` integra y `main` publica versiones (ver [estrategia de ramas](docs/01-Audit/Branch_Comparison_and_Strategy.md)). La modernización avanza en `feature/modernizacion` y no se fusiona hasta que se revise completa.

## Licencia

Pendiente de decisión ([ADR-0010](docs/02-Architecture/ADRs.md)). Qt Charts, Qt Data Visualization y PyQt6 se distribuyen bajo GPLv3 o licencia comercial; hasta resolverlo, no distribuya binarios.
