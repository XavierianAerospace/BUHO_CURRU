# Pruebas

Red de seguridad de la modernización, creada en la Etapa 0 como **pruebas de caracterización**: fijaban el comportamiento del código tal como lo midió la auditoría, defectos incluidos ([Test_Results](../docs/09-Testing/Test_Results.md), evidencias E1–E10).

- Si una prueba falla sin que se buscara cambiar ese comportamiento, hay una regresión.
- Cuando una etapa corrige un defecto, la prueba que lo fijaba se **invierte en el mismo commit**, para que la corrección quede demostrada. Así se hizo en la Etapa 1 con DAT-01…12, COM-01/02, SEG-01, COD-02 y UI-04 ([Test_Results §4](../docs/09-Testing/Test_Results.md#4-etapa-1--corrección-de-problemas-críticos-2026-11-21)).

Cada prueba indica en su comentario el hallazgo del [registro](../docs/01-Audit/Findings_Register.md) que cubre.

## Qué se prueba

| Suite | Código real bajo prueba | Hallazgos |
|---|---|---|
| `cpp/tst_datacleaner.cpp` | `DataCleaner`: marca, no sustituye | DAT-01, DAT-04, DAT-05, DAT-06 |
| `cpp/tst_parser.cpp` | `TelemetryParser`: parser estricto de la trama serie | DAT-08 |
| `cpp/tst_persistence.cpp` | `SessionWriter` y `TelemetryCsv`: `raw.log`, `samples.csv`, grabaciones, lectores de formatos anteriores | DAT-02, DAT-03, DAT-07, DAT-09, DAT-11 |
| `cpp/tst_sensordata.cpp` | `SensorData::serialize/deserialize` (texto TCP 5000) | DAT-08, DAT-10 |
| `cpp/tst_rangechecker.cpp` | `RangeChecker` (alertas de la UI) | DAT-17 |
| `cpp/tst_sensormanager.cpp` | `SensorManager` real (adquisición, persistencia, publicación, «Ver antiguos», coste por muestra) | DAT-02/04/07/08/10/11, UI-04, REN-01 |
| `cpp/tst_session_exit.cpp` | Ciclo de vida de producción en un proceso aparte (cierre normal y forzado) | DAT-03 |
| `cpp/tst_datatopic.cpp` | `DataTopic` real en 127.0.0.1 con un puerto libre | SEG-01 |
| `python/test_legacy_viewer_tcp.py` | `Source_Py/client_viewer.py::_client_worker` con sockets reales | COM-01, COM-02, DAT-12 |
| `python/test_pywindow_telemetry.py` | `PyWindow/main.py` (`tcp_worker`, parser) | E9, COM-02 |
| `python/test_map_server_routes.py` | `PyWindow/backend/server.py` (Flask) | E10 |
| `python/test_attitude_rotation.py` | `on_attitude_update` de ambos visores sobre pyqtgraph real, contra la matriz ZYX | COD-02 |
| `python/test_legacy_fixtures.py` | Datos del simulador conservados de `build/Source_Py` | TC-REG-03 |
| `python/test_tools.py` | Herramientas de `tools/` | PRU-02 |

## Reglas de diseño

- **Código de producción sin cambios para probarlo.** CMake compila los `.cpp` originales. Las pruebas Python ejecutan las funciones del archivo real. Cuando un módulo no se puede importar sin abrir ventanas (el visor heredado importa PyQt6 WebEngine), se extraen solo las funciones necesarias con `ast`.
- **Sin hardware ni red externa.** `SensorManager` se enlaza con dobles de `DataTopic` y `SerialReader` (`cpp/fakes/`), que implementan la misma interfaz: nunca se abre `COM3`. `DataTopic` real solo se prueba en 127.0.0.1, que no dispara el Firewall de Windows. Los sockets de las pruebas Python escuchan en `127.0.0.1` con un puerto asignado por el sistema.
- **Aislamiento.** Cada prueba usa un directorio temporal propio y fija `BUHO_DATA_DIR` hacia él (`cpp/support/BuhoTestSupport.h`, `tmp_path`). Ninguna escribe en `%LOCALAPPDATA%` ni en el repositorio.
- **Determinismo.** Las pruebas C++ no usan `<random>`: el ruido es un patrón fijo. Las del visor heredado esperan a un efecto observable, el CSV que escribe el visor, antes de enviar el siguiente fragmento TCP. En el mapa offline una pausa breve separa los fragmentos, y el resultado esperado es el mismo aunque lleguen juntos.

## Ejecutar

Desde la raíz del repositorio: C++ con `ctest --preset win-release` (tras compilar) y Python con `python -m pytest tests/python` (dependencias en `python/requirements.txt`).

Qt Test escribe la salida en formato TAP: en Windows, su formato de texto se pierde cuando el proceso no tiene consola, como en la CI o en un IDE. Los resultados JUnit quedan en `out/build/<preset>/test-results/`.

## Lo que todavía no cubren

- La lectura serie real (`SerialReader::onReadyRead`) necesita un puerto virtual (com0com o socat): se cubre en TC-INT-01.
- Las ventanas Qt (`Widget`, `Graph3DWindow`, `InicioWindow`, `TopToolbar`, `WindowManager`) y el video: pruebas de interfaz de la Etapa 4. Mientras tanto, UI-01, UI-03 y UI-10 y el cableado de la grabación REC están verificados leyendo el código.
- El `.exe` del visor generado con PyInstaller (DAT-12 en ejecución).
