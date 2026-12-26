# Pruebas

Red de seguridad de la modernización, creada en la Etapa 0 como **pruebas de caracterización**: fijaban el comportamiento del código tal como lo midió la auditoría, defectos incluidos ([Test_Results](../docs/09-Testing/Test_Results.md), evidencias E1–E10).

La auditoría del 12 de diciembre de 2026 recoge el fallo que busca cada suite y la respuesta comprobada. El inventario enlaza cada prueba y variante ejecutada con su código y resultado. [Auditoría de robustez y rendimiento](../docs/09-Testing/Test_Results.md#22-auditoría-de-robustez-cobertura-y-rendimiento-2026-12-12) · [Inventario de pruebas](../docs/09-Testing/Test_Case_Inventory.md).

- Si una prueba falla sin que se buscara cambiar ese comportamiento, hay una regresión.
- Cuando una etapa corrige un defecto, la prueba que lo fijaba se **invierte en el mismo commit**, para que la corrección quede demostrada. Así se hizo en la Etapa 1 con DAT-01…12, COM-01/02, SEG-01, COD-02 y UI-04 ([Test_Results §4](../docs/09-Testing/Test_Results.md#4-etapa-1--corrección-de-problemas-críticos-2026-11-21)).
- La Etapa 2 añadió las comprobaciones de arquitectura, el hilo de adquisición y el enlace serie ([Test_Results §5](../docs/09-Testing/Test_Results.md#5-etapa-2--reorganización-arquitectónica-2026-11-22)).
- La Etapa 3 añadió las propiedades de las reglas de calidad, el reproceso determinista, la reproducción con reloj y los esquemas de la sesión ([Test_Results §6](../docs/09-Testing/Test_Results.md#6-etapa-3--modernización-de-datos-2026-11-22)). Invirtió las pruebas del eje X por número de muestra (DAT-13).

Cada prueba indica en su comentario el hallazgo del [registro](../docs/01-Audit/Findings_Register.md) que cubre.

## Qué se prueba

| Suite | Código real bajo prueba | Hallazgos |
|---|---|---|
| `check_core_dependencies.cmake` (`core_dependencies`) | Los includes de `src/core`: solo biblioteca estándar, QtCore y el propio núcleo | ADR-0001, ARQ-09 |
| `check_no_singletons.cmake` (`no_singletons`) | `src/`, `Source_Files/`, `Header_Files/`: ningún `static T* instance()` ni `m_instance` | ARQ-02, ARQ-07 |
| `cpp/tst_datacleaner.cpp` | `DataCleaner`: marca, no sustituye | DAT-01, DAT-04, DAT-05, DAT-06 |
| `cpp/tst_quality_rules.cpp` | Reglas de calidad configurables y sus propiedades: rampa, escalón, ruido, pico aislado, cruce de 360°, faltantes, tasa con el reloj de recepción, sin fix; perfil, SHA-256 y reglas mal formadas | DAT-15, ADR-0004 |
| `cpp/tst_parser.cpp` | `TelemetryParser`: parser estricto de la trama serie, prefijo de emisor | DAT-08, ARQ-06 |
| `cpp/tst_sensordata.cpp` | `SensorData::serialize/deserialize` (texto TCP 5000) | DAT-08, DAT-10 |
| `cpp/tst_rangechecker.cpp` | `RangeChecker` (alertas de la UI), por campo | DAT-17, ARQ-06 |
| `cpp/tst_sessionclock.cpp` | `SessionClock`: cronómetro y «señal perdida» | ARQ-02 |
| `cpp/tst_lineframer.cpp` | `LineFramer`: líneas de más de 1 KB, memoria acotada | COM-13 |
| `cpp/tst_appconfig.cpp` | `AppConfig`: capas, avisos, guardado del archivo del usuario; el esquema, `defaults.json` y el código coinciden | ADR-0008, COM-05, COM-09, DAT-17 |
| `cpp/tst_telemetry_v1.cpp` | Contrato v1: formato, nulls con su calidad, modo, `t_rx_utc` null sin hora de recepción y una referencia fija compartida con Python | COM-03, DAT-16 |
| `cpp/tst_process_supervisor.cpp` | `ProcessSupervisor` con un proceso auxiliar real (`process_probe.cpp`): reinicios, gracia, árbol, aplicación que muere de golpe, control sin Job Object | COM-07, COM-10, COM-12 |
| `cpp/tst_dashboard_viewmodel.cpp` | `DashboardViewModel`: lógica de la ventana 2D sin interfaz; eje X en segundos (la ventana de 5 s muestra 5 s) | COD-01, DAT-13 |
| `cpp/tst_dashboard_snapshot.cpp` | Golden master de la ventana 2D (`fixtures/dashboard_snapshot.txt`, grabado antes de dividirla y regrabado a propósito en la Etapa 3 por el eje de tiempo y el modo archivo) | COD-01, DAT-13 |
| `cpp/tst_offline_map_smoke.cpp` | **Opcional** (`BUHO_MAP_SMOKE=1`): mapa offline real en `--headless`; puertos dinámicos y árbol de procesos al detenerlo | ARQ-03, COM-12 |
| `cpp/tst_gui_frametime.cpp` | **Opcional** (`BUHO_GUI_BENCH=1`): tiempo de cuadro de la ventana 2D a 50 Hz, coste según la duración de la sesión (hasta 2 h de datos) y latencia serie → gráfica; con `BUHO_SOAK_MINUTES=<n>`, soak en tiempo real con CPU, memoria y retraso del bucle por minuto. Offscreen; las largas necesitan `QTEST_FUNCTION_TIMEOUT` | Criterio de la Etapa 2, REN-02, RAS-02 |
| `cpp/tst_view_buffers.cpp` | `SeriesBuffer` y `TrajectoryBuffer`: memoria acotada, reducción que conserva extremos reales y el último punto, trayectoria 3D uniforme y acotada; `LocalTangentPlane`: metros sobre WGS-84, ida y vuelta a grados y misma escala en Este y Norte; `RocketMesh`: el modelo del cohete desde el STL | REN-02, REN-03 |
| `cpp/tst_video_mailbox.cpp` | Buzón de video «el último frame gana» y memoria con la interfaz bloqueada (con un control como antes); con `BUHO_VIDEO_BENCH=1`, 4 flujos reales de ffmpeg recibidos por `VideoSubsystem` | REN-05 |
| `cpp/tst_persistence.cpp` | `SessionWriter` y `TelemetryCsv`: `raw.log`, `samples.csv` con su columna `quality`, `manifest.json`, `events.jsonl`, grabaciones, lectores de formatos anteriores | DAT-02, DAT-03, DAT-07, DAT-09, DAT-11, DAT-15, DAT-18 |
| `cpp/tst_session_tools.cpp` | Reproceso determinista de una sesión grabada por la adquisición real (byte a byte), conversor y exportación, ida y vuelta de precisión, `buho_data` por línea de órdenes, y las sesiones de referencia de los esquemas (`fixtures/session_v1`) | TC-REG-02, DAT-14, DAT-18 |
| `cpp/tst_datatopic.cpp` | `DataTopic` real en 127.0.0.1 con un puerto libre, conectado al bus; cliente que no lee; servidor v1 por TCP | SEG-01, COM-04, COM-03 |
| `cpp/tst_serial_reader.cpp` | `SerialReader` real con `QSerialPort` dentro de un hilo, abriendo un puerto que no existe | ARQ-01, COM-05 |
| `cpp/tst_acquisition_worker.cpp` | `AcquisitionWorker` sin hilos: adquisición, persistencia, manifiesto y eventos, publicación, «Ver antiguos» con reloj, velocidad, pausa y control de flujo, historial acotado, enlace serie y reconexión, coste por muestra | DAT-02/04/07/08/10/11/18/19, UI-04, REN-01, REN-06, COM-05, COM-13 |
| `cpp/tst_acquisition_thread.cpp` | `SensorManager` con su hilo: interfaz bloqueada a 200 Hz (y control sin hilo), ráfagas, orden del reinicio, órdenes entre hilos, cierre; 1 h de datos reproducida sin congelar la interfaz (y control con todo de golpe) | ARQ-01, REN-01, REN-06, COM-05 |
| `cpp/tst_session_exit.cpp` | Ciclo de vida de producción en un proceso aparte, con el hilo de adquisición (cierre normal y forzado) | DAT-03, ARQ-07 |
| `cpp/tst_theme.cpp` | Contraste WCAG de los tokens de los dos temas, QSS desde los tokens y en puntos, ninguna fuente en píxeles, tema guardado, centro de notificaciones y franja de avisos | UI-02, UI-06, UI-08, UI-09 |
| `cpp/tst_trajectory_window.cpp` | Ventana «Trayectoria 3D y cámaras»: fps y resolución medidos en las tarjetas, clic al soltar, arrastre del recuadro de miniaturas desde una miniatura y dentro del área; resolución de la cámara; rótulos en grados; con OpenGL (offscreen se omiten): longitud, latitud y altura (en metros por dentro, misma escala), el cohete en la última posición, color del tema tras reiniciar, doble clic a pantalla completa con la franja de miniaturas, recuadro sobre las vistas, trayectoria en miniatura con una cámara ampliada y tamaño mínimo | UI-01, UI-08, DAT-13, COD-10 |
| `cpp/tst_main_shell.cpp` | Ventana principal offscreen: tabla de equivalencias del Documento 8 §5.6 (≤ 2 clics y atajos), barra de estado y cabecera, confirmaciones, módulos Sesiones, Configuración, Diagnóstico, Visores y Actitud (convención del horizonte), tamaño mínimo con las fuentes del sistema | UI-02, UI-07, UI-08, UI-10, COD-02 |
| `cpp/tst_app_services.cpp` | Biblioteca `buho_app` offscreen: grabación, cronómetro y diálogo serie sin ventanas (que guarda el puerto elegido); ventana 2D alimentada por el bus; reproducción en la ventana 2D (controles, sin mezclar vivo y archivo); indicador COM; visores externos; ventana de inicio; ventana principal opcional | ARQ-01, ARQ-02, ARQ-03, REN-04, REN-06, COM-05, COM-10 |
| `python/test_legacy_viewer_tcp.py` | `Source_Py/client_viewer.py::_client_worker` con sockets reales | COM-01, COM-02, DAT-12 |
| `python/test_pywindow_telemetry.py` | `PyWindow/main.py` (`tcp_worker`, parser) | E9, COM-02 |
| `python/test_map_server_routes.py` | `PyWindow/backend/server.py` (Flask) | E10 |
| `python/test_attitude_rotation.py` | `on_attitude_update` de ambos visores sobre pyqtgraph real, contra la matriz ZYX | COD-02 |
| `python/test_legacy_fixtures.py` | Datos del simulador conservados de `build/Source_Py` | TC-REG-03 |
| `python/test_tools.py` | Herramientas de `tools/` | PRU-02 |
| `python/test_config_contract.py` | `defaults.json` frente al esquema; ambos visores leen `topic.port` del archivo compartido | COM-09 |
| `python/test_contract_v1.py` | Referencia v1 generada en C++ frente al esquema publicado; consumidor de referencia | COM-03, COD-04 |
| `python/test_viewer_security.py` | El visor no tiene mapa 2D ni carga nada de Internet; ajustes de WebEngine de los visores | SEG-04, SEG-05 |
| `cpp/tst_deployment_check.cpp` | Autodiagnóstico de la instalación (`--self-test`): lo imprescindible pasa en el árbol de compilación, un fallo hace fallar el resultado, el informe se escribe. La entrada `app_self_test` ejecuta el propio `XAE_003_Telemetry --self-test` | BLD-01 |
| `python/test_docs.py` | Revisión cruzada documentos ↔ código (`tools/check_docs.py`), documentos generados al día y avisos de la aplicación cubiertos por la guía de solución de problemas | DOC-02 |
| `python/test_packaging_tools.py` | `tools/lock_requirements.py` y `tools/make_sbom.py`: hashes, licencias, hash de cada archivo, determinismo; preset `win-package` reproducible | SEG-02, SEG-08, DEP-02 |
| `python/test_cesium_render.py` | `script.js` del mapa en Node con un Cesium simulado: `requestRenderMode`, un dibujo por dato y estela acotada (se omite sin Node.js) | REN-07 |
| `python/test_session_schema.py` | Sesiones de referencia (generadas en C++) frente a los esquemas de `docs/04-Data/schemas`; el validador `tools/validate_session.py` detecta 18 tipos de error; SHA-256 de las reglas | DAT-14, DAT-18 |

## Reglas de diseño

- **Código de producción sin cambios para probarlo.** Las pruebas enlazan las mismas bibliotecas que la aplicación (`buho_core`, `buho_storage`, `buho_publish`, `buho_app`) o compilan los `.cpp` originales. Las pruebas Python ejecutan las funciones del archivo real. Cuando un módulo no se puede importar sin abrir ventanas (el visor heredado importa PyQt6 WebEngine), se extraen solo las funciones necesarias con `ast`.
- **Referencias grabadas.** El golden master de la ventana 2D, la referencia del contrato v1 y las sesiones de referencia se regeneran solo a propósito (`BUHO_RECORD_SNAPSHOT=1`, `BUHO_RECORD_CONTRACT=1`, `BUHO_RECORD_SESSION=1`) y el cambio se revisa en el diff. Las sesiones de referencia se guardan sin conversión de fin de línea (`.gitattributes`).
- **Sin hardware ni red externa.** La adquisición se enlaza con un doble de `SerialReader` (`cpp/fakes/`) que implementa la misma interfaz: nunca se abre `COM3`. Ninguna prueba toca el archivo de configuración real: `Workspace` fija `BUHO_CONFIG` en un directorio temporal. El doble permite simular que el puerto abre o no, una desconexión del USB y una línea demasiado larga, y es seguro entre hilos. El `SerialReader` real solo abre un puerto que no existe. `DataTopic` real solo escucha en 127.0.0.1, que no dispara el Firewall de Windows. Los sockets de las pruebas Python escuchan en `127.0.0.1` con un puerto asignado por el sistema.
- **Aislamiento.** Cada prueba usa un directorio temporal propio y fija `BUHO_DATA_DIR` hacia él (`cpp/support/BuhoTestSupport.h`, `tmp_path`). Ninguna escribe en `%LOCALAPPDATA%` ni en el repositorio.
- **Determinismo.** Las pruebas C++ no usan `<random>`: el ruido es un patrón fijo. Las del visor heredado esperan a un efecto observable, el CSV que escribe el visor, antes de enviar el siguiente fragmento TCP. En el mapa offline una pausa breve separa los fragmentos, y el resultado esperado es el mismo aunque lleguen juntos.
- **Hilos.** Las pruebas con hilos esperan a resultados observables (`QTRY_*`), no a tiempos fijos. Los umbrales de tiempo tienen margen amplio frente a lo medido (hueco máximo < 150 ms frente a 17–25 ms medidos). La prueba de control sin hilo demuestra que el umbral distingue ambos diseños.

## Ejecutar

Desde la raíz del repositorio: C++ con `ctest --preset win-release` (tras compilar) y Python con `python -m pytest tests/python` (dependencias en `python/requirements.txt`).

Qt Test escribe la salida en formato TAP: en Windows, su formato de texto se pierde cuando el proceso no tiene consola, como en la CI o en un IDE. Los resultados JUnit quedan en `out/build/<preset>/test-results/`.

## Lo que todavía no cubren

- La lectura serie real con datos (`SerialReader::onReadyRead`) y la desconexión física del USB necesitan un puerto virtual (com0com o socat) o el hardware: TC-INT-01.
- `Graph3DWindow` en la CI: su vista 3D necesita OpenGL y las pruebas que la usan se omiten offscreen (en un equipo con pantalla pasan). El video real de las cámaras. UI-03 y los indicadores de la ventana 2D (UI-01) siguen verificados leyendo el código.
- La ventana principal con una persona usándola (prueba de tareas con operadores) y en pantallas reales al 150 % y 200 %: `tst_main_shell` mide offscreen.
- El tiempo de cuadro en el equipo real: `tst_gui_frametime` es una aproximación offscreen, sin las cámaras dibujándose.
- El dibujo de la vista 3D y del video (OpenGL) y la CPU del mapa Cesium en el navegador.
- Los visores con su ventana (pywebview, WebEngine): el mapa se prueba con `--headless` y el visor heredado con pruebas de texto.
- El `.exe` del visor generado con PyInstaller (DAT-12 en ejecución).
- Las reglas de calidad con sesiones reales de vuelo o de banco: las pruebas usan señales sintéticas.
- El reproceso en Linux (TC-REG-02 pide Windows y Linux): solo se ha ejecutado en Windows.
- Los controles de reproducción de la barra superior con una persona usándolos: se prueban offscreen.
