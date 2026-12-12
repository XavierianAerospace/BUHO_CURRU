# Documento 9 — Auditoría de rendimiento (Fase VII)

> Regla aplicada: **no se proponen optimizaciones sin un problema identificado** y **no se inventan mejoras porcentuales**. Las cifras "medidas" provienen de ejecuciones reales; las demás se marcan como análisis o pendientes.

## 1. Entorno de medición

| Elemento | Valor |
|---|---|
| Equipo | Windows 11 Pro 10.0.26200 (máquina de desarrollo del equipo) |
| Compilador / Qt | MinGW 11.2 (Qt Tools) · Qt 6.7.3 `mingw_64` · build **Release** |
| Código | Fuentes de producción **sin modificar** (`DataCleaner.cpp`, `FileHelper.cpp`, `SensorData.h`) compiladas en un arnés aparte ([evidence/cpp](evidence/cpp/main.cpp)) |
| Almacenamiento | Directorio temporal del usuario (SSD); antivirus en tiempo real activo (no desactivado) |
| Repeticiones | P1: 3.000 muestras; P1b: 1.000 por componente; P2: 50 repeticiones por tamaño |

## 2. Resultados medidos

| ID | Métrica | Método | Resultado | Problema | Optimización propuesta | Resultado esperado (criterio, no promesa) |
|---|---|---|---|---|---|---|
| P1 | Coste síncrono por muestra (raw + limpieza + processed + sesión) | Cronómetro `steady_clock` sobre 3.000 muestras | **7.396–8.363 µs/muestra** (2 ejecuciones) | Ejecutado en el hilo GUI en producción (REN-01) | Archivo abierto por sesión + escritura bufferizada en hilo dedicado | ≤ 200 µs/muestra en el hilo GUI (criterio de aceptación de la Etapa 1) |
| P1b | `FileHelper::appendRawData` | 1.000 llamadas | **7.649 µs/llamada** | `create_directories` ×2 + `exists` + `peek` + open/close por muestra | Ídem | — |
| P1b | `FileHelper::appendCleanData` | 1.000 llamadas | **238 µs/llamada** | open/close por muestra | Ídem | — |
| P1b | `DataCleaner::clean` | 1.000 llamadas | **38 µs/llamada** | No es cuello de botella (REN-10) | Ninguna por rendimiento (sí por corrección: DAT-01) | — |
| P2 | Copia del historial al `QScatterDataArray` por muestra | 50 repeticiones | 1.000 pts: 0,007 ms · 10.000: 0,072 ms · 36.000: **0,407 ms** | Crece O(n) por muestra → O(n²) acumulado (REN-03); el coste de render no está medido | Actualización incremental + submuestreo | Coste por muestra independiente de la duración |
| D1 | Tamaño del despliegue `windeployqt` | `windeployqt --release --compiler-runtime` | **35 archivos / 69 MB**; opcionales: `opengl32sw.dll` 20,6 MB, `Qt6Pdf.dll` 10,0 MB, `D3Dcompiler_47.dll` 4,2 MB | REN-09 | `--no-opengl-sw`, excluir plugin `qpdf` si no se usa | Paquete funcional en equipo limpio (validar renderizado por software antes de excluir `opengl32sw`) |
| D2 | Arranque del paquete con `PATH` limpio (offscreen) | Proceso lanzado 5 s | Vivo, **25 MB** de *working set* en la ventana de inicio | — | — | Línea base para comparar |
| B1 | Tiempo de compilación desde cero (`develop`, Release, Ninja, 8 hilos) | `cmake --build` | **26 s** (`origin/main`: 16 s) | — | — | Línea base de CI |
| W1 | Render continuo del mapa | `viewer.scene.requestRenderMode` en navegador | `false` | Render a la frecuencia de pantalla aunque no haya cambios (REN-07) | `requestRenderMode: true` + `requestRender()` al recibir datos | CPU/GPU en reposo cercano a 0 (medir en Etapa 5) |

Derivado de P1 (cálculo, no medición): con ~8 ms de E/S por muestra en el hilo GUI, el techo teórico es ≈ 120–135 muestras/s **antes** de dibujar nada; a 50 Hz la E/S consumiría ≈ 40 % del hilo GUI.

## 3. CPU y memoria (análisis de código; medido en la Etapa 5: ver §8)

| Riesgo | Evidencia | Hallazgo |
|---|---|---|
| Series 2D sin límite + `SeriesAnimations` | `widget.cpp:135,479` | REN-02 |
| `pointHistory` sin límite y reconstrucción completa | `Graph3DWindow.cpp:139-160` | REN-03 |
| `vectorData` sin límite y sin uso | `SensorManager.cpp:92` | DAT-19 |
| Muestras Cesium sin límite (`SampledPositionProperty`) | `script.js:120` | REN-07 |
| 3 parseos de la misma muestra en C++ | `SensorManager.cpp:59-81`, `widget.cpp:459`, `Graph3DWindow.cpp:129` | REN-04 |
| Copias de frame: `image.copy()` + `convertToFormat` + `glTexImage2D` por *paint* | `VideoManager.cpp:221`; `CameraWidget.cpp:130-162` | REN-05 |
| Cálculo de timestamps con `std::put_time` por muestra aunque solo se usan en la primera | `DataCleaner.cpp:32-40` | Menor (incluido en los 38 µs medidos) |
| `QtWebEngine` importado sin uso en el visor PyWindow | `PyWindow/client_viewer.py:38-39` | REN-08 |
| `std::localtime` (no reentrante) | `DataCleaner.cpp:36` | Sin impacto hoy (un solo hilo) |

## 4. Rendimiento de interfaz

| Aspecto | Situación | Riesgo |
|---|---|---|
| Tiempo de inicio | Inicio rápido (ventana simple); la ventana 3D arranca 4 receptores de video | Bajo |
| Operaciones bloqueantes en GUI | E/S por muestra (P1), `waitForStarted()` del visor (hasta 30 s por defecto), replay CSV síncrono, `QProcess` | Alto |
| Actualización de widgets | 10 gráficas × (`append` + `setName` + rango de ejes + etiqueta) por muestra; sin agrupar a una frecuencia de refresco | Medio |
| Grandes volúmenes | Replay de un archivo largo publica todas las filas de golpe | Alto |

## 5. Rendimiento de comunicaciones

| Aspecto | Situación |
|---|---|
| Latencia | Serie → GUI: dominada por E/S síncrona (~8 ms medidos). GUI → Python: TCP loopback + re-parseo (no medido) |
| Frecuencia | Desconocida en vuelo real **[PENDIENTE]**; simulador 5 Hz |
| Tamaño de paquete | ~150 B por muestra (TCP); video ~2 Mbps por cámara (según comando de referencia) |
| Serialización | CSV con decimales fijos (`QString::number`) y re-parseo en cada consumidor |
| Colas | Señales encoladas sin límite (telemetría y frames) |
| Conexiones innecesarias | `flush()` por mensaje y cliente |

## 6. Rendimiento de Docker

No aplica: no existe configuración Docker (DKR-01). Objetivos para la implementación en el [Plan Docker](../08-Deployment/Develop_Docker_Plan.md#6-rendimiento-objetivos-medibles).

## 7. Plan de perfilado (Etapa 5)

| Qué | Herramienta | Escenario | Métrica |
|---|---|---|---|
| CPU por hilo | Windows Performance Recorder / `perf` (Linux CI) | Simulador a 10, 50 y 200 Hz durante 2 h | % CPU hilo GUI; muestras perdidas |
| Memoria | Process Explorer / heaptrack (Linux) | Ídem + 4 cámaras | Crecimiento MB/h |
| Frame time UI | `QElapsedTimer` instrumentado en `paintEvent` + `QSG_RENDER_TIMING` donde aplique | Ídem | p95 < 16 ms |
| Latencia extremo a extremo | `t_rx_mono` → render (marcadores en logs) | 50 Hz | p95 < 100 ms |
| Video | fps de entrada vs fps mostrados, frames descartados | 4×30 fps | Descartes = 0 con GUI libre |
| Cesium | CPU/GPU en reposo y con 10 Hz | Mapa abierto 30 min | Uso en reposo |

## 8. Resultados de la Etapa 5

Medido en la rama `feature/modernizacion`, offscreen, en el equipo de §1 conectado a la red. Detalle y método en [Test_Results §8](../09-Testing/Test_Results.md#8-etapa-5--optimización-2026-12-02).

| Riesgo de §3–§5 | Antes (medido) | Después (medido) |
|---|---|---|
| Series 2D sin límite y con animaciones (REN-02) | 1 s de datos a 50 Hz costaba 0,3 s con 1 min de sesión y 0,6–0,76 s con 10 min; +140 MB a los 15 min | Un refresco de las 10 gráficas, 8–12 ms con 1 o 120 min de datos; +20 MB a las 2 h |
| Actualización de widgets por muestra (§4) | 10 gráficas × (punto, leyenda, ejes) por muestra | Refresco agrupado, 40 Hz como máximo; latencia serie → gráfica p95 77–82 ms (antes 53 ms) |
| Frames sin contrapresión (REN-05) | +396 MB con la interfaz bloqueada 5 s (4×30 fps) | +4 MB; con 4 flujos reales, 30 fps mostrados por cámara |
| Trayectoria 3D reconstruida por muestra (REN-03) | O(n) por muestra | Carga por partes y acotada; dibujo sin medir |
| Cesium dibujando sin parar (REN-07) | `requestRenderMode = false` | `true`, un dibujo por dato, y sin bucle continuo en reposo: 13,1 % → 0,8 % de un núcleo (R-196) |
| Soak 2 h | — | +21,9 MB, 0 muestras perdidas, CPU mediana 33 % de un núcleo sin crecer; episodios en los minutos 4–40 y 52–54 sin causa comprobada |
