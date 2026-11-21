# Resultados de pruebas

Secciones: [Auditoría AS-IS (2026-11-20)](#1-ejecutadas) · [Etapa 0: red de pruebas de caracterización (2026-11-21)](#3-etapa-0--red-de-pruebas-de-caracterización-2026-11-21) · [Etapa 1: corrección de problemas críticos (2026-11-21)](#4-etapa-1--corrección-de-problemas-críticos-2026-11-21)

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
