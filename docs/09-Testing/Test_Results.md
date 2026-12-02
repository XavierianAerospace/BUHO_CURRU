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
  - La conexión `WindowManager` ↔ `SensorManager` de la grabación REC no tiene prueba automatizada (`WindowManager` depende de las ventanas). Sí la tiene el escritor de grabaciones.
- **SEG-01 con la aplicación completa** (`Get-NetTCPConnection` con la app en marcha): la clase real está probada. La app crea el servidor al abrir una ventana de gráficas.
- **DAT-12 con el `.exe` de PyInstaller:** el código ya no usa `__file__`, pero falta compilar `FRECCIA_XAE.exe` y comprobarlo.
- **Rendimiento con clientes TCP reales y con hardware.**
- **CI de GitHub:** sin publicar la rama.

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

- **Hardware real:** desconexión y reconexión física del USB (COM-05) y adquisición a 200 Hz con el computador de vuelo. Sin un par de puertos virtuales (com0com) tampoco se probó la lectura real de datos (`SerialReader::onReadyRead`).
- **Interfaz:** el tiempo de cuadro en el equipo real (R-81 es offscreen) y la sesión guiada de GUI con el equipo, también con `ui.shell` y la vista 3D.
- **Visores con ventana:** el mapa offline con su ventana pywebview y el visor heredado (WebEngine) tras los cambios de SEG-04 no se abrieron: no se abren ventanas en el equipo del usuario sin una sesión guiada. Están probados por código, con `--headless` el mapa y con pruebas de texto el visor.
- **Python de Microsoft Store:** sus hijos (TileServer-GL) salen del Job Object. Al detener el mapa se terminan (R-73), pero si la aplicación se cerrara de forma anómala podrían quedar vivos. Con un Python de python.org no pasa (`map.python`).
- **Cola hacia la interfaz:** las muestras viajan al hilo de la interfaz por la cola de eventos de Qt, que no está acotada. Si la interfaz se bloquea mucho tiempo, esa cola crece (a 200 Hz, unas 12.000 muestras por minuto). La adquisición y el disco no se ven afectados. No se ha medido el consumo de memoria en ese caso.
- **CI de GitHub:** sin publicar la rama.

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
- **CI y Linux:** el reproceso determinista y el validador de esquemas corren en `ctest` y `pytest`, pero la CI de GitHub no se ha ejecutado (rama sin publicar) y TC-REG-02 pide también Linux.
- **Interfaz:** los controles de reproducción y el eje de tiempo de la vista 3D (OpenGL) no se han usado con una persona ni con pantalla; la vista 3D no se prueba offscreen.
- **Parquet:** no implementado (dependencia nueva, requiere autorización).
- **Identificador de sesión:** la sesión del contrato v1 (puerto 5010) y la de disco aún no comparten identificador.
