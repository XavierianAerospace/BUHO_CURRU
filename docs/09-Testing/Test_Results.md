# Resultados de pruebas

Secciones: [Auditoría AS-IS (2026-11-20)](#1-ejecutadas) · [Etapa 0: red de pruebas de caracterización (2026-11-21)](#3-etapa-0--red-de-pruebas-de-caracterización-2026-11-21) · [Etapa 1: corrección de problemas críticos (2026-11-21)](#4-etapa-1--corrección-de-problemas-críticos-2026-11-21) · [Etapa 2: reorganización arquitectónica (2026-11-22)](#5-etapa-2--reorganización-arquitectónica-2026-11-22)

## Auditoría AS-IS (2026-11-20)

Commit probado: `develop @ 5b9843f` (y `origin/main @ 2cceb50` para la compilación). Fuentes exportadas con `git archive` a un directorio temporal (sin `build/` versionado) para garantizar una compilación desde cero **sin modificar el repositorio**.

Entorno: Windows 11 Pro 10.0.26200 · Qt 6.7.3 `mingw_64` · MinGW 11.2 · CMake 3.30.5 · Ninja · Python 3.13 (PyQt6 6.11, pyqtgraph 0.14.0, Flask 3.1.3, pywebview 6.2.1) · Node 24.15 · FFmpeg 8.1.1 · Docker 29.4.3.

Reproducción: [`../01-Audit/evidence/README.md`](../01-Audit/evidence/README.md).

## 1. Ejecutadas

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-01 | Compilación de `develop` desde cero (Release, Ninja, `-j 8`) | Éxito en **26 s**, 0 warnings con flags por defecto; FFmpeg no encontrado → backend CLI | ✅ |
| R-02 | Compilación de `origin/main` desde cero | Éxito en **16 s** | ✅ |
| R-03 | Compilación de `develop` con `-Wall -Wextra` | 6 warnings: `TopToolbar.cpp:219` (3 parámetros sin uso), `VideoDecoder.cpp:41,63` (parámetros sin uso sin FFmpeg), `FileHelper.cpp:18` (`nowTimestamp` sin uso) | ⚠️ (COD-10) |
| R-04 | E1 — ascenso tras plataforma con ruido | 1/120 muestras sin alterar; salida ≈ −0,01 m hasta la muestra 110 | ❌ defecto (DAT-01) |
| R-05 | E1b — ascenso tras plataforma constante | 1/120; salida 0,14–0,17 m | ❌ defecto (DAT-01) |
| R-06 | E2 — cruce de yaw 360→0 | 2,00 → 309,98; 22,00 → 318,59 | ❌ defecto (DAT-06) |
| R-07 | E3 — servo 0° | 0 → 90 | ❌ defecto (DAT-05) |
| R-08 | E4 — valores fuera de rango | lat→0, lon→0, sats→4, HDOP→1,5, presión→1013,25, sin bandera | ❌ defecto (DAT-04) |
| R-09 | E5 — archivo de sesión | `0.000,4.628,-74.064,…` (3 decimales; hora del PC; `Hora` duplicada) | ❌ defecto (DAT-02/09/14) |
| R-10 | E6 — raw/processed | `4.62835,-74.0641,…`; processed sin encabezado | ❌ defecto (DAT-07/14) |
| R-11 | E7 — campo corrupto / línea truncada | 0 silencioso / registro en ceros | ❌ defecto (DAT-08) |
| R-12 | `exit-test` — salida sin destruir objetos | Archivo de sesión de **0 bytes** | ❌ defecto (DAT-03) |
| R-13 | P1 — coste por muestra (3.000 muestras, 2 ejecuciones) | 8.363 µs y 7.396 µs | ❌ (REN-01) |
| R-14 | P1b — desglose | `appendRawData` 7.649 µs · `appendCleanData` 238 µs · `clean` 38 µs | Medición |
| R-15 | P2 — copia del scatter 3D | 1.000: 0,007 ms · 10.000: 0,072 ms · 36.000: 0,407 ms | Medición |
| R-16 | E8 — framing TCP del visor heredado (sockets reales) | Corte en byte 5 → `lat=34567.0`; en byte 60 → campos desplazados | ❌ defecto (COM-01) |
| R-17 | E9 — framing de `PyWindow/main.py` | Registro correcto | ✅ |
| R-18 | E10 — rutas Flask | `/` 200, `/tile` 302, *path traversal* 404 (2 variantes) | ✅ |
| R-19 | E11 — imports sin uso (AST) | Listado en [Doc 5 §5](../01-Audit/Python_Qt_Audit.md#5-auditoría-específica-de-python) | ⚠️ |
| R-20 | Orden de Euler (pyqtgraph 0.14.0) | (0,30,90): visor (0,1,0) vs ZYX (0,0,866,−0,5) | ❌ defecto (COD-02) |
| R-21 | Página Cesium en navegador (Flask local, sin TileServer) | Cesium 1.141.0; 1 capa (TileServer); **0 peticiones externas**; créditos ocultos; `requestRenderMode=false`; errores solo en consola | ⚠️ (SEG-02, REN-07, COM-11) — hipótesis de ion descartada |
| R-22 | `windeployqt` | 35 archivos, 69 MB; 0 DLL Qt3D | Medición |
| R-23 | Arranque del paquete con `PATH` limpio, `QT_QPA_PLATFORM=offscreen`, 5 s | Proceso vivo, 25 MB *working set*; sin escucha en 5000 (esperado en la ventana de inicio) | ✅ |
| R-24 | Contrastes WCAG | Ver [Doc 8 §2.1](../07-UX-UI/UX_UI_Audit_and_Redesign.md#21-contraste-medido-fórmula-de-luminancia-relativa-wcag-2x) | ⚠️ |

## 2. No ejecutadas (y procedimiento para completarlas)

| Prueba | Motivo | Procedimiento |
|---|---|---|
| GUI interactiva completa (2D/3D/cámaras) | Requiere sesión de escritorio y operador; no se abrieron ventanas en el equipo del usuario | TC-UI-* con offscreen + sesión manual guiada en Etapa 0 |
| Hardware real (computador de vuelo, radio, cámaras) | No disponible | Sesión de banco con el equipo de aviónica; capturar `raw.log` de referencia |
| TileServer-GL + MBTiles | MBTiles (~70 GB) fuera del repo; `npx tileserver-gl` habría descargado paquetes | Perfil Docker `tiles` (Doc 14) |
| Orfandad de `ffmpeg.exe`/`node.exe` al cerrar (COM-07/12) | Requiere GUI con video/mapa | TC-DIST-04 |
| "Solo mapa" cierra la app (UI-03) | Requiere interacción | TC-UI-02 |
| Escritura del CSV del visor en `_MEI*` (DAT-12) | Requiere compilar el .exe con PyInstaller | Construir con `FRECCIA_XAE.spec` y ejecutar TC del visor |
| Docker | No existe configuración (DKR-01) | TC-DIST-09 tras la Etapa 2/6 |
| Instalación en equipo limpio | No hay instalador (BLD-01) | TC-DIST-02 |

## 3. Etapa 0 — red de pruebas de caracterización (2026-11-21)

Rama `feature/modernizacion` (desde `develop @ 5b9843f`), commit `81f155d`. Mismo equipo y kit que la auditoría, más pytest 9.2.0 en un entorno virtual aislado. Las pruebas están en [`tests/`](../../tests/README.md). Fijan el comportamiento **actual**: que pasen significa que el código se comporta como se midió en la auditoría, defectos incluidos. No significa que el código sea correcto.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-25 | Compilación con `cmake --preset win-release` en un **clon limpio** de la rama | Éxito en 22,7 s, 0 avisos; `GUI_FRECCIA.exe` + 6 ejecutables de prueba | ✅ |
| R-26 | Compilación con `cmake --preset win-debug` en el mismo clon | Éxito, 0 avisos | ✅ |
| R-27 | Pruebas C++ (`ctest`, Qt Test): 6 suites, **72 casos** (incluye filas de datos) | 72/72 en Release y en Debug | ✅ |
| R-28 | Pruebas Python (`pytest tests/python`): **28 casos** | 28/28 en 3,8–5,5 s | ✅ |
| R-29 | Reproducción de E1–E10 y COD-02 en las pruebas | Mismos valores que R-04…R-20 (p. ej. yaw 2° → 309,98°, `lat=34567.0`, archivo de 0 bytes al salir, 1/120 muestras del ascenso) | ✅ |
| R-30 | Sensibilidad (mutaciones en una copia del árbol): precisión 3→8 decimales, sin sustitución 3σ, aceptar tramas de 14 campos, parser del mapa con 3 campos | **4/4 detectadas**: 5 casos C++ fallan, una suite cae por acceso fuera de rango y 1 caso Python falla | ✅ |
| R-31 | Preset `ci-windows` con las variables que exporta el workflow (simulado en local) | Configura, compila y pasa 6/6 | ✅ |
| R-32 | Higiene del repositorio en el clon: `git ls-files build`, IDE, `*.pyc`, `*.log` | 0 archivos; el árbol sigue limpio tras compilar y probar | ✅ |
| R-33 | Arranque de `GUI_FRECCIA.exe` (preset, `offscreen`, 5 s) | Proceso vivo, 38,6 MB; sin puertos en escucha (ventana de inicio) | ✅ |
| R-34 | Workflow de GitHub Actions `ci-windows` | **No ejecutado**: requiere publicar la rama (sin `push` por decisión del usuario). Nombres de paquetes de Qt verificados en el repositorio público (`qt.qt6.673.win64_mingw`, módulos `qtcharts`/`qtdatavis3d`/`qtserialport`/`qt3d`; MinGW 11.2 = `tools_mingw90`) | Pendiente |

No cubierto aún (ver [tests/README](../../tests/README.md#lo-que-todavía-no-cubren)): lectura serie real (`SerialReader`), servidor TCP real de `DataTopic` (abrirlo dispararía el aviso del Firewall en equipos de desarrollo), ventanas Qt y video. La sesión guiada de GUI con el equipo sigue pendiente.

## 4. Etapa 1 — corrección de problemas críticos (2026-11-21)

Rama `feature/modernizacion`, commit `3e4b93a`, mismo equipo y kit. Las pruebas de caracterización de la Etapa 0 que fijaban defectos se **invirtieron** en el mismo commit que los corrige. Ahora exigen el comportamiento correcto.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-35 | Compilación desde un clon limpio (`win-release`) | 0 avisos; app + 8 ejecutables de prueba | ✅ |
| R-36 | Pruebas C++ (8 suites) | **115/115** casos | ✅ |
| R-37 | Pruebas Python | **37/37** | ✅ |
| R-38 | E1 invertida: ascenso de +3 m/muestra | 120/120 muestras con su valor (antes 1/120). Marcadas como atípicas 10 (plataforma con ruido) y 9 (constante), todas en las primeras 10 muestras | ✅ DAT-01 |
| R-39 | E2 invertida: yaw 250°→360°→80° | 0 sustituciones y 0 marcas en 80 muestras (antes 2° → 309,98°) | ✅ DAT-06 |
| R-40 | E3/E4 invertidas | Servo 0° y 180° válidos. En 15 casos de valor imposible se conserva el valor original, con su bandera | ✅ DAT-04/05 |
| R-41 | E5/E6 invertidas: persistencia | lat/lon con todos sus decimales (`4.62834567`), fecha/hora GPS por muestra más `t_rx_utc` y `t_rx_mono_ns`; ida y vuelta exacta de valores, banderas y tiempos | ✅ DAT-02/09 |
| R-42 | E7 invertida: parser | 10 tipos de campo ilegible → `parse_error` sin ceros. Trama corta → `incomplete`, registrada en `raw.log` con sus bytes exactos | ✅ DAT-07/08 |
| R-43 | `exit-test` invertida (proceso aparte) | Cierre normal: `samples.csv` y `raw.log` completos (antes 0 bytes). Cierre forzado a 1,5 s: lo vaciado por el temporizador está en disco | ✅ DAT-03 |
| R-44 | Coste por muestra en el hilo de la interfaz | **13,4–13,8 µs** (3.000 muestras, `processRawData` completo con escritura real; antes 7.396–8.363 µs). Medido con el `DataTopic` de prueba, sin clientes TCP | ✅ REN-01 (objetivo ≤ 200 µs) |
| R-45 | `DataTopic` real en 127.0.0.1 | Escucha solo en loopback; una línea por publicación; el 9.º cliente se desconecta | ✅ SEG-01 |
| R-46 | E8 invertida: visor heredado con sockets reales | Trama cortada en cada uno de sus 121 bytes: 121/121 registros exactos. Reconexión tras reiniciar el emisor en < 5 s | ✅ COM-01/02 |
| R-47 | Orden de Euler de ambos visores | = Rz·Ry·Rx (tolerancia 1e-3) en 5 combinaciones de ángulos | ✅ COD-02 |
| R-48 | Recursos con el directorio de trabajo vacío (offscreen, `QT_FORCE_STDERR_LOGGING=1`) | Binario de la Etapa 0: "No se cargó el logo" y "GIF no válido". Binario de la Etapa 1: sin errores | ✅ ARQ-08 |
| R-49 | Sensibilidad: 5 mutaciones que reintroducen defectos corregidos (servo 0° inválido, estadística lineal para ángulos, sin cierre en `aboutToQuit`, parser que acepta campos ilegibles, Euler con `local=False`) | **5/5 detectadas**: fallan 13 casos C++ y 5 Python | ✅ |

**Pendiente de validación** (no se pudo comprobar en esta sesión):

- **Interfaz real:**
  - UI-03 («solo mapa»), UI-01 (indicadores), UI-04 (botones de recepción tras «Ver antiguos») y UI-10 (confirmación de reinicio) están verificados leyendo el código y con las pruebas de `SensorManager`. Falta la sesión guiada de GUI con el equipo.
  - REC está cubierto por `tst_app_services` sin ventanas y por las pruebas del escritor. Queda validar con operadores y provocar un fallo de almacenamiento durante la grabación.
- **SEG-01 con la aplicación completa** (`Get-NetTCPConnection` con la app en marcha): la clase real está probada. La app crea el servidor al abrir una ventana de gráficas. **Hecho después** (R-173): con la aplicación completa escucha solo en 127.0.0.1:5000 y :5010.
- **DAT-12 con el `.exe` de PyInstaller:** el código ya no usa `__file__`, pero falta compilar `FRECCIA_XAE.exe` y comprobarlo. **Hecho después** (R-157, R-172).
- **Rendimiento con clientes TCP reales y con hardware.**
- **CI de GitHub:** sin publicar la rama. **Hecho después** (R-169).

## 5. Etapa 2 — reorganización arquitectónica (2026-11-22)

Rama `feature/modernizacion`, mismo equipo y kit. Commits `8cc66ae` (núcleo `buho_core` y regla de dependencias), `7a71938` (bus tipado y publicador inyectado), `f32721e` (raíz de composición sin singletons), `93cb058` (hilo de adquisición, enlace serie y límite de línea), `cf335a0` (diálogo serie) y `366de9f` (comprobaciones de arquitectura).

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-50 | Compilación desde un clon limpio (`win-release`) de `366de9f` | 0 avisos; app, 13 ejecutables de prueba y el proceso auxiliar de cierre. 562 s con el portátil en batería (CPU a 1,2 de 3,0 GHz); 89 s en un clon anterior de `93cb058`. Árbol limpio tras compilar y probar; `git ls-files build` vacío | ✅ |
| R-51 | Compilación con avisos como errores (`BUHO_WARNINGS_AS_ERRORS=ON`: `-Wall -Wextra -Werror`) | 0 avisos | ✅ COD-10 |
| R-52 | Pruebas C++: 13 suites de Qt Test y 2 comprobaciones de arquitectura (15 entradas de `ctest`) | **150/150** casos, también en el clon limpio | ✅ |
| R-53 | Pruebas Python | **37/37** (sin cambios en la etapa) | ✅ |
| R-54 | Regla de dependencias del núcleo (`core_dependencies`) | 12 archivos de `src/core`, sin violaciones. Un núcleo de prueba que incluye `QtWidgets` y un adaptador falla con ambas líneas señaladas | ✅ ADR-0001, ARQ-09 |
| R-55 | «0 singletons» (`no_singletons`) | 0 en 47 archivos de la aplicación. Un archivo con `static T* instance()` falla. Una ruta inexistente también falla (antes pasaba con 0 archivos) | ✅ ARQ-02, ARQ-07 |
| R-56 | Hilo de adquisición: interfaz bloqueada 500 ms mientras llegan 2 s de datos a 200 Hz | 400/400 muestras, en orden. Hueco máximo entre marcas de recepción: **16–25 ms** en 7 ejecuciones. Prueba de control sin hilo: **514–530 ms** | ✅ ARQ-01 |
| R-57 | Ráfaga de 5.000 líneas lo más rápido posible | 5.000/5.000 en el bus y en `samples.csv`, en orden | ✅ ARQ-01 |
| R-58 | Coste por muestra (3.000 muestras, ya en el hilo de adquisición) | **14,2 µs** con el portátil conectado a la red; **47–78 µs** en batería (22 %, CPU a 1,2 de 3,0 GHz). Objetivo ≤ 200 µs | ✅ REN-01 |
| R-59 | Enlace serie con el doble de `SerialReader` | Sin dispositivo: reintentos a 1 s y 2 s, espera siguiente 4 s. Desconexión simulada con el puerto abierto: «reconectando», un reintento fallido y apertura al volver el dispositivo. Cambio de puerto en caliente con resultado. Un error no fatal no cierra el enlace. `shutdown()` detiene los reintentos. Lo mismo con el hilo en marcha | ✅ COM-05 |
| R-60 | `SerialReader` real (`QSerialPort`) movido a un hilo, con un puerto inexistente | Falla con el mensaje del sistema («El sistema no puede encontrar el archivo especificado.»), 2 errores fatales notificados (uno por intento), 0 avisos de Qt (la prueba falla con cualquier aviso), destruido en su hilo | ✅ |
| R-61 | `LineFramer`: líneas largas | Una línea de 1.024 bytes se acepta; de 1.025 o más, se descarta y se cuenta. 500 KB sin `\n`: memoria pendiente ≤ 1.024 bytes y un solo descarte. `overlong` en `raw.log` con sus primeros 1.024 bytes | ✅ COM-13 |
| R-62 | «Reiniciar» con 50 muestras aún en cola | El aviso llega después de las 50. El cronómetro queda parado (antes las muestras viejas lo volvían a arrancar) | ✅ ARQ-01 |
| R-63 | Servicios e interfaz offscreen (biblioteca `buho_app`) | Grabación REC, cronómetro y diálogo serie sin ninguna ventana. Ventana 2D alimentada por el bus; un dato inválido no se grafica. Indicador COM con el estado del enlace, también si la ventana se abre con el enlace ya establecido | ✅ ARQ-02, REN-04, COM-05 |
| R-64 | Estabilidad: las 4 suites con hilos o temporización, 10 veces seguidas | 40/40 | ✅ |
| R-65 | Sensibilidad: 8 mutaciones (sin límite de línea, sin reconexión tras perder el enlace, sin espera creciente, adquisición en el hilo de la interfaz, fachada sin actualizar el puerto, reinicio del cronómetro antes de las muestras en cola, sin cierre en `aboutToQuit` con hilo, diálogo que ignora la velocidad elegida) | **8/8 detectadas** | ✅ |
| R-66 | Cobertura de líneas de `src/core` (gcov de MinGW 11.2, compilación Debug `--coverage`, las 15 entradas de `ctest`, combinando todas las unidades de compilación) | **97,7 %** (384/393 líneas). Por archivo: 95,6–100 % | ✅ objetivo ≥ 80 % |
| R-67 | Funciones nuevas de más de 80 líneas (conteo de llaves en los 21 `.cpp` de la aplicación tocados desde `74eb14d`) | 0 de 179. Cinco funciones superan 80 líneas y existían en la línea base: el constructor de la ventana 2D (543 líneas; ~566 antes), el de `Graph3DWindow` (148), `Graph3DWindow::applyLayout` (93), el constructor de `InicioWindow` (108) y `TopToolbar::setupUI` (108) | ✅ (heurística) |
| R-68 | Arranque de `GUI_FRECCIA.exe` (`offscreen`, 4 s) | Proceso vivo, 38,1 MB; solo el aviso de fuentes de la plataforma `offscreen` | ✅ |
| R-69 | Tiempo de cuadro de la interfaz p95 < 16 ms con el simulador a 50 Hz | Medido después de forma aproximada, offscreen (R-81: p95 4,8–4,9 ms). En el equipo real, con pantalla, sigue sin medir | ⚠️ |

**Segunda parte (2026-11-22).** Commits `e65eb1d` (configuración), `e3ae3dd` (procesos supervisados y mapa offline), `ea5136b` (ventana principal), `a813e85` y `66a7eee` (golden master y división de la ventana 2D), `70eef82` (seguridad de los visores, errores silenciados, duplicados), `371cd66` (contrato v1) y `d46f085` (tiempo de cuadro).

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-70 | Configuración por capas (`tst_appconfig`, 14 casos) | Orden por defecto < perfil < usuario < entorno < argumentos. Claves desconocidas, de otro tipo o fuera de rango ignoradas con aviso. El archivo del usuario conserva sus demás claves al guardar y no se sobrescribe si no es JSON válido. El esquema, `defaults.json` y las validaciones del código coinciden: más de 35 comprobaciones de límites. Las pruebas encontraron un fallo real: el archivo seguía abierto al reemplazarlo y Windows lo impedía | ✅ ADR-0008 |
| R-71 | La configuración la leen C++ y Python (`test_config_contract.py`, 20 casos) | `defaults.json` cumple el esquema. Ambos visores leen `topic.port` del mismo archivo; manda la variable de entorno; un archivo inválido se ignora | ✅ COM-09 |
| R-72 | Supervisor de procesos (`tst_process_supervisor`, 14 casos con un proceso auxiliar real) | `start()` no bloquea. Reinicio con espera de 100 y 200 ms hasta el límite. Parada: gracia y después muerte de todo el árbol, también de un nieto que quedó solo. Una aplicación que muere de golpe se lleva a su hijo, sea supervisado o un `QProcess` suelto con el Job Object (así se lanzan los ffmpeg). Control sin Job Object: el hijo queda huérfano | ✅ COM-07, COM-10, COM-12 |
| R-73 | Mapa offline real en `--headless` (`BUHO_MAP_SMOKE=1`; Python de Microsoft Store, TileServer-GL instalado, MBTiles planetario) | Listo en 4,1 s (6,1 s la primera vez), con Flask y TileServer-GL en puertos dinámicos; la página usa el TileServer-GL dinámico. En la primera ejecución, al detenerlo quedaron vivos `cmd.exe` y `node.exe` fuera del Job Object, lanzados por el Python empaquetado; se corrigió recorriendo además el árbol por proceso padre. Después, python y sus 4 descendientes terminados y los dos puertos cerrados | ✅ ARQ-03, COM-12 |
| R-74 | Visores desde la aplicación (`tst_app_services`) | Visor heredado con `[host] [puerto]` reales y `BUHO_TOPIC_PORT`. Mapa con la telemetría real, puertos dinámicos distintos y su `.mbtiles`. La ventana de inicio solo valida y entrega la selección | ✅ |
| R-75 | Ventana principal opcional (`ui.shell`) | Vista 2D en pestaña, sin duplicarse. La barra de estado refleja enlace (abierto, reconectando), grabación y un proceso externo. La vista 3D (OpenGL) no se prueba offscreen | ✅ |
| R-76 | Golden master de la ventana 2D (`tst_dashboard_snapshot`) | Referencia de 308 líneas grabada antes de dividir la ventana: 10 muestras con dato inválido, trama sin presión, avisos y un crítico; ventana de 5 s; hover; modo archivo; «Reiniciar». Idéntica después de la división | ✅ COD-01 |
| R-77 | `DashboardViewModel` sin interfaz (9 casos) | Gráficas y rejilla, textos, NaN no graficados, alertas por campo y por sitio, reinicio a t = 0, ventana de tiempo, eje Y, indicadores | ✅ COD-01 |
| R-78 | Contrato v1 (`tst_telemetry_v1`, 6 casos; `tst_datatopic` por TCP; `test_contract_v1.py`, 23 casos) | Formato, nulls con su calidad y modo `replay`. Servidor real: `hello`, `session_started`, `telemetry`, `heartbeat` y nueva sesión tras reiniciar. La referencia generada en C++ cumple el esquema publicado; el esquema rechaza 7 mensajes rotos; consumidor de referencia en Python. Una mutación en el C++ se detecta por esa referencia compartida | ✅ COM-03 |
| R-79 | Seguridad de los visores (`test_viewer_security.py`) | SRI de Leaflet desde la CDN comprobado contra el Leaflet 1.9.4 del repositorio. Sin contenido inseguro, ventanas emergentes, portapapeles ni agente de usuario falso en el visor heredado; sin sandbox desactivado en el de PyWindow | ✅ SEG-04, SEG-05 |
| R-80 | Errores silenciados | 0 `catch(...)` en C++. Las llamadas a un `self.webview` inexistente, que fallaban en cada mensaje, se retiraron. Los demás `except` silenciosos de los visores y el mapa informan del fallo o llevan comentado por qué se ignoran | ✅ COD-05 |
| R-81 | Tiempo de cuadro de la ventana 2D a 50 Hz (`BUHO_GUI_BENCH=1`, conectado a la red) | Redibujado completo con `grab()`: p50 4,3–4,4 ms, p95 4,8–4,9 ms, p99 5,2–5,7 ms. Retraso del bucle de eventos: p95 4,0 ms (624 cuadros en 10 s, 2 ejecuciones). Es una cota superior offscreen, por software y sin GPU, con hasta 500 puntos por serie | ✅ aproximación del criterio p95 < 16 ms |
| R-82 | Funciones nuevas de más de 80 líneas | 0 de 281 en los 26 `.cpp` tocados. `main()`, que llegó a 122 líneas en esta etapa, se repartió. Quedan 5 largas que ya existían: `Graph3DWindow` y su `applyLayout`, `InicioWindow`, `TopToolbar::setupUI` y `VideoManager::runFfmpegCliLoop` | ✅ (heurística) |
| R-83 | Sensibilidad de la segunda parte | **13/13** mutaciones detectadas: 3 de configuración, 5 del supervisor, 4 de la ventana 2D y 1 del contrato | ✅ |
| R-84 | Totales | C++: 207 casos en 20 suites más 2 comprobaciones de arquitectura (22 entradas de `ctest`; las 2 opcionales se omiten sin su variable). Python: 83 | ✅ |
| R-85 | Cobertura de líneas de `src/core` tras la segunda parte (mismo método que R-66) | **96,6 %** (736/762). `AppConfig` 95,3 %, `TelemetryV1` 97,1 %, el resto entre 95,6 % y 100 %. La compilación Debug con cobertura también pasa las 22 entradas | ✅ objetivo ≥ 80 % |

**Pendiente de validación** (no se pudo comprobar en esta sesión):

- **Hardware real:** quedan pendientes la desconexión y reconexión física del USB (COM-05) y la adquisición a 200 Hz con el computador de vuelo. La prueba posterior con com0com verificó `SerialReader::onReadyRead` para tramas fragmentadas, excesivas y válidas en COM4/COM5. [Resultados de la auditoría](../09-Testing/Test_Results.md#22-auditoría-de-robustez-cobertura-y-rendimiento-2026-12-12).
- **Interfaz:** el tiempo de cuadro en el equipo real (R-81 es offscreen) y la sesión guiada de GUI con el equipo, también con `ui.shell` y la vista 3D.
- **Visores con ventana:** el mapa offline con su ventana pywebview y el visor heredado (WebEngine) tras los cambios de SEG-04 no se abrieron: no se abren ventanas en el equipo del usuario sin una sesión guiada. Están probados por código, con `--headless` el mapa y con pruebas de texto el visor. **Después:** el visor con WebEngine y el mapa 3D se abrieron en este equipo y en Windows Sandbox (R-171, R-172); el mapa ya no usa pywebview cuando lo muestra el visor.
- **Python de Microsoft Store:** sus hijos (TileServer-GL) salen del Job Object. Al detener el mapa se terminan (R-73), pero si la aplicación se cerrara de forma anómala podrían quedar vivos. Con un Python de python.org no pasa (`map.python`). **Hecho después** (R-177): el servidor del mapa ata TileServer-GL a un Job Object propio; tras un cierre forzado no queda nada en 2 s.
- **Cola hacia la interfaz:** las muestras viajan al hilo de la interfaz por la cola de eventos de Qt, que no está acotada. Si la interfaz se bloquea mucho tiempo, esa cola crece (a 200 Hz, unas 12.000 muestras por minuto). La adquisición y el disco no se ven afectados. No se ha medido el consumo de memoria en ese caso.
- **CI de GitHub:** sin publicar la rama. **Hecho después** (R-169).

## 6. Etapa 3 — modernización de datos (2026-11-22)

Commits `afd8e4b` (reglas de calidad), `ad6075a` (manifiesto y eventos), `07451b8` (reproceso, conversor, exportación y `buho_data`), `c9da206` (reproducción), `0597970` (eje de tiempo), `d956719`, `93e9b33` y `0e1dc1d` (esquemas, validador y sesiones de referencia) y `f2ccea6` (secuencia en la reproducción), en la rama `feature/modernizacion` sin fusionar. Equipo de la auditoría, Windows 11, Qt 6.7.3 MinGW 11.2, **en batería** (las cifras de tiempo dependen de la alimentación: ver R-58).

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-86 | Reglas de calidad como configuración (`tst_quality_rules`) | Salen de la sección `quality` de `defaults.json`; un perfil cambia solo sus claves; el SHA-256 es estable, cambia con cualquier valor y se reproduce desde el manifiesto; 9 variantes de reglas mal formadas y un campo que falta se rechazan enteras (no se aplican a medias). El esquema de configuración y el código aplican los mismos límites (`tst_appconfig`, que ahora resuelve las referencias `$ref`) | ✅ DAT-15, ADR-0004 |
| R-87 | Propiedades (ADR-0004 §4.1): 8 campos, a 5 y 50 Hz (`tst_quality_rules`, 64 casos con sus filas) | Rampa a la mitad de la tasa máxima (los ángulos dando vueltas): 0 picos, 0 tasas. Escalón tras ruido: pico durante 11 muestras (mitad de la ventana + 1) y tasa solo en el salto. Ruido normal (generador determinista): **0,40 %** de picos y 0 tasas. Pico aislado: 1 pico y 2 tasas (el pico y la vuelta). Cruces de 360° y ±180° a ±0,5 y ±7°/muestra: 0 marcas. Faltantes intercalados: ni marcas ni contaminación. En todas las series, 0 valores cambiados | ✅ |
| R-88 | Elección de la ventana y de k: simulación en Python del mismo algoritmo, 40.000 muestras con `random.gauss` (semilla 7) | Picos falsos con ruido normal / con una senoide con ruido; muestras marcadas tras un escalón. Ventana 15: k = 3 → 2,96 % / 2,48 % / 8; k = 4,5 → 0,54 % / 0,29 % / 8. **Ventana 21, k = 4 → 0,41 % / 0,25 % / 11** (elegido). Ventana 31, k = 4 → 0,15 % / 0,21 % / 16 (el ascenso de E1 quedaría marcado hasta la muestra 18). La primera versión (15 y 3) se descartó por esa tasa de falsos picos | ✅ medido |
| R-89 | Ascenso de E1 con Hampel (`tst_datacleaner`) | 11 de 120 muestras marcadas, la última en la muestra 12 (con 3σ eran 10 y 9), con plataforma constante y con ruido; 0 valores cambiados. Las dos pruebas de pico pasan a una plataforma de 30 muestras: la ventana necesita 21 valores | ✅ DAT-01 |
| R-90 | Manifiesto y eventos (`tst_persistence`, `tst_acquisition_worker`) | `manifest.json` desde la apertura (`open`) y reescrito al cerrar (`closed`, con hora de fin y recuento por estado), nunca a medias (`QSaveFile`); un segundo cierre no lo cambia. Origen, operador y reglas del perfil en la sesión real. Eventos en orden, con reloj monótono no decreciente; cierre con motivo `reset` o `shutdown`; sin sesión abierta no se anota nada. Grabaciones sin manifiesto propio; una sesión nunca se sobrescribe | ✅ DAT-18 |
| R-91 | Reproceso determinista, TC-REG-02 (`tst_session_tools`) | Sesión grabada por la adquisición REAL (400 líneas con los seis estados de `raw.log`: ok, empty, incomplete, parse_error, ignored y overlong; con las cuatro marcas) reprocesada con las reglas de su manifiesto: `raw.log` y `samples.csv` **idénticos byte a byte**; también con las reglas de un perfil. Con otras reglas cambian solo las columnas de marcas (seq, tiempos y valores iguales). Una sesión sin manifiesto (Etapas 1 y 2) se reprocesa con las reglas por defecto, con aviso | ✅ criterio de la Etapa 3 en local; ⚠️ CI de GitHub y Linux sin ejecutar |
| R-92 | Compatibilidad con los formatos anteriores, TC-REG-03 | `raw_telemetry.csv` y `processed_telemetry.csv` (sin encabezado): 1.888 filas cada uno convertidas a v1 con **todos los valores idénticos bit a bit**, `t_rx_*` vacíos y hora de inicio tomada del GPS. `clean_session_*`: la nota de 3 decimales queda en el manifiesto | ✅ |
| R-93 | Ida y vuelta de precisión | 1.000 muestras con valores aleatorios (lat/lon `double`, resto `float`) → `samples.csv` → lector: idénticas bit a bit; también a través de la exportación de 17 columnas | ✅ DAT-02 |
| R-94 | Reloj de la reproducción (`tst_acquisition_worker`) | 1 s de datos dura 1,006–1,012 s a 1× y 102–116 ms a 10×, con los tiempos originales. La pausa detiene el reloj (al seguir no sale lo atrasado de golpe). Con control de flujo no sale el lote siguiente sin la confirmación de la interfaz | ✅ REN-06 |
| R-95 | 1 h de datos sin congelar la interfaz (`tst_acquisition_thread`) | 36.000 filas (1 h a 10 Hz) a «Máx», con una «interfaz» que gasta 100 µs por muestra: **3,9 s**, y ningún evento de la interfaz (enviado cada 5 ms desde otro hilo, como un clic) espera más de **15–16 ms**. Control, todo de golpe como antes: un evento espera **3,6 s**. La primera versión esperaba al temporizador tras cada confirmación (22 s para la misma hora); ahora el siguiente lote sale al confirmarse el anterior | ✅ criterio de REN-06 |
| R-96 | Reproducción en la ventana 2D real, offscreen (`tst_app_services`) | En modo archivo aparecen la velocidad («Máx» por defecto) y la pausa; las gráficas empiezan vacías y se llenan con las 1.888 filas; una muestra en vivo durante el archivo, y una del archivo ya en vivo, no se grafican | ✅ |
| R-97 | Eje de tiempo real, DAT-13 (`tst_dashboard_viewmodel`, golden master) | A 5 Hz la ventana de 5 s contiene 26 muestras (5 s); el tiempo nunca va hacia atrás. Las pruebas que fijaban el eje por número de muestra se invirtieron. Golden master regrabado a propósito: sus tramas pasan por `validateLine` con tiempos fijos a 5 Hz y solo cambian los valores de X, la ventana de 5 s y el punto bajo el cursor | ✅ |
| R-98 | Esquemas publicados y validador, DAT-14 (`test_session_schema.py`, 28) | Tres sesiones de referencia escritas por el código (en vivo con los seis estados, las cuatro marcas y los nueve eventos; su reproceso; una conversión) cumplen los cuatro esquemas; el SHA-256 de las reglas calculado en Python coincide con el de C++; el validador detecta 18 tipos de error; una sesión de la adquisición real tiene la misma forma que la referencia | ✅ DAT-14, DAT-18 |
| R-99 | Contrato v1 (`tst_telemetry_v1`, `test_contract_v1.py`) | Sin hora de recepción, `t_rx_utc` es `null` (antes, 1970-01-01). La referencia compartida con Python gana una línea, que cumple el esquema | ✅ DAT-16 |
| R-100 | Historial de muestras (`tst_acquisition_worker`) | Acotado a 10.000: con 10.500 muestras quedan las 10.000 últimas | ✅ DAT-19 |
| R-101 | `buho_data` por línea de órdenes | `reprocess` (mismo `samples.csv`), `convert`, `export`, `--rules` con la forma de un perfil; reglas mal formadas → código 1; orden desconocida o sin entrada → 2; una salida existente no se sobrescribe | ✅ |
| R-102 | Coste por muestra con las reglas nuevas | 11,9–13,1 µs (3 ejecuciones, en batería). Dentro del objetivo de 200 µs. No se compara con R-58 porque el estado del equipo no estaba controlado | ✅ REN-01 |
| R-103 | Sensibilidad: 19 mutaciones (Hampel sin 1,4826; inválidos en el historial; tasa sin diferencia circular; sin Δt mínimo; sin fix con el mínimo incluido; perfil ignorado; reproceso de líneas ignored; quality sin picos; manifiesto sin cerrar; cierre por salida como reset; velocidad ignorada; sin control de flujo; pausa sin detener el reloj; eje en décimas de segundo; vivo y archivo mezclados; modo archivo sin vaciar; `t_rx_utc` 1970; hora inventada al convertir; historial sin límite) | **21/21** detecciones (19 mutaciones; 2 detectadas por dos pruebas cada una) | ✅ |
| R-104 | Cobertura de líneas de `src/core` (mismo método que R-66) | **97,1 %** (879/905). `DataCleaner` 98,7 %, `QualityRules` 98,9 %, `Timeline` 100 %, `SamplePipeline` 85,7 % (6/7), el resto entre 95,2 % y 100 %. La compilación Debug con cobertura también pasa las 24 entradas | ✅ objetivo ≥ 80 % |
| R-105 | Clon limpio de `0e1dc1d` | Configura, compila en 108 s con 0 avisos, 24/24 entradas de `ctest`, 111/111 pruebas Python; el árbol queda sin cambios | ✅ |
| R-106 | Totales | C++: 299 casos en 22 suites (las 2 opcionales se omiten sin su variable) más 2 comprobaciones de arquitectura: 24 entradas de `ctest`. Python: 111 | ✅ |
| R-107 | Estabilidad: las 5 suites con hilos o temporización, 10 veces seguidas | **50/50**: `tst_acquisition_worker`, `tst_acquisition_thread`, `tst_app_services`, `tst_session_tools` y `tst_dashboard_snapshot`, 10 vueltas sin un fallo | ✅ |
| R-108 | Tiempo de cuadro de la ventana 2D a 50 Hz con el eje de tiempo (`BUHO_GUI_BENCH=1`) | 2 ejecuciones offscreen, **en batería**: 622–624 cuadros en 10 s; redibujado completo p50 4,7 ms, p95 6,2–6,3 ms, p99 6,8–7,4 ms; retraso del bucle de eventos p95 6,0 ms. Por debajo de 16 ms. No es comparable con R-81 (4,8–4,9 ms), medido conectado a la red | ✅ aproximación offscreen |

**Problemas encontrados durante la etapa y corregidos antes de cerrarla:**

- Al pasar `getVectorData()` a devolver una copia (DAT-19), dos pruebas guardaban una referencia a un elemento de esa copia temporal. Pasaban al ejecutarse solas y fallaban bajo `ctest`, con la memoria ya reutilizada. Se corrigieron para copiar el elemento.
- La regla `*.log` del `.gitignore` dejaba fuera del commit las bitácoras `raw.log` de referencia; y con `core.autocrlf` git las habría entregado con CRLF. Se añadieron una excepción y el atributo `-text`; el clon limpio (R-105) lo confirma.
- Al revisar el código nuevo: las filas reproducidas de un CSV sin secuencia llegaban con `seq` = 0, y el publicador del contrato v1, que abre sesión cuando la secuencia no avanza, anunciaba una sesión por muestra (defecto presente desde la Etapa 2; el esquema exige `seq` ≥ 1). Ahora llevan su número de fila (`f2ccea6`).
- La primera medida del bloqueo de la interfaz (un temporizador) no contaba el primer bloqueo y el despachador de Windows limita la espera de los temporizadores a unos 250 ms: el control salía en 0 ms. Se sustituyó por la espera de un evento enviado desde otro hilo (R-95).

**Pendiente de validación** (además de lo pendiente de la Etapa 2, §5):

- **Reglas con datos reales:** los valores por defecto (rangos, tasas, escala mínima de Hampel, 4 satélites) no se han contrastado con sesiones reales de vuelo ni de banco. Con el simulador, que genera valores aleatorios en cada trama, muchas muestras salen con `rate_exceeded`.
- **CI y Linux:** el reproceso determinista y el validador de esquemas corren en `ctest` y `pytest`. **Hecho después** (R-208): CI aprobada en Windows y Ubuntu.
- **Interfaz:** los controles de reproducción y el eje de tiempo de la vista 3D (OpenGL) no se han usado con una persona ni con pantalla; la vista 3D no se prueba offscreen.
- **Parquet:** no implementado (dependencia nueva, requiere autorización).
- **Identificador de sesión:** la sesión del contrato v1 (puerto 5010) y la de disco no compartían identificador. **Hecho después** (R-199).

## 7. Etapa 4 — modernización de interfaces (2026-12-01)

Commits `bb1a199` (sistema de diseño, avisos y centro de notificaciones) y `cb11682` (ventana principal por módulos), en la rama `feature/modernizacion` sin fusionar. Equipo de la auditoría, Windows 11, Qt 6.7.3 MinGW 11.2. Todas las pruebas de interfaz son **offscreen**: nadie ha usado todavía la ventana nueva en una pantalla real (ver «Pendiente de validación»).

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-109 | Contraste de los tokens (`tst_theme`), fórmula WCAG 2.x | Texto, texto atenuado y los tres niveles de estado ≥ 4,5:1 sobre los tres fondos de cada tema; cada familia de gráficas ≥ 3:1 sobre la superficie y sobre los fondos de aviso y crítico. Al medir, dos colores del Documento 8 no llegaban en el tema claro: verde `#1A7F37` (4,48:1 sobre `surface2`) y ámbar `#9A6700` (4,29:1). Se sustituyeron por `#197A35` y `#8F5F00` | ✅ UI-09 |
| R-110 | Hoja de estilo desde los tokens y fuentes en puntos (`tst_theme`) | La QSS de los dos temas sale de los tokens (ninguno queda sin resolver) y fija las fuentes en pt, ninguna menor que la de pie de figura; ningún archivo de `Source_Files` ni `Header_Files` usa `font-size` en px ni `setPixelSize`. El tema se aplica a toda la aplicación, avisa a las vistas y se guarda en `ui.theme` | ✅ UI-08 (código), UI-09 |
| R-111 | Estado sin depender del color (`tst_theme`, `tst_dashboard_snapshot`) | Cada nivel tiene icono y nombre (✔ Normal, ▲ Aviso, ✖ Crítico, ○ Sin dato). Las gráficas en alerta muestran una insignia con texto y ya no parpadean. Golden master regrabado a propósito: títulos de las tarjetas, insignia y franja de avisos | ✅ UI-06 |
| R-112 | Centro de notificaciones (`tst_theme`, `tst_main_shell`) | Los avisos repetidos se agrupan (×n); se reconocen uno a uno o todos; la franja muestra el más grave sin reconocer, con su acción sugerida, y se oculta sin pendientes. Llegan al centro: desconexión y reconexión del puerto serie, fallo de escritura, pérdida de señal, reproducción fallida, avisos de la configuración al arrancar y caída de un proceso supervisado | ✅ UI-02 (parcial: ver pendientes) |
| R-113 | Tabla de equivalencias del Documento 8 §5.6 (`tst_main_shell`, 14 filas) | Cada control anterior está en la barra de menús (2 clics) con su atajo: Grabar `Ctrl+R`, Reproducir sesión `Ctrl+O`, Recibir datos `F5`, Nueva sesión (con confirmación), módulos `Ctrl+1…7`, Configurar puerto serie, Salir `Ctrl+Q`, Pantalla completa `F11`. Los atajos no se repiten. A 1 clic: los 7 botones de la navegación, Grabar en la cabecera, la recepción en la barra de estado y el tema | ✅ criterio de la Etapa 4 (≤ 2 clics) |
| R-114 | Módulo Operación (`tst_main_shell`, `tst_app_services`) | La ventana 2D va dentro de la ventana principal, sin su barra superior; conserva la ventana de tiempo, los 4 servos de la trama (UI-05) y la pausa de cada gráfica con `Espacio`; «Pausar o seguir las gráficas» las pausa todas | ✅ |
| R-115 | Barra de estado y cabecera con datos reales (`tst_main_shell`, `tst_app_services`) | Puerto, baudios y estado del enlace («abierto», «reconectando»), frecuencia y edad de la última muestra, recepción, grabación con su tiempo, visores y clientes TCP. La cabecera cuenta los avisos sin reconocer y abre Diagnóstico. Cerrar la ventana o `Ctrl+Q` con una grabación en curso piden confirmación; «No» la mantiene | ✅ UI-10 |
| R-116 | Módulos nuevos (`tst_main_shell`) | **Sesiones:** lista la sesión grabada (tipo, estado cerrada, 2 muestras), la exporta al CSV de 17 columnas con aviso y la reproduce. **Configuración:** guarda solo lo que cambia con la validación del arranque, aplica tema y operador al momento, rechaza un umbral al revés y aplica el puerto serie sin reiniciar. **Diagnóstico:** líneas aceptadas y descartadas, procesos y avisos. **Visores:** muestra el motivo si un visor no arranca y el estado del supervisor | ✅ |
| R-117 | Horizonte artificial nativo, COD-02 / ADR-0012 (`tst_main_shell`) | Convención comprobada: con roll 30° el horizonte sube por la derecha y con pitch 10° baja 10° en pantalla. Muestra roll, pitch y yaw con un decimal o «—» sin dato, y no mezcla datos en vivo con los de un archivo | ✅ COD-02 (parcial) |
| R-118 | Tamaño mínimo de la ventana principal (`tst_main_shell`, con las fuentes del sistema) | Con todos los módulos abiertos: **1058×664** lógicos, dentro de 1280×720 (una pantalla 1920×1080 al 150 %). Sin `QT_QPA_FONTDIR`, offscreen mide con una fuente de reserva mucho más ancha (1690×644); por eso la prueba se omite, con aviso, si no encuentra las fuentes | ⚠️ aproximación offscreen |
| R-119 | Sensibilidad: 16 mutaciones (verde del Documento 8 en el tema claro; avisos sin agrupar; franja que no se oculta; Grabar sin atajo; cerrar sin confirmar; calibraciones sin su opción; horizonte que gira con el avión; horizonte que sube con el morro; actitud que mezcla vivo y archivo; exportar sin avisar; Configuración que da por guardado lo rechazado; nueva sesión sin confirmar; reproducción fallida sin aviso; tema sin guardar; barra de estado sin la reconexión; lanzador que oculta el error) | **16/16** detectadas | ✅ |
| R-120 | Clon limpio de `cb11682` | Configura y compila con 0 avisos en 216 s (a la vez que las mutaciones: no es comparable con los 108 s de R-105); 26/26 entradas de `ctest`; el árbol queda sin cambios. Las pruebas Python no se ejecutaron en el clon (sí en el árbol de trabajo: 111/111) | ✅ |
| R-121 | Totales | C++: 340 casos en 24 suites (las 2 opcionales se omiten sin su variable) más 2 comprobaciones de arquitectura: 26 entradas de `ctest`. Python: 111 | ✅ |
| R-122 | Estabilidad: `tst_main_shell`, `tst_app_services`, `tst_theme` y `tst_dashboard_snapshot`, 10 veces seguidas | **40/40**: 10 vueltas de cada suite sin un fallo | ✅ |

**Problemas encontrados durante la etapa y corregidos antes de cerrarla:**

- En el tema claro, el verde y el ámbar del Documento 8 no llegaban a 4,5:1 sobre `surface2` (R-109). La prueba se escribió antes de cambiar los colores.
- La franja de avisos aparecía en el golden master como una tarjeta vacía; se excluye del volcado de tarjetas y se vuelca aparte como «aviso».
- La ventana principal tenía dos botones con el mismo nombre accesible («Grabación»): el de la cabecera y el segmento de la barra de estado. Un lector de pantalla no los distinguía; el segmento pasa a «Estado de la grabación».
- En la mutación E4-M10 (exportar sin avisar), la prueba no fallaba con un mensaje: terminaba de golpe al leer el último aviso de una lista vacía. Ahora comprueba antes que la lista no está vacía, y la mutación sale como fallo normal.
- Primera medida del tamaño mínimo: 1690×644 por la fuente de reserva de la plataforma offscreen. Con las fuentes del sistema, 1058×664 (R-118).

**Pendiente de validación:**

- **Operadores:** el riesgo de la etapa (aceptación) sigue abierto. Falta la prueba de tareas con el equipo y la sesión guiada de GUI. Por eso la ventana principal sigue siendo opcional (`ui.shell`, por defecto `false`).
- **Escalado real a 150 % y 200 %:** solo se ha medido el tamaño lógico offscreen (R-118). Falta verlo en pantallas reales con esos factores. **Hecho después** (R-200): completo al 150 %; al 200 % en 1920×1080 se recorta.
- **Trayectoria ENU** (Documento 8 §5.3): no implementada; la vista 3D sigue con longitud, tiempo y latitud. Es la capa 3 que quedó de la Etapa 3. **Hecho después** (2026-12-06): Este y Norte en metros con la misma escala; la vertical sigue siendo el tiempo, como pidió el equipo (R-184).
- **Cámaras como módulo propio:** siguen dentro de Trayectoria, con el modo foco y el PiP de antes.
- **Modelo 3D de actitud dentro de la aplicación:** Qt Quick 3D no está instalado y su descarga necesita autorización. El modelo `.stl` sigue en el visor FRECCIA_XAE, que se inicia desde el módulo Visores. **Hecho después**: el equipo decidió (2026-12-05) que el modelo 3D va en el visor, junto al mapa 3D (R-172); ya no hace falta Qt Quick 3D para esto.
- **Mapa dentro de la aplicación:** sigue en su ventana (fase pendiente de ADR-0005); se inicia y se detiene desde el módulo Visores. **Hecho después**: decisión del equipo (2026-12-05), el mapa 3D va en la ventana del visor, en 2/3, con el ángulo de ataque (R-172).
- **Docks y segundo monitor:** no implementados.
- **i18n (UI-11):** los textos están en español, pero no pasan por `tr()` (1 llamada en `Source_Files`) ni hay archivos `.ts`. **Después:** los botones y diálogos de Qt salen en español con su traducción (R-178); `tr()` y archivos `.ts` siguen sin hacer, y no hacen falta mientras la interfaz sea solo en español.
- **UI-02:** los avisos del visor y del mapa se procesan en la aplicación (R-205). Falta verificar la presentación de los avisos con operadores.
- **Calibraciones:** ocultas tras `ui.showCalibration` hasta que exista el protocolo de comandos hacia el firmware.
- La vista 3D (OpenGL) y el video no se prueban offscreen.

## 8. Etapa 5 — optimización (2026-12-02)

Commits `d41ac2d` (optimizaciones y mediciones), en la rama `feature/modernizacion` sin fusionar. Equipo de la auditoría (Intel Core i7-1185G7, 32 GB), Windows 11, Qt 6.7.3 MinGW 11.2, **conectado a la red**. Todas las mediciones de interfaz son **offscreen** (render por software, sin GPU ni sincronización vertical) y con las fuentes del sistema (`QT_QPA_FONTDIR`). La línea base es el código de `2b48e9d` (Etapa 4) con las mismas pruebas, medido en el mismo equipo y el mismo día. Ninguna cifra es una estimación.

**Ventana 2D (REN-02).** Datos sintéticos a 50 Hz que se meten en la ventana 2D (1280×720) tan rápido como los procesa. A los 1, 10, 30, 60 y 120 minutos de datos se mide cuánto tarda en procesar 1 s de telemetría (50 muestras), el redibujado completo (`grab()`) y la memoria privada del proceso. La línea base se cortó por tiempo (600 s de medición) antes de llegar a los 30 minutos.

| Datos en la ventana | Antes: 1 s de datos (p50) | Antes: redibujado p50 | Antes: memoria | Después: un refresco (p50) | Después: redibujado p50 | Después: memoria |
|---|---|---|---|---|---|---|
| 1 min, ventana «Máx» | 315–388 ms | 33–39 ms | +17–18 MB | 11,6 ms | 10,5 ms | +7 MB |
| 10 min, «Máx» | 608–656 ms | 58–63 ms | +95–98 MB | 8,6 ms | 22,0 ms (p95 46,5) | +11 MB |
| 14,4 min, «Máx» | corte por tiempo | — | +140 MB | — | — | — |
| 30 min, «Máx» | no se alcanzó | — | — | 9,7 ms | 12,8 ms | +18 MB |
| 60 min, «Máx» | no se alcanzó | — | — | 11,1 ms | 16,3 ms | +19 MB |
| 120 min, «Máx» | no se alcanzó | — | — | 8,0 ms | 11,2 ms | +20 MB |
| 1 min, ventana 60 s | 346 ms | 19 ms | +14 MB | 10,0 ms | 8,0 ms | +3 MB |
| 10 min, 60 s | 762 ms | 57 ms | +89 MB | 11,9 ms | 8,1 ms | +8 MB |
| 15,7 min, 60 s | corte por tiempo | — | +142 MB | — | — | — |
| 120 min, 60 s | no se alcanzó | — | — | 9,9 ms | 7,5 ms | +16 MB |

Antes, cada muestra pasaba por las 10 gráficas y procesar 1 s de datos costaba entre 0,3 s (1 min de sesión) y 0,76 s (10 min): a ese ritmo, la interfaz no habría seguido una sesión de 50 Hz mucho más allá del cuarto de hora. Ahora un refresco de las 10 gráficas cuesta 8–12 ms sin importar la duración, y la memoria se estabiliza en unos +20 MB.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-123 | Búfer de las gráficas (`tst_view_buffers`, 14 casos) | Memoria acotada (recientes + 2 por cubeta; lo más antiguo se descarta con aviso); lo resumido son muestras reales (mínimo y máximo exactos de cada segundo, un pico de hace 400 s sigue); la reducción da como mucho el máximo de puntos, en orden, dentro del intervalo, con los picos y el último punto; el tiempo no retrocede; el cursor busca en todo el historial. Con 2 h a 50 Hz: 77.314 puntos guardados de 360.000 y **0,14 ms** por gráfica para reducir a 2.000 puntos (0,59 ms antes de usar el resumen por segundo para la ventana «Máx») | ✅ REN-02 |
| R-124 | Coste según la duración (`tst_gui_frametime`, opcional) | Tabla de arriba: el refresco y la memoria no crecen entre 1 y 120 minutos de datos. El redibujado tiene ruido (una medida de 46,5 ms de p95 a los 10 min en «Máx») | ✅ REN-02 |
| R-125 | Tiempo de cuadro a 50 Hz (`tst_gui_frametime`, 10 s, redibujado completo cada 16 ms) | Antes: p50 5,6 ms, p95 6,6–6,8 ms; 406–416 cuadros; retraso del bucle p95 17 ms. Después: p50 6,0 ms, p95 7,3–8,6 ms; 506–516 cuadros; retraso del bucle p95 16 ms. Igual de rápido y con el bucle algo más libre (más cuadros en 10 s). La primera ejecución de cada versión dio cifras peores (antes 11,2 / 15,5 ms; después 16,6 / 33,0 ms) que no se repitieron: se toman las ejecuciones emparejadas | ✅ RAS-02 (aproximación offscreen) |
| R-126 | Latencia de extremo a extremo (serie → gráfica dibujada, 50 Hz) | Antes: p50 36 ms, p95 53 ms (cada muestra se dibujaba al llegar, con el coste de la tabla). Después: **p50 53 ms, p95 77–82 ms**, máx. 99–101 ms. De serie al hilo de la interfaz: p50 15–16 ms, p95 27–28 ms. Periodo de refresco elegido midiendo: 50 ms (20 Hz, el plan proponía 10–20 Hz) daba p95 ≈ 116 ms, fuera del objetivo; 33 ms, 88–99 ms; **25 ms (40 Hz como máximo)**, 77–82 ms. El refresco se hace al llegar la muestra si ya pasó el periodo (flanco de subida); con un temporizador puro la latencia era mayor | ✅ objetivo < 100 ms; ⚠️ más que antes, a cambio de que el coste no crezca |
| R-127 | Soak en tiempo real (`tst_gui_frametime`, `BUHO_SOAK_MINUTES=120`): adquisición real en su hilo, doble del puerto serie a 50 Hz | 120 min a 50 Hz en tiempo real: 370.069 tramas enviadas y graficadas, **0 perdidas**. Memoria privada +11,8 MB a los 10 min, +18,7 a los 30, +20,3 a los 60 y **+21,9 MB a los 120**: +1,6 MB en la segunda hora (el búfer reciente se llena a los ~22 min; después solo crece el resumen por segundo, una cubeta de 40 B por segundo y gráfica). CPU del proceso: mediana 33,3 % de un núcleo; media 36,8 % en los minutos 2–10 y 32,9 % en los 111–120 (no crece). Redibujado p95: mediana 8,6 ms; retraso del bucle p95: mediana 6 ms. **Episodios** en los minutos 4–40 y 52–54: CPU de hasta 89 %, redibujado p50 de hasta 20 ms (6–7 ms el resto) y retraso del bucle de hasta 2,9 s (minuto 14). Del minuto 55 al 120, estable: CPU 31,5–44,3 %, redibujado p50 6,6–9,0 ms, retraso p95 5–9 ms. El redibujado es el mismo trabajo cada minuto y en los episodios tarda 2,5 veces más: apunta a que el equipo iba más lento (frecuencia o carga externa), pero el registro de Windows no muestra eventos de energía, térmicos ni de análisis en esas horas, así que **la causa no está comprobada** | ✅ memoria y muestras; ⚠️ episodios sin explicar |
| R-128 | Trayectoria 3D (`tst_view_buffers`) | Estela con las dos últimas muestras; el resto, en orden; con 100.000 muestras y capacidad 64 guarda entre 33 y 64 puntos repartidos de forma uniforme (uno de cada `stride`, potencia de dos) con 12 recargas completas como mucho. La vista 3D añade solo lo nuevo y refresca a 10 Hz. **La vista 3D (OpenGL) no se mide offscreen** | ✅ REN-03 en la lógica; ⚠️ coste de dibujo sin medir |
| R-129 | Buzón de video (`tst_video_mailbox`) | «El último frame gana»: un aviso por frame pendiente y los reemplazados se cuentan. 4 cámaras a 30 fps con la interfaz bloqueada 5 s: **+4 MB** con el buzón (600 frames, 596 descartados); **+396 MB** con una señal encolada por frame, como antes (control en la misma prueba) | ✅ REN-05 (memoria acotada) |
| R-130 | 4 cámaras reales (`tst_video_mailbox`, `BUHO_VIDEO_BENCH=1`): 4 ffmpeg 8.1.1 emiten `testsrc` 640×360 a 30 fps (H.264, MPEG-TS por UDP) y los recibe el `VideoSubsystem` de la aplicación | 20 s con la interfaz libre: **29,9–30,1 fps mostrados** por cámara; recibidos 34,4–35,8 fps; 85–118 descartados por cámara (4–6 por segundo). Con la interfaz bloqueada 5 s: +6 MB. Los descartes con la interfaz libre son frames que llegan en el mismo lote del receptor ffmpeg (recibe más de los 30 fps de la fuente); el objetivo «descartes = 0 con la interfaz libre» del Documento 9 §7 **no se cumple tal cual**. Se muestra la frecuencia de la fuente. Falta comprobar con las cámaras reales si esos frames sobrantes son duplicados del filtro `fps=30` | ⚠️ |
| R-131 | Mapa Cesium (`test_cesium_render.py`): el `script.js` real en Node con un Cesium simulado | El visor se crea con `requestRenderMode` y `maximumRenderTimeChange` infinito; cada dato pide un dibujo; con 2.000 s de datos a 1 Hz se guardan como mucho ~1.100 muestras (estela de 900 s y limpieza cada 200), no 2.000. **No mide la CPU ni la GPU del navegador** | ✅ REN-07 en la lógica; ⚠️ CPU en reposo sin medir |
| R-132 | Sensibilidad: 18 mutaciones (columna sin mínimo y máximo; cubeta sin extremos; recientes y resumen sin límite; sin el último punto; reducción sin máximo; tiempo hacia atrás; trayectoria sin compactar o sin doblar el paso; buzón que avisa siempre, que se queda con el primero o que no cuenta descartes; gráfica que no sigue los datos; etiquetas sin refrescar; cursor sin historial; Cesium sin pedir dibujo, sin limpiar o dibujando sin parar) | **18/18** detectadas. El cableado del buzón dentro de `VideoSubsystem` solo lo ejerce la medición opcional con ffmpeg (R-130), no una prueba de la suite | ✅ |
| R-133 | Clon limpio de `d41ac2d` | Configura y compila con 0 avisos en 129 s (a la vez que las mutaciones: no es comparable con R-105); 28/28 entradas de `ctest` y 113/113 pruebas Python; el árbol queda sin cambios | ✅ |
| R-134 | Totales | C++: 359 casos en 26 suites (las opcionales se omiten sin su variable) más 2 comprobaciones de arquitectura: 28 entradas de `ctest`. Python: 113 | ✅ |
| R-135 | Estabilidad: `tst_view_buffers`, `tst_video_mailbox`, `tst_app_services`, `tst_dashboard_snapshot` y `tst_main_shell`, 10 veces seguidas | **50/50**: 10 vueltas de cada suite sin un fallo | ✅ |

**Problemas encontrados durante la etapa y corregidos antes de cerrarla:**

- La primera medición de la línea base se cortó a los 300 s: es el límite por función de QtTest («Received a fatal error»), no un fallo del código. Las mediciones largas usan `QTEST_FUNCTION_TIMEOUT`.
- Con el refresco a 20 Hz con temporizador, la latencia p95 era de 116 ms, por encima del objetivo. Se midió con 33 y 25 ms y con un temporizador de precisión (no cambiaba nada: no era la resolución de 15,6 ms de Windows) y se eligió refrescar con flanco de subida cada 25 ms como mínimo (R-126).
- Una versión de la medición del coste por duración no incluía el refresco (quedaba para el temporizador, fuera de la medida) y daba 1 ms por segundo de datos. Se añadió la medida explícita de un refresco. Con ella se vio que reducir la ventana «Máx» crecía con la duración (7,6 → 13 ms) y se añadió el resumen por segundo de toda la sesión (R-123).

**Pendiente de validación** (además de lo pendiente de etapas anteriores):

- **Equipo real con pantalla y GPU:** todas las cifras de interfaz son offscreen. RAS-02 (p95 < 16 ms con 50 Hz y 4×30 fps a la vez) no se ha medido con las cámaras dibujándose: el video OpenGL no funciona offscreen.
- **Vista 3D y video dibujados:** coste de la trayectoria 3D y de la subida de texturas (ahora solo con frame nuevo) sin medir.
- **Mapa Cesium:** CPU y GPU en reposo y a 10 Hz con el mapa abierto 30 min (Documento 9 §7), sin medir.
- **ADR-0011:** libav compila y pasa la prueba de video sintético (R-206). El renderizador usa shaders de Qt (R-214). Falta comparar con Qt Multimedia y medir el costo de presentación con las cámaras reales.
- **REN-09** (tamaño del paquete) pasa a la Etapa 6 (distribución), donde se valida en un equipo limpio.
- La CI de GitHub no se ha ejecutado (no se ha publicado la rama). **Hecho después** (R-169).

## 9. Etapa 6 — distribución (2026-12-02)

Commits `0477e32` (paquetes, autodiagnóstico y Docker), `625d594` (longitud de ruta y verificación de instalación) y `9190b7b` (semilla de hash de PyInstaller), en la rama `feature/modernizacion` sin fusionar. Mismo equipo (Windows 11, Qt 6.7.3 MinGW 11.2, CMake 3.30.5), con Inno Setup 6.7.3 instalado para la etapa (winget, por usuario) y Python 3.13.14. Decisiones del usuario: instalar Inno Setup; Docker solo como archivos validados, sin descargar imágenes; descargas de PyPI en una carpeta aislada para los visores; la licencia (ADR-0010) sigue pendiente, así que **los paquetes son internos y no se publican**.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-136 | Despliegue con `windeployqt` (REN-09) | Por defecto: 35 archivos, 70 MB. Con lo que la aplicación usa (plataforma, estilo y solo el lector GIF; sin PDF, SVG, el resto de formatos, TLS ni el compilador de D3D) y sin OpenGL por software: 26 archivos, 36 MB. En el paquete, con OpenGL por software (respaldo para equipos sin controlador; opción `BUHO_DEPLOY_OPENGL_SW`): **18 archivos, 53,5 MB**. El código C++ no usa TLS (las coincidencias de `https` son del JavaScript de Cesium) | ✅ REN-09 |
| R-137 | Paquetes con CPack (`tools/package_windows.ps1 -WithViewer`) | Instalador Inno Setup de **164 MB** y ZIP de **237 MB**, con el visor congelado (1.973 archivos, 567 MB sin comprimir), los textos de licencia de Qt, GCC y winpthreads, `THIRD_PARTY_NOTICES.md` y el SBOM CycloneDX (2.029 componentes: 33 bibliotecas con su licencia y cada archivo con su SHA-256). `SHA256SUMS.txt` junto a los paquetes. 361–402 s desde un clon limpio (4 ejecuciones), con las ruedas ya descargadas | ✅ BLD-01 |
| R-138 | Reproducibilidad: dos clones limpios del mismo commit en rutas distintas (`out/ra`, `out/rbb`), empaquetados por separado | Con el commit `9190b7b`: los dos **ZIP son idénticos bit a bit** (SHA-256 `5b09c84f…`), con sus 1.997 archivos y fechas iguales, `GUI_FRECCIA.exe` y `buho_data.exe` incluidos. Los **instaladores Inno Setup difieren** (`3fc1bc7e…` y `e2f05b2c…`): su contenido sale de la misma carpeta, idéntica, pero Inno Setup guarda metadatos propios de cada compilación. Con el commit anterior solo difería el orden de las entradas de `base_library.zip` del visor (y el SBOM que lo lista): se corrigió con `PYTHONHASHSEED=0` | ✅ ZIP; ⚠️ instalador |
| R-139 | Rutas del equipo de compilación en los binarios (TC-SEC-07) | Compilación de desarrollo: la ruta del árbol de fuentes aparece 2 veces en `GUI_FRECCIA.exe` (UTF-16, `BUHO_SOURCE_DIR`). Paquete: **0** en `GUI_FRECCIA.exe` y `buho_data.exe` (`BUHO_EMBED_SOURCE_DIR=OFF`, `-ffile-prefix-map`) | ✅ |
| R-140 | Instalación limpia (`packaging/windows/verify_install.ps1`, TC-DIST-02 parcial y TC-DIST-05) | Instalación silenciosa **por usuario, sin elevación**, en 34 s: 1.999 archivos, 626 MB, entrada de desinstalación en HKCU. Los 1.996 archivos del SBOM coinciden con su SHA-256 (los 2 restantes son el desinstalador de Inno Setup). `GUI_FRECCIA --self-test` con PATH = System32: correcto (plataforma `windows`, estilo `windows11`, GIF y PNG, recursos, carpeta de datos escribible, OpenGL 4.6 de Intel Iris Xe, 11 puertos serie, visor encontrado; **ffmpeg no encontrado**, como se espera: no va en el paquete). El visor congelado sigue en marcha a los 10 s (offscreen). Desinstalación silenciosa: carpeta, entrada del registro y menú Inicio eliminados, 0 procesos, datos del usuario conservados | ✅ con la salvedad de abajo |
| R-141 | Autodiagnóstico (`tst_deployment_check`, `app_self_test`) | Pasa en el árbol de compilación (offscreen: OpenGL como aviso); un fallo imprescindible hace fallar el resultado y un aviso no; el informe se escribe con `QSaveFile` | ✅ |
| R-142 | Bloqueos con hashes (DEP-02, SEG-08) | `Source_Py/requirements.lock.txt` (20 paquetes, con PyInstaller 6.22.3) y `Source_Files/PyWindow/requirements.lock.txt` (16; `proxy-tools` solo existe como código fuente y necesita setuptools para compilarse) se instalan con `--require-hashes` sin acceso a PyPI. `deployment/docker/map-web/requirements.lock.txt` (8, ruedas Linux) | ✅ para los visores; ⏳ `tools/` y `tests/python` sin bloqueo |
| R-143 | Visor congelado (PyInstaller onedir) | Antes de aislarlo incluía scipy, matplotlib y PIL tomados de los paquetes del usuario (684 MB): con `PYTHONNOUSERSITE` y `python -s`, solo lo bloqueado (571 MB). Se corrigió la ruta del logo en el visor congelado (`"Map / assets"`, que nunca existía). Arranca con PATH = System32 | ✅ |
| R-144 | Docker (DKR-01): `deployment/docker/compose.yaml` con TileServer-GL y el backend del mapa (waitress) | `docker compose config`: con la plantilla `.env.example` resuelve; sin `.env` falla con el mensaje de la variable que falta (imágenes fijadas por digest obligatorias). `serve.py` en la estructura del contenedor responde `/` con la URL de TileServer, sirve `Cesium.js` (200) y redirige las teselas (302). **Contenedores no arrancados ni imágenes descargadas** (decisión del usuario) | ⚠️ TC-DIST-09 pendiente |
| R-145 | Pruebas de las herramientas (`test_packaging_tools.py`, 6) | Bloqueo: una línea por descarga con su hash; rechaza dos versiones y archivos desconocidos. SBOM: licencias de Qt (Charts y Data Visualization GPL, no LGPL), MIT de winpthreads, paquetes Python con purl, hash de cada archivo, sin incluirse a sí mismo, determinista y fechado solo con `SOURCE_DATE_EPOCH`. Preset `win-package` reproducible y sin rutas | ✅ |
| R-146 | Totales | C++: 362 casos en 27 suites más 2 comprobaciones de arquitectura y el autodiagnóstico del ejecutable: 30 entradas de `ctest`. Python: 119 | ✅ |

**Problemas encontrados durante la etapa y corregidos antes de cerrarla:**

- CPack instalaba por componentes en carpetas separadas y `windeployqt` no encontraba el ejecutable: se quitaron los componentes (paquete único).
- Inno Setup no abre rutas de 260 caracteres o más: con el visor, la ruta más larga es la raíz del repositorio + 204 caracteres. Clonado en una carpeta profunda, el empaquetado fallaba. `package_windows.ps1` lo comprueba antes y lo explica; la raíz no puede pasar de ~55 caracteres (este repositorio: 42).
- PyInstaller tomaba paquetes del usuario que no están en el bloqueo (R-143).
- Dos paquetes del mismo commit solo diferían en el orden de las entradas de `base_library.zip` (y en el SBOM que lo lista): `PYTHONHASHSEED=0` (R-138).

**Pendiente de validación:**

- **Equipo limpio de verdad (TC-DIST-02):** Windows Sandbox necesita activarse con elevación y no se usó; la prueba aísla el PATH, pero Qt, Python y FFmpeg siguen instalados en el equipo. **Hecho después** (R-167): correcto en Windows Sandbox, sin Qt, Python ni FFmpeg.
- **Uso real del paquete instalado:** el autodiagnóstico no abre ventanas; abrir la interfaz instalada y adquirir con el simulador (TC-DIST-03), cierre forzado (TC-DIST-04), reinstalación y actualización (TC-DIST-06) no se probaron. **Después:** la interfaz instalada se abrió con un usuario normal en Windows Sandbox (R-171) y el paquete completo (aplicación, visor y servidor del mapa) en este equipo (R-172); cierre forzado (R-177) y actualización desde 0.6.0 y reinstalación (R-176) hechos después; adquirir con el simulador, **Hecho después** (R-196).
- **Docker:** `docker compose up` con las imágenes fijadas por digest (TC-DIST-09); el *healthcheck* de TileServer-GL supone `wget` y `/health` en la imagen. Los servicios sim, bridge, tiles-job y builder del Documento 14 quedan sin crear. **Después:** arrancado con las imágenes fijadas y el *healthcheck* corregido (R-164); siguen sin crear sim, bridge, tiles-job y builder.
- **Auditoría de dependencias (TC-DIST-10):** `pip-audit` y `trivy` no se ejecutaron (requieren descargas no autorizadas). **Hecho después** (pip-audit R-161, trivy R-165).
- **Licencia (ADR-0010):** bloquea publicar. El workflow `release-windows` sube los paquetes como artefactos y no crea un release; no se ha ejecutado (la rama no se ha publicado). **Hecho después**: licencia decidida (R-162); lo que falta está en §12.
- **Firma Authenticode:** sin certificado; el instalador mostrará la advertencia de SmartScreen. **Después:** firma opcional en el script de paquetes (R-166); falta el certificado. Sin firma no es solo un aviso: Smart App Control bloquea el instalador (R-171).
- **Numeración de versiones:** 0.6.0 es preliminar. **Hecho después**: 2.0.0 (R-162).
- **ffmpeg y mapas vectoriales:** el video CLI requiere ffmpeg y los mapas vectoriales requieren TileServer-GL. El paquete con visor incorpora el servidor para MBTiles raster (R-204).

## 10. Etapa 7 — documentación (2026-12-02)

Rama `feature/modernizacion` sin fusionar. Criterio de la etapa: «revisión cruzada código↔documentos sin discrepancias; diagramas TO-BE pasan a AS-IS». Estado de cada documento previsto en el [Documento 16 §2.1](../11-Roadmap/Documentation_Plan.md#21-estado-tras-la-etapa-7-2026-12-02).

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-147 | Revisión cruzada automática (`tools/check_docs.py`): enlaces y anclas, rutas citadas, claves de configuración, variables de entorno, presets y pruebas, en todos los Markdown del repositorio | **0 discrepancias** en los documentos vigentes. 38 referencias históricas en los documentos de la auditoría (AS-IS de `develop @ 5b9843f`), la mayoría a archivos que conserva la etiqueta `archive/legacy-2026-11` (lista guardada en `docs/01-Audit/evidence/archived_paths.txt` para la CI, donde la etiqueta no existe) | ✅ |
| R-148 | Documentos generados desde el código, con `--check` en `test_docs.py` | [Configuración](../08-Deployment/Configuration.md) (esquema, valores por defecto y variables de `AppConfig.cpp`), [Sistema de diseño](../07-UX-UI/Design_System.md) (tokens y contraste WCAG calculado de `Theme.cpp`), inventario de clases del [SDD](../02-Architecture/SDD.md) y [deuda técnica](../11-Roadmap/Technical_Debt.md) (registro de hallazgos y pendientes de este documento): los cuatro al día | ✅ |
| R-149 | Avisos de la aplicación frente a la guía de [solución de problemas](../10-Maintenance/Troubleshooting.md) | Los 7 orígenes que publica el código (Puerto serie, Telemetría, Almacenamiento, Reproducción, Exportación, Configuración, Proceso externo) tienen su apartado | ✅ |
| R-150 | Clases documentadas con su responsabilidad | 56 de 56 clases y estructuras de primer nivel; antes de la etapa, 16 no tenían comentario en el código | ✅ |
| R-151 | Totales | C++: 30/30 entradas de `ctest` (sin cambios de comportamiento en la etapa). Python: 125 (6 nuevas de documentación) | ✅ |

**Problemas encontrados al revisar documentos contra el código, corregidos en la etapa:**

- El esquema de configuración no mencionaba `viewers/FRECCIA_XAE` (Etapa 6) como lugar de búsqueda del visor.
- `README_MAPA.md` decía que Node.js y TileServer-GL se instalan solos (el mapa solo los busca) y que funciona en Docker, compilado a .exe y en Linux y Mac, sin comprobar (DOC-02).
- El README principal decía que la aplicación «limpia» los datos: los marca sin corregirlos (ADR-0004).
- Al escribir el manual de usuario contra el código: para volver a los datos en vivo tras una reproducción hay que pulsar «Reiniciar» o «Nueva sesión…», no «Recibir datos»; el mapa offline se reinicia 2 veces, no 3 como el visor.
- La primera versión del comprobador dio 33 discrepancias; casi todas eran rutas relativas o abreviadas que él no resolvía. Las reales están en la lista anterior.

**Pendiente de validación:**

- **Manual de usuario con operadores:** nadie del equipo lo ha seguido con la aplicación instalada.
- **Exactitud de la prosa:** la comprobación automática cubre referencias, no afirmaciones; el SAD, el SDD y los manuales se revisaron leyendo el código.
- **Seguridad:** `Threat_Model` y `Permissions_Matrix` sin crear. **Hecho después**: [Threat_Model](../06-Security/Threat_Model.md) y [Permissions_Matrix](../06-Security/Permissions_Matrix.md) (R-174).
- **Versionado:** la política depende de la decisión de numeración. **Hecho después**: numeración 2.0.0 (R-162) y política en [Development §8](../10-Maintenance/Development.md#8-versiones) (R-174).

## 11. Pendientes atacados tras la Etapa 7 (2026-12-03)

Commits `f69889e` (video.bind), `d360fcd` (ejecutables), `e14b187` (backend de video), `972e93f` (sesiones interrumpidas), `15f49dc` y `08f2d64` (registros), `5b1116a` (visores), en la rama `feature/modernizacion` sin fusionar. Se atacaron los pendientes que se pueden resolver y comprobar en el código; los que dependen del equipo (licencia, operadores, hardware, versiones, publicar la rama) o de permisos no concedidos (Windows Sandbox, imágenes Docker, `pip-audit`) siguen en la [deuda técnica](../11-Roadmap/Technical_Debt.md).

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-152 | Dirección de escucha del video (SEG-03), medida con `Get-NetUDPEndpoint` sobre ffmpeg con la línea de órdenes de la aplicación | El modo que se compila escuchaba **solo en 127.0.0.1** (desde `a8146f7`, anterior a la auditoría), no en todas las interfaces como suponía SEG-03; el modo biblioteca usaba `0.0.0.0` fijo. Con `localaddr`: 127.0.0.1 → 127.0.0.1, 0.0.0.0 → 0.0.0.0; una dirección ajena hace fallar a ffmpeg (`bind failed`). Nueva clave `video.bind` (127.0.0.1 por defecto, el comportamiento de siempre). Las 4 cámaras reales siguen a 30,0–30,3 fps mostrados con la URL nueva | ✅ SEG-03; ⚠️ falta confirmar con el equipo si las cámaras reales emiten desde otro equipo |
| R-153 | Búsqueda de ejecutables (SEG-06): `tst_video_mailbox`, `test_map_launch_security.py` (5) | ffmpeg: la ruta configurada y el que va junto a la aplicación ganan al del `PATH`. TileServer-GL: `TILESERVER_GL_BIN`, la carpeta npm del usuario antes que el `PATH`, un `.ps1` del `PATH` no se ejecuta con `-ExecutionPolicy Bypass`, y `npx --no` no descarga nada | ✅ SEG-06 |
| R-154 | Backend de video (BLD-02) | `BUHO_VIDEO_BACKEND=AUTO` resuelve CLI en este equipo (sin bibliotecas de FFmpeg); `LIB` falla al configurar diciendo qué falta (las cuatro bibliotecas y la cabecera); un valor inválido también falla. El preset de paquetes fija `CLI` | ✅ BLD-02 |
| R-155 | Sesiones interrumpidas (TC-DIST-08): `tst_session_tools`, `tst_main_shell` | Con el manifiesto en `open` y el final de `raw.log` cortado, como tras un cierre forzado: la sesión aparece como pendiente, `recover` crea `<sesión>_recuperada` cerrada y con sus muestras, la original queda idéntica byte a byte y deja de estar pendiente; no sobrescribe una copia existente. En el módulo Sesiones, la sesión en curso es «● en curso» (antes contaba como interrumpida) y «Recuperar» funciona con su aviso. Al arrancar, aviso «Sesiones» | ✅ TC-DIST-08 |
| R-156 | Registros (TC-DIST-07): `tst_logging`, `tst_process_supervisor` | La aplicación escribe `logs/buho.log` (antes sus mensajes no quedaban en ningún sitio) con hora UTC y nivel, sin cortar el manejador anterior; rota en marcha; los registros de los visores rotan antes de cada arranque; se guardan 5 de 10 MB. Arrancando la aplicación sin pantalla: primera línea «BUHO_CURRU 0.6.0 iniciada; datos en …» | ✅ TC-DIST-07 (sin rotación real de 10 MB en uso) |
| R-157 | Visor congelado (DAT-12, ARQ-04, UI-05) | Lanzado desde otra carpeta con PATH mínimo: los dos CSV (80 líneas en 10 s) en la carpeta de datos del usuario y ninguno dentro del visor; ya no falta el logo. El modelo STL se busca también junto al programa y va en el paquete (`test_viewer_resources.py`, 4). «Actitud» en lugar de «Ángulo de ataque» en el visor PyWindow | ✅ DAT-12, UI-05; ⚠️ la carga del STL no se ve sin pantalla |
| R-158 | Mapa sin teselas (COM-11): `test_cesium_render.py` | Con el proveedor de teselas fallando, la página muestra un aviso (`role="alert"`) con la dirección de TileServer-GL y qué comprobar, una sola vez aunque fallen muchas teselas, y pide un dibujo | ✅ COM-11 en la lógica; ⚠️ sin abrir el mapa en un navegador |
| R-159 | Sensibilidad: 11 mutaciones (sin `localaddr`; ffmpeg del PATH primero; `.ps1` del PATH por `PATHEXT`; `npx` que descarga; sesiones recuperadas pendientes; sesión en curso como interrumpida; sin rotación; manejador anterior cortado; supervisor sin rotar; STL solo en el directorio de trabajo; mapa sin aviso) | **11/11** detectadas | ✅ |
| R-161 | Auditoría de dependencias Python (TC-DIST-10): pip-audit 2.10.1, base de avisos de PyPI, 2026-12-03, con `--no-deps --disable-pip` sobre las versiones fijadas | **0 vulnerabilidades conocidas** en 63 paquetes y 7 archivos, ninguno omitido: bloqueo del visor (20), del mapa (16) y del contenedor del mapa (8), y los `requirements.txt` del visor (9), del mapa (2), de las pruebas (7) y de las herramientas (1). Los bloqueos incluyen las dependencias indirectas; los `requirements.txt` de pruebas y herramientas solo las directas. No cubre Qt, MinGW, CesiumJS ni Leaflet (sin herramienta equivalente autorizada; `trivy` sigue pendiente). Añadida a `release-windows.yml` | ✅ TC-DIST-10 en Python; ⚠️ C++ y JavaScript sin auditar |
| R-160 | Totales | C++: 369 casos en 28 suites más 2 comprobaciones de arquitectura y el autodiagnóstico del ejecutable: 31 entradas de `ctest`. Python: 135 | ✅ |

**Problemas que destaparon las mutaciones, corregidos:**

- La prueba del orden de búsqueda de ffmpeg dejaba un `ffmpeg.exe` vacío junto al ejecutable cuando fallaba (un `QCOMPARE` sale antes de la limpieza): desde entonces se omitía, y ese archivo habría dejado sin video la compilación de desarrollo. Ahora limpia siempre (`qScopeGuard`).
- La prueba del `.ps1` en el `PATH` no simulaba PowerShell, así que pasaba aunque el código lo aceptara. Con PowerShell simulado apareció un fallo real: `shutil.which("tileserver-gl")` devuelve un `.ps1` si `PATHEXT` lo incluye. El código ya no acepta un `.ps1` desde el `PATH`, y la mutación P-M3 pasó a ser quitar ese filtro.
- Una restauración de archivo tras una mutación falló con un error transitorio de Windows (`EINVAL`); el archivo se restauró desde git y el ejecutor de mutaciones ahora reintenta.

## 12. Licencia, versión 2.0.0, firma, Docker y trivy (2026-12-03)

Decisiones del equipo del 2026-12-03: licencia GPL-3.0-or-later con titular «Semillero XavierianAerospace», versión 2.0.0 y ejecutable `BUHO_CURRU_XAE_003.exe`. Con acceso concedido al equipo se arrancó Docker Desktop, se descargaron las imágenes y trivy (como contenedor), y se usó el MBTiles del planeta que había en el Escritorio. Rama `feature/modernizacion`, sin fusionar.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-162 | Licencia y nombre (ADR-0010, SEG-02, ARQ-10): `test_license.py` (6), `test_packaging_tools.py`; paquete generado con `package_windows.ps1 -WithViewer` y `verify_install.ps1` | `LICENSE` es el texto de la GPLv3; el instalador `BUHO_CURRU_XAE_003-2.0.0-win64.exe` lleva la página de licencia (`LicenseFile` en el `.iss`), editor «Semillero XavierianAerospace» y `LICENSE.txt` en la raíz; el SBOM declara `GPL-3.0-or-later`. Instalación limpia: 1998 archivos frente al SBOM sin problemas, autodiagnóstico «BUHO_CURRU 2.0.0» con PATH mínimo, visor en marcha, desinstalación sin restos y datos del usuario conservados. La carpeta de datos sigue siendo `BUHO_CURRU`. La prueba de nombres destapó que `package_windows.ps1` buscaba `BUHO_CURRU-*` y habría fallado tras compilar: corregido | ✅; ⚠️ validación jurídica pendiente |
| R-163 | Atribución del mapa (SEG-02): `test_cesium_render.py` y el mapa real en el navegador integrado, servido por los contenedores de R-164 | El contenedor de créditos ya no se oculta; «Data attribution» muestra «© MapTiler © OpenMapTiles © OpenStreetMap contributors» (TileServer-GL declara «© MapTiler © OpenStreetMap contributors» para este MBTiles). El globo se dibuja con teselas reales del planeta sin red externa | ✅ |
| R-164 | Contenedores del mapa (TC-DIST-09): `docker compose up -d --build` con Docker 29.4.3, imágenes fijadas por digest (`maptiler/tileserver-gl@sha256:24d0364e1d40da0ae3fb3269f617c26e36a883ad4b7454e5c4064a8795bfc807`, TileServer-GL 5.7.0; `python:3.13-slim@sha256:168d3a5d10f2152f8e8d77b6843ac82c22a846cfefeef7afdf9aa630404e82a7`), MBTiles de 75 GB montado de solo lectura | **El *healthcheck* de TileServer-GL no podía funcionar**: la imagen no trae `wget` ni `curl` (se suponía en la Etapa 6); con él, `map-web` no habría arrancado nunca. Ahora usa `node`. Resultado: los dos servicios *healthy*, `/health` 200, tres teselas PNG (z 0, 5 y 10) por la misma URL que usa la página, `Cesium.js` 200; raíz de solo lectura, sin capacidades y sin root (`node`, uid 10001) comprobados con `docker inspect`; memoria 210 MiB y 28 MiB. `docker compose down` deja 0 contenedores | ✅ TC-DIST-09 |
| R-165 | Imágenes y repositorio con trivy 0.77.0 (TC-DIST-10), ejecutado como contenedor sin acceso al motor de Docker: imágenes por `docker save`, repositorio con los archivos versionados | **map-web**: 5 HIGH en Python venían del `pip` de la imagen base (sus copias de urllib3 y msgpack, y setuptools); se quitó `pip` de la imagen final y quedan **0** en Python. Quedan 54 HIGH del Debian 13.8 de la imagen oficial de Python (14 CVE en 22 paquetes del sistema; solo 1 con versión corregida). **tileserver-gl** (imagen de terceros): Ubuntu 24.04 con 1059 avisos (1055 en `linux-libc-dev`, las cabeceras del núcleo) y 62 en sus módulos Node (33 CVE en `tar`, `cross-spawn`, `body-parser` y `undici`, 2 críticos), todos con versión corregida aguas arriba. **Repositorio**: 0 vulnerabilidades en los `requirements.txt`; 3 «secretos» `jwt-token` que son el token público por defecto que CesiumJS trae en su biblioteca (`script.js` lo deja vacío); `DS-0026` (LOW): el *healthcheck* de map-web está en `compose.yaml`, no en el Dockerfile | ✅ map-web; ⚠️ tileserver-gl depende de una imagen nueva de MapTiler (mitigado: solo 127.0.0.1, solo lectura, sin capacidades) |
| R-166 | Firma Authenticode opcional en `package_windows.ps1` | Sin certificado no se firma nada y el paquete sale igual (R-162). Con `BUHO_SIGN_THUMBPRINT` o `BUHO_SIGN_PFX` firma los ejecutables antes de CPack y el instalador después, con sello de tiempo, y verifica cada firma; la contraseña del `.pfx` solo por variable de entorno (`test_license.py`). No hay certificado ni `signtool` (Windows SDK) en este equipo | ⏳ sin probar con un certificado real |
| R-167 | Equipo limpio en Windows Sandbox (TC-DIST-02): `tools/sandbox_verify.ps1` con el instalador 2.0.0, Windows Sandbox activado por el equipo el 2026-12-03 | **Correcto en un Windows limpio y sin red** (Windows 11 24H2 dentro del Sandbox; sin python, qmake, ffmpeg ni node): instalación en 22 s, 1998 archivos frente al SBOM sin problemas, autodiagnóstico «BUHO_CURRU 2.0.0» con PATH mínimo, todas las DLL presentes, OpenGL por software (Mesa llvmpipe: el Sandbox no tiene GPU), visor FRECCIA_XAE en marcha, desinstalación sin restos ni procesos. 50 s en total; el Sandbox se cierra solo. **La primera versión del script no servía en este Windows**: el `.wsb` con `LogonCommand` arrancó, pero la sesión de usuario nunca se inició y el comando no corrió (20 min sin resultado). Ahora usa la CLI `wsb` (arranque sin ventana y `wsb exec` como SYSTEM), con dos correcciones que destapó: los procesos de `wsb exec` no tienen `TEMP` ni carpetas de perfil, y `verify_install.ps1` abortaba sin dar resultados si la cuenta no tiene menú Inicio (ahora lo anota como INFO). Además, una excepción en `verify_install.ps1` o un código vacío cuentan como fallo y el éxito exige la línea «RESULTADO: correcto» (comprobado: los dos primeros intentos fallidos dieron código 1). Diferencias con un usuario normal: instala en el perfil de SYSTEM, no comprueba los accesos directos del menú Inicio y no abre la interfaz | ✅ TC-DIST-02 salvo abrir la interfaz y los accesos directos |
| R-169 | Rama publicada (2026-12-03) como `origin/feature/modernizacion`, rama nueva sin fusionar (`main` y `develop` sin cambios), y CI `ci-windows` en GitHub | Primera ejecución: falló en la comprobación de artefactos, que tomaba por registros los `raw.log` de las sesiones de referencia (`ece0748`). Segunda: compiló y pasaron las pruebas C++, pero pytest no podía importar el visor (faltaba PyQt6-WebEngine en `tests/python/requirements.txt`; reproducido en un clon limpio con un entorno nuevo, `44b7b67`). Tercera, [en verde](https://github.com/XavierianAerospace/BUHO_CURRU/actions/runs/47061936203) en 6 min: compilación con avisos como errores, 31 entradas de `ctest` y pytest. Aviso de GitHub: `checkout@v4`, `setup-python@v5` y `upload-artifact@v4` usan Node.js 20, en retirada | ✅ |
| R-170 | Acciones de GitHub en Node.js 24: `checkout@v5`, `setup-python@v6`, `upload-artifact@v6` (las primeras con `runs.using: node24`, comprobado en su `action.yml`; `install-qt-action@v4` ya usaba `setup-python` v6) | [CI en verde](https://github.com/XavierianAerospace/BUHO_CURRU/actions/runs/47579709067) en 6 min, todos los pasos correctos y **sin anotaciones**: desaparece el aviso de Node.js 20 de R-169 | ✅ |
| R-171 | Interfaz con un usuario normal en Windows Sandbox (TC-DIST-02): `tools/sandbox_verify.ps1 -Ui` con `packaging/windows/verify_ui.ps1` | **Lo que destapó, en orden:** (1) con la vGPU del Sandbox el compositor de Windows (`dwm.exe`) falla cada 2-3 s y la sesión de usuario nunca llega a iniciarse (por eso no corría el `LogonCommand` de R-167); con `<vGPU>Disable</vGPU>` inicia en 5 s. (2) **Smart App Control bloquea el instalador sin firmar** («Una directiva de Control de aplicaciones bloqueó este archivo», solo «Aceptar»; CodeIntegrity 3077, «Enterprise signing level»): un Windows 11 recién instalado lo tiene en evaluación y pasa a activado a los pocos minutos, y entonces bloquea también a SYSTEM; en este equipo está apagado. (3) **La ventana de inicio salía recortada** a 125 %: un mínimo explícito de 480×320 sustituía al del contenido y `main.cpp` pedía `resize(300, 150)` (regresión de la Etapa 4, `bb1a199`); corregido en `6891e9b`. (4) **El visor congelado quedaba en blanco sin GPU**: «Failed to load opengl32sw»; la DLL va en `_internal/PyQt6/Qt6/bin` y `LoadLibrary` no la busca allí; un hook de arranque pone `QT_OPENGL_DLL` (`10a0eec`). (5) **Las gráficas de la ventana 2D clásica tenían el fondo blanco** de Qt Charts con el texto del tema oscuro: el tema se aplicaba antes de `setChart` (`59a0506`). Cada corrección tiene una prueba que falla sin ella. **Resultado final** (paquete de `59a0506`, Sandbox nuevo, 3 min 38 s): instalación por usuario con las opciones por defecto, acceso del menú Inicio correcto, modo clásico hasta «Gráficas 2D» y ventana única hasta «BUHO_CURRU · Operación» marcando «Gráficas 2D» y pulsando «Iniciar adquisición» por UI Automation, visor dibujado sin errores de OpenGL, desinstalación sin restos; capturas en `out/sandbox/ui`. Para seguir tras (2), Smart App Control se apaga **solo dentro del Sandbox** y queda como aviso | ✅ TC-DIST-02 con usuario normal; ⚠️ Smart App Control exige firmar |
| R-168 | Totales | C++: 369 casos en 28 suites más 2 comprobaciones de arquitectura y el autodiagnóstico de `BUHO_CURRU_XAE_003`: 31/31 entradas de `ctest`. Python: 142 (7 nuevas: licencia, nombre del paquete, firma y atribución del mapa); 144 tras R-167 (2 más: el resultado del Sandbox y la cuenta sin menú Inicio); 149 tras R-171 (hook de OpenGL y prueba de interfaz). C++ tras R-171: 371 casos (2 más: ventana de inicio y fondo de las gráficas), 31/31 entradas. `check_docs.py`: 0 discrepancias | ✅ |

**Pendiente de validación:**

- Validación jurídica de la licencia y de los avisos de terceros (ADR-0010, SEG-02).
- Firma con un certificado real de la institución (R-166).
- En un equipo limpio con un usuario normal: abrir la interfaz instalada y comprobar los accesos directos del menú Inicio (R-167 corre como SYSTEM, sin sesión ni pantalla). **Hecho después** (R-171).
- **Smart App Control** (R-171): sin firma, el instalador no se puede instalar en equipos que lo tengan activado. Falta comprobar con el paquete firmado (R-166) que lo deja pasar: `sandbox_verify.ps1 -Ui` lo dice en `out/sandbox/sac.txt`.
- La vista de actitud recupera la misma malla y los mismos ángulos en modo software al fallar OpenGL (R-212). Queda probar el paquete en Windows Sandbox.
- La ventana 2D clásica no cabe en una pantalla de 1214×651 a 125 % (su mínimo es 1058×664 lógicos, UI-08); en la ventana única sí cabe. **Hecho después** (R-179).
- Una imagen de TileServer-GL sin las vulnerabilidades de R-165, cuando MapTiler la publique.
- `release-windows.yml` en GitHub (solo se lanza a mano o con una etiqueta `v*`).

## 13. Visor: mapa 3D y ángulo de ataque (2026-12-05)

Decisión del equipo (2026-12-05): **el mapa 2D no va en la aplicación**; las cámaras van en «Trayectoria 3D y cámaras»
(sin cambios) y el visor FRECCIA_XAE muestra el **mapa 3D en 2/3** de su ventana y el **ángulo de ataque** (modelo 3D
de actitud) en el tercio restante; la primera ventana, las gráficas, no cambia. Rama `feature/modernizacion`, sin
fusionar. Equipo: Windows 11, Intel Iris Xe (OpenGL 4.6), pantalla 1920×1080 al 125 %.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-172 | Visor rehecho (`69390b6`, `e191ca1`, `d91082b`) y su integración: el visor carga la página del servidor del mapa (`BUHO_MAP_URL`) y le envía la telemetría (≤ 10 Hz); la aplicación arranca el servidor sin ventana (`--headless`) en puertos libres o usa `map.url`; la ventana de inicio tiene una opción por ventana. Comprobado con capturas de pantalla, con el visor desde las fuentes y congelado, y con el paquete completo lanzado por la aplicación y manejado por UI Automation | **Funciona como se pidió**: mapa Cesium con las teselas del planeta y la posición de FRECCIA moviéndose sobre Bogotá; cohete girando con la telemetría; 0 errores GL. Por el camino aparecieron y se corrigieron: (1) **la vista de actitud del visor congelado no dibujaba ni con GPU**: el hook de R-171 ponía `QT_OPENGL_DLL`, que Qt toma como LA biblioteca OpenGL aunque haya GPU, y Qt dibujaba con `opengl32sw` mientras PyOpenGL llamaba al driver (`wglGetCurrentContext` 0 en el sistema y 2 en `opengl32sw`); ahora añade la carpeta al `PATH`; (2) con `QT_QUICK_BACKEND=software` WebEngine perdía WebGL («WebGL initialization failed») y sin él la vista 3D se quedaba sin contexto: Qt Quick en OpenGL (`QSG_RHI_BACKEND=opengl`) arregla las dos; (3) **el visor terminaba en `0xC0000409` al cerrarlo** con el mapa cargado (Chromium falla en `DLL_PROCESS_DETACH`, también con `os._exit`), así que la aplicación lo reabría y el servidor del mapa no se detenía: ahora sale con `TerminateProcess` (código 0) y, al cerrar el visor, servidor, TileServer-GL y aplicación terminan en 6 s sin restos. Pruebas nuevas: plan de lanzamiento, ventana de inicio, carga útil del mapa, salida del visor y hook | ✅; ⚠️ sin GPU (máquina virtual, Sandbox) el ángulo de ataque no dibuja: Qt usa `opengl32sw` y PyOpenGL el driver |
| R-173 | SEG-01 con la aplicación completa (`Get-NetTCPConnection` durante R-172) | BUHO_CURRU escucha solo en `127.0.0.1:5000` y `127.0.0.1:5010`; el servidor del mapa y TileServer-GL, solo en 127.0.0.1 con puertos elegidos por el sistema | ✅ |
| R-174 | SEG-10, seguridad y versiones | El servidor del mapa usa waitress (el de desarrollo de Flask solo si falta, con aviso; prueba con un waitress simulado); [Threat_Model](../06-Security/Threat_Model.md), [Permissions_Matrix](../06-Security/Permissions_Matrix.md) y la [política de versiones](../10-Maintenance/Development.md#8-versiones) escritos a partir del código | ✅ |
| R-175 | Totales | C++: 373 casos (2 más: plan de lanzamiento del visor con y sin servidor del mapa), 31/31 entradas de `ctest`. Python: 156 (sin la prueba SRI de Leaflet; nuevas: carga útil del mapa, salida del visor, hook, waitress). `check_docs.py`: 0 discrepancias | ✅ |

**Pendiente de validación:**

- Comprobar el modo software de la vista de actitud con Windows Sandbox y escritorio remoto (R-212).
- El mapa raster se sirve con el proceso autónomo del paquete (R-204). Falta generar y validar un MBTiles regional con los datos escogidos por el equipo.
- Probar el visor con el computador de vuelo: la convención de ángulos (COD-02) y el ritmo real de la telemetría.

## 14. Actualización, cierre forzado, idioma, pantallas pequeñas y Linux (2026-12-06)

Rama `feature/modernizacion`, sin fusionar. Pruebas en Windows Sandbox (Windows 11 limpio), en este equipo y en la CI
de GitHub.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-176 | Actualizar de 0.6.0 a 2.0.0, reinstalar y desinstalar con un usuario normal en Windows Sandbox (TC-DIST-06) | **Fallo encontrado y corregido**: la actualización dejaba `GUI_FRECCIA.exe` (0.6.0) y su acceso «BUHO_CURRU» en el menú Inicio, que seguía abriendo la 0.6.0 junto al nuevo «BUHO_CURRU XAE». `packaging/windows/upgrade.iss` (`[InstallDelete]`, por `CPACK_INNOSETUP_EXTRA_SCRIPTS`) los borra y reinstala el visor entero. Después: un solo acceso, los mismos 1999 archivos que una instalación limpia, configuración y sesiones conservadas, una sola entrada de desinstalación; reinstalar y desinstalar, correctos | ✅ TC-DIST-06 |
| R-177 | Cierre forzado de la aplicación con el visor y el servidor del mapa en marcha (TC-DIST-04), en este equipo con el Python de Microsoft Store | **Fallo encontrado y corregido**: el visor y el servidor morían con la aplicación, pero `node.exe` de TileServer-GL quedaba vivo indefinidamente (los hijos del Python de Store salen del Job Object de la aplicación). El servidor del mapa lanza ahora TileServer-GL suspendido, lo mete en un Job Object propio con `KILL_ON_JOB_CLOSE` y lo reanuda. Después: nada vivo a los 2 s. Prueba con procesos reales y una de control que reproduce el fallo | ✅ TC-DIST-04 |
| R-178 | Idioma (UI-11) | Los textos propios ya estaban en español; los de Qt no («Yes», «No», «Cancel»). `UiLanguage` carga `qtbase_es.qm`, que el paquete instala en `translations\`; el autodiagnóstico lo informa («Traducción de Qt: español (&Sí)» en Windows Sandbox). Filtros del diálogo STL del visor en español | ✅ |
| R-179 | Ventana 2D clásica en una pantalla pequeña (UI-08) | Mínimo 906×598 lógicos, más que una pantalla 1366×768 al 125 % (unos 1093×545 útiles). Alto mínimo de cada gráfica de 150 a 120: ahora 906×538 (la ventana principal, 1058×604). Maximizada a 1920×1080, **idéntica píxel a píxel** a la de antes (0 de 216 960 muestras); a 1366 de ancho se ve entera. Se probó y descartó un área con desplazamiento, que hacía las gráficas más altas que la ventana | ✅ |
| R-180 | CI en Linux (TC-REG-02): `.github/workflows/ci-linux.yml`, Ubuntu 24.04, Qt 6.7.3 gcc_64 ([ejecución](https://github.com/XavierianAerospace/BUHO_CURRU/actions/runs/47610928285)) | Compila sin cambios en el código. Destapó un fallo real (`VideoManager` buscaba `ffmpeg.exe` junto a la aplicación también en Linux) y tres supuestos de Windows en las pruebas (nombre y permisos de ffmpeg; SIGTERM, que en Linux sí termina un proceso; puerto serie por defecto en la referencia del panel), y en la CI que PyQt6 cargaba el Qt 6.7.3 de la aplicación por `LD_LIBRARY_PATH`. Pruebas C++: 31/31 entradas. Python: en verde (las que dependen de Windows, como las de Job Objects, se omiten allí). Las pruebas que fallan se publican como anotaciones, visibles sin iniciar sesión | ✅ |
| R-181 | Totales | C++: 375 casos, 31/31 entradas de `ctest` en Windows y en Linux. Python: 160 en Windows. `check_docs.py`: 0 discrepancias | ✅ |

**Pendiente de validación:**

- Adquirir con el simulador en el paquete instalado (TC-DIST-03): en Windows Sandbox no hay puerto serie. **Hecho después** en este equipo, con la versión portable (R-196).
- Los avisos como errores en Linux (la CI de Linux compilaba sin `-Werror`). **Hecho después** (R-201).

## 15. Ventana «Trayectoria 3D y cámaras» (2026-12-06)

Pedido del equipo: la ventana conserva su división (las 4 cámaras en rejilla 2×2 a la izquierda, la trayectoria a
la derecha) y sus herramientas (cámara a pantalla completa con las demás en miniatura, miniaturas que se mueven,
trayectoria a pantalla completa); lo demás se corrige. Probado en este equipo (Windows 11 con GPU, pantalla
1920×1080 al 125 %) con el simulador serie por el par com0com COM4↔COM5, en la ventana suelta y en la ventana
principal (`ui.shell`), y con `tst_trajectory_window`.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-182 | Herramientas de la ventana con el ratón, en la versión anterior | **Fallos encontrados**: el doble clic en la trayectoria no hacía nada (el filtro estaba en el contenedor y el evento llega a la ventana 3D); arrastrar desde una miniatura cambiaba de cámara y el recuadro solo se movía desde su borde de 2 px; el recuadro de miniaturas tapaba «Grabar», «Detener» y «Ver antiguos»; las tarjetas mostraban «Calidad Imagen/Señal: --%» siempre, porque nada lo medía | Corregidos en R-183 |
| R-183 | Herramientas, corregidas | Doble clic: la trayectoria pasa a ocupar la ventana y vuelve con otro doble clic. Al activarlo aparecieron dos fallos que antes no se veían: la barra superior se quedaba con la mitad del alto (el alto sobrante es ahora de las vistas) y la vista 3D no cambiaba de tamaño (se recoloca después del evento). Con la trayectoria a pantalla completa, las 4 miniaturas van en una franja encima de ella: encima de la vista 3D quedaban ocultas (es una ventana nativa) y hacer nativo el recuadro lo arreglaba pero retrasaba el cambio de módulo en la ventana principal más de 1,5 s (medido y descartado). Un arrastre desde una miniatura mueve el recuadro y un clic sin arrastre cambia de cámara (el clic cuenta al soltar). El recuadro va sobre las vistas, no sobre la barra, y no sale del área al mover ni al achicar la ventana. Las tarjetas muestran los fps y la resolución medidos de los frames recibidos («--» sin video). La lógica del recuadro pasó de la cabecera a su `.cpp` (COD-10) | ✅ |
| R-184 | Trayectoria en metros (Documento 8 §5.3) | Antes: longitud y latitud en grados, cada eje con su propia escala (el recorrido salía deformado), vista de frente casi a ras con los rótulos de los ejes horizontales de canto e ilegibles. Ahora: Este y Norte en metros desde la primera posición válida de la sesión (WGS-84 → ECEF → ENU, sin aproximaciones), con la misma escala en los dos ejes; el tiempo sigue en vertical; vista en perspectiva desde arriba, rótulos de cara a la cámara y unidades en los títulos; al pulsar un punto se ve «Este … m · Norte … m · … s». Un primer intento invertía el Norte y daba una imagen en espejo; se corrigió antes de publicar. Tras «Reiniciar», la trayectoria vuelve al color del tema (antes, un azul fijo) y toma un origen nuevo. El fondo de la vista antes del primer cuadro es el del tema (antes, blanco). La vista 3D se aleja al ser más ancha que alta, para que no se corte | ✅ |
| R-185 | Lo que no cambia | Rejilla maximizada a 1920×1080: la vista 3D en el mismo sitio y con el mismo tamaño que en la versión anterior (953×935 píxeles en 963,80), y 0 píxeles distintos en la barra superior y en las imágenes de las cámaras (0 de 225 600 muestras). Tamaño mínimo: 922×288 lógicos (antes 1082×540, al límite de una pantalla de 1366×768 al 125 %). En la ventana principal, Trayectoria se muestra al instante al volver de otro módulo, también tras usar la pantalla completa | ✅ |
| R-186 | Pruebas | `tst_trajectory_window`: 9 casos nuevos (en la CI, offscreen, se omiten los 5 que necesitan OpenGL; en este equipo, 9/9). `tst_view_buffers`: 2 casos nuevos (metros sobre WGS-84 y misma escala). C++: 32/32 entradas de `ctest` | ✅ |

**Pendiente de validación:**

- Con las 4 cámaras reales: los fps y la resolución se han probado con frames sintéticos, no con ffmpeg y video de las cámaras. **Hecho después** en parte: con la cámara del computador por ffmpeg y UDP (R-187); falta con las del cohete.
- El origen es la primera posición válida de la sesión, no un punto de lanzamiento confirmado: si esa primera posición es errónea, todo el recorrido se desplaza.
- La vertical sigue siendo el tiempo, como estaba; usar la altura (la «U» de ENU) cambiaría lo que muestra la vista y queda a decisión del equipo. **Hecho después**: el equipo pidió la altura (R-188).
- El cambio de tamaño mantiene el zoom elegido con OpenGL en Windows (R-214). Falta probar la interacción completa con un operador y pantalla.

## 16. Trayectoria en longitud, latitud y altura, el cohete y la cámara del computador (2026-12-06)

Pedidos del equipo tras la §15: la vertical de la trayectoria es la altura; los ejes son longitud, latitud y
altura; las dos esferas rojas de la estela pasan a ser el modelo CAD del cohete (el del visor de ángulo de ataque),
con la punta en la última posición y la cola en la penúltima; con una cámara ampliada, la trayectoria aparece en
miniatura como las cámaras; y probar los fps con la cámara del computador, dejándolo configurado. Probado en este
equipo con el simulador (con `--radius 0.005 --climb 40`, un ascenso de 40 m/s en un círculo de unos 550 m) y la
cámara integrada.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-187 | Cámara del computador en las 4 tarjetas: `tools/webcam_cameras.py` (nuevo) abre la cámara una vez con ffmpeg, la codifica una vez en H.264 y la envía en MPEG-TS por UDP a los puertos de `video.ports` (5600–5603), el formato con el que se probó la recepción (R-130) | Con la «Integrated Camera» de este equipo: las 4 tarjetas «✔ CONECTADO», **30–31 fps** e imagen en vivo, también en miniatura. La resolución mostrada era siempre 640×360 (el receptor escala y rellena todo a ese tamaño): ahora el receptor la lee del informe de ffmpeg y la tarjeta muestra la de la cámara, **1280×720**; al registro siguen yendo solo los avisos y errores de ffmpeg | ✅ |
| R-188 | Ejes longitud, latitud y altura | La vertical es la altura (`AltDiff`, la única de la trama; sin altura válida no se dibuja el punto) y el tiempo pasa a la etiqueta del punto elegido («Lon … · Lat … · Altura … m · … s»). Longitud y latitud se rotulan en grados con los decimales que pide el ancho del eje; por dentro siguen en metros desde la primera posición, con la misma escala en los dos ejes, para no deformar el recorrido. Vista oblicua más baja, para ver la subida | ✅ |
| R-189 | El cohete en lugar de las esferas rojas | El STL del visor (`assets/model/CoheteGUI.STL`, 8060 triángulos, compilado en el ejecutable) se convierte al cargar en un modelo con la punta en el origen; la punta se detecta como el extremo estrecho (13,6 mm de radio frente a 70 mm). Va con la punta en la última posición y orientado hacia la penúltima. Fallos encontrados por el camino y corregidos: el cohete quedaba oculto dentro de las esferas de la trayectoria (ahora más finas, 0,07 en vez de 0,2); Qt no lo dibujaba porque su ajuste automático de la altura no cuenta la serie oculta de la estela y la punta quedaba fuera del eje (la altura se ajusta ahora con todos los puntos); y apuntaba al revés porque Qt invierte el eje Z dentro de la vista. Comprobado en pantalla: punta en la última posición y aletas hacia atrás, a lo largo del recorrido. Entre dos muestras seguidas hay pocos metros: si la penúltima queda más cerca que el largo mínimo visible (1,4 unidades de la vista), el cohete conserva la dirección pero es más largo que esa distancia. Si el modelo no se puede cargar, quedan las esferas | ✅ |
| R-190 | Trayectoria en miniatura con una cámara ampliada | Va en el recuadro con las otras 3 cámaras (se ve sobre la cámara porque la vista 3D es una ventana nativa); arrastrarla mueve el recuadro y un clic la pone a pantalla completa, como las miniaturas de cámara | ✅ |
| R-191 | Pruebas | `tst_trajectory_window`: 12 casos (5 nuevos o cambiados; offscreen se omiten los 7 que necesitan OpenGL; en este equipo, 12/12). `tst_view_buffers`: ida y vuelta metros ↔ grados y el modelo del cohete. `tst_video_mailbox`: resolución de origen en líneas reales de ffmpeg 8.1.1. Python: el simulador (`--radius`, `--climb`, sin cambios por defecto) y `webcam_cameras.py`. C++: 32/32 entradas de `ctest`; Python: 163 | ✅ |

**Pendiente de validación:**

- Con las cámaras del cohete: la cámara del computador prueba la recepción, los fps y la resolución, pero no el enlace real (bitrate, pérdidas, distancia).
- La referencia de `AltDiff` (altura relativa a qué) sigue **[PENDIENTE]** con el equipo de aviónica (Data_Dictionary).
- El cohete se orienta con las dos últimas posiciones, como se pidió, no con la actitud medida (roll, pitch, yaw).

## 17. Nombre XAE_003_Telemetry e instalador limpio (2026-12-06)

Pedido del equipo: la aplicación es de XAE, con identificador 003; se quita FRECCIA del nombre y se llama
XAE_003_Telemetry; un instalador limpio y una copia en el Escritorio.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-192 | Cambio de nombre | Ejecutable `XAE_003_Telemetry.exe` (antes `BUHO_CURRU_XAE_003.exe`), instalador `XAE_003_Telemetry-2.0.0-win64.exe`, carpeta y acceso del menú Inicio `XAE_003_Telemetry`, títulos «XAE_003_Telemetry - …» y visor `XAE_003_Visor` (antes `FRECCIA_XAE`; la aplicación sigue encontrando uno con ese nombre). Un primer nombre del visor, `XAE_003_Telemetry_Visor`, dejaba una ruta de 265 caracteres en el paquete (Inno Setup admite 259) y se acortó. La ventana de inicio, «Acerca de» y las propiedades del `.exe` (recurso de versión, comprobado con `VersionInfo`: empresa «Semillero XavierianAerospace (XAE)», «Aplicación 003») dicen que es de XAE con identificador 003. Sin cambios: la carpeta de datos `BUHO_CURRU` y las variables `FRECCIA_*`; al actualizar se borran el ejecutable, el acceso y el visor con los nombres anteriores (`upgrade.iss`). C++: 32/32; Python: 163; `check_docs.py`: 0 discrepancias | ✅ |
| R-193 | Instalador limpio (sin la carpeta de compilación anterior) desde `b78f361`, en Windows Sandbox con `tools/sandbox_verify.ps1 -Ui` | Instalación y desinstalación correctas; autodiagnóstico correcto (visor encontrado en `viewers\XAE_003_Visor`; ffmpeg no está en el Sandbox, aviso esperado); interfaz con un usuario normal: acceso «XAE_003_Telemetry» en el menú Inicio, ventanas «XAE_003_Telemetry - Inicio», «XAE_003_Telemetry - Gráficas 2D», «XAE_003_Telemetry · Operación» y el visor «XAE_003_Telemetry - Mapa 3D y ángulo de ataque»; sin restos al desinstalar. SHA-256 del instalador `52e4b988…d019`; copia idéntica en el Escritorio del equipo de desarrollo | ✅ |

**Pendiente de validación:**

- **Hecho después** (R-194): el mapa 3D del paquete.
- Actualizar sobre una instalación 2.0.0 con el nombre anterior (`BUHO_CURRU_XAE_003`): las reglas de `upgrade.iss` están probadas en la actualización desde 0.6.0 (R-176), no con estos nombres.
- La firma del instalador: sin certificado, Smart App Control lo bloquea en los equipos que lo tienen activado (en este equipo está apagado).

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-194 | Mapa 3D con la versión portable, en este equipo (pedido del equipo: el `.mbtiles` está en el Escritorio por su tamaño) | **Fallo encontrado y corregido**: el paquete no traía el servidor del mapa (`PyWindow`) y el visor mostraba «No se encontró el mapa offline (PyWindow/main.py)». Ahora va en `<app>/PyWindow` (unos 10 MB) y la aplicación toma el `.mbtiles` del Escritorio real del usuario (`QStandardPaths::DesktopLocation`; primero `maptiler-osm-2020-02-10-v3.11-planet.mbtiles`, si no el primero) y se lo pasa al servidor; `map.mbtiles` manda si está. El autodiagnóstico lo informa («Mapa 3D (servidor)», «Mapa 3D (.mbtiles)») y su línea de versión dice XAE_003_Telemetry. Con el paquete nuevo (`782edee`): el mapa carga con las teselas del archivo de 69,9 GB del Escritorio; al cerrar no queda ningún proceso. Necesita Python con Flask y TileServer-GL en el equipo (aquí están). No se repitió la prueba en Windows Sandbox (sin Python ni TileServer-GL allí el mapa no puede cargar) | ✅ |

## 18. Misión orbital simulada (2026-12-06)

Pedido del equipo: el simulador del Escritorio envía una trayectoria completa desde la Javeriana hasta la órbita,
dos vueltas a la Tierra y regreso a Bogotá, «a lo SpaceX».

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-195 | `tools/serial_simulator.py --mission orbital` (y la copia del Escritorio, que la usa por defecto) | Despegue desde la Javeriana (4,6286 N, 74,0646 O), ascenso de 9 min a 400 km con 51,6° de inclinación, dos vueltas completas y reentrada con aterrizaje vertical en el mismo punto; sin la rotación de la Tierra, para volver a Bogotá. 2345 tramas, unos 8 minutos (despegue y regreso ×5, órbita ×60). Con las reglas normales, la altura de 1876 tramas sale inválida (más de 50 km) y no se dibujaría: el perfil `config/profiles/mision_orbital.json` amplía solo la altura (hasta 1000 km) y los ritmos de cambio; con él, 0 tramas inválidas al procesarlas con el lector real (`buho_data convert --rules`) y 40 dudosas (los saltos de la longitud en ±180°), que se dibujan. La presión simulada no baja de 0,1 hPa (el límite inferior de las reglas se marcaba inválido). Acceso «XAE_003_Telemetry (misión orbital)» en el Escritorio con `--profile mision_orbital`. No se vio de punta a punta por com0com: la copia de la aplicación del usuario tenía COM5 abierto y el otro par (CNCA0↔CNCB0) no lo abre la aplicación | ✅ |

## 19. Revisión completa (2026-12-12)

Pedido del equipo: revisar todo lo que falta. Se usó la aplicación de principio a fin en este equipo (Windows 11,
1920×1080 al 125 %, Qt 6.7.3) con la misión orbital por com0com (COM4 → COM5), el mapa con el `.mbtiles` del planeta y
las tres ventanas, y se miró el registro de una sesión real del 2026-12-06 (5 horas, 2506 muestras).

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-196 | Misión orbital completa con la versión portable y con la compilación corregida: gráficas, trayectoria, mapa y ángulo de ataque | Despegue, dos vueltas, reentrada y aterrizaje en la Javeriana dibujados en las tres ventanas; ningún proceso vivo al cerrar. CPU (% de un núcleo, 8–10 s por medida), antes → después de apagar el bucle continuo de Cesium: en reposo con el mapa abierto, navegador 13,1 → 0,8 y visor 4,7 → 0,2; aplicación 0,9 → 1,9. En órbita a 5 Hz, la aplicación, 17,8 → 18,2 | ✅ REN-07, REN-03, TC-DIST-03 |
| R-197 | Cámaras: 4 flujos de prueba 1280×720 a 30 fps (patrón de ffmpeg) a la vez que la misión | Las 4 tarjetas muestran 30 fps y 1280×720; la aplicación usa un 73 % de un núcleo. Sin cámaras ya no se lanza ffmpeg: se espera al primer paquete en el puerto (en la sesión real del 2026-12-06 hubo unos 16 700 arranques y un registro de 7,2 MB) | ✅ con prueba |
| R-198 | Datos que no se ven sin explicación | En la sesión real, 1876 de 2506 alturas quedaron inválidas (misión orbital sin su perfil) y nada lo decía. Ahora, tras 10 muestras seguidas con un campo fuera de rango, hay un aviso con el valor y qué hacer, una vez por episodio. En el mapa, sin altura, «Alt —» (decía «0.0 m»); la ficha del cohete, en español; el mapa se recentra si el cohete sale de la vista y nadie lo ha movido en 15 s | ✅ con prueba, y visto en pantalla |
| R-199 | Dos copias abiertas a la vez; sesión del contrato v1 | La segunda copia publica en un puerto libre (50224 en la prueba), se lo pasa a su visor y lo avisa; antes su visor mostraba los datos de la primera. La sesión en vivo del puerto 5010 lleva el `session_id` de la carpeta en disco; una reproducción, uno propio | ✅ SEG-09 (parcial), DAT-18 |
| R-200 | Escalado con `QT_SCALE_FACTOR` en 1920×1080; licencia de CesiumJS | Al 150 %, las ventanas de inicio, gráficas y trayectoria se ven completas. Al 200 % (960×540 lógicos, menos que el mínimo de 1058×664) los números de los ejes se sustituyen por puntos y se recortan «DESCONECTADO» y las tarjetas de los servos. El paquete llevaba CesiumJS sin su licencia: añadidos el texto Apache-2.0, el manifiesto, el aviso y el componente del SBOM; retirados dos bundles sin uso | ✅ 150 %; ⚠️ 200 %; ✅ DEP-04 |
| R-201 | Pruebas automáticas | `ctest` 32/32 entradas (455 comprobaciones C++, 13 omitidas); `pytest` 172/172; `check_docs.py` sin discrepancias. La CI de Linux compila con avisos como errores: destapó dos (funciones sin uso fuera de Windows en una prueba y el búfer de `isoUtc`), corregidos. CI en verde en Windows y Linux con `b3be7f3` | ✅ |
| R-202 | Instalador limpio desde `b3be7f3` en Windows Sandbox con `-Ui`; versión portable con la misión orbital | Instalación, interfaz con un usuario normal, visor y desinstalación correctos; misión completa en el portable, con el mapa centrado en Bogotá al aterrizar. Visto en esa prueba: el `.exe` y el instalador salían con el icono genérico de Windows; llevan el logo de XAE desde el commit siguiente | ✅ |

**Pendiente de validación:**

- Hardware real: computador de vuelo, desconexión física del USB y las cámaras del cohete.
- Operadores: sesión de uso con el manual. La hace el equipo.
- Probar el desplazamiento de la interfaz con operadores al 200 % (R-213).
- Servidor de producción con Waitress en loopback. **Hecho después** (R-203, R-204).

## 20. Cierre de hallazgos de modernización (2026-12-12)

| ID | Prueba | Resultado |
|---|---|---|
| R-203 | Servidor raster y dependencia WSGI | Un proceso real de Waitress sirvió Cesium y devolvió el PNG de una base MBTiles por HTTP. La prueba usa coordenadas XYZ y comprueba la conversión a TMS; además, comprueba que puede arrancar con un ejecutable de TileServer-GL inexistente. Sin Waitress, devuelve un error de instalación. |
| R-204 | Autonomía del servidor de mapas en el paquete | Desde un árbol de instalación con SBOM, el servidor congelado sirvió una página y una tesela raster con solo System32 en el PATH. Se mantiene pendiente la prueba del instalador firmado con Smart App Control. |
| R-205 | Avisos de procesos y puerto vectorial | Un proceso auxiliar escribió avisos en stdout y stderr. El supervisor los entregó a la aplicación y los conservó en el log. Se verificó el rechazo de un puerto ocupado y el arranque y cierre del servidor con el MBTiles vectorial del planeta. |
| R-206 | libav en Windows con cuatro flujos sintéticos H.264 por UDP | Compilado con Qt 6.7.3 y FFmpeg 7.1. El receptor liberó el puerto en menos de un segundo sin video. En 20 segundos, recibió 30,0 fps por canal y entregó 29,4–29,6 fps; la memoria privada creció 4 MB al detener el hilo de interfaz durante 5 segundos. |
| R-207 | PoC Qt Graphs 6.10.2 | Con MinGW 13.1 se compiló y ejecutó offscreen una aplicación QWidget que usa `QQuickWidget`, `Q3DScatterWidgetItem`, una serie con un punto, rango del eje X y zoom. La sobrecarga de `addItem` resulta ambigua con un temporal en este kit; se verificó con un objeto local. Falta trasladar etiquetas geográficas, selección, tema y superposición de cámaras. [Guía de migración de Qt Graphs](https://doc.qt.io/qt-6.10/qtgraphs-migration-guide.html). |
| R-208 | CI del último commit publicado | Linux y Windows con resultado satisfactorio en `d2df3a3`. El índice actual también pasó la comprobación de artefactos excluidos. |
| R-209 | Verificación local | Windows, Qt 6.7.3, compilación con avisos como errores, 32 entradas CTest y 174 pruebas pytest aprobadas. Se omitió la prueba de zoom en modo offscreen porque el backend no podía crear el contexto OpenGL. |
| R-210 | Dependencias de pruebas y herramientas | Dependencias directas e indirectas de pytest bloqueadas con hashes de ruedas CPython 3.13 para Windows y Linux x86_64, incluidas PyQt6, WebEngine, Flask y Waitress. El simulador serie usa la rueda de pyserial con hash fijo. |

**Pendiente de validación**

- Validar en campo la escala al 200 %, la estabilidad con pantalla y GPU, y la convención de ángulos con el computador de vuelo.
- Confirmar el origen de `AltDiff` y las reglas de calidad con el equipo de aviónica y datos reales identificados.
- Generar el conjunto raster regional de operaciones y revisar su cobertura y atribución.
- Ejecutar con un certificado institucional el ciclo de actualización desde el instalador con nombre anterior y la prueba de Smart App Control.

## 21. Consolidación de visores y ajustes de interfaz (2026-12-12)

| ID | Prueba | Resultado |
|---|---|---|
| R-211 | Contrato v1 en el visor y compatibilidad heredada | Se enviaron mensajes de referencia v1 por TCP, con tramas partidas y campos inválidos. Se comprobó el cambio de sesión, la conservación del CSV, el registro v1 separado y el descarte de líneas excesivas. El lanzador entrega ambos puertos efectivos. El modo de solo actitud usa el mismo visor. |
| R-212 | Renderizado de actitud sin OpenGL | Pruebas offscreen confirman que un fallo de OpenGL activa QPainter y publica un aviso. Una segunda prueba dibuja la malla en dos orientaciones y verifica que la imagen gira. El visor sigue mostrando datos cuando falla la escritura de su registro. |
| R-213 | Interfaz compacta | Con `QT_SCALE_FACTOR=2` y 948×480 lógicos, las ventanas conservan la navegación y el panel de gráficas mantiene su tamaño mínimo dentro de una zona desplazable. |
| R-214 | Renderizado de cámaras y zoom | Con contexto OpenGL de Windows en ventanas ocultas, conservó el zoom al redimensionar. Las cámaras usan `QOpenGLTextureBlitter`; se verificaron la orientación, las filas RGB888 con relleno y la actualización de la textura con un segundo cuadro. [Documentación de Qt](https://doc.qt.io/qt-6/qopengltextureblitter.html). |
| R-215 | Arranque del mapa vectorial | La comprobación HTTP se ejecuta solo tras leer en el registro del proceso hijo que abrió el puerto esperado. La confirmación de otro puerto se rechaza. Se comprobó el arranque y el cierre del árbol con el MBTiles vectorial del planeta. |

## 22. Auditoría de robustez, cobertura y rendimiento (2026-12-12)

### Alcance y criterio

Se revisó el registro CTest de la compilación actual y los casos que pytest recolectó. La tabla explica el fallo que cada grupo intenta detectar, la conducta que verifica y la parte que queda fuera de esa evidencia. El [inventario de pruebas de esta auditoría](Test_Case_Inventory.md) enumera cada caso y sus variantes. El entorno fue Windows 11, Qt 6.7.3, MinGW 11.2 y Python 3.13. La compilación C++ usó avisos como errores.

Se usaron archivos y configuraciones temporales, procesos de prueba, paquetes sintéticos en loopback y, donde se indica, dependencias reales. Una prueba que comprueba una llamada, un archivo o una simulación no certifica la experiencia completa en pantalla, el hardware de vuelo ni una instalación firmada.

La compilación Release pasó 32 de 32 entradas de CTest. QtTest registró 408 casos y variantes, sin contar las funciones de inicio y fin, en 29 suites. En la ejecución base pasaron 392, y las 16 omisiones por plataforma o requisito opcional se ejercitaron en ejecuciones adicionales. Las otras tres entradas de CTest son dos comprobaciones de arquitectura y el autodiagnóstico del ejecutable. Pytest pasó 178 de 178 casos.

### Cuelgues y pérdida de datos

| Punto | Cómo responde el sistema | Evidencia y límite |
|---|---|---|
| Diagnóstico mientras adquisición está ocupada | La interfaz solicita una instantánea encolada. El trabajador devuelve recuentos, directorio y error juntos. Las consultas repetidas se agrupan mientras hay una pendiente. | La prueba mantiene ocupado el hilo y comprueba que veinte solicitudes devuelven el control de inmediato y producen una sola respuesta. Conserva el último estado visible mientras espera. |
| Archivo de reproducción con un prefijo o tramo dañado | El lector acota el reconocimiento a 64 fragmentos. Una línea CSV de más de 64 KiB se descarta entera. Durante la reproducción, los tramos inválidos se leen por tandas y el siguiente turno del hilo puede atender pausa o cierre. El lote visual sigue limitado a 25 filas y espera confirmación. | Una prueba fuerza cesión entre lecturas, descarta una fila sobredimensionada sin interpretar su cola y recupera la siguiente fila. Otra recupera una muestra después de 300 filas inválidas. Un archivo sin filas válidas tras la exploración diferida muestra un aviso de reproducción. Los errores de lectura dejan un diagnóstico, y una exportación interrumpida no publica un archivo parcial. La cuota limita el trabajo de análisis. Un acceso a disco bloqueado por el sistema operativo puede tardar más. |
| Interfaz bloqueada con telemetría en vivo | La adquisición, el parser, las reglas y la sesión en disco tienen su propio hilo. | La prueba de 500 ms compara el comportamiento con y sin ese hilo. Las señales de telemetría en vivo todavía pueden acumular eventos destinados a la interfaz. El buzón de video y la confirmación de reproducción no acotan esa otra cola. |
| Operación o cierre con E/S detenida | El cierre normal guarda, detiene serie y espera el hilo. La sesión primaria se vacía cada segundo. | Las pruebas de cierre normal y forzado pasan bajo E/S funcional. El plazo actual de espera del hilo empieza después de pedir el cierre con una llamada encolada bloqueante. Un controlador o un volumen que no responde puede retrasar la orden previa; REC también hace E/S en el hilo gráfico. Quedan abiertos el cierre con un trabajador detenido y las operaciones interactivas que todavía esperan una respuesta síncrona. |
| Puerto serie ausente, ocupado o perdido | El adaptador comunica el error. Adquisición mantiene el estado y hace reintentos con espera creciente. Se conserva la separación entre las muestras aceptadas y los bytes crudos. | Hay prueba del adaptador real para un puerto ausente y simulación de reconexión. La prueba del par virtual comprueba lectura real y encuadre por COM4/COM5 (com0com). La retirada física del USB sigue fuera de la prueba virtual. |
| TCP lento, fragmentado o con líneas gigantes | Se limita la cola por cliente en C++, se descartan mensajes pendientes de un cliente lento y se cuentan. El lector de los visores reensambla UTF-8 por línea, descarta el resto de una línea demasiado larga y vuelve a conectar. | Sockets reales y pruebas de límite de clientes. La protección de un cliente lento no representa por sí sola toda la presión de clientes y visores durante dos horas. |
| Escritura interrumpida, permisos y formatos anteriores | Los registros primarios se vacían periódicamente y se cierran de forma ordenada. El reproceso preserva el original. El visor avisa una vez por archivo de su bitácora y sigue recibiendo. | Terminación de un subproceso, vuelta exacta de datos y fallo simulado de escritura del visor. Quedan por medir disco lleno a mitad de sesión, retirada de volumen y un disco de red que queda sin responder. |
| Cámara sin señal o con productor más rápido que la interfaz | Cada canal espera tráfico, deja caducar la lectura o interrumpe libav, vuelve a intentar y conserva como máximo una imagen pendiente para la interfaz. | El cierre sin señal y el uso de memoria del buzón se verifican. La prueba sintética de cuatro UDP mide recepción y entrega; la cámara física, pérdidas del enlace y renderizado combinado se validan por separado. |
| Visor, servidor de mapa o proceso hijo detenido | El supervisor limita reinicios, aplica gracia y cierra el Job Object en Windows. El mapa vectorial espera la confirmación de su propio TileServer y su salud HTTP antes de abrir el puerto de Waitress. El visor comunica fallos y la vista de actitud cambia a QPainter. | Árboles reales, prueba de control sin Job Object y mapa vectorial en loopback. La prueba no cubre cierre de todo el árbol Unix ni la identidad del servidor local de la página del mapa en el visor. |

### Cobertura por suite

Cada fila describe los casos funcionales de la suite. El inventario distingue las omisiones de las aprobaciones y de las ejecuciones adicionales.

| Suite | Qué fallo busca y qué exige | Qué queda fuera |
|---|---|---|
| `core_dependencies`, `no_singletons` | Impiden acoplar el núcleo a la interfaz o introducir los patrones de singleton buscados por las reglas. | Comprueban el árbol fuente. No miden latencia ni detectan dependencias indirectas arbitrarias. |
| `tst_acquisition_thread` | Comprueba hilo, ráfaga sin pérdida, orden de reinicio, desconexión y cierre. Contrasta reproducción fluida con publicación masiva y aísla Diagnóstico de un trabajador ocupado. | Dobles serie y de latencia. El cierre probado presupone E/S operativa. |
| `tst_acquisition_worker` | Distingue trama inválida de campo ausente, conserva crudos, aplica límites del enlace y prueba reloj, pausa, velocidad, contrapresión, recuperación tras datos dañados y aviso cuando la exploración no encuentra ninguna fila válida. | Se prueba el trabajador en un solo hilo y con doble serie. |
| `tst_app_services` | Confirma REC y cronómetro sin ventanas, reinicio ordenado, configuración y puertos de visores, composición de pantallas y alcance de precarga al navegar. | Prueba de integración en memoria y sin tarea humana. |
| `tst_appconfig` | Revisa las capas, la versión, tipos, rangos, perfiles y protección de un JSON deteriorado al guardar. | No mide la lectura o escritura en un archivo bloqueado por el sistema. |
| `tst_dashboard_snapshot` | Fija la salida de referencia de una secuencia 2D. Detecta cambios de contenido, etiquetas y estado. | Es una referencia de datos de prueba, no una comparación visual de todas las resoluciones. |
| `tst_dashboard_viewmodel` | Verifica diez gráficas, eje temporal, ventanas, alertas, etiquetas, límites Y y omisión de valores inválidos. | No prueba el pintado de Qt ni costo por fotograma. |
| `tst_datacleaner` | Asegura que rampa, ángulos, servos, faltantes y picos se marquen sin reescribir datos. Verifica reinicio del historial. | Las curvas sintéticas no validan los umbrales del computador de vuelo. |
| `tst_datatopic` | Verifica loopback, límites de clientes y cola, entrega TCP, mensajes v1 y sesión del disco. | La carga de red a largo plazo y la autenticación fuera de loopback son distintas. |
| `tst_deployment_check`, `app_self_test` | Comprueban que un fallo necesario da error y que el ejecutable genera un informe utilizable. | El informe no prueba Smart App Control ni la firma. |
| `tst_gui_frametime` | Mide dibujo a 50 Hz, costo frente a la duración, retardo de extremo a extremo y estabilidad en tiempo real. | La aprobación indica que se produjo la medición; cada umbral se compara por separado. El dibujo offscreen no incluye cuatro cámaras en pantalla. |
| `tst_lineframer` | Conserva finales de línea, acumula fragmentos válidos, acepta el límite exacto y descarta una línea excesiva una sola vez. | No observa el controlador físico serie. |
| `tst_logging` | Comprueba rotación y escritura de mensajes de la aplicación. | No simula un volumen de registros bloqueado o sin espacio. |
| `tst_main_shell` | Recorre controles, módulos, avisos, confirmaciones, configuración, reproducción y tamaños lógicos. | Una prueba de interacción sintética no reemplaza una sesión de operadores. |
| `tst_offline_map_smoke` | Levanta el mapa vectorial real, consulta sus servicios y verifica el cierre del árbol. | No mide WebGL, GPU ni tiempos de repintado de Cesium. |
| `tst_parser` | Verifica tramas de 15–17 campos, prefijos, espacios, valores opcionales y rechazo de conversiones corruptas e infinitas. | Separa formato válido de calidad física de los datos. |
| `tst_persistence` | Verifica precisión, ambos relojes, marcas y causas, manifiesto, eventos, crudo, compatibilidad y lectura acotada ante filas gigantes. | El éxito de vaciar un archivo no garantiza persistencia ante la pérdida súbita de energía. |
| `tst_process_supervisor` | Ejercita inicio, fallo, reinicios, gracia, rotación y avisos. Usa hijos y nietos reales y un control que queda huérfano a propósito. | Los casos de árbol de procesos y Job Objects específicos son de Windows. |
| `tst_quality_rules` | Revisa la configuración, límites, rampas a 5/50 Hz, escalones, ruido, cruce circular, falta de fix y determinismo. | Cubre señales sintéticas y perfiles publicados, no una campaña real. |
| `tst_rangechecker` | Valida estados normales, de aviso y críticos, umbrales configurados y rechazo de rangos incoherentes. | No certifica los límites operativos de aviónica. |
| `tst_sensordata` | Verifica precisión del transporte, round-trip, campos vacíos o inválidos y rechazo de datos ilegibles. | Prueba el formato, no RTT ni tráfico sostenido. |
| `tst_serial_reader` | El adaptador real falla con un puerto inexistente dentro del hilo correcto. El caso opcional usa un par virtual para probar fragmentación y descarte. | No retira el USB ni usa el computador de vuelo. |
| `tst_session_exit` | Salida normal completa y salida forzada que conserva lo que ya se había vaciado. | El proceso de prueba no bloquea el controlador ni el disco. |
| `tst_session_tools` | Compara reprocesos, reglas, conversión, precisión, herramientas, recuperación y protección frente a sobrescritura. | Las referencias deterministas no cubren todas las variantes de archivos editados a mano. |
| `tst_sessionclock` | Inicia cronómetro con la primera muestra, pausa al perder señal, reanuda, reinicia y verifica el formato. | Es un reloj lógico probado con eventos controlados. |
| `tst_telemetry_v1` | Comprueba tipos de mensajes, nulos con calidad, instantes, secuencia de reproducción y compatibilidad con la referencia. | Debe contrastarse con un consumidor para verificar el encuadre TCP. |
| `tst_theme` | Verifica contraste, estilos en puntos, guardado del tema y agrupación/reconocimiento de avisos. | Contraste y reglas de estilo no equivalen a una validación de accesibilidad con operadores. |
| `tst_trajectory_window` | Verifica zoom, bytes de textura, velocidad y tamaño de video, clic, arrastre, estela, ejes, modelo y miniaturas. | Ocho casos OpenGL se ejecutaron además en el entorno nativo de Windows con ventanas ocultas. |
| `tst_video_mailbox` | Comprueba resolución fuente, enlace/configuración, ausencia de trabajo sin tráfico, cierre, último cuadro y crecimiento bajo bloqueo. | Los cuatro UDP opcionales son sintéticos y no prueban el enlace de las cámaras reales. |
| `tst_view_buffers` | Verifica memoria acotada, extremos reales, picos, cercanía, densidad, tiempo monotónico, metros, escala y STL. | El punto de origen operativo sigue dependiendo de que el primer fix sea adecuado. |
| `test_attitude_rotation` | Revisa matriz ZYX contra una referencia y que la misma malla gire al entrar al modo software. | No verifica la correspondencia de ejes y signos del firmware real. |
| `test_cesium_render` | Un Cesium simulado verifica reposo, estela, recenter, faltantes, error de teselas y créditos. | La prueba ejecuta JS real con una simulación de Cesium; no mide CPU o GPU del navegador. |
| `test_config_contract` | Compara configuración con esquema y cubre orden, puerto y tipos incoherentes. | No reabre equipo, no aplica ajustes a un visor congelado. |
| `test_contract_v1` | Contrasta los mensajes C++ con el esquema y las decisiones de aceptación/rechazo del consumidor. | No mide ritmo, almacenamiento ni comportamiento bajo alta concurrencia. |
| `test_docs` | Detecta referencias rotas, inventarios derivados viejos y orígenes de aviso sin guía. | Los enlaces correctos no garantizan que todas las afirmaciones estén vigentes. |
| `test_legacy_fixtures` | Conserva encabezado, forma y recuento de los archivos históricos. | No es una prueba nueva con hardware o con sesiones largas reales. |
| `test_legacy_viewer_tcp` | Parte tramas en todos los cortes, reconecta, revisa formatos y archivos, evita duplicados y conserva la conexión con escritura fallida. | No perfila los eventos Qt del visor con 200 Hz en pantalla. |
| `test_license` | Comprueba licencia, avisos, versión, nombre y tratamiento del parámetro de firma. | No constituye revisión jurídica ni firma con un certificado real. |
| `test_map_child_job` | Mata el servidor de prueba y comprueba el destino de sus nietos. El control demuestra el problema sin Job Object. | Solo cubre Windows. |
| `test_map_launch_security` | Comprueba precedencia de ejecutables, configuración local, ausencia de descarga implícita, rechazo de puerto ocupado, anuncio del puerto del hijo y limpieza si falla la apertura de Waitress. | No certifica la identidad del contenido web cargado en el visor. |
| `test_map_server_routes` | Verifica estáticos y errores de ruta, teselas vectoriales y un MBTiles raster servido por un proceso Waitress. | El MBTiles pequeño de prueba no mide concurrencia de render ni cobertura de campo. |
| `test_packaging_tools` | Revisa hashes, inventario, iconos, reproducibilidad, actualización y fallos de la lógica de comprobación en Sandbox. | Varias comprobaciones inspeccionan código o archivos. Un `PASS` no equivale a ejecutar un instalador firmado. |
| `test_pywindow_telemetry` | Verifica reensamblado, reconexión, reinicio de sesión, recepciones v1 y campos CSV ausentes. | Ejecuta el servidor/cliente con un doble de ventana, sin pywebview real. |
| `test_session_schema` | Valida sesiones, reglas, estados y archivos; comprueba error o aviso ante datos incoherentes. | No fuerza un daño real del almacenamiento. |
| `test_tools` | Comprueba simuladores reproducibles, parámetros, fan-out de video, cliente de referencia y perfil de la misión simulada. | No usa una cámara ni el computador de vuelo en las comprobaciones de herramientas. |
| `test_viewer_exit` | Comprueba código de salida, vaciado de salida y orden de cierre de WebEngine. | No abre el visor empacado con Chromium y hardware en esta prueba. |
| `test_viewer_freeze` | Comprueba el hook de OpenGL por software y la configuración del empaquetado. | No mide FPS sin GPU ni simula todos los controladores. |
| `test_viewer_resources` | Verifica precedencia de STL, ubicación junto al programa y recursos de un paquete simulado. | No certifica que cualquier STL importado sea correcto. |
| `test_viewer_security` | Inspecciona ajustes WebEngine, el sandbox y la dependencia de Waitress en la ruta de producción. | No es una revisión de vulnerabilidades del navegador o del resto de dependencias. |

### Rendimiento medido

Las mediciones de redibujado se hicieron con la ventana de 1280 × 720 fuera de pantalla y datos sintéticos. La última prueba de historial cargó 361.040 muestras de 120 minutos de telemetría en 25–47 segundos según la vista. La tasa de referencia era de 50 Hz. Los percentiles de estos ensayos cortos son sensibles a la carga del equipo. El temporizador de la vista puede atender una actualización antes de la llamada a refresco instrumentada, por lo que el redibujado completo es la referencia para comparar con el objetivo de 16 ms.

| Prueba | Antes | Después | Lectura |
|---|---|---|---|
| Ventana de 60 s con 120 min de historial | Roll tenía 1.009 puntos. Refresco p95 11,29 ms. Redibujado p95 7,0 ms. | Roll tenía 505 puntos. Refresco p95 6,15 ms. Redibujado p95 5,5 ms. | El ahorro viene de acotar los puntos al seguir datos en vivo. Se conserva la precarga lateral para navegar y para dibujar la línea si solo queda una muestra visible. |
| Ventana «Máx» con 120 min de historial | 507 puntos de Roll. Redibujado p95 18,7 ms. Refresco p95 8,43 ms. | 505 puntos, redibujado p95 16,8 ms, refresco p95 6,82 ms. En la repetición previa se observaron 15,5 ms a 120 min y 18,8 ms a 60 min. | La cantidad dibujada se mantiene acotada. El historial resumido se recorre por cubetas y el costo de pintar fluctúa. El p95 sigue superando 16 ms en parte de las ejecuciones. |
| Tiempo de cuadro 2D a 50 Hz, 10 s | p95 7,6 ms, p99 20,5 ms. Retraso del bucle p95 6,0 ms. | p95 7,4 ms, p99 8,3 ms. Retraso p95 16,0 ms. | El p95 de redibujado quedó bajo 16 ms en este ensayo. El retraso del bucle empeoró en esta repetición. |
| Trama serie simulada hasta verla en la gráfica, 50 Hz | p95 86,8 ms, máximo 105,7 ms. | p95 68,9 ms, máximo 87,0 ms. La entrega al hilo de la interfaz registró p95 25,6 ms. | Cumple el objetivo p95 < 100 ms de TC-PERF-03 en este banco sintético. |
| Memoria privada de las gráficas tras cargar 120 min | +17 MiB en «Máx», +18 MiB en 60 s. | +16 MiB en «Máx», +17 MiB en 60 s respecto al inicio. | La serie carga cada intervalo a resolución acotada. La memoria del proceso conserva historial resumido. |
| Estabilidad de la captura sintética a 50 Hz durante 2 min | La primera medición se solapó con una compilación, lo que impide comparar su CPU y sus tiempos directamente. | Se graficaron las 6.060 muestras tras vaciar la cola. La CPU del proceso fue 29,6 % y 30,9 % de un núcleo, la memoria privada subió 3,1 y 5,7 MiB y el redibujado p95 fue 7,1 y 7,4 ms. | El retraso p95 del bucle fue 22 y 21 ms. El ensayo termina cuando confirma la entrega de todas las muestras y no sustituye la prueba de 2 h. |
| Cuatro flujos H.264 por UDP, FFmpeg 8.1.1 a 640 × 360 | El registro JUnit del primer intento se cayó durante mensajes concurrentes de QtTest. | 30,0 fps entregados por cada canal durante 20 s, sin descartes por el buzón con la interfaz libre. Durante 5 s de bloqueo se descartaron cuadros antiguos en cada canal y la memoria privada creció 3 MiB. | Las cifras corresponden al proceso de prueba y a la entrega a la interfaz. Los emisores sintéticos tienen un plazo y el registro JUnit se serializa. [Código de JUnit en Qt 6.7.3](https://raw.githubusercontent.com/qt/qtbase/v6.7.3/src/testlib/qjunittestlogger.cpp#L232-L261). |

El mapa vectorial se probó con un MBTiles planetario real en loopback. El primer intento detectó que el puerto de Waitress estaba abierto antes de que el servidor pudiera contestar solicitudes. Tras el cambio, la página respondió en 4,8 s, la salud de TileServer-GL dio HTTP 200 y el mismo servicio entregó una tesela PNG a través de la ruta de Flask. El cierre terminó Python y sus cuatro descendientes y liberó ambos puertos. Los casos Python cubren el fallo de arranque de TileServer y el cierre del hijo si falla la apertura de Waitress.

**Pendiente de validación**

- **Fiabilidad de adquisición y grabación:** retirada física de USB, 200 Hz con el computador de vuelo, disco lleno en mitad de REC, desaparición de un volumen y recuperación ante E/S detenida. El cierre y varias acciones interactivas aún utilizan llamadas síncronas hacia adquisición.
- **Presión prolongada de telemetría en vivo:** medir y acotar las señales pendientes del hilo gráfico cuando la interfaz queda ocupada durante más tiempo que el bloqueo sintético. Verificar que la captura y los consumidores mantienen el orden y el volumen requeridos.
- **Rendimiento operativo:** completar TC-PERF-02 con 50 Hz y cuatro cámaras a 30 fps durante 2 h en la misma aplicación, p95 < 16 ms y estabilidad de memoria ±5 % tras la primera hora. Medir el consumo de Cesium en un navegador real y el comportamiento del modo «Máx» con pantalla activa.
- **Cobertura de entorno:** validar la experiencia completa con operadores, hardware de vuelo, cámaras reales e instalador firmado. La compilación y las ejecuciones de esta auditoría se hicieron en Windows; las ejecuciones Linux de otras secciones corresponden a revisiones anteriores.

## 23. Modo vuelo, recuperación, video grabado e inglés (2026-12-26)

Pedido del equipo: revisar los cambios sin confirmar del 2026-12-12 y añadir las funciones propuestas. Equipo de desarrollo
(Windows 11, Qt 6.7.3 MinGW, ffmpeg 8.1.1), com0com COM4 → COM5.

| ID | Prueba | Resultado | Estado |
|---|---|---|---|
| R-216 | Revisión de los cambios sin confirmar (§20 a §22) | Leído el código línea a línea: sin datos aleatorios, de demostración ni valores de relleno en lo que se muestra; lo ausente es «—». Un efecto no deseado: las gráficas 2D reservaban su tamaño preferido y solo se veían 4 de 10 en 1280×720. Corregido (`FitScrollArea`), con prueba | ✅ `c7bf324`, `ec19d5f` |
| R-217 | Fases del vuelo (`tst_flight`) | Vuelos calculados con las ecuaciones del movimiento, de 1 a 50 Hz, con y sin ruido, y con periodos que no dividen la ventana (1,02 s; 0,92 s; 2,1 s). Apogeo a menos de 2,5 m más el ruido. Sin fases inventadas con ±5 m de ruido, picos, cortes de señal, órbita, golpe transónico de 0,4 s, primera lectura mala, puesta a cero del barómetro, ráfagas o la aplicación abierta en pleno vuelo | ✅ |
| R-218 | Vuelo de cohete sonda por puerto serie, en pantalla | `--mission sounding --crc`: apogeo real 914 m, medido 913 m; velocidad máxima 117 m/s (real 120); aterrizaje detectado; sesión válida con `validate_session.py`. Ventanas de modo vuelo, gráficas y público revisadas en español y en inglés | ✅ |
| R-219 | Código QR | 5 códigos (versiones 1 a 10) leídos con un decodificador independiente (OpenCV). El dibujo exacto queda fijado en la prueba | ✅ |
| R-220 | Cámaras grabadas (`tst_flight_app`, con ffmpeg real) | Empezar y parar de grabar deja menos de 0,7 s entre imágenes (la primera versión reiniciaba ffmpeg: más de 5 s sin imagen y el video 5 s desfasado, medido por la revisión). El archivo dura lo grabado (±1 s) y su hora de inicio es la del primer paquete | ✅ |
| R-221 | Informe PDF, KML y comparación | PDF de 2 páginas revisado a la vista; KML bien formado con sus 4 marcas; OpenRocket en pies convertido a metros y alineado por el despegue | ✅ |
| R-222 | Vista del celular | Sin clave, 403; otra ruta, 404; POST, 405; petición de 9 KB, 400; clave nueva en cada arranque | ✅ en este equipo; ⚠️ falta con un teléfono real y el Firewall |
| R-223 | Revisión independiente del código nuevo (3 revisores y un verificador que intentó refutar cada hallazgo) | 25 defectos confirmados y corregidos. Los de cálculo, protocolo, archivos y órdenes tienen prueba de regresión; los de presentación se comprobaron leyendo el código. Los más serios: referencia de la rampa que no se recuperaba, estimación de caída con un GPS antiguo y el video desfasado | ✅ `7f7651b` |
| R-225 | Segunda revisión independiente, sobre las correcciones (2 revisores y un verificador) | 18 defectos confirmados y corregidos, entre ellos un cierre inesperado con cohetes de dos etapas, introducido al corregir la primera ronda. Las pruebas nuevas del seguimiento fallan con el código anterior | ✅ |
| R-226 | 2 400 vuelos aleatorios contra el seguimiento | De 1 a 200 Hz, con ruido, tramas perdidas, entrega a bloques, cortes de señal, ritmo o pérdidas distintos en la rampa, piloto y principal, y térmicas. Los que pasan de 40 m y no pierden la señal al despegar: secuencia y altura máxima correctas en todos. La hora del despegue falla más de lo previsto en 2, con una baliza muy lenta en la rampa; la velocidad de caída tiene un pico en 11, con una radio que retiene un segundo entero | ✅ |
| R-228 | Interfaz parada al aparecer la franja de avisos (visto en la misión orbital: unos 25 s; la adquisición no perdió tramas) | Con la franja, el título del eje vertical no cabía y Qt Charts lo recortaba letra por letra en cada cambio de eje: hasta 47 ms por refresco y gráfica, con diez gráficas. Los títulos se ajustan ahora una vez por cambio de tamaño: de 2 a 5 ms casi siempre, 8 ms como máximo, de 150 × 120 a 420 × 400. Prueba `axisTitlesAlwaysFit` | ✅ |
| R-229 | Tercera revisión independiente (2 revisores y un verificador) | 9 defectos confirmados y corregidos, con prueba. El más serio, introducido en la segunda ronda: con una cámara que no envía paquetes MPEG-TS enteros (la orden que documentaba el proyecto) la grabación se partía en decenas de archivos | ✅ |
| R-230 | Misión orbital completa en pantalla con el mapa | El mapa se aleja con el ascenso, recentra durante las dos vueltas y mantiene la estela; sesión válida | ✅ |
| R-227 | Vuelo completo en pantalla: 4 cámaras a 720p30, REC, mapa real de 69,9 GB, voz y vista del celular | `sounding` por COM4 → COM5 a 5 Hz: apogeo 912 m (real 914), 73 % de un núcleo y 269 a 274 MB durante el vuelo, 4 videos de 88,7 s, sesión válida y cierre ordenado. La página del celular se siguió en vivo en un navegador de 375 × 812. La voz se activó sin errores en el registro (nadie la escuchó) | ✅ |
| R-224 | Interfaz en inglés | 589 textos; `update_translations.py --check` sin pendientes; recorrido en pantalla | ✅ |

**Pendiente de validación:**

- Vuelos de menos de unos 40 m: con los valores por defecto (`flight.liftoffHeightM`, 15 m) pueden no detectarse.
- Todo el modo vuelo con un vuelo real: los umbrales vienen de vuelos calculados, no de sesiones de vuelo.
- La trama ampliada y las órdenes (ICD §2.3 y §2.4) con el equipo de aviónica: hoy solo las habla el simulador.
- La vista del celular con teléfonos reales en la red del lanzamiento, y la voz con el ruido del campo.
- La exportación de OpenRocket con archivos del equipo: probada con su formato documentado, no con un proyecto real.
