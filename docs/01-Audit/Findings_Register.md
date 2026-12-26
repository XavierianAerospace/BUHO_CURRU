# Registro de hallazgos (Fase XVII)

> **Línea base auditada** — `develop` @ `5b9843f` (= `origin/develop`), `origin/main` @ `2cceb50`, `main` local @ `c5bd8d1` (merge no publicado, árbol idéntico a `develop`).
> Fecha: 2026-11-20. Las ubicaciones `archivo:línea` se refieren a `develop` salvo indicación.
> Evidencias reproducibles en [`evidence/`](evidence/README.md) y resultados en [`../09-Testing/Test_Results.md`](../09-Testing/Test_Results.md).

## Convenciones

| Campo | Valores |
|---|---|
| **Severidad** | CRÍTICO · ALTO · MEDIO · BAJO · INFORMATIVO |
| **Confianza** | **Medido** (prueba ejecutada) · **Código** (confirmado leyendo el código / semántica documentada de la librería) · **Ejecución** (observado ejecutando) · **Hipótesis** (pendiente de validación — no se presenta como error confirmado) |
| **Método** | RC revisión de código · GR git/grep · ME medición con arnés (E1–E8, P1–P2) · EJ ejecución real (build, navegador, arranque) · DL documentación/fuente de librería |
| **Prioridad** | P0 inmediato (Etapa 1) · P1 fundacional (Etapas 0–2) · P2 modernización (Etapas 3–6) · P3 oportunista |
| **Esfuerzo** (estimación, no medición) | XS ≤ 2 h · S ≤ 1 día · M 2–4 días · L 1–2 semanas · XL > 2 semanas |
| **Riesgo de corrección** | B bajo · M medio · A alto (probabilidad de regresión) |

## Resumen cuantitativo

| Área | CRÍTICO | ALTO | MEDIO | BAJO | INFO | Total |
|---|---:|---:|---:|---:|---:|---:|
| Arquitectura (ARQ) | 0 | 4 | 4 | 2 | 0 | 10 |
| Código (COD) | 0 | 2 | 5 | 4 | 0 | 11 |
| Datos (DAT) | 3 | 9 | 6 | 1 | 0 | 19 |
| Comunicación (COM) | 0 | 3 | 8 | 2 | 0 | 13 |
| Seguridad (SEG) | 0 | 2 | 6 | 2 | 2 | 12 |
| Rendimiento (REN) | 0 | 1 | 5 | 3 | 1 | 10 |
| Interfaz (UI) | 0 | 4 | 6 | 2 | 0 | 12 |
| Dependencias (DEP) | 0 | 1 | 2 | 1 | 0 | 4 |
| Docker (DKR) | 0 | 1 | 0 | 0 | 0 | 1 |
| Compilación (BLD) | 0 | 1 | 2 | 1 | 1 | 5 |
| Repositorio/Git (GIT) | 0 | 2 | 1 | 1 | 0 | 4 |
| Documentación (DOC) | 0 | 1 | 1 | 0 | 0 | 2 |
| Pruebas (PRU) | 0 | 1 | 1 | 0 | 0 | 2 |
| **Total** | **3** | **32** | **47** | **19** | **4** | **105** |

## Seguimiento de la modernización

Estado en la rama `feature/modernizacion`, que **no está fusionada** en `develop` ni en `main`: mientras no se fusione, estos hallazgos siguen abiertos en esas ramas. Los hallazgos que no aparecen en la tabla siguen abiertos. Evidencias en Test_Results: [§3 Etapa 0](../09-Testing/Test_Results.md#3-etapa-0--red-de-pruebas-de-caracterización-2026-11-21), [§4 Etapa 1](../09-Testing/Test_Results.md#4-etapa-1--corrección-de-problemas-críticos-2026-11-21) y [§5 Etapa 2](../09-Testing/Test_Results.md#5-etapa-2--reorganización-arquitectónica-2026-11-22), [§6 Etapa 3](../09-Testing/Test_Results.md#6-etapa-3--modernización-de-datos-2026-11-22) y [§7 Etapa 4](../09-Testing/Test_Results.md#7-etapa-4--modernización-de-interfaces-2026-12-01) [§8 Etapa 5](../09-Testing/Test_Results.md#8-etapa-5--optimización-2026-12-02) y [§9 Etapa 6](../09-Testing/Test_Results.md#9-etapa-6--distribución-2026-12-02) y [§11, pendientes tras la Etapa 7](../09-Testing/Test_Results.md#11-pendientes-atacados-tras-la-etapa-7-2026-12-03).

| Hallazgo | Etapa | Estado | Evidencia |
|---|---|---|---|
| GIT-01 | E0 | **Resuelto en la rama**: 2.216 artefactos fuera del índice (siguen en disco), `.gitignore` raíz, control en la CI | R-32 · commit `aacb195` |
| GIT-03 | E0 | **Resuelto en la rama**: archivos de IDE ignorados y fuera del índice | `aacb195` |
| SEG-07 | E0 | **Parcial**: binarios, IDE y logs fuera del índice. Siguen en el historial, que no se reescribe por regla del encargo | `aacb195` |
| GIT-02 | E0 | **Parcial**: tags locales `baseline-2026-11-develop` y `baseline-2026-11-main`, sin publicar. La sincronización de `main` por PR queda pendiente: el usuario pidió no tocar las ramas principales hasta revisar todo | — |
| PRU-01 | E0 | **Parcial**: la Etapa 0 dejó 100 pruebas (72 C++, 28 Python); tras la Etapa 6 pasan en local 362 casos C++, 2 comprobaciones de arquitectura, el autodiagnóstico del ejecutable y 119 pruebas Python. La CI pasa en GitHub desde el 2026-12-03 (R-169); 373 casos C++ y 156 Python el 2026-12-05 (R-175); 455 comprobaciones C++ y 172 Python el 2026-12-12 (R-201) | R-27…R-31, R-34, R-52, R-53, R-105, R-106, R-120, R-121, R-133, R-134 |
| PRU-02 | E0 | **Resuelto en la rama**: herramientas parametrizadas y probadas en `tools/` | `tests/python/test_tools.py` |
| BLD-03 | E0 | **Resuelto en la rama**: `CMakePresets.json` verificado en un clon limpio y en la CI de GitHub (presets `ci-windows` y, desde el 2026-12-06, `ci-linux`) | R-25, R-26, R-31, R-169, R-180 |
| DOC-01 | E0, E7 | **Parcial**: README con compilación, ejecución, pruebas, paquetes y estructura; desde la Etapa 7, manual de usuario, de instalación, guía de desarrollo, SAD y SDD. El criterio de aceptación exige que lo valide un integrante nuevo instalando desde cero | `README.md`, `docs/README.md` |
| DEP-02 | E0, E6 | **Parcial**: `requirements.txt` por componente con versiones observadas; desde la Etapa 6, bloqueos con hashes de los dos visores (y del contenedor del mapa) que se instalan con `--require-hashes`. `tools/` y `tests/python` siguen sin bloqueo | `Source_Py/`, `Source_Files/PyWindow/`, `tools/`, `tests/python/` |
| DAT-01 | E1 | **Resuelto en la rama**: la limpieza marca y no sustituye; historial con valores crudos, sin realimentación. Ascenso conservado 120/120 | R-38 · `eecf83f` |
| DAT-02 | E1 | **Resuelto en la rama**: `samples.csv` con precisión completa; ida y vuelta exacta | R-41 |
| DAT-03 | E1 | **Resuelto en la rama**: cierre en `aboutToQuit` y vaciado cada segundo; prueba en proceso aparte (normal y forzado). Desde la Etapa 3 el manifiesto distingue una sesión interrumpida (`state: open`). Sin archivo `.partial` recuperable, que queda para la Etapa 6 (TC-DIST-08) | R-43, R-90 |
| DAT-04 | E1 | **Resuelto en la rama**: valor original más bandera `invalid`, sin publicar; sin constantes fabricadas | R-40 |
| DAT-05 | E1 | **Resuelto en la rama**: servo 0° válido | R-40 |
| DAT-06 | E1, E3 | **Resuelto en la rama**: estadística circular para roll, pitch y yaw; desde la Etapa 3, diferencias circulares sin trigonometría y ventana de Hampel desenvuelta (giros de más de media vuelta en la ventana) | R-39, R-87 |
| DAT-07 | E1, E3 | **Resuelto en la rama**: `raw.log` con cada línea recibida (bytes exactos, `seq`, hora UTC y monótona, estado). Desde la Etapa 3 se reprocesa de forma determinista (`buho_data reprocess`) | R-41, R-42, R-91 |
| DAT-08 | E1 | **Resuelto en la rama**: parser estricto; nunca 0 implícito | R-42 |
| DAT-09 | E1 | **Resuelto en la rama**: `gps_date`, `gps_time`, `t_rx_utc` y `t_rx_mono_ns` por muestra | R-41 |
| DAT-10 | E1 | **Resuelto en la rama**: «Reiniciar» no publica datos | `tst_acquisition_worker` (antes `tst_sensormanager`) |
| DAT-11 | E1 | **Resuelto en la rama**: REC en formato `samples.csv`, independiente de la ventana 2D y reproducible. Sin prueba automatizada del cableado `WindowManager` | `tst_persistence` |
| DAT-12 | E1, E7 | **Resuelto en la rama**: CSV del visor en la carpeta de datos del usuario; comprobado con el `.exe` congelado lanzado desde otra carpeta (ninguno dentro del visor) | R-157 |
| DAT-17 | E1 | **Resuelto en la rama**: umbrales con `BUHO_PRESSURE_WARN` y `BUHO_PRESSURE_CRIT`; los valores por defecto no cambian | `tst_rangechecker` |
| COM-01 | E1 | **Resuelto en la rama**: reensamblado de líneas; 121/121 cortes correctos | R-46 |
| COM-02 | E1 | **Resuelto en la rama**: reconexión cada segundo | R-46 |
| SEG-01 | E1 | **Resuelto en la rama**: 127.0.0.1 por defecto y límite de 8 clientes; medido con la aplicación completa (solo 127.0.0.1:5000 y :5010). El modo LAN con token es de la Etapa 2 | R-45, R-173 |
| UI-01 | E1 | **Resuelto en la rama**: indicadores medidos o «—», también en las tarjetas de cámara (fps y resolución medidos) y, desde el 2026-12-12, en el rótulo del mapa (decía «Alt 0.0 m» sin tener altura) y en la actitud del visor antes del primer dato. Visto en pantalla con datos | R-183, R-196, R-198 |
| UI-03 | E1 | **Resuelto en la rama**: «solo mapa» mantiene la app viva hasta cerrar el visor; usado en pantalla con las tres ventanas | R-172, R-196 |
| UI-04 | E1 | **Resuelto en la rama**: estado de recepción único y restaurado tras «Ver antiguos»; una carga fallida no lo cambia | `tst_acquisition_worker`, `tst_acquisition_thread` |
| REN-01 | E1, E2 | **Resuelto en la rama**: 13–14 µs/muestra con escritura bufferizada (objetivo ≤ 200 µs). Desde la Etapa 2 corre en el hilo de adquisición: 14,2 µs conectado a la red y 47–78 µs en batería | R-44, R-58 |
| COD-02 | E1, E4 | **Parcial**: ZYX en ambos visores (tolerancia 1e-3). Desde la Etapa 4, módulo Actitud nativo (ADR-0012) con horizonte artificial y convención comprobada; el modelo 3D va en el visor, junto al mapa 3D, por decisión del equipo (2026-12-05, R-172). Falta validar la convención con el computador de vuelo | R-47, R-117 |
| ARQ-04 | E1, E7 | **Resuelto en la rama**: datos en `%LOCALAPPDATA%\BUHO_CURRU` o `BUHO_DATA_DIR`, recursos compilados, visor buscado sin depender del directorio de trabajo y, desde la Etapa 7, el modelo STL del visor encontrado también junto al programa y empaquetado | R-157, `test_viewer_resources.py` |
| ARQ-08 | E1 | **Resuelto en la rama**: `resources.qrc` compilado | R-48 |
| ARQ-01 | E2 | **Resuelto en la rama**: serie, parser, calidad, disco y publicación en el hilo `adquisicion`; la interfaz usa la fachada `SensorManager`. Con la interfaz bloqueada 500 ms, 0 muestras perdidas y marcas de recepción a tiempo. Tiempo de cuadro aproximado offscreen: p95 4,8–4,9 ms a 50 Hz. El disco se escribe en ese mismo hilo (sin escritor aparte) y la cola hacia la interfaz no está acotada. Falta medir en el equipo real | R-56, R-57, R-62, R-81 · `93cb058` |
| ARQ-02 | E2 | **Resuelto en la rama**: cronómetro y «señal perdida» en `SessionClock`; diálogo serie independiente de las ventanas; REC ya lo era desde la Etapa 1. Probado sin ninguna ventana | R-63 · `f32721e`, `cf335a0` |
| ARQ-06 | E2 | **Resuelto en la rama**: `RangeChecker` por `SensorField` (mismos umbrales); el prefijo `#ID:` se quita en el parser | `tst_rangechecker`, `tst_parser` · `7a71938` |
| ARQ-07 | E2 | **Resuelto en la rama**: raíz de composición con propietario explícito. Cierre ordenado: grabación, adquisición (se espera a su hilo, 5 s como máximo) y video (5 s como máximo) | R-43, R-55 · `f32721e`, `93cb058` |
| ARQ-09 | E2 | **Resuelto en la rama**: Qt 3D retirado de la compilación y de la CI | R-54 · `8cc66ae` |
| COD-03 | E2 | **Resuelto en la rama**: los `static` locales con estado de la ventana 2D (índice, `RangeChecker`, contador de colores) pasan a miembros y la instancia única forzada se retiró con COD-08. Quedan solo dos tablas constantes (paleta y escala de tiempo) | `7a71938`, `f32721e` |
| COD-06 | E2 | **Resuelto en la rama**: retirados `TopToolbar::updateSerialConfig`, `WindowManager::isMapActive`, el diálogo serie duplicado, `abrirVentana3DDesdeExterno`, `rawPacketReceived`/`decodeRawPacket` (nunca emitida), `InicioWindow::onError/onFinished` (sin conexiones), la señal `serialConfigChanged` (sin receptores) y 10 `QLabel` por gráfica que nunca se mostraban. `getVectorData` sigue en la fachada: lo usan las pruebas | `8cc66ae`, `f32721e`, `e3ae3dd`, `66a7eee`, `70eef82` |
| COD-08 | E2 | **Resuelto en la rama**: el constructor de la ventana 2D ya no hace `close(); return;` | `f32721e` |
| COD-09 | E2 | **Resuelto en la rama**: prototipo «Atenea» retirado; archivado en la etiqueta local `archive/legacy-2026-11` | `8cc66ae` |
| COD-10 | E2 | **Parcial**: `-Wall -Wextra` en todos los objetivos con 0 avisos, y `-Werror` en el preset de CI. De lo demás del hallazgo (QObjects con lógica en cabeceras), la de `PiPContainer` (Graph3DWindow.h:36-97) pasó a su `.cpp` (R-183); el resto no se ha revisado | R-51 · `8cc66ae` · R-183 |
| COM-04 | E2 | **Resuelto en la rama**: más de 1 MB pendiente para un cliente → sus mensajes se descartan y se cuentan | `tst_datatopic` · `7a71938` |
| COM-05 | E2 | **Resuelto en la rama, pendiente de hardware**: máquina de estados del enlace con reintento 1–8 s, errores del puerto tratados y estado visible. El puerto elegido en «Configurar COM» se guarda y se usa en el siguiente arranque. Probado con el doble y con el adaptador real sobre un puerto inexistente. Falta la desconexión física del USB | R-59, R-60, R-63, R-70 · `93cb058`, `e65eb1d` |
| COM-13 | E2 | **Resuelto en la rama**: líneas de más de 1 KB descartadas, contadas y registradas como `overlong`; memoria acotada | R-61 · `93cb058` |
| REN-04 | E2 | **Resuelto en la rama**: las vistas reciben la muestra tipada del bus; ningún consumidor C++ reparsea el texto | R-63 · `7a71938` |
| COM-06 | E2 | **Resuelto en la rama**: puertos de las cámaras desde `video.ports` (mismos 5600–5603). `Instrucciones.txt` decía 5616 para la cámara 4: corregido | `e65eb1d` |
| COM-09 | E2 | **Resuelto en la rama**: un archivo de configuración leído por la app C++ y por los dos visores Python | R-71 · `e65eb1d` |
| COM-10 | E2 | **Resuelto en la rama**: `ProcessSupervisor` arranca sin bloquear, reinicia si el visor falla, lo detiene con gracia y registra su salida; parada probada | R-72 · `e3ae3dd` |
| COM-07 | E2 | **Resuelto en la rama (Windows)**: con la aplicación en su Job Object, un proceso lanzado con un `QProcess` suelto, como ffmpeg, muere con ella aunque termine de golpe. Probado con un proceso equivalente; no con ffmpeg y cámaras reales | R-72 · `e3ae3dd` |
| COM-12 | E2 | **Resuelto en la rama**: al detener el mapa termina todo su árbol (python, cmd, node), medido con el mapa real. Con el Python de Microsoft Store, tras un cierre anómalo de la app podrían quedar | R-72, R-73 · `e3ae3dd` |
| ARQ-03 | E2 | **Parcial**: el mapa 3D está dentro del visor (2/3 de su ventana, con el ángulo de ataque), por decisión del equipo (2026-12-05); la app arranca el servidor del mapa sin ventana y lo detiene con el visor, comprobado con el paquete (R-172). Falta la fase de teselas raster de ADR-0005 | R-73, R-74 · `e3ae3dd` |
| ARQ-05 | E2 | **Parcial**: retirados del árbol, sin referencias y archivados en `archive/legacy-2026-11`: los originales de las herramientas de `tools/`, `client_viewer2.py`, `ventana_extra.py`, `stl_rotator_pyglet.py`, `Map/Map.*` y el prototipo QML `MapViewer/`. Quedan dos visores Python con funciones parecidas (heredado y `PyWindow/client_viewer.py`) y dos `.spec` | `70eef82` |
| COD-01 | E2 | **Resuelto en la rama**: `DashboardViewModel` con pruebas unitarias, `ChartPanel` reutilizable y ninguna función de la ventana 2D de más de 80 líneas; sin cambios visibles (golden master) | R-76, R-77 · `66a7eee` |
| COD-04 | E2 | **Parcial**: en C++ un solo parser (`TelemetryParser`) y un contrato v1 con pruebas en C++ y Python. Los visores Python siguen leyendo el CSV con su propio parser hasta pasarse a v1 | R-78 · `371cd66` |
| COD-05 | E2 | **Resuelto en la rama**: 0 `catch(...)`; los `except` silenciosos de los visores y el mapa informan del fallo o documentan por qué se ignoran | R-80 · `70eef82` |
| COD-07 | E2 | **Parcial**: puertos, rutas, umbrales y plazos en la configuración con esquema. Los estilos QSS en línea y los *design tokens* son de la Etapa 4 | `e65eb1d` |
| COM-03 | E2 | **Resuelto en la rama**: contrato v1 (JSON por línea en `topic.v1Port`) publicado en el ICD y en un esquema, con pruebas de contrato en C++ y Python. Los visores actuales aún no lo consumen | R-78 · `371cd66` |
| SEG-04 | E2 | **Resuelto en el código**: ajustes seguros de WebEngine (solo se mantiene lo que el mapa en línea necesita), sin agente de usuario falso y Leaflet de la CDN con SRI. Desde el 2026-12-05 el visor ya no tiene el mapa 2D ni carga nada de Internet: muestra el mapa 3D local, comprobado abriéndolo (R-172) | R-79, R-172 · `70eef82` |
| SEG-05 | E2 | **Resuelto en la rama**: sin flags de Chromium inseguros ni importaciones de WebEngine sin uso | R-79 · `70eef82` |
| DAT-13 | E3 | **Resuelto en la rama**: eje en segundos desde la primera muestra (`t_rx_mono_ns`) en la ventana 2D y en la vista 3D; a 5 Hz la ventana de 5 s muestra 5 s. La vista 3D (OpenGL) se prueba con `tst_trajectory_window` en un equipo con pantalla (offscreen se omite); desde el 2026-12-06 sus ejes son longitud, latitud y altura (en metros por dentro, R-184, R-188) | R-97 · `0597970` · R-184, R-188 |
| DAT-14 | E3 | **Resuelto en la rama, pendiente de la CI de GitHub**: `samples.csv` v1 y `raw.log` con esquema publicado (Table Schema) y validador (`tools/validate_session.py`) que la CI ejecuta sobre sesiones de referencia generadas por el código. Los archivos antiguos (encabezado duplicado, sin encabezado, `Presion`/`Presión`) se siguen leyendo y se convierten con `buho_data convert`. Se escribe UTF-8 sin BOM, como el resto de formatos (el lector acepta BOM) | R-98 · `d956719` |
| DAT-15 | E3 | **Resuelto en la rama**: el motivo de cada marca por campo queda en la columna `quality` (`out_of_range`, `rate_exceeded`, `spike`, `no_fix`) y las reglas aplicadas, con su SHA-256, en el manifiesto | R-86, R-90 · `afd8e4b` |
| DAT-16 | E2, E3 | **Resuelto en la rama**: `mode: replay` en el contrato v1 (Etapa 2); desde la Etapa 3 la reproducción va a su ritmo, sin hora de recepción inventada (`t_rx_utc` null) y con secuencia también en los formatos que no la guardaban (antes el contrato v1 anunciaba una sesión por muestra) | R-78, R-99 · `c9da206`, `f2ccea6` |
| DAT-18 | E3 | **Resuelto en la rama**: diccionario y esquemas versionados, identificador de sesión, manifiesto y eventos; `seq` por línea desde la Etapa 1 y en el contrato v1. Desde el 2026-12-12 la sesión en vivo del contrato v1 es la de la carpeta en disco (`session_id`) | R-90, R-98, R-199 · `ad6075a`, `d956719` |
| DAT-19 | E3 | **Resuelto en la rama**: historial acotado a 10.000 muestras (solo diagnóstico y pruebas) | R-100 · `c9da206` |
| REN-06 | E3 | **Resuelto en la rama**: reproducción con reloj, velocidad, pausa y control de flujo, en el hilo de adquisición y sin cargar el archivo en memoria; con 1 h de datos ningún evento de la interfaz espera más de 16 ms. Falta usar los controles con una persona | R-94, R-95, R-96 · `c9da206` |
| UI-02 | E4 | **Parcial**: centro de notificaciones con franja, agrupación y reconocimiento; recibe enlace serie, escritura, señal, reproducción, configuración y procesos supervisados. Los fallos internos del visor y del mapa Python no llegan (solo su caída) | R-112 |
| UI-05 | E4, E7 | **Resuelto en la rama**: HDOP y satélites sin «°», decimales por magnitud, títulos de tarjetas corregidos, 4 servos (los de la trama), la opción del visor como «Visor de actitud y mapa» y, desde la Etapa 7, «Actitud» en el visor PyWindow | R-111, R-114, R-157 |
| UI-06 | E4 | **Resuelto en la rama**: estado con icono y texto, insignia en las gráficas, sin parpadeo, reconocimiento en el centro de notificaciones | R-111, R-112 |
| UI-07 | E4 | **Parcial**: ventana principal con navegación por módulos, cabecera y barra de estado; todo a ≤ 2 clics; «pantalla actual» marcada; calibraciones ocultas tras `ui.showCalibration`. Opcional (`ui.shell`) hasta la prueba con operadores | R-113 |
| UI-08 | E4 | **Parcial**: fuentes en puntos y tamaños de ventana ajustables. Se verificó el diseño completo al 150 % en 1920×1080; al 200 % todavía se recortan ejes, indicadores y tarjetas. Falta adaptar vistas a 960×540 lógicos y verificarlo en pantalla | R-110, R-118, R-179, R-185, R-200 |
| UI-09 | E4 | **Resuelto en la rama**: tokens, QSS generada y tema claro/oscuro guardado. Las gráficas de la ventana 2D clásica no tomaban el fondo del tema (texto claro sobre blanco); corregido con prueba | R-109, R-110, R-171 |
| UI-11 | E7 | **Resuelto en la rama**: textos propios en español; los de Qt (botones estándar de los diálogos) con su traducción al español, instalada con el paquete e informada por el autodiagnóstico. Sin `tr()` ni `.ts`: la interfaz es solo en español | R-178 |
| UI-10 | E1, E4 | **Resuelto en la rama**: confirmación al empezar una sesión nueva y al salir con una grabación en curso | R-115 |
| UI-12 | E4 | **Resuelto en la rama**: puertos reales con su descripción, sin selector de sistema operativo, botón «Actualizar» | `tst_app_services` |
| DOC-02 | E7 | **Resuelto en la rama**: la configuración y los puertos se documentan **generados** desde `config/defaults.json` y su esquema; `README_MAPA.md` ya no dice que Node.js y TileServer-GL se instalan solos ni que el mapa funciona en Docker o compilado; `tools/check_docs.py` comprueba en cada `pytest` que lo citado en los documentos existe | `test_docs.py` |
| GIT-04 | E7 | **Resuelto en la rama**: convención de mensajes documentada en la [guía de desarrollo §7](../10-Maintenance/Development.md#7-git) y seguida en los commits de la modernización | — |
| SEG-03 | E7 | **Resuelto en la rama**: medido, el receptor CLI escuchaba solo en 127.0.0.1 (no en todas las interfaces); `video.bind` lo hace explícito y configurable (127.0.0.1 por defecto) y el modo biblioteca ya no usa `0.0.0.0` fijo. Falta confirmar con el equipo de dónde emiten las cámaras reales | R-152 |
| SEG-06 | E7 | **Resuelto en la rama**: ffmpeg configurado o junto a la aplicación antes que el del `PATH`; TileServer-GL desde `TILESERVER_GL_BIN` o la carpeta npm del usuario antes que el `PATH`, sin `.ps1` del `PATH` con `Bypass` y con `npx --no` | R-153 |
| BLD-02 | E7 | **Resuelto en la rama**: `BUHO_VIDEO_BACKEND` (AUTO, CLI, LIB) exige las cuatro bibliotecas; LIB falla diciendo qué falta; `HAS_FFMPEG` solo en `buho_app` | R-154 |
| COM-11 | E7 | **Resuelto en la rama**: aviso visible en la página del mapa sin teselas, comprobado ejecutando `script.js`; el mapa con teselas, visto con el `.mbtiles` del planeta en el visor | R-158, R-194, R-196 |
| ARQ-10 | E7 | **Resuelto en la rama**: nombre decidido por el equipo; el ejecutable fue `BUHO_CURRU_XAE_003.exe` (BUHO_CURRU + XAE + 003) y, desde el 2026-12-06, `XAE_003_Telemetry.exe` (aplicación 003 de XAE), con el visor `XAE_003_Visor` (antes FRECCIA_XAE) y los títulos de ventana «XAE_003_Telemetry - …». La carpeta de datos sigue siendo `BUHO_CURRU` para conservar la configuración y las sesiones | R-162, R-192 |
| REN-02 | E5 | **Parcial**: memoria y puntos dibujados acotados, refresco agrupado hasta 40 Hz y precarga reducida al seguir datos. Con 120 min acumulados, la vista de 60 s dio 5,5 ms p95. «Máx» dio 16,8 ms p95 en la última repetición. Queda validar TC-PERF-02 con 50 Hz y cuatro cámaras durante dos horas. | R-123, R-124, R-127 · [Auditoría de robustez y rendimiento](../09-Testing/Test_Results.md#22-auditoría-de-robustez-cobertura-y-rendimiento-2026-12-12) |
| REN-03 | E5 | **Resuelto en la rama**: trayectoria 3D acotada y cargada por partes (antes, reconstruida entera con cada muestra). Con las tres ventanas abiertas y la misión orbital a 5 Hz, toda la aplicación (gráficas y vista 3D incluidas) usa un 18 % de un núcleo. El coste de la GPU no se ha medido por separado | R-128, R-196 · `d41ac2d` |
| REN-05 | E5 | **Resuelto en la rama**: buzón «el último frame gana» y textura actualizada al llegar una imagen. El render usa `QOpenGLTextureBlitter` y se probó con OpenGL nativo. Cuatro flujos sintéticos de FFmpeg entregaron 30 fps cada uno y la memoria privada creció 3 MiB durante 5 s de bloqueo, con descarte de cuadros antiguos. | R-129, R-130, R-214 · [Auditoría de robustez y rendimiento](../09-Testing/Test_Results.md#22-auditoría-de-robustez-cobertura-y-rendimiento-2026-12-12) |
| REN-07 | E5, revisión | **Resuelto en la rama**: `requestRenderMode` no bastaba (el bucle de Cesium gastaba 13,1 % de un núcleo en reposo). El bucle continuo se apaga sin datos ni ratón: 0,8 % del navegador y 0,2 % del visor, por debajo del criterio del 2 %. Estela acotada a 900 s | R-131, R-196 · `d41ac2d` |
| REN-08 | E1, E2 | **Resuelto en la rama**: el visor PyWindow ya no importa WebEngine (Etapa 2) y el visor FRECCIA_XAE abre sus CSV una vez por sesión (Etapa 1) | `70eef82`, `e0ce08c` |
| BLD-01 | E6 | **Resuelto en la rama**: `install()` con `windeployqt`, CPack Inno Setup (por usuario) y ZIP, `tools/package_windows.ps1` con SHA-256. Workflow de release sin ejecutar | R-137, R-140 · `0477e32` |
| BLD-04 | E6 | **Resuelto en la rama**: sin `MACOSX_BUNDLE_INFO_PLIST` a un archivo inexistente | `0477e32` |
| REN-09 | E6 | **Resuelto en la rama**: aplicación desplegada en 18 archivos y 53,5 MB (35 y 70 MB por defecto), solo con los plugins que usa; OpenGL por software opcional. Probada en Windows Sandbox, sin GPU, con OpenGL por software (R-167); el visor congelado no encontraba su `opengl32sw.dll` y quedaba en blanco (corregido, R-171); falta un equipo limpio de campo | R-136 |
| DEP-01 | E6 | **Parcial**: el paquete lleva la aplicación con sus DLL y el visor congelado con su Python. El servidor del mapa va en el paquete desde el 2026-12-06 (R-194); ffmpeg, Python con Flask, Node.js con TileServer-GL y el `.mbtiles` siguen siendo requisitos externos. Instalación y uso comprobados con un usuario normal en un Windows limpio (R-171), pero en un Windows 11 con Smart App Control activado (el estado por defecto de una instalación nueva) Windows **bloquea** el instalador sin firmar, sin opción de continuar: hace falta firmarlo | R-137, R-140, R-171 |
| SEG-02 | E6, E7 | **Parcial**: licencia GPL-3.0-or-later (ADR-0010), avisos de terceros, SBOM, página de licencia del instalador y atribución visible del mapa. Falta la validación jurídica institucional | R-137, R-162, R-163, R-200 |
| SEG-08 | E6, E7 | **Parcial**: dependencias Python bloqueadas con hashes, SBOM y auditoría Python en el flujo de release. Docker exige digests y se probó con imágenes fijadas. Falta auditar el conjunto actual de binarios Qt y MinGW y el CesiumJS del paquete, y revisar los hallazgos de TileServer-GL | R-142, R-145, R-161, R-164, R-165, R-210 |
| SEG-12 | E6 | **Verificado**: el instalador funciona por usuario y sin elevación | R-140 |
| DKR-01 | E6, E7 | **Resuelto en la rama** (modalidad develop): `deployment/docker` con TileServer-GL y el backend del mapa (waitress, usuario sin privilegios, sistema de archivos de solo lectura, puertos en 127.0.0.1), arrancado con imágenes fijadas por digest y el MBTiles real: servicios *healthy*, teselas servidas y mapa dibujado; el *healthcheck* de TileServer-GL se corrigió (la imagen no trae `wget`). Los servicios sim, bridge, tiles-job y builder del Documento 14 siguen sin crear | R-144, R-164 |
| SEG-10 | E7, revisión | **Parcial**: el servidor del mapa usa waitress si está instalado (sí en Docker y con `requirements.lock.txt`); si no, el de desarrollo de Flask, con un aviso en `mapa.log`. Solo escucha en 127.0.0.1. Falta que cada equipo lo instale | R-194 |
| SEG-11 | Revisión | **Resuelto en la rama** (informativo): estación de un solo usuario, aceptado en el modelo de amenazas; acciones protegidas en la [matriz de permisos](../06-Security/Permissions_Matrix.md) y confirmación al cerrar o reiniciar con una grabación en curso | R-115 |
| SEG-09 | Revisión | **Parcial**: si el puerto 5000 está ocupado (otra copia abierta) la aplicación publica en uno libre, se lo pasa a su visor y avisa; antes el visor mostraba los datos de la otra copia. Sin comprobar la identidad de quien escucha en el 8080 (TileServer-GL) | R-199 |
| DEP-04 | Revisión | **Resuelto en la rama**: un solo bundle de CesiumJS (`index.js` e `index.cjs`, sin referencias, retirados), con manifiesto, licencia Apache-2.0 y su componente en el SBOM. Leaflet ya no está entre los archivos versionados | R-200 |
| REN-10 | Revisión | **Resuelto** (informativo): medida sin acción necesaria; no es cuello de botella | P1b |
| BLD-05 | Revisión | **Resuelto** (hallazgo positivo): la compilación limpia es un trabajo de la CI en Windows y Linux | R-169, R-180 |
| COD-11 | Revisión | **Resuelto en la rama** para la interfaz: textos en español en el código, con `tr()`, y traducción completa al inglés (`translations/xae003_en.ts`, comprobada en cada ejecución de pruebas). Siguen mezclados los identificadores del código anterior y parte del registro técnico, que no ve el operador | R-179, R-198, R-224 |
| ARQ-03 | Revisión | **Resuelto en la rama**: la aplicación inicia y detiene el mapa del visor. Puede servir teselas raster directamente de MBTiles y reutiliza la dirección de su servidor si ya está activo. La generación regional del archivo cartográfico se sigue en ADR-0005 | R-172, R-203 |
| COD-07 | Revisión | **Resuelto en la rama**: la aplicación C++ usa la hoja de estilo única de `Theme` y sus tokens, también para video, vista previa y animación de inicio. La configuración valida puertos, rutas y umbrales | R-209 |
| COD-10 | Revisión | **Resuelto en la rama**: `SensorData` inicializa sus campos y se compila con `-Wall -Wextra -Werror`. La lógica de `PiPContainer` reside en su archivo de implementación | R-183, R-209 |
| COM-08 | Revisión | **Resuelto en la rama**: libav usa `timeout` para UDP y un callback de interrupción para cerrar. El decodificador consume paquetes y parámetros en el hilo receptor y entrega imágenes propias al buzón | R-206 |
| DEP-01 | Revisión | **Parcial**: el paquete con visor incorpora el servidor del mapa, su Python y Waitress. El usuario proporciona el MBTiles; los mapas vectoriales requieren TileServer-GL y el video CLI requiere ffmpeg. Falta verificar el instalador firmado en Smart App Control | R-171, R-204 |
| DEP-02 | Revisión | **Resuelto en la rama**: los visores, mapa, herramientas y entorno de pruebas fijan las dependencias Python con hashes. La CI exige hashes en Windows y Linux | R-210 |
| DEP-03 | Revisión | **Resuelto en la rama**: PoC compilada con Qt 6.10.2 y Qt Graphs Widgets. La migración de las gráficas de producción es un trabajo posterior | R-207 |
| PRU-01 | Revisión | **Resuelto en la rama**: CTest y pytest se ejecutan en GitHub Actions para Windows y Linux. Ambas CI pasaron en `d2df3a3` | R-208 |
| SEG-04 | Revisión | **Verificado**: las pruebas de WebEngine mantienen desactivados portapapeles, ventanas emergentes, contenido inseguro y acceso remoto desde archivos locales; el visor carga Cesium local y el paquete ya se abrió en Sandbox | R-172, R-209 |
| SEG-07 | Revisión | **Resuelto en la rama**: los artefactos de compilación, archivos IDE y logs generados están fuera del índice y la CI impide reintroducirlos. El historial conserva las versiones anteriores | R-208 |
| SEG-09 | Revisión | **Parcial**: puertos internos dinámicos, comprobación HTTP `/health` con el proceso hijo activo y rechazo de puertos de teselas ya ocupados. Sigue pendiente eliminar la carrera entre seleccionar el puerto y abrirlo | R-199, R-205 |
| SEG-10 | Revisión | **Resuelto en la rama**: el mapa local exige Waitress y escucha en loopback. El paquete con visor lo incluye. Se comprueba el fallo explícito si falta la dependencia en una instalación desde fuentes | R-203, R-204 |
| UI-02 | Revisión | **Parcial**: fallos del servidor, del modelo, del renderizador web y de las teselas vectoriales llegan al centro de notificaciones con el registro correspondiente. Falta verificar la presentación de los avisos durante una sesión con operadores y los errores de OpenGL por software | R-205 |
| ARQ-05 | Revisión de código | **Resuelto en la rama**: hay una implementación del visor Python con modo de solo actitud. Se conservaron los scripts de entrada y la receta onefile común. El ejecutable del paquete sigue el formato onedir | R-211 |
| COD-04 | Revisión de código | **Resuelto en la rama**: un lector Python comparte el contrato v1 y la compatibilidad con CSV. La aplicación entrega al visor el puerto v1 efectivo; los binarios anteriores conservan el acceso al CSV | R-211 |
| UI-02 | Revisión de código | **Parcial**: si OpenGL falla, el visor muestra la misma malla y orientación con QPainter y envía un aviso. Si no puede guardar su registro, mantiene la conexión y avisa. Falta probar la presentación durante una sesión con operadores | R-212 |
| UI-08 | Revisión de código | **Parcial**: las gráficas clásicas y los módulos en la ventana principal disponen de desplazamiento cuando su contenido supera el área disponible. Falta la validación con operadores y pantalla a escala 200 % | R-213 |
| SEG-09 | Revisión de código | **Parcial**: el supervisor pasa los puertos v1 y CSV de la propia instancia. El mapa vectorial exige que su proceso TileServer-GL confirme la apertura del puerto antes de consultar su salud por HTTP. Queda validar la identidad del servidor de la página en el visor | R-199, R-205, R-211, R-215 |

---

## Tabla principal

| ID | Área | Archivo | Línea o sección | Hallazgo | Impacto | Severidad | Recomendación |
|---|---|---|---|---|---|---|---|
| ARQ-01 | Arquitectura | `main.cpp`, `SensorManager.cpp`, `FileHelper.cpp`, `DataTopic.cpp` | main.cpp:18; SensorManager.cpp:15-30 | Adquisición serie, parseo, limpieza, escritura a disco y publicación TCP se ejecutan en el hilo de la GUI. | Congelamientos, pérdida de capacidad de muestreo (ver REN-01), UI acoplada a E/S. | ALTO | Hilo de adquisición + escritor asíncrono con cola acotada; GUI solo consume eventos. |
| ARQ-02 | Arquitectura | `WindowManager.cpp`, `widget.cpp` | WindowManager.cpp:107-111,127-135; widget.cpp:550,553-572 | Singletons usados como localizador de servicios; grabación REC, cronómetro de sesión, timeout de señal y diálogo serie **solo funcionan si existe la ventana 2D**. | Con solo la ventana 3D abierta, "Grabar" crea un archivo vacío y el cronómetro no avanza. | ALTO | Casos de uso en capa de aplicación (SessionService, AcquisitionService) independientes de las vistas. |
| ARQ-03 | Arquitectura | `InicioWindow.cpp` | :41 | El C++ lanza el visor heredado `Source_Py/dist/FRECCIA_XAE.exe` (Leaflet online); el mapa 3D offline Cesium (`PyWindow/main.py`) no está integrado en el flujo normal. | La funcionalidad más reciente (mapa offline) requiere arranque manual por terminal. | ALTO | Decidir integración (ADR-0005): sidecar supervisado transitorio → mapa embebido. |
| ARQ-04 | Arquitectura | Múltiples | SensorManager.cpp:84,95; FileHelper.cpp:62,105,161; DataCleaner.cpp:15; widget.cpp:68; TopToolbar.cpp:95,231; InicioWindow.cpp:14,21,41,93; Graph3DWindow.cpp:29 | Todas las rutas son relativas al directorio de trabajo (`../data`, `../Source_Py`, `./assets`, `./Source_Py/dist`). | En un ejecutable instalado los datos se escriben en ubicaciones inesperadas o protegidas (fallo silencioso) y faltan iconos/GIF. | ALTO | `QStandardPaths` para datos/logs/config; recursos en `.qrc`; rutas de ejecutables relativas a `applicationDirPath()`. |
| ARQ-05 | Arquitectura | `Source_Py/`, `Source_Files/PyWindow/`, `src/`, `Others/` | — | Implementaciones paralelas: 3 visores Python, 2 pilas de mapa, 2 `DataCleaner`/`FileHelper`, 2 simuladores, 2 `.spec` de PyInstaller. | Correcciones aplicadas en una copia y no en otra (p. ej. framing TCP corregido solo en PyWindow). | MEDIO | Consolidar en un solo componente por función; archivar el resto en una etiqueta Git. |
| ARQ-06 | Arquitectura | `RangeChecker.h`, `widget.cpp` | RangeChecker.h:24-53; widget.cpp:453-457,476; SensorManager.cpp:51-55 | Reglas de dominio indexadas por textos de UI ("Satélites", "Presión"); la tolerancia a prefijos `#…:` está en el consumidor (vista) y no en el parser productor. | Cambiar un texto de la UI desactiva una alerta; tramas con prefijo rompen la latitud en C++. | MEDIO | Identificadores de campo del esquema; normalización de trama en el parser de dominio. |
| ARQ-07 | Arquitectura | `main.cpp`, singletons | main.cpp:18-31; DataTopic.cpp:6-11; VideoSubsystem.cpp:11-28 | Objetos raíz creados con `new` sin padre y nunca destruidos; no hay cierre ordenado (`aboutToQuit`). | Causa directa de DAT-03 (pérdida de datos) y COM-07 (procesos/hilos sin parar). | MEDIO | Raíz de composición con ownership explícito y secuencia de apagado. |
| ARQ-08 | Arquitectura | `resources.qrc`, `CMakeLists.txt` | — | `resources.qrc` existe pero no se compila (no hay `qt_add_resources`). | Recursos dependen del CWD; no viajan con el ejecutable. | MEDIO | Compilar recursos en el binario. |
| ARQ-09 | Arquitectura | `CMakeLists.txt`, `Graph3DWindow.h` | CMakeLists.txt:17-22,149-154; Graph3DWindow.h:143-146 | 6 módulos Qt 3D requeridos y enlazados sin ningún uso; 4 miembros Qt3D declarados y nunca inicializados. | Dependencia de build innecesaria (no de runtime: 0 DLL Qt3D desplegadas). | BAJO | Retirar o implementar la vista 3D del modelo con Qt Quick 3D (ADR-0007). |
| ARQ-10 | Arquitectura | Global | — | Nombre del producto inconsistente: BUHO_CURRU, GUI_FRECCIA, FRECCIA_XAE, Atenea_UI, Freccia_Proyect. | Confusión en binarios, documentación y soporte. | BAJO | Definir nombre canónico y alias técnicos. |
| COD-01 | Código | `widget.cpp` | :44-587 | Constructor de `Widget` de ~540 líneas: layout, estilos, parseo, alertas, temporizadores y persistencia. | Baja mantenibilidad y testabilidad. | ALTO | Separar en `TelemetryDashboardView` + `ChartPanel` reutilizable + ViewModel. |
| COD-02 | Código | `Source_Py/client_viewer.py`, `PyWindow/client_viewer.py` | 1156-1158; 363-365 | Orden de rotaciones de Euler invertido (`Rx·Ry·Rz` en vez de `Rz·Ry·Rx`): con yaw = 90° el pitch se muestra como roll. | Visualización de actitud incorrecta para el operador. | ALTO | Componer en orden ZYX (`local=True` en secuencia yaw→pitch→roll) y validar con la convención del computador de vuelo. |
| COD-03 | Código | `widget.cpp` | :42,97,450,460 | Estado global oculto en `static` locales (`t`, `RangeChecker`, `colorIndex`, `ventanaUnica`). | Instancias comparten estado; reinicios inconsistentes. | MEDIO | Estado como miembros del ViewModel. |
| COD-04 | Código | `SensorManager.cpp`, `SensorData.h`, Python | SensorManager.cpp:54-81; SensorData.h:49-74; main.py:287-324; client_viewer.py:1199-1214 | Cuatro parsers distintos del mismo formato, sin verificación de conversión. | Divergencias y errores silenciosos (DAT-08). | MEDIO | Un único parser de dominio versionado (C++) y contrato JSON hacia Python. |
| COD-05 | Código | Varios | SensorManager.cpp:57,100-102; main.py:337-341; PyWindow/client_viewer.py:350-353,366-367; FileHelper.cpp:71-76 | `catch(...)` sobre conversiones que no lanzan; `except Exception: pass`; streams sin verificación de estado. | Fallos invisibles (escrituras perdidas, `AttributeError` silenciado en cada mensaje). | MEDIO | Errores tipados, registro estructurado y estado visible en UI. |
| COD-06 | Código | Varios | ver detalle | Código muerto o inacabado: `abrirVentana3DDesdeExterno`, `updateSerialConfig`, `onError/onFinished`, `decodeRawPacket` (genera frames simulados), señales sin conectar, `getVectorData`, `isMapActive`, `nowTimestamp`, miembros sin uso, acciones de calibración. | Ruido, falsas expectativas de funcionalidad. | MEDIO | Eliminar tras pruebas de regresión o implementar. |
| COD-07 | Código | Varios | TopToolbar.cpp:36-131; widget.cpp; DataTopic.cpp:17; Graph3DWindow.cpp:82-85 | QSS en línea duplicado y números mágicos (puertos, timeouts, tamaños, umbrales). | Cambios de estilo/config requieren recompilar y tocar muchos archivos. | MEDIO | Design tokens + archivo de configuración con esquema. |
| COD-08 | Código | `widget.cpp` | :47-53 | Instancia única forzada en el constructor (`close(); return;`). | Objeto a medio construir si se instancia dos veces. | BAJO | Controlar instancias desde el shell/registro de módulos. |
| COD-09 | Código | `src/`, `include/`, `data/gps_log.csv` | src/DataCleaner.cpp:80-81 | Prototipo GPS "Atenea" no compilado, con bug (`data = cleaned; data.clear();`) y colisión de nombres con `DataCleaner`/`FileHelper` del producto. | Confusión; riesgo si se incluye por error. | BAJO | Archivar (etiqueta Git) y retirar del árbol. |
| COD-10 | Código | Varios | TopToolbar.cpp:219; VideoDecoder.cpp:41,63; FileHelper.cpp:18; Graph3DWindow.h:36-97; SensorData.h:8-25 | 6 warnings con `-Wall -Wextra`; QObjects con lógica en headers; `SensorData` sin inicializadores por defecto. | Deuda menor; riesgo de lecturas no inicializadas. | BAJO | `-Wall -Wextra -Werror` en CI; inicializadores por defecto. |
| COD-11 | Código | Global | — | Mezcla español/inglés en identificadores, UI y logs. | Inconsistencia. | BAJO | Convención: código en inglés, UI en español vía `tr()`. |
| DAT-01 | Datos | `DataCleaner.cpp` | :106-153 | Filtro 3σ con imputación por la media **y realimentación** (la historia guarda el valor imputado): congela cualquier tendencia sostenida. | Durante un ascenso de +3 m/muestra solo 1/120 muestras pasan; la altitud "limpia" queda ≈0 m (E1/E1b). Afecta gráficas, CSV y TCP. | CRÍTICO | Detectar sin imputar (banderas), ventana sobre valores crudos, límites de tasa físicos, Hampel/mediana solo para visualización. |
| DAT-02 | Datos | `FileHelper.cpp` | :179-198 | El CSV de sesión (el único que reproduce "Ver antiguos") escribe todo con `setprecision(3)` fijo. | Latitud/longitud cuantizadas a ~111 m (E5); pérdida irreversible. | CRÍTICO | Precisión completa (`%.8f` lat/lon, `%.17g` dobles) y prueba de ida y vuelta. |
| DAT-03 | Datos | `FileHelper.h`, `main.cpp` | FileHelper.h:51; main.cpp:18 | El stream del CSV de sesión nunca se cierra ni vacía al salir (objetos no destruidos). | Prueba `exit-test`: 3 muestras escritas → **archivo de 0 bytes**; en sesiones largas se pierde la cola. | CRÍTICO | Escritor con `flush` periódico + cierre en `aboutToQuit`; archivo `.partial` renombrado al cerrar. |
| DAT-04 | Datos | `DataCleaner.cpp` | :76-104 | Imputación con constantes fabricadas sin bandera: lat/lon→0 (Null Island), sats→4, HDOP→1.5, presión→1013.25, temp→25, servos→90. | Datos falsos indistinguibles de reales (E4). | ALTO | Conservar valor original + bandera de calidad + motivo; nunca inventar valores en el registro persistido. |
| DAT-05 | Datos | `DataCleaner.cpp` | :98-101 | Un servo en 0° (válido según el propio rango 0–180) se reemplaza por 90°. | Comandos de superficies de control falseados (E3). | ALTO | Eliminar la regla "casi cero → 90". |
| DAT-06 | Datos | `DataCleaner.cpp` | :106-137 | El cruce de yaw 360°→0° se trata como atípico y se sustituye por la media. | Yaw 2,0° registrado como 309,98° y bloqueado (E2). | ALTO | Estadística circular / *unwrap* para ángulos. |
| DAT-07 | Datos | `SensorManager.cpp`, `FileHelper.cpp` | SensorManager.cpp:54-55,84; FileHelper.cpp:66-77 | No existe captura cruda: "raw" guarda valores ya convertidos con 6 cifras significativas (lon con 4 decimales ≈ 11 m) y las líneas con <15 campos se descartan sin registro. | Sin trazabilidad ni posibilidad de reprocesar (E6). | ALTO | Bitácora cruda inmutable: bytes recibidos + timestamp de recepción + secuencia. |
| DAT-08 | Datos | `SensorData.h`, `SensorManager.cpp` | SensorData.h:49-74; SensorManager.cpp:59-81 | Conversiones sin `ok`: un campo corrupto se convierte en 0 y una línea truncada produce un registro en ceros. | Ceros falsos que luego el filtro estadístico enmascara o propaga (E7). | ALTO | Parser estricto por campo con estado de parseo. |
| DAT-09 | Datos | `FileHelper.cpp` | :184-185 | En el CSV de sesión las columnas Fecha/Hora contienen la hora de inicio del PC, no la fecha/hora GPS de cada muestra. | Se pierde la base temporal del vuelo (E5). | ALTO | Persistir `t_gps`, `t_rx_utc`, `t_rx_mono` por muestra. |
| DAT-10 | Datos | `SensorManager.cpp`, `widget.cpp` | SensorManager.cpp:105-109; widget.cpp:538-551 | "Reiniciar" publica un registro en ceros a todas las vistas y clientes TCP. | Punto falso en (0,0) en gráficas/mapa, arranca el cronómetro sin datos. | ALTO | Evento de control `SessionReset` separado de los datos. |
| DAT-11 | Datos | `WindowManager.cpp`, `FileHelper.cpp`, `SensorManager.cpp` | WindowManager.cpp:107-111; FileHelper.cpp:99-145; SensorManager.cpp:136-144 | REC: solo graba con la ventana 2D abierta; al detener reescribe el archivo anteponiendo una línea no-CSV; sus 17 columnas no son reproducibles por "Ver antiguos" (exige ≥18 y encabezado `Hora,`). | Grabaciones vacías o no reutilizables por la propia app. | ALTO | Unificar formato de sesión + manifiesto JSON; grabación como caso de uso. |
| DAT-12 | Datos | `Source_Py/client_viewer.py` | :1167-1177 | El visor empaquetado (PyInstaller onefile) escribe sus CSV junto a `__file__`, que reside en el directorio temporal `_MEI*` borrado al salir; además rotula como "raw" el flujo ya limpiado. | Pérdida de datos del visor en producción. | ALTO | Directorio de datos del usuario + nombres correctos (o eliminar la duplicación de registro). |
| DAT-13 | Datos | `widget.cpp`, `Graph3DWindow.cpp` | widget.cpp:117,410-436,479,494-496; Graph3DWindow.cpp:107,138 | El eje X es el índice de muestra pero se rotula "Tiempo (s)"; la "ventana de tiempo" en segundos opera en muestras. | Con el simulador a 5 Hz, "5 s" muestra 1 s. | MEDIO | Eje temporal real (t_rx o t_gps). |
| DAT-14 | Datos | `FileHelper.cpp` | :35-37,80-89,166-167 | Encabezado duplicado `Hora`, `processed_telemetry.csv` sin encabezado, `Presion`/`Presión`, UTF-8 sin BOM, raw/processed acumulan sesiones sin identificador ni rotación. | Interoperabilidad y análisis posteriores frágiles. | MEDIO | Esquema CSV v1 documentado y validado. |
| DAT-15 | Datos | `DataCleaner.cpp` | :42-44,67-74 | El registro de errores solo cubre lat/lon/satélites/HDOP; el resto de correcciones no deja rastro. | Trazabilidad incompleta. | MEDIO | Registro de transformaciones por campo. |
| DAT-16 | Datos | `SensorManager.cpp` | :168 | La reproducción de un CSV se re-publica por TCP como si fuera en vivo. | Los visores registran datos históricos como nuevos. | MEDIO | Campo `mode: live/replay` en el contrato. |
| DAT-17 | Datos | `RangeChecker.h` | :30 | Umbral de presión pensado para nivel del mar (aviso fuera de 800–1200 hPa). | En Bogotá (~750 hPa) la alerta queda permanentemente activa (fatiga de alarmas). | MEDIO | Umbrales configurables por sitio/vehículo. |
| DAT-18 | Datos | Global | — | Sin diccionario de datos, sin versión de esquema, sin identificador de sesión ni secuencia en las tramas. | Imposible detectar huecos o evolucionar el formato. | MEDIO | Ver [Data_Dictionary](../04-Data/Data_Dictionary.md) y esquema v1. |
| DAT-19 | Datos | `SensorManager.h/.cpp` | .h:23,42; .cpp:92 | `vectorData` crece sin límite y nunca se lee. | Memoria creciente sin uso. | BAJO | Eliminar o acotar (buffer circular). |
| COM-01 | Comunicación | `Source_Py/client_viewer.py` | :1185-1214 | El visor heredado no reensambla líneas entre lecturas TCP. | Con un corte de segmento emite registros corruptos: `lat=34567.0` o campos desplazados (E8, sockets reales). | ALTO | Buffer de línea (como `PyWindow/main.py:353-371`) o retirar el visor. |
| COM-02 | Comunicación | `Source_Py/client_viewer.py` | :1179-1218 | Sin reintento de conexión. | Si arranca antes que el servidor TCP o este se reinicia, el mapa queda sin datos. | ALTO | Bucle de reconexión con backoff. |
| COM-03 | Comunicación | `SensorData.h`, `DataTopic.cpp` | SensorData.h:27-47; DataTopic.cpp:30-40 | Contrato inexistente: CSV posicional de 15/17 campos sin versión, secuencia, timestamp de recepción ni heartbeat. | Los consumidores no detectan huecos, datos obsoletos ni cambios de formato. | ALTO | Mensaje versionado (JSON Lines/WebSocket) con `v`, `seq`, `t_rx`, `mode`, `quality`. |
| COM-04 | Comunicación | `DataTopic.cpp` | :30-40 | Escritura a clientes sin límite de buffer ni política para clientes lentos; `flush()` por mensaje. | Crecimiento de memoria del proceso GUI. | MEDIO | Cola por cliente acotada con descarte y métricas. |
| COM-05 | Comunicación | `SerialReader.cpp`, `SensorManager.cpp` | SerialReader.cpp:11-44; SensorManager.cpp:20-29 | Sin manejo de `errorOccurred` (desconexión USB), sin reconexión; abre COM3 o `/dev/pts/3` automáticamente a los 200 ms. | Pérdida silenciosa del enlace; captura accidental de otro dispositivo serie. | MEDIO | Máquina de estados de enlace + selección explícita/recordada del puerto. |
| COM-06 | Comunicación | `Graph3DWindow.cpp`, `Instrucciones.txt` | Graph3DWindow.cpp:82-85; Instrucciones.txt:29-32 | Puertos de video 5600–5603 fijos en código; la documentación indica 5600/5601/5602/**5616**. | Cámara 4 sin video siguiendo la documentación. | MEDIO | Puertos en configuración; documentación generada desde la config. |
| COM-07 | Comunicación | `VideoSubsystem.cpp`, `VideoManager.cpp` | VideoSubsystem.cpp:11-28; VideoManager.cpp:165-239 | El subsistema de video nunca se detiene; hilos y `QProcess` de ffmpeg no se paran ordenadamente al salir. | **Hipótesis**: `ffmpeg.exe` huérfanos temporales que retienen los puertos UDP (probablemente terminan por EPIPE/timeout). | MEDIO | `stop()` en apagado + Job Object `KILL_ON_JOB_CLOSE`. |
| COM-08 | Comunicación | `VideoManager.cpp` | :50,87,94 | Modo biblioteca FFmpeg: `stimeout` no aplica a UDP (bloqueo sin timeout); punteros `AVPacket*`/`AVCodecParameters*` emitidos por señal solo son seguros con conexión directa. | **Hipótesis** (modo no compilado en el entorno auditado): bloqueo al cerrar o *use-after-free* si se cambia el hilo del decodificador. | MEDIO | Opción `timeout` + `AVIOInterruptCB`; transferir propiedad explícita. |
| COM-09 | Comunicación | `DataTopic.cpp`, `PyWindow/main.py` | DataTopic.cpp:17; main.py:12-17 | Puertos configurables por entorno en Python pero fijos en C++. | Desalineación si se cambia un puerto. | MEDIO | Configuración única compartida. |
| COM-10 | Comunicación | `InicioWindow.cpp` | :41-63 | Visor lanzado sin argumentos ni supervisión; `waitForStarted()` bloquea la GUI; nunca se detiene. | Proceso huérfano tras cerrar la app. | MEDIO | `ProcessSupervisor` con salud, reinicio y parada. |
| COM-11 | Comunicación | `cesium_app/static/script.js` | :170-177 | Si TileServer no está activo, el mapa muestra un globo azul y los errores solo van a la consola (verificado en navegador). | Fallo silencioso para el operador. | MEDIO | Estado del servicio de teselas visible en la UI. |
| COM-12 | Comunicación | `PyWindow/main.py` | :383-395 | Se termina el *wrapper* `.cmd`/`npx` de TileServer-GL; el `node.exe` hijo podría quedar vivo en Windows. | **Hipótesis**: puerto 8080 ocupado en el siguiente arranque. | BAJO | Árbol de procesos con Job Object o `taskkill /T`. |
| COM-13 | Comunicación | `SerialReader.cpp` | :35-44 | Buffer de lectura sin límite si no llega `\n` (p. ej. baudios erróneos). | Crecimiento de memoria. | BAJO | Límite de longitud de línea + contador de descartes. |
| SEG-01 | Seguridad | `DataTopic.cpp` | :17 | Servidor de telemetría en `QHostAddress::Any:5000`, sin autenticación ni cifrado. | Cualquier equipo de la red recibe la telemetría y puede abrir conexiones sin límite (ver COM-04). | ALTO | Enlazar a 127.0.0.1 por defecto; modo LAN explícito con token y lista blanca. |
| SEG-02 | Seguridad | Proyecto | — | Licenciamiento no resuelto: sin `LICENSE`; Qt Charts/Data Visualization y PyQt6 (GPLv3/comercial), FFmpeg (builds GPL), Cesium (Apache-2.0 sin LICENSE/NOTICE), atribución OSM/OpenMapTiles oculta, User-Agent falsificado contra la política de teselas de OSM. | Bloqueante legal para distribuir el ejecutable. | ALTO | Elegir licencia del proyecto, inventario SBOM + avisos de terceros; validación jurídica. |
| SEG-03 | Seguridad | `VideoManager.cpp` | :43,155 | Puertos UDP de video escuchando en todas las interfaces. | Inyección de video por cualquier host; superficie de ataque del decodificador. | MEDIO | Interfaz y origen configurables; firewall. |
| SEG-04 | Seguridad | `Source_Py/client_viewer.py` | :206-230,886-889 | WebEngine con acceso de contenido local a URLs remotas, contenido inseguro, portapapeles y ventanas desde JS; Leaflet por CDN sin SRI; UA falsificado. | Superficie de ataque web innecesaria. | MEDIO | Ajustes por defecto seguros; recursos locales. |
| SEG-05 | Seguridad | `PyWindow/client_viewer.py` | :11-18,38-39 | Desactiva el sandbox de Chromium y fuerza WebGL inseguro aunque ya no usa WebEngine. | Patrón inseguro copiable. | MEDIO | Eliminar flags e imports. |
| SEG-06 | Seguridad | `VideoManager.cpp`, `PyWindow/main.py` | VideoManager.cpp:114-141; main.py:110-177 | Ejecutables resueltos por `PATH` (ffmpeg, tileserver-gl, npx) y `.ps1` con `-ExecutionPolicy Bypass`. | Secuestro de PATH → ejecución de código. | MEDIO | Binarios empaquetados con ruta absoluta y hash verificado. |
| SEG-07 | Seguridad | `build/`, `*.user`, logs | — | Binario ELF `build/Atenea`, `.obj` y archivos IDE/log versionados con rutas personales (`C:\Users\…`, `/home/…`, Escritorio en `tileserver-gl.log` de `main`). | Fuga de información y binarios sin procedencia. | MEDIO | Retirar del índice + `.gitignore`. |
| SEG-08 | Seguridad | Global | — | Dependencias sin fijar: sin `requirements`/lock, `tileserver-gl` global sin versión, ffmpeg del sistema, sin SBOM. | Builds no reproducibles; vulnerabilidades no rastreables. | MEDIO | Lockfiles, versiones fijadas, `pip-audit`/`npm audit`, SBOM CycloneDX. |
| SEG-09 | Seguridad | `PyWindow/main.py`, visores | main.py:241-246 | Se confía en cualquier proceso que escuche en 127.0.0.1:8080/5000. | Suplantación por proceso local. | BAJO | Puertos dinámicos + verificación de identidad/health. |
| SEG-10 | Seguridad | `PyWindow/main.py` | :24-25 | Servidor de desarrollo Werkzeug en ejecución normal (127.0.0.1). | Robustez limitada. | BAJO | Servir estáticos desde la app o `waitress`. |
| SEG-11 | Seguridad | Global | — | Sin autenticación/autorización de usuarios. | Aceptable para estación monousuario. | INFORMATIVO | Confirmaciones en acciones destructivas; auth solo si se expone por red. |
| SEG-12 | Seguridad | Global | — | No se identificó ninguna operación que requiera privilegios de administrador; en Linux el puerto serie requiere grupo `dialout`. | Positivo: mínimo privilegio alcanzable. | INFORMATIVO | Mantener; instalador por usuario. |
| REN-01 | Rendimiento | `FileHelper.cpp` | :61-77 | Persistencia síncrona por muestra en el hilo GUI: **7,4–8,4 ms/muestra** (medido); `appendRawData` 7,6 ms por `create_directories`+`exists`+`peek`+open/close. | Techo ≈120–135 muestras/s solo en E/S; tirones de UI. | ALTO | Archivo abierto por sesión, escritura bufferizada en hilo dedicado. |
| REN-02 | Rendimiento | `widget.cpp` | :135,479 | 10 series sin límite y `SeriesAnimations` activas en streaming. | Coste creciente con la duración (medición pendiente). | MEDIO | Buffer circular, decimación, sin animaciones, refresco a 10–20 Hz. |
| REN-03 | Rendimiento | `Graph3DWindow.cpp` | :138-160 | Reconstrucción completa del scatter 3D por muestra (O(n), O(n²) acumulado). | Copia medida 0,41 ms con 36 000 puntos; coste de render pendiente. | MEDIO | Actualización incremental y submuestreo. |
| REN-04 | Rendimiento | `SensorManager.cpp`, `widget.cpp`, `Graph3DWindow.cpp` | SensorManager.cpp:98; widget.cpp:459; Graph3DWindow.cpp:129 | Cada consumidor re-serializa/re-parsea la misma muestra (3 parseos en C++ + Python). | CPU y riesgo de divergencia. | MEDIO | Bus tipado (`TelemetrySample` como metatipo). |
| REN-05 | Rendimiento | `VideoManager.cpp`, `CameraWidget.cpp` | VideoManager.cpp:221; CameraWidget.cpp:129-170 | Frames (~691 KB c/u a 640×360) por señal encolada sin contrapresión; OpenGL inmediato y re-subida completa de textura por *paint*. | Crecimiento de memoria si la GUI se bloquea. | MEDIO | Buzón "último frame gana"; renderer moderno. |
| REN-06 | Rendimiento | `SensorManager.cpp` | :130-169 | "Ver antiguos" publica todo el archivo de forma síncrona en el hilo GUI. | Congelamiento proporcional al tamaño + ráfaga de eventos. | MEDIO | Reproductor con reloj y control de velocidad en hilo propio. |
| REN-07 | Rendimiento | `script.js` | :155-168,120 | Cesium con `requestRenderMode=false` (verificado) y muestras de trayectoria sin límite. | Uso continuo de GPU/CPU en reposo. | BAJO | `requestRenderMode` + `requestRender()` al recibir datos. |
| REN-08 | Rendimiento | Python | PyWindow/client_viewer.py:38-39; client_viewer.py:1196-1211 | Import de QtWebEngine sin uso; apertura/cierre de CSV por línea. | Arranque/RAM y E/S innecesarios. | BAJO | Eliminar imports; escritor bufferizado. |
| REN-09 | Rendimiento | Empaquetado | — | Despliegue `windeployqt`: 35 archivos / 69 MB; ~35 MB opcionales (`opengl32sw` 20,6 MB, `Qt6Pdf` 10 MB, `D3Dcompiler_47` 4,2 MB). | Tamaño de distribución. | BAJO | Flags `--no-opengl-sw`, exclusión de plugins no usados (validar en equipo limpio). |
| REN-10 | Rendimiento | `DataCleaner.cpp` | — | `DataCleaner::clean` cuesta ~38 µs/muestra (medido). | No es cuello de botella. | INFORMATIVO | No optimizar; priorizar REN-01. |
| UI-01 | Interfaz | `widget.cpp`, `Graph3DWindow.cpp` | widget.cpp:526-528; Graph3DWindow.cpp:131-136 | Indicadores falsos: "Estable: 3", "Inicializado", "N/A" fijos; calidad de imagen/señal de cámaras generada con `rand()` incluso sin video. | El operador toma decisiones con información inventada. | ALTO | Mostrar solo métricas medidas o "sin dato". |
| UI-02 | Interfaz | Varios | InicioWindow.cpp:56-62; FileHelper.cpp; script.js:188-193 | Fallos solo en `qDebug`/consola: ejecutable del mapa ausente, escritura fallida, desconexión serie, TileServer caído. | Fallos silenciosos en operación. | ALTO | Centro de notificaciones + estado de servicios. |
| UI-03 | Interfaz | `InicioWindow.cpp`, `main.cpp` | InicioWindow.cpp:64-65; main.cpp:16-32 | Marcar solo "Graficas Map" cierra la aplicación (última ventana cerrada) y deja el visor sin fuente de datos. | Opción de inicio inutilizable. Confianza: código (semántica de `quitOnLastWindowClosed`); validación en ejecución pendiente. | ALTO | Shell con ventana principal persistente. |
| UI-04 | Interfaz | `SensorManager.cpp`, `TopToolbar.cpp` | SensorManager.cpp:114; TopToolbar.cpp:198-201,240-243 | Tras "Ver antiguos" la recepción queda deshabilitada aunque "Recibir datos" aparece activo. | Datos en vivo ignorados sin aviso. | ALTO | Estado único de adquisición observable. |
| UI-05 | Interfaz | Varios | widget.cpp:258,370,521-524; InicioWindow.cpp:35; Graph3DWindow.cpp:30; PyWindow/client_viewer.py:167 | Etiquetas/unidades erróneas: HDOP en "°", "Satélital" muestra la fecha, "Ángulo de ataque" para actitud, "3D y OSM" sin OSM, "Iniciar Simulación" para adquisición real, Servos 5–6 siempre 0°. | Interpretación errónea. | MEDIO | Revisión terminológica con el equipo de vuelo. |
| UI-06 | Interfaz | `widget.h` | :59-88 | Alertas solo por color de fondo (amarillo/rojo intermitente a 2 Hz), sin texto, icono ni reconocimiento. | Accesibilidad (daltonismo) y fatiga. | MEDIO | Severidad con icono+texto+color y reconocimiento. |
| UI-07 | Interfaz | `TopToolbar.cpp` | :99-131,110-113,168-171 | Navegación multiventana; funciones en menú hamburguesa; ítem deshabilitado pintado de verde como "pantalla actual"; calibraciones sin efecto. | Funciones difíciles de localizar; expectativas falsas. | MEDIO | Shell con navegación lateral y módulos. |
| UI-08 | Interfaz | Varios | InicioWindow.cpp:13; Graph3DWindow.cpp:292,310; TopToolbar.cpp:35 | Tamaños fijos en píxeles y fuentes en px. | Escalado DPI/resoluciones deficiente. | MEDIO | Layouts y métricas de fuente; tokens de espaciado. |
| UI-09 | Interfaz | Global | — | Sin design system: paletas distintas por módulo, sin tema claro. | Inconsistencia visual. | MEDIO | Ver [Design System](../07-UX-UI/UX_UI_Audit_and_Redesign.md). |
| UI-10 | Interfaz | `TopToolbar.cpp` | :240-243 | "Reiniciar" borra todo sin confirmación. | Pérdida accidental de la visualización/sesión. | MEDIO | Confirmación + deshacer cuando aplique. |
| UI-11 | Interfaz | Varios | TopToolbar.cpp:128,276-285; CameraWidget.cpp:47 | Diálogos y textos en inglés en una UI en español. | Inconsistencia. | BAJO | i18n con `tr()`. |
| UI-12 | Interfaz | `widget.cpp` | :662-691 | Diálogo serie con selector de SO innecesario y puertos ficticios (`/dev/pts/0–31`, `COM1–100`). | Confusión al configurar. | BAJO | Enumeración real + descripción del dispositivo. |
| DEP-01 | Dependencias | Global | — | Dependencias de ejecución no declaradas ni empaquetadas: Python 3.13 + PyQt6/WebEngine, pyqtgraph, numpy, trimesh/numpy-stl, Flask, pywebview; Node.js + `tileserver-gl`; FFmpeg; MBTiles planetario (~70 GB según README_MAPA). | Instalación manual frágil; incumple el objetivo de `main`. | ALTO | Manifiestos con versión, empaquetado o eliminación de runtimes (ADR-0005/0006). |
| DEP-02 | Dependencias | Instrucciones | Source_Py/Instrucciones.txt:36-41 | Instrucciones contradictorias (PyQt5 y PyQt6, pyvista/vtk sin uso en el visor principal; PySide2/PySide6 en prototipos). | Entornos divergentes. | MEDIO | Un `requirements.txt` por componente con lock. |
| DEP-03 | Dependencias | `CMakeLists.txt` | :10-25 | Qt Charts y Qt Data Visualization: el kit Qt 6.10.2 instalado en la máquina auditada no incluye Data Visualization (el proyecto no compila con él tal cual); Qt posiciona Qt Graphs como sucesor. | **Hipótesis** sobre la hoja de ruta: validar estado de mantenimiento. | MEDIO | PoC con Qt Graphs antes de actualizar Qt. |
| DEP-04 | Dependencias | `cesium_app/static/Cesium` | — | CesiumJS 1.141.0 y Leaflet 1.9.4 vendorizados sin manifiesto; Cesium en 3 variantes de bundle (`Cesium.js`, `index.js`, `index.cjs` ≈ 15 MB). | Tamaño y trazabilidad. | BAJO | Manifiesto de versión/licencia; incluir solo el bundle usado. |
| DKR-01 | Docker | Todas las ramas | historial completo | **No existe Dockerfile, compose ni `.dockerignore` en `develop`, `main` ni en todo el historial.** | La modalidad "develop dockerizada" no existe. | ALTO | Diseñar e implementar según [Plan Docker](../08-Deployment/Develop_Docker_Plan.md). |
| BLD-01 | Compilación | `CMakeLists.txt` | :4-8,168-172 | Sin empaquetado: no hay `windeployqt`/CPack/instalador; `install()` apunta a `examples/charts/GUI_FRECCIA`; el .exe Python se construye aparte y se busca por ruta relativa. | Distribución manual. | ALTO | Pipeline CMake install → deploy → CPack (Inno Setup/ZIP). |
| BLD-02 | Compilación | `CMakeLists.txt` | :43-70 | Búsqueda manual de FFmpeg enlaza bibliotecas `-NOTFOUND` si solo `avcodec` existe; `add_definitions` global; sin opción para elegir backend. | Fallos de enlace opacos. | MEDIO | `option(BUHO_VIDEO_BACKEND)` + `find_package` estricto. |
| BLD-03 | Compilación | `build.sh`, `*.user` | — | Reproducibilidad atada al kit local; `build.sh` solo Linux y escribe en el `build/` versionado. | Builds diferentes por desarrollador. | MEDIO | `CMakePresets.json` + CI. |
| BLD-04 | Compilación | `CMakeLists.txt` | :136-140 | `MACOSX_BUNDLE_INFO_PLIST` apunta a un archivo inexistente (copiado de ejemplo Qt). | Ruido. | BAJO | Eliminar. |
| BLD-05 | Compilación | — | — | Positivo: `develop` y `origin/main` compilan desde cero sin errores (26 s / 16 s, 0 warnings por defecto) con Qt 6.7.3 + MinGW 11.2; el paquete desplegado arranca con `PATH` limpio. | Base sólida para automatizar. | INFORMATIVO | Convertir en job de CI. |
| GIT-01 | Repositorio | `build/` y otros | — | 2.200 artefactos de compilación versionados (81 % de los archivos), sin `.gitignore` raíz; el commit `114b093` ("…agregarlos a .gitignore") hizo lo contrario; pack de 91,6 MiB. | Ruido en diffs, conflictos, tamaño. | ALTO | `git rm -r --cached build` + `.gitignore` (con aprobación). |
| GIT-02 | Repositorio | Ramas | — | `origin/main` carece del subsistema de video y de 23 commits; `main` local tiene un merge no publicado (`c5bd8d1`); sin tags; la misma rama de feature se fusionó en ramas distintas (#14→main, #24→develop). | Divergencia y riesgo de regresiones. | ALTO | Estrategia de ramas (Doc 10) + tag de línea base. |
| GIT-03 | Repositorio | `*.user`, `.qtcreator`, `.idea`, `*.pyproject.user` | — | Archivos de IDE versionados (5 variantes de `CMakeLists.txt.user`). | Conflictos y fuga de rutas. | MEDIO | Ignorar. |
| GIT-04 | Repositorio | Historial | — | Mensajes poco descriptivos ("Orden", "Correccion video" ×2). | Historial poco trazable. | BAJO | Conventional Commits. |
| DOC-01 | Documentación | `README.md` | :1 | README de una línea (`# Atenea_UI`). | Sin onboarding ni operación documentada. | ALTO | README + docs de este paquete. |
| DOC-02 | Documentación | `README_MAPA.md`, `Instrucciones.txt` | README_MAPA.md:24-26,176; Instrucciones.txt:5,29 | Afirmaciones inexactas: instalación automática de Node/TileServer y soporte Docker; `./Atenea`; puerto 5616. | Instrucciones que no funcionan. | MEDIO | Corregir y generar desde la config. |
| PRU-01 | Pruebas | Global | — | Sin pruebas automatizadas (0 tests C++/Python), sin CTest/pytest, sin CI. | Toda refactorización es riesgosa. | ALTO | Red de seguridad (Etapa 0) antes de refactorizar. |
| PRU-02 | Pruebas | `Others/`, `verify_topic.py`, `mock_telemetry.py` | — | Herramientas de prueba manual con puertos/COM fijos y sin documentar. | Útiles pero no repetibles. | MEDIO | Convertirlas en fixtures de integración. |

---

## Fichas extendidas

### Hallazgos CRÍTICO y ALTO

| ID | Evidencia | Método | Confianza | Dependencias afectadas | Esfuerzo | Riesgo | Prioridad | Criterio de aceptación |
|---|---|---|---|---|---|---|---|---|
| DAT-01 | E1: rampa +3 m/muestra tras plataforma con ruido σ=0,05 → 1/120 muestras pasan, salida ≈ −0,01 m hasta la muestra 110; E1b (plataforma constante) → 1/120 | ME, RC | Medido | Gráficas 2D/3D, CSV processed/sesión, TCP, mapa | M | M | P0 | Test de rampa, escalón y ruido: 100 % de muestras físicamente plausibles conservan su valor; los atípicos quedan **marcados**, no sustituidos. |
| DAT-02 | E5: `0.000,4.628,-74.064,…` para lat 4.62834567 / lon −74.06412345 | ME | Medido | "Ver antiguos", análisis post-vuelo | XS | B | P0 | Ida y vuelta escribir→leer conserva ≥ 8 decimales en lat/lon. |
| DAT-03 | `exit-test`: 3 muestras vía `DataCleaner` + salir de `main` sin `delete` → archivo de 0 bytes | ME | Medido | Todas las sesiones | S | B | P0 | Cerrar la app (botón X, menú o `QCoreApplication::quit`) deja el archivo completo; prueba automatizada de cierre. |
| ARQ-01 | Ningún `moveToThread` en adquisición; P1 mide 7,4–8,4 ms/muestra en el hilo llamador | RC, ME | Código | Toda la app | L | A | P1 | Con 200 Hz simulados, la GUI mantiene < 16 ms por frame y 0 muestras perdidas. |
| ARQ-02 | `setSessionTimerText` y `WindowManager::procesarDatos` solo se invocan desde `widget.cpp` (grep) | GR, RC | Código | REC, cronómetro, diálogo serie | M | M | P1 | Grabar/cronometrar/configurar serie funcionan con cualquier combinación de vistas abiertas. |
| ARQ-03 | `InicioWindow.cpp:41`; ninguna referencia a `PyWindow` desde C++ | GR | Código | Mapa offline | M | M | P1 | El mapa offline se inicia y detiene desde la app sin terminal. |
| ARQ-04 | 15 rutas relativas listadas | GR | Código | Datos, assets, visor | M | M | P0 | Ejecutando desde `C:\Program Files\…` con CWD arbitrario: datos en `%LOCALAPPDATA%`, iconos visibles. |
| COD-01 | `widget.cpp:44-587` | RC | Código | Vista 2D | L | A | P2 | Ninguna función > 80 líneas; ViewModel con pruebas unitarias. |
| COD-02 | Fuente pyqtgraph 0.14.0 `applyTransform(local=False)`: `tr * transform`; caso yaw=90°, pitch=30° → morro (0,1,0) vs ZYX (0,0.866,−0.5) | DL, ME | Medido | Visor de actitud | XS | B | P0 | Para ángulos de prueba, la orientación del modelo coincide con la matriz ZYX de referencia (tolerancia 1e-3). |
| DAT-04 | E4: lat 95→0, lon 200→0, sats 0→4, HDOP 0→1,5, presión 0→1013,25 | ME | Medido | Mapa, CSV, alertas | M | M | P0 | Ningún valor persistido es inventado; cada corrección lleva bandera y motivo. |
| DAT-05 | E3: Servo1 0,0 → 90,0 | ME | Medido | Servos, CSV | XS | B | P0 | 0° se conserva. |
| DAT-06 | E2: entrada 2,0° → 309,98° | ME | Medido | Yaw, actitud | S | B | P0 | Cruce 359→1 sin marcas ni sustituciones. |
| DAT-07 | E6: `4.62835,-74.0641,…`; `SensorManager.cpp:54-55` descarta líneas | ME, RC | Medido | Trazabilidad | M | B | P0 | Cada byte recibido queda en la bitácora cruda con timestamp y secuencia; reproceso determinista. |
| DAT-08 | E7: `4.6X83` → 0,000000; línea de 3 campos → registro en ceros | ME | Medido | Todo el pipeline | S | B | P0 | Campos inválidos producen estado `PARSE_ERROR` y no valores 0. |
| DAT-09 | E5: columna Hora = `23:45:10.248` (PC) vs `15:00:00.000` (GPS) | ME | Medido | Análisis temporal | S | B | P0 | Cada fila conserva t_gps, t_rx_utc y t_rx_mono. |
| DAT-10 | `clearData()` publica `SensorData{}`; conexión del Widget es `QueuedConnection` → se procesa después del reset | RC | Código | Gráficas, mapa, TCP | S | B | P0 | Tras "Reiniciar" ninguna vista ni cliente recibe un registro de datos. |
| DAT-11 | Código citado; `loadFromCsv` exige ≥18 columnas | RC | Código | Grabación | M | M | P0 | Una grabación se reproduce en la propia app y en herramientas externas. |
| DAT-12 | `Path(__file__).parent` en script principal de PyInstaller onefile | RC, DL | Código (validación en ejecución pendiente) | Visor heredado | XS | B | P0 | Tras cerrar el .exe, los CSV existen en la carpeta de datos del usuario. |
| COM-01 | E8 con sockets TCP reales: corte en byte 5 → `lat=34567.0`; corte en byte 60 → `lat=1.5, lon=-2.25, roll=123.45…` | ME | Medido | Mapa y actitud del visor heredado | XS | B | P0 | Prueba con cortes en todos los bytes de una trama: 0 registros corruptos. |
| COM-02 | Sin bucle de reconexión en `_client_worker` | RC | Código | Visor heredado | XS | B | P0 | Reiniciar el servidor TCP: el visor se reconecta en < 5 s. |
| COM-03 | `serialize()` y `publish()` | RC | Código | Todos los consumidores | M | M | P1 | Especificación v1 publicada en ICD + pruebas de contrato en C++ y Python. |
| SEG-01 | `listen(QHostAddress::Any, 5000)` | RC | Código | Seguridad de red | S | B | P0 | `netstat`/`Get-NetTCPConnection` muestra 5000 solo en 127.0.0.1 por defecto. |
| SEG-02 | Ausencia de `LICENSE`; módulos Qt enlazados; `creditContainer.style.display="none"` (verificado en navegador) | GR, EJ | Código (validación jurídica pendiente) | Distribución | M | B | P0 | Licencia del proyecto definida; `THIRD_PARTY_NOTICES` generado; atribución visible. |
| REN-01 | P1/P1b | ME | Medido | GUI, captura | S | B | P0 | ≤ 0,2 ms/muestra en el hilo GUI; E/S en hilo dedicado. |
| UI-01 | Código citado | RC | Código | Operación | XS | B | P0 | Ningún indicador muestra valores constantes o aleatorios. |
| UI-02 | Código citado; verificación en navegador del mapa sin TileServer | RC, EJ | Ejecución | Operación | M | B | P1 | Cada fallo de servicio/archivo/enlace genera notificación visible y entrada de log. |
| UI-03 | `close()` tras `emit iniciar(false,false)` sin ventanas visibles | RC, DL | Código | Inicio | S | B | P0 | La opción "solo mapa" mantiene la app viva y el mapa recibe datos. |
| UI-04 | `receivingEnabled_=false` sin emitir `receptionStatusChanged` | RC | Código | Adquisición | XS | B | P0 | Estado del botón = estado real tras cualquier secuencia. |
| DEP-01 | Imports y README_MAPA; sin manifiestos | GR | Código | Distribución | L | M | P1 | Instalación en equipo limpio sin pasos manuales. |
| DKR-01 | `git log --all --name-only` sin archivos Docker | GR | Código | Modalidad develop | L | B | P1 | `docker compose up` desde clon limpio deja servicios *healthy*. |
| BLD-01 | `CMakeLists.txt:168-172` | RC | Código | Distribución | L | M | P1 | CI produce instalador y ZIP firmados/con hash. |
| GIT-01 | `git ls-files` 2.718 archivos, 2.200 en `build/` | GR | Código | Todo el equipo | XS | B | P1 | `git ls-files build` vacío; `.gitignore` cubre artefactos. |
| GIT-02 | `git rev-list`, `git merge-base`, `git diff --stat` | GR | Código | Releases | S | M | P1 | Tag de línea base; `main` y `develop` alineados por PR; protección de ramas. |
| DOC-01 | `README.md` | GR | Código | Onboarding | M | B | P1 | README validado por un integrante nuevo instalando desde cero. |
| PRU-01 | Sin directorios ni configuración de pruebas | GR | Código | Modernización | L | B | P0 | CI ejecuta pruebas unitarias e integración en cada PR. |

### Hallazgos MEDIO, BAJO e INFORMATIVO

| ID | Evidencia / método | Confianza | Dependencias | Esfuerzo | Riesgo | Prioridad | Criterio de aceptación |
|---|---|---|---|---|---|---|---|
| ARQ-05 | GR: inventario de duplicados | Código | Python, datos | M | M | P2 | Un componente por función; duplicados archivados. |
| ARQ-06 | RC | Código | Alertas, parser | S | B | P2 | Reglas indexadas por `FieldId`; test con trama con prefijo. |
| ARQ-07 | RC | Código | Apagado | M | M | P1 | Apagado ordenado documentado y probado. |
| ARQ-08 | GR | Código | Assets | XS | B | P1 | Iconos presentes con CWD arbitrario. |
| ARQ-09 | GR + windeployqt (0 DLL Qt3D) | Medido | Build | XS | B | P3 | Build sin Qt3D o con uso real. |
| ARQ-10 | GR | Código | Marca | XS | B | P3 | Nombre canónico en binarios y docs. |
| COD-03 | RC | Código | Vista 2D | S | M | P2 | Sin `static` mutables en lambdas. |
| COD-04 | RC | Código | Pipeline | M | M | P1 | Un parser con pruebas de contrato. |
| COD-05 | RC | Código | Diagnóstico | S | B | P1 | 0 `catch(...)` vacíos; errores registrados. |
| COD-06 | GR: conteo de referencias | Código | Varios | S | M | P2 | Lista de código muerto resuelta con regresión verde. |
| COD-07 | RC | Código | UI, config | M | B | P2 | Estilos en un solo QSS generado de tokens. |
| COD-08 | RC | Código | Vista 2D | XS | B | P3 | Sin lógica de instancia en constructores. |
| COD-09 | RC | Código | Ninguna (no compilado) | XS | B | P3 | Prototipo archivado. |
| COD-10 | EJ: build `-Wall -Wextra` (6 warnings) | Medido | Calidad | XS | B | P2 | 0 warnings con `-Wall -Wextra -Werror`. |
| COD-11 | RC | Código | i18n | S | B | P3 | Convención aplicada. |
| DAT-13 | RC + cálculo con simulador a 5 Hz | Código | Gráficas | S | B | P1 | Eje en segundos reales; ventana de 5 s muestra 5 s. |
| DAT-14 | ME (E6, E5) | Medido | Interoperabilidad | S | B | P1 | Validador de esquema CSV en CI. |
| DAT-15 | RC | Código | Trazabilidad | S | B | P2 | Toda transformación queda registrada. |
| DAT-16 | RC | Código | Linaje | S | B | P2 | Mensajes con `mode`. |
| DAT-17 | RC + presión atmosférica a 2.600 m (~750 hPa) | Código | Alertas | XS | B | P1 | Sin alertas en reposo en el sitio configurado. |
| DAT-18 | GR | Código | Todo | M | B | P1 | Diccionario y esquema versionados. |
| DAT-19 | GR | Código | Memoria | XS | B | P3 | Memoria estable en 2 h. |
| COM-04 | RC | Código | GUI | S | B | P1 | Cliente que no lee no hace crecer la memoria > límite. |
| COM-05 | RC | Código | Enlace serie | M | M | P1 | Desenchufar/enchufar USB: estado visible y reconexión. |
| COM-06 | RC + Instrucciones | Código | Video | XS | B | P1 | Puertos desde config; docs coherentes. |
| COM-07 | RC | Hipótesis | Video, puertos | S | M | P1 | Tras cerrar la app: 0 procesos ffmpeg y puertos UDP libres. |
| COM-08 | RC + documentación FFmpeg | Hipótesis | Video (modo lib) | S | M | P2 | Cierre < 1 s sin flujo de video. |
| COM-09 | RC | Código | Config | S | B | P1 | Un archivo de config leído por C++ y Python. |
| COM-10 | RC | Código | Procesos | M | M | P1 | Supervisor con reinicio y parada probada. |
| COM-11 | EJ (navegador integrado, Flask local sin TileServer) | Ejecución | Mapa | S | B | P2 | Mensaje visible "servicio de teselas no disponible". |
| COM-12 | RC | Hipótesis | Mapa | S | B | P2 | Tras cerrar: 0 `node.exe` del mapa. |
| COM-13 | RC | Código | Serie | XS | B | P2 | Líneas > 1 KB descartadas y contadas. |
| SEG-03 | RC | Código | Video | S | B | P2 | Bind configurable; reglas de firewall documentadas. |
| SEG-04 | RC | Código | Visor heredado | S | B | P1 | Ajustes seguros o visor retirado. |
| SEG-05 | RC | Código | Visor PyWindow | XS | B | P1 | Flags eliminados. |
| SEG-06 | RC | Código | Video, mapa | S | B | P2 | Rutas absolutas verificadas. |
| SEG-07 | GR | Código | Repo | XS | B | P1 | Sin rutas personales ni binarios en el árbol. |
| SEG-08 | GR | Código | Build | M | B | P1 | Lockfiles + auditoría de dependencias en CI. |
| SEG-09 | RC | Código | Mapa | S | B | P3 | Puertos dinámicos verificados. |
| SEG-10 | RC | Código | Mapa | XS | B | P3 | Sin servidor de desarrollo en runtime. |
| SEG-11 | RC | Código | — | — | — | P3 | Matriz de acciones protegidas definida. |
| SEG-12 | RC | Código | — | — | — | — | Instalación por usuario sin elevación. |
| REN-02 | RC | Código (medición pendiente) | Vista 2D | M | M | P2 | CPU estable (±10 %) entre minuto 1 y minuto 120. |
| REN-03 | ME (P2) | Medido parcial | Vista 3D | S | B | P2 | Coste por muestra independiente de la longitud. |
| REN-04 | RC | Código | Pipeline | M | M | P2 | 1 parseo por muestra. |
| REN-05 | RC + cálculo de tamaño de frame | Código | Video | M | M | P2 | Memoria acotada con GUI bloqueada 5 s. |
| REN-06 | RC | Código | Replay | M | M | P2 | Reproducir 1 h de datos sin congelar la UI. |
| REN-07 | EJ (`viewer.scene.requestRenderMode === false`) | Ejecución | Mapa | XS | B | P3 | CPU en reposo < 2 %. |
| REN-08 | RC | Código | Python | XS | B | P3 | Sin imports sin uso. |
| REN-09 | EJ (`windeployqt`) | Medido | Instalador | S | M | P2 | Paquete funcional en equipo limpio con tamaño reducido. |
| REN-10 | ME (P1b) | Medido | — | — | — | — | — |
| UI-05 | RC | Código | UI | S | B | P1 | Glosario aplicado en la UI. |
| UI-06 | RC | Código | UI | S | B | P2 | Alertas con icono+texto y reconocimiento. |
| UI-07 | RC | Código | UI | L | M | P2 | Toda función alcanzable en ≤ 2 clics desde el shell. |
| UI-08 | RC | Código | UI | M | B | P2 | UI usable a 100 %, 150 % y 200 % de escala. |
| UI-09 | RC | Código | UI | M | B | P2 | Tokens aplicados en todos los módulos. |
| UI-10 | RC | Código | UI | XS | B | P1 | Confirmación presente. |
| UI-11 | RC | Código | UI | S | B | P3 | Textos vía `tr()`. |
| UI-12 | RC | Código | UI | S | B | P2 | Lista real de puertos con descripción. |
| DEP-02 | RC | Código | Entorno | S | B | P1 | Un entorno reproducible por componente. |
| DEP-03 | EJ (kits instalados) + hoja de ruta Qt | Hipótesis | Gráficas | M | M | P2 | PoC Qt Graphs documentada. |
| DEP-04 | GR | Código | Mapa | XS | B | P3 | Manifiesto y bundle único. |
| BLD-02 | RC | Código | Video | S | B | P2 | Configuración falla claramente si falta una lib. |
| BLD-03 | RC | Código | Build | S | B | P1 | `cmake --preset` funciona en CI y local. |
| BLD-04 | RC | Código | — | XS | B | P3 | — |
| BLD-05 | EJ | Medido | — | — | — | — | — |
| GIT-03 | GR | Código | Repo | XS | B | P1 | IDE ignorado. |
| GIT-04 | GR | Código | Repo | XS | B | P3 | Convención documentada. |
| DOC-02 | RC | Código | Docs | S | B | P1 | Docs verificadas contra la config. |
| PRU-02 | RC | Código | Pruebas | S | B | P1 | Herramientas parametrizadas y documentadas. |

## Hipótesis descartadas durante la auditoría

| Hipótesis | Verificación | Resultado |
|---|---|---|
| La opción `imageryProvider: false` (eliminada de la API de Cesium ≥ 1.107) haría que Cesium 1.141 cargue la capa base de Cesium ion y contacte `api.cesium.com`. | Ejecución en navegador integrado + inspección de red. | **Descartada**: 1 sola capa (TileServer), 0 peticiones externas. |
| La copia de datos del scatter 3D es el cuello de botella dominante. | P2. | **Descartada como dominante**: 0,41 ms con 36 000 puntos; el riesgo real es el render (pendiente de medir). |
| Qt 3D aumenta el tamaño del despliegue. | `windeployqt`. | **Descartada**: 0 DLL Qt3D desplegadas (solo dependencia de build). |
