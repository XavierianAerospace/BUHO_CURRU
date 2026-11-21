# Pruebas de caracterización (Etapa 0)

Estas pruebas **fijan el comportamiento actual** del código, incluidos los defectos que midió la auditoría ([Test_Results](../docs/09-Testing/Test_Results.md), evidencias E1–E10). Su objetivo es detectar cualquier cambio de comportamiento durante la modernización:

- Si una prueba falla sin que se buscara cambiar ese comportamiento, hay una regresión.
- Si la [Etapa 1](../docs/11-Roadmap/Modernization_Plan.md) corrige un defecto (p. ej. DAT-01), la prueba correspondiente se **invierte en el mismo cambio**, para que la corrección quede demostrada.

Cada prueba indica en su comentario el hallazgo del [registro](../docs/01-Audit/Findings_Register.md) que caracteriza.

## Qué se prueba

| Suite | Código real bajo prueba | Hallazgos |
|---|---|---|
| `cpp/tst_datacleaner.cpp` | `DataCleaner` | DAT-01 (3σ con realimentación), DAT-04, DAT-05, DAT-06 |
| `cpp/tst_persistence.cpp` | `FileHelper` vía `DataCleaner` | DAT-02 (3 decimales, hora del PC), DAT-03, DAT-09, formatos CSV |
| `cpp/tst_sensordata.cpp` | `SensorData::serialize/deserialize` (payload TCP 5000) | DAT-08 |
| `cpp/tst_rangechecker.cpp` | `RangeChecker` (alertas de la UI) | DAT-17 |
| `cpp/tst_sensormanager.cpp` | `SensorManager` real (parser serie, persistencia, publicación, «Ver antiguos») | DAT-02/04/08, UI-04 |
| `cpp/tst_session_exit.cpp` | Ciclo de vida de producción en un proceso aparte | DAT-03 |
| `python/test_legacy_viewer_tcp.py` | `Source_Py/client_viewer.py::_client_worker` con sockets reales | COM-01 (E8), COM-02, DAT-12 |
| `python/test_pywindow_telemetry.py` | `PyWindow/main.py` (`tcp_worker`, parser) | E9, COM-02 |
| `python/test_map_server_routes.py` | `PyWindow/backend/server.py` (Flask) | E10 |
| `python/test_attitude_rotation.py` | `on_attitude_update` de ambos visores sobre pyqtgraph real | COD-02 |
| `python/test_legacy_fixtures.py` | Datos del simulador conservados de `build/Source_Py` | TC-REG-03 |
| `python/test_tools.py` | Herramientas de `tools/` | PRU-02 |

## Reglas de diseño

- **Código de producción sin modificar.** CMake compila los `.cpp` originales. Las pruebas Python ejecutan las funciones del archivo real. Cuando un módulo no se puede importar sin abrir ventanas (el visor heredado importa PyQt6 WebEngine), se extrae solo la función con `ast`.
- **Sin hardware ni red externa.** `SensorManager` se enlaza con dobles de `DataTopic` y `SerialReader` (`cpp/fakes/`), que implementan la misma interfaz. Nunca se abre `COM3` ni el puerto 5000 en `0.0.0.0`. Los sockets de las pruebas Python escuchan en `127.0.0.1` con un puerto asignado por el sistema.
- **Aislamiento.** El código escribe en `../data` relativo al directorio de trabajo, así que cada prueba trabaja en un directorio temporal propio (`cpp/support/BuhoTestSupport.h`, `tmp_path`).
- **Determinismo.** Las pruebas C++ no usan `<random>`: el ruido es un patrón fijo. Las del visor heredado esperan a un efecto observable, el CSV que escribe el visor, antes de enviar el siguiente fragmento TCP. En el mapa offline una pausa breve separa los fragmentos, y el resultado esperado es el mismo aunque lleguen juntos.

## Ejecutar

Desde la raíz del repositorio: C++ con `ctest --preset win-release` (tras compilar) y Python con `python -m pytest tests/python` (dependencias en `python/requirements.txt`).

Qt Test escribe la salida en formato TAP: en Windows, su formato de texto se pierde cuando el proceso no tiene consola, como en la CI o en un IDE. Los resultados JUnit quedan en `out/build/<preset>/test-results/`.

## Lo que todavía no cubren

- La lectura serie real (`SerialReader::onReadyRead`) necesita un puerto virtual (com0com o socat): se cubre en TC-INT-01 (Etapa 1).
- El servidor TCP real de `DataTopic` (escucha en `0.0.0.0:5000`): se prueba al corregir SEG-01 en la Etapa 1. Abrirlo desde una prueba dispararía el aviso del Firewall de Windows en los equipos de desarrollo.
- Las ventanas Qt (`Widget`, `Graph3DWindow`, `InicioWindow`) y el video: pruebas de interfaz de la Etapa 4.
