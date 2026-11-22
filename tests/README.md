# Pruebas

Red de seguridad de la modernización, creada en la Etapa 0 como **pruebas de caracterización**: fijaban el comportamiento del código tal como lo midió la auditoría, defectos incluidos ([Test_Results](../docs/09-Testing/Test_Results.md), evidencias E1–E10).

- Si una prueba falla sin que se buscara cambiar ese comportamiento, hay una regresión.
- Cuando una etapa corrige un defecto, la prueba que lo fijaba se **invierte en el mismo commit**, para que la corrección quede demostrada. Así se hizo en la Etapa 1 con DAT-01…12, COM-01/02, SEG-01, COD-02 y UI-04 ([Test_Results §4](../docs/09-Testing/Test_Results.md#4-etapa-1--corrección-de-problemas-críticos-2026-11-21)).
- La Etapa 2 añadió las comprobaciones de arquitectura, el hilo de adquisición y el enlace serie ([Test_Results §5](../docs/09-Testing/Test_Results.md#5-etapa-2--reorganización-arquitectónica-2026-11-22)).

Cada prueba indica en su comentario el hallazgo del [registro](../docs/01-Audit/Findings_Register.md) que cubre.

## Qué se prueba

| Suite | Código real bajo prueba | Hallazgos |
|---|---|---|
| `check_core_dependencies.cmake` (`core_dependencies`) | Los includes de `src/core`: solo biblioteca estándar, QtCore y el propio núcleo | ADR-0001, ARQ-09 |
| `check_no_singletons.cmake` (`no_singletons`) | `src/`, `Source_Files/`, `Header_Files/`: ningún `static T* instance()` ni `m_instance` | ARQ-02, ARQ-07 |
| `cpp/tst_datacleaner.cpp` | `DataCleaner`: marca, no sustituye | DAT-01, DAT-04, DAT-05, DAT-06 |
| `cpp/tst_parser.cpp` | `TelemetryParser`: parser estricto de la trama serie, prefijo de emisor | DAT-08, ARQ-06 |
| `cpp/tst_sensordata.cpp` | `SensorData::serialize/deserialize` (texto TCP 5000) | DAT-08, DAT-10 |
| `cpp/tst_rangechecker.cpp` | `RangeChecker` (alertas de la UI), por campo | DAT-17, ARQ-06 |
| `cpp/tst_sessionclock.cpp` | `SessionClock`: cronómetro y «señal perdida» | ARQ-02 |
| `cpp/tst_lineframer.cpp` | `LineFramer`: líneas de más de 1 KB, memoria acotada | COM-13 |
| `cpp/tst_persistence.cpp` | `SessionWriter` y `TelemetryCsv`: `raw.log`, `samples.csv`, grabaciones, lectores de formatos anteriores | DAT-02, DAT-03, DAT-07, DAT-09, DAT-11 |
| `cpp/tst_datatopic.cpp` | `DataTopic` real en 127.0.0.1 con un puerto libre, conectado al bus; cliente que no lee | SEG-01, COM-04 |
| `cpp/tst_serial_reader.cpp` | `SerialReader` real con `QSerialPort` dentro de un hilo, abriendo un puerto que no existe | ARQ-01, COM-05 |
| `cpp/tst_acquisition_worker.cpp` | `AcquisitionWorker` sin hilos: adquisición, persistencia, publicación, «Ver antiguos», enlace serie y reconexión, coste por muestra | DAT-02/04/07/08/10/11, UI-04, REN-01, COM-05, COM-13 |
| `cpp/tst_acquisition_thread.cpp` | `SensorManager` con su hilo: interfaz bloqueada a 200 Hz (y control sin hilo), ráfagas, orden del reinicio, órdenes entre hilos, cierre | ARQ-01, REN-01, COM-05 |
| `cpp/tst_session_exit.cpp` | Ciclo de vida de producción en un proceso aparte, con el hilo de adquisición (cierre normal y forzado) | DAT-03, ARQ-07 |
| `cpp/tst_app_services.cpp` | Biblioteca `buho_app` offscreen: grabación, cronómetro y diálogo serie sin ventanas; ventana 2D alimentada por el bus; indicador COM | ARQ-01, ARQ-02, REN-04, COM-05 |
| `python/test_legacy_viewer_tcp.py` | `Source_Py/client_viewer.py::_client_worker` con sockets reales | COM-01, COM-02, DAT-12 |
| `python/test_pywindow_telemetry.py` | `PyWindow/main.py` (`tcp_worker`, parser) | E9, COM-02 |
| `python/test_map_server_routes.py` | `PyWindow/backend/server.py` (Flask) | E10 |
| `python/test_attitude_rotation.py` | `on_attitude_update` de ambos visores sobre pyqtgraph real, contra la matriz ZYX | COD-02 |
| `python/test_legacy_fixtures.py` | Datos del simulador conservados de `build/Source_Py` | TC-REG-03 |
| `python/test_tools.py` | Herramientas de `tools/` | PRU-02 |

## Reglas de diseño

- **Código de producción sin cambios para probarlo.** Las pruebas enlazan las mismas bibliotecas que la aplicación (`buho_core`, `buho_storage`, `buho_publish`, `buho_app`) o compilan los `.cpp` originales. Las pruebas Python ejecutan las funciones del archivo real. Cuando un módulo no se puede importar sin abrir ventanas (el visor heredado importa PyQt6 WebEngine), se extraen solo las funciones necesarias con `ast`.
- **Sin hardware ni red externa.** La adquisición se enlaza con un doble de `SerialReader` (`cpp/fakes/`) que implementa la misma interfaz: nunca se abre `COM3`. El doble permite simular que el puerto abre o no, una desconexión del USB y una línea demasiado larga, y es seguro entre hilos. El `SerialReader` real solo abre un puerto que no existe. `DataTopic` real solo escucha en 127.0.0.1, que no dispara el Firewall de Windows. Los sockets de las pruebas Python escuchan en `127.0.0.1` con un puerto asignado por el sistema.
- **Aislamiento.** Cada prueba usa un directorio temporal propio y fija `BUHO_DATA_DIR` hacia él (`cpp/support/BuhoTestSupport.h`, `tmp_path`). Ninguna escribe en `%LOCALAPPDATA%` ni en el repositorio.
- **Determinismo.** Las pruebas C++ no usan `<random>`: el ruido es un patrón fijo. Las del visor heredado esperan a un efecto observable, el CSV que escribe el visor, antes de enviar el siguiente fragmento TCP. En el mapa offline una pausa breve separa los fragmentos, y el resultado esperado es el mismo aunque lleguen juntos.
- **Hilos.** Las pruebas con hilos esperan a resultados observables (`QTRY_*`), no a tiempos fijos. Los umbrales de tiempo tienen margen amplio frente a lo medido (hueco máximo < 150 ms frente a 17–25 ms medidos). La prueba de control sin hilo demuestra que el umbral distingue ambos diseños.

## Ejecutar

Desde la raíz del repositorio: C++ con `ctest --preset win-release` (tras compilar) y Python con `python -m pytest tests/python` (dependencias en `python/requirements.txt`).

Qt Test escribe la salida en formato TAP: en Windows, su formato de texto se pierde cuando el proceso no tiene consola, como en la CI o en un IDE. Los resultados JUnit quedan en `out/build/<preset>/test-results/`.

## Lo que todavía no cubren

- La lectura serie real con datos (`SerialReader::onReadyRead`) y la desconexión física del USB necesitan un puerto virtual (com0com o socat) o el hardware: TC-INT-01.
- `Graph3DWindow`, `InicioWindow`, `TopToolbar` y el video: pruebas de interfaz de la Etapa 4. Mientras tanto, UI-01, UI-03 y UI-10 están verificados leyendo el código.
- El tiempo de cuadro de la interfaz (p95) con el simulador: criterio de la Etapa 2 aún sin medir.
- El `.exe` del visor generado con PyInstaller (DAT-12 en ejecución).
