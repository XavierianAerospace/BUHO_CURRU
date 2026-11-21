# Evidencias reproducibles de la auditoría

Arnés usado para **medir** los hallazgos (no para corregirlos). Compila y ejecuta el código de producción **sin modificarlo**. En la Etapa 0 estas mediciones se convirtieron en pruebas de caracterización automáticas en [`tests/`](../../../tests/README.md), que se ejecutan con `ctest` y `pytest`. El arnés se conserva como registro de cómo se obtuvieron las cifras de la auditoría, incluidas las de rendimiento (P1, P2), que no son pruebas de aprobado/fallo.

| Archivo | Qué demuestra | Hallazgos |
|---|---|---|
| [`cpp/main.cpp`](cpp/main.cpp) + [`cpp/CMakeLists.txt`](cpp/CMakeLists.txt) | E1–E7 (limpieza, precisión, parseo), `exit-test` (pérdida al cerrar), P1/P1b (coste por muestra), P2 (scatter 3D) | DAT-01…09, DAT-03, REN-01, REN-03 |
| [`python/py_evidence.py`](python/py_evidence.py) | E8 (framing TCP con sockets reales), E9, E10 (rutas Flask), E11 (imports sin uso) | COM-01, SEG (rutas), COD |
| [`python/euler_check.py`](python/euler_check.py) | Orden de rotaciones del visor vs ZYX | COD-02 |
| [`python/serve_cesium.py`](python/serve_cesium.py) | Sirve la página Cesium (sin TileServer) para inspección en navegador | COM-11, REN-07, SEG-02 |
| [`outputs/`](outputs/) | Salidas obtenidas el 2026-11-20 sobre `develop @ 5b9843f` | — |

## Precauciones

- El código de producción escribe en `../data` y `../Source_Py` **relativo al directorio de trabajo**: ejecute el arnés desde un directorio vacío fuera del repositorio.
- El repositorio versiona carpetas `__pycache__`: ejecute Python con `PYTHONDONTWRITEBYTECODE=1` o sobre una copia exportada (`git archive`) para no modificar archivos versionados.
- `serve_cesium.py` solo escucha en `127.0.0.1`.

## Reproducción (PowerShell, Windows)

El arnés mide el código **auditado** (línea base AS-IS). Desde la Etapa 1 la rama `feature/modernizacion` ya no contiene `FileHelper.cpp` ni el comportamiento medido, así que se compila contra una exportación del tag de línea base. El parámetro `BUHO_SOURCE_ROOT` indica esa exportación.

Exportar la línea base:

```powershell
New-Item -ItemType Directory -Force $env:TEMP\buho-baseline | Out-Null; git archive baseline-2026-11-develop | tar -x -C $env:TEMP\buho-baseline
```

Compilar el arnés C++ (Qt 6.7.3 MinGW):

```powershell
$env:PATH = "C:\Qt\Tools\mingw1120_64\bin;C:\Qt\6.7.3\mingw_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;$env:PATH"
cmake -S docs\01-Audit\evidence\cpp -B $env:TEMP\buho-evidence-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.7.3/mingw_64 -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1120_64/bin/g++.exe -DBUHO_SOURCE_ROOT=$env:TEMP/buho-baseline
cmake --build $env:TEMP\buho-evidence-build
```

Ejecutar desde un directorio de trabajo vacío:

```powershell
New-Item -ItemType Directory -Force $env:TEMP\buho-evidence-run\work | Out-Null; Set-Location $env:TEMP\buho-evidence-run\work; & $env:TEMP\buho-evidence-build\buho_evidence.exe
```

Prueba de pérdida al cerrar (resultado esperado hoy: archivo de 0 bytes):

```powershell
New-Item -ItemType Directory -Force $env:TEMP\buho-exit\work | Out-Null; Set-Location $env:TEMP\buho-exit\work; & $env:TEMP\buho-evidence-build\buho_evidence.exe exit-test; Get-ChildItem ..\data\clean_session_*.csv | Select-Object Name, Length
```

Evidencias Python (desde la raíz del repo, sin escribir `.pyc`):

```powershell
$env:PYTHONDONTWRITEBYTECODE = "1"; python docs\01-Audit\evidence\python\py_evidence.py .
```

```powershell
python docs\01-Audit\evidence\python\euler_check.py
```

## Resultados de referencia

Ver [`outputs/evidence-output.txt`](outputs/evidence-output.txt), [`outputs/py-evidence-output.txt`](outputs/py-evidence-output.txt) y el resumen en [Test_Results.md](../../09-Testing/Test_Results.md). Los tiempos (P1/P1b) dependen del equipo y del antivirus; los resultados funcionales (E1–E8) son deterministas (semilla fija).
