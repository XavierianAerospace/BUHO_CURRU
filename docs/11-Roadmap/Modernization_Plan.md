# Documento 12 — Plan de modernización (Fase XVIII)

> Esfuerzos en **persona-semana (ps)**: estimaciones para 1–2 desarrolladores con conocimiento del código, **no mediciones**. Cada etapa termina con pruebas verdes en CI y documentación actualizada; no se avanza acumulando cambios sin validar.

## Vista general

```mermaid
flowchart LR
    E0["E0 Línea base<br/>1–1,5 ps"] --> E1["E1 Críticos<br/>2–3 ps"] --> E2["E2 Arquitectura<br/>4–6 ps"] --> E3["E3 Datos<br/>2–3 ps"] --> E4["E4 Interfaz<br/>3–4 ps"] --> E5["E5 Optimización<br/>1–2 ps"] --> E6["E6 Distribución<br/>2–3 ps"] --> E7["E7 Documentación<br/>1 ps + continua"]
    E2 -. "PoC Docker y mapa en paralelo" .-> E6
```

Total orientativo: **16–23,5 ps**. Las etapas 3–5 pueden solaparse parcialmente una vez estable la Etapa 2.

---

## Etapa 0 — Conservación y línea base

| Campo | Contenido |
|---|---|
| Objetivos | Congelar el estado auditado; crear la red de seguridad antes de tocar lógica |
| Archivos afectados | `.gitignore`, `.gitattributes`, `CMakePresets.json`, `.github/workflows/ci-windows.yml`, `tests/` (nuevo), `tools/` (copias de simulador/verify), `docs/` |
| Cambios | Tags `baseline-2026-11-*`; PR de sincronización de `main` (Doc 10 §4); `git rm --cached` de `build/`, IDE, `__pycache__`; CI que compila `develop` (Release, MinGW 11.2, Qt 6.7.3) y ejecuta pruebas; **pruebas de caracterización** que fijan el comportamiento actual (incluido el defectuoso) del parser, `DataCleaner` y formatos CSV, usando el arnés de evidencias como base; inventario de dependencias (`requirements.txt` con versiones observadas) |
| Dependencias | Aprobación de los 5 puntos del [Informe ejecutivo §5](../00-Overview/Executive_Summary.md#5-decisiones-que-requieren-aprobación-antes-del-momento-b) |
| Riesgos | Bajo; el `git rm --cached` puede sorprender a quien abra Qt Creator con rutas antiguas (documentar) |
| Esfuerzo | 1–1,5 ps |
| Pruebas | CI verde; las pruebas de caracterización reproducen E1–E8 |
| Resultado esperado | Repositorio limpio, reproducible, con red de pruebas |
| Criterios de finalización | `git ls-files build` vacío; CI compila y ejecuta ≥ 20 pruebas; tags creados; README mínimo de compilación |

**Estado (2026-11-21):** ejecutada en la rama `feature/modernizacion`, que no está fusionada. Resultados en [Test_Results §3](../09-Testing/Test_Results.md#3-etapa-0--red-de-pruebas-de-caracterización-2026-11-21).

| Criterio | Estado |
|---|---|
| `git ls-files build` vacío | ✅ en la rama |
| CI compila y ejecuta ≥ 20 pruebas | ✅ En GitHub desde el 2026-12-03 (R-169): compila con avisos como errores y pasan las 31 entradas de `ctest` y 142 pruebas Python |
| Tags creados | ⚠️ creados en local, sin publicar |
| README mínimo de compilación | ✅ |
| PR de sincronización de `main` (Doc 10 §4) | ⏸️ aplazado a petición del usuario: no tocar las ramas principales hasta revisar todo |

## Etapa 1 — Corrección de problemas críticos

| Campo | Contenido |
|---|---|
| Objetivos | Eliminar pérdida/alteración de datos, fallos de comunicación, exposición de red e indicadores falsos — **sin cambiar la arquitectura** |
| Hallazgos | DAT-01…12, DAT-17, COM-01/02, SEG-01, UI-01/03/04/10, REN-01, COD-02, ARQ-04, ARQ-08 |
| Archivos afectados | `DataCleaner.*`, `FileHelper.*`, `SensorManager.*`, `SensorData.h`, `DataTopic.cpp`, `widget.cpp`, `Graph3DWindow.cpp`, `InicioWindow.cpp`, `TopToolbar.cpp`, `WindowManager.cpp`, `main.cpp`, `RangeChecker.h`, `CMakeLists.txt` (qrc), `Source_Py/client_viewer.py`, `PyWindow/client_viewer.py` |
| Cambios | (1) Limpieza: eliminar imputación/fabricación; marcar en vez de sustituir; ángulos circulares; servo 0° válido. (2) Persistencia: precisión completa, columnas GPS por muestra, encabezados correctos, archivo abierto por sesión con `flush` periódico y cierre en `aboutToQuit`, sin `create_directories` por muestra; rutas en `QStandardPaths`. (3) Parser estricto con estado y bitácora de líneas descartadas. (4) "Reiniciar" sin registro en ceros; estado Rx coherente tras replay. (5) `DataTopic` en 127.0.0.1 y límite de clientes. (6) Visor heredado: buffer de línea, reconexión, CSV en carpeta de usuario, orden de Euler correcto. (7) Quitar indicadores falsos (mostrar "—"). (8) Opción "solo mapa" no cierra la app. (9) Recursos en `.qrc`. (10) Umbral de presión configurable (perfil Bogotá) |
| Dependencias | Etapa 0 |
| Riesgos | Medio: cambios en formatos CSV → mantener lector legacy de `clean_session_*` para "Ver antiguos" |
| Esfuerzo | 2–3 ps |
| Pruebas | Unitarias de E1–E8 invertidas (ahora deben pasar); prueba de cierre (`exit-test` → archivo completo); framing TCP con cortes en todos los bytes; integración serie con simulador; prueba de bind (`Get-NetTCPConnection`) |
| Resultado esperado | Datos íntegros y trazables con la UI actual |
| Criterios de finalización | Todos los criterios de aceptación de los hallazgos CRÍTICO/ALTO de datos y comunicación en verde; ≤ 0,2 ms/muestra de E/S en el hilo GUI |

**Estado (2026-11-21):** ejecutada en la rama `feature/modernizacion`, que no está fusionada. Commits `eecf83f` (datos), `669cb50` (SEG-01), `e0ce08c` (visores) y `3e4b93a` (interfaz). Resultados en [Test_Results §4](../09-Testing/Test_Results.md#4-etapa-1--corrección-de-problemas-críticos-2026-11-21) y estado por hallazgo en el [registro](../01-Audit/Findings_Register.md#seguimiento-de-la-modernización).

| Criterio | Estado |
|---|---|
| Criterios de aceptación CRÍTICO/ALTO de datos y comunicación | ✅ con pruebas automáticas: DAT-01…11, DAT-08, COM-01/02, SEG-01 (clase real). ⚠️ DAT-12 falta comprobarlo con el `.exe` |
| ≤ 0,2 ms/muestra de E/S en el hilo de la interfaz | ✅ 13–14 µs medidos |
| Pruebas E1–E8 invertidas | ✅ |
| Prueba de cierre (`exit-test` → archivo completo) | ✅ normal y forzado |
| Framing TCP con cortes en todos los bytes | ✅ 121/121 |
| Integración serie con simulador | ⏸️ requiere un par de puertos virtuales (com0com); queda con TC-INT-01 |
| Prueba de *bind* con `Get-NetTCPConnection` sobre la app completa | ⏸️ la clase real está probada en loopback; falta con la app en marcha (sesión guiada de GUI) |
| Interfaz (UI-01/03/04/10) | ⚠️ por código y pruebas de componentes; falta la sesión guiada de GUI |

## Etapa 2 — Reorganización arquitectónica

| Campo | Contenido |
|---|---|
| Objetivos | Monolito modular hexagonal (ADR-0001), bus tipado (ADR-0003), configuración (ADR-0008), supervisor (ADR-0007), shell |
| Hallazgos | ARQ-01/02/03/05/06/07/09, COD-01/03/04/05/06/07, COM-04/05/09/10, REN-04 |
| Archivos afectados | Nuevo `src/core`, `src/infrastructure`, `src/app`; migración de todas las clases actuales (tabla de mapeo en [Doc 11 §5](../02-Architecture/Target_Architecture.md#5-estructura-del-repositorio-propuesta-fase-xi)); `services/map` |
| Cambios | Extraer `TelemetrySample`, parser, reglas y sesión a `buho_core`; `SerialSource` en hilo con máquina de estados; `CsvSessionRepository` en hilo; `TelemetryBus`; `AcquisitionService` y `SessionService` (grabación/cronómetro/diálogo serie independientes de vistas); `ProcessSupervisor` (Job Object); `AppConfig` con perfiles; shell `QMainWindow` que aloja las vistas actuales sin rediseño visual aún; eliminar singletons; retirar código muerto verificado; PoC del mapa (ADR-0005) y PoC Docker (ADR-0009) |
| Dependencias | Etapa 1 |
| Riesgos | Alto (refactor amplio) → mitigado con pruebas de caracterización, PRs pequeños por módulo, *feature flags* para el shell |
| Esfuerzo | 4–6 ps |
| Pruebas | Unitarias del núcleo (≥ 80 % de líneas en `core`), contrato v1, integración serie/replay/simulador, apagado sin procesos residuales |
| Resultado esperado | Núcleo testeable sin GUI; GUI libre de E/S |
| Criterios de finalización | Test de dependencias: `core` no incluye QtWidgets/QtNetwork/FFmpeg; 0 singletons; ninguna función nueva > 80 líneas; GUI p95 < 16 ms con simulador a 50 Hz |

**Estado (2026-11-22):** ejecutada en la rama `feature/modernizacion`, que no está fusionada, con lo pendiente que se indica abajo. Primera parte: `8cc66ae` (núcleo), `7a71938` (bus), `f32721e` (raíz de composición), `93cb058` (hilo de adquisición), `cf335a0` (diálogo serie), `366de9f` (comprobaciones de arquitectura). Segunda parte: `e65eb1d` (configuración), `e3ae3dd` (procesos y mapa offline), `ea5136b` (ventana principal), `a813e85` y `66a7eee` (ventana 2D), `70eef82` (seguridad y duplicados), `371cd66` (contrato v1) y `d46f085` (tiempo de cuadro). Resultados en [Test_Results §5](../09-Testing/Test_Results.md#5-etapa-2--reorganización-arquitectónica-2026-11-22) y estado por hallazgo en el [registro](../01-Audit/Findings_Register.md#seguimiento-de-la-modernización).

| Criterio | Estado |
|---|---|
| Test de dependencias del núcleo | ✅ `core_dependencies` en CTest; detecta un núcleo con violaciones (R-54) |
| 0 singletons | ✅ `no_singletons` en CTest (R-55) |
| Ninguna función nueva > 80 líneas | ✅ 0 de 179, con un conteo heurístico (R-67). Las 5 funciones largas ya existían; partir la ventana 2D es COD-01, pendiente |
| GUI p95 < 16 ms con el simulador a 50 Hz | ⚠️ aproximación offscreen: redibujado completo p95 4,8–4,9 ms (R-81). Falta en el equipo real. Además, un bloqueo de 500 ms de la interfaz no retrasa ni pierde muestras a 200 Hz (R-56) |
| Unitarias del núcleo (≥ 80 % de líneas en `core`) | ✅ 97,7 % (R-66) |
| Contrato v1 | ✅ publicado y con pruebas de contrato en C++ y Python (R-78). Los visores actuales aún no lo consumen |
| Integración serie, replay y simulador | ⚠️ replay y enlace serie con el doble ✅; el simulador por un puerto virtual necesita com0com (TC-INT-01) |
| Apagado sin procesos residuales | ✅ supervisor y Job Object, también con la aplicación muriendo de golpe (R-72); el mapa real deja 0 procesos al detenerse (R-73). ⚠️ No medido con ffmpeg y cámaras reales, ni con el Python de Microsoft Store tras un cierre anómalo |

| Cambio previsto | Estado en la rama |
|---|---|
| Extraer muestra, parser, reglas y sesión a `buho_core` | ✅ `SensorData`, `TelemetryParser`, `DataCleaner`, `RangeChecker`, `SessionClock`, `TelemetryBus`, `LineFramer`. La escritura de la sesión (`SessionWriter`) es un adaptador en `buho_storage` |
| Fuente serie en hilo con máquina de estados | ✅ `AcquisitionWorker` y `SerialReader` en el hilo `adquisicion`, con la fachada `SensorManager` |
| Repositorio de sesión en hilo | ⚠️ escribe en el hilo de adquisición, no en uno propio |
| `TelemetryBus` | ✅ |
| Grabación, cronómetro y diálogo serie independientes de las vistas | ✅ `WindowManager`, `SessionClock`, `SerialConfigDialog`; sin renombrar a `AcquisitionService`/`SessionService` |
| Eliminar singletons | ✅ |
| Retirar código muerto verificado | ✅ COD-06, COD-09 y los duplicados sin uso de ARQ-05 |
| `ProcessSupervisor` (Job Object) | ✅ (COM-07, COM-10, COM-12) |
| `AppConfig` con perfiles | ✅ por capas y con esquema; el puerto elegido se recuerda. El mecanismo de perfiles existe, pero no se publica ninguno: el perfil `docker` llega con la PoC de Docker |
| Shell `QMainWindow` | ✅ opcional (`ui.shell`), sin rediseño visual |
| División de la ventana 2D (COD-01) | ✅ sin cambios visibles (golden master) |
| PoC del mapa (ADR-0005) | ✅ en la forma que eligió el usuario (2026-11-22): el mapa offline actual, lanzado y supervisado por la app, sin Docker. La fase de teselas raster y el mapa embebido no se han iniciado |
| PoC Docker (ADR-0009) | ⏸️ aplazada por decisión del usuario (2026-11-22) |

Hallazgos de la etapa que quedan abiertos o parciales: ARQ-03 (resto de ADR-0005), ARQ-05 (dos visores Python y dos `.spec`), COD-04 (los visores Python siguen con su parser de CSV), COD-07 (QSS y tokens, Etapa 4), COD-10 (QObjects con lógica en cabeceras), COM-05 (validación con hardware) y SEG-04 (abrir el visor para confirmarlo).

## Etapa 3 — Modernización de datos

| Campo | Contenido |
|---|---|
| Objetivos | ADR-0004 completo: capas 0–3, esquema v1, manifiesto, reproducción con reloj, exportación |
| Hallazgos | DAT-13/14/15/16/18/19, REN-06 |
| Archivos afectados | `src/core/telemetry`, `src/core/quality`, `src/core/session`, `src/infrastructure/storage`, `docs/04-Data`, `docs/05-Communication/schemas` |
| Cambios | `raw.log` + `samples.csv` v1 + `manifest.json` + `events.jsonl`; reglas configurables (Hampel, tasa, rangos por perfil); `ReplaySource` con velocidad y `mode=replay`; conversor de sesiones legacy; exportación CSV/Parquet; eje temporal real en gráficas |
| Dependencias | Etapa 2 |
| Riesgos | Medio: validar reglas con datos reales de vuelo/banco **[PENDIENTE: obtener sesiones reales]** |
| Esfuerzo | 2–3 ps |
| Pruebas | Propiedades (rampa/escalón/ruido/cruce 360°), ida y vuelta de precisión, reproceso determinista (mismo `raw.log` + mismas reglas = mismo `samples.csv`), compatibilidad legacy |
| Resultado esperado | Sesiones reproducibles y auditables |
| Criterios de finalización | Diccionario y esquemas publicados; reproceso determinista verificado en CI |

**Estado (2026-11-22):** ejecutada en la rama `feature/modernizacion`, que no está fusionada, con lo pendiente que se indica abajo. Commits: `afd8e4b` (reglas de calidad), `ad6075a` (manifiesto y eventos), `07451b8` (reproceso, conversor, exportación y `buho_data`), `c9da206` (reproducción), `0597970` (eje de tiempo), `d956719`, `93e9b33` y `0e1dc1d` (esquemas, validador y sesiones de referencia) y `f2ccea6` (secuencia en la reproducción). Resultados en [Test_Results §6](../09-Testing/Test_Results.md#6-etapa-3--modernización-de-datos-2026-11-22).

| Criterio | Estado |
|---|---|
| Diccionario y esquemas publicados | ✅ [Data_Dictionary §1.2 y §3.2](../04-Data/Data_Dictionary.md#32-sesión-v1-desde-la-etapa-3-dat-14-dat-15-dat-18) y cuatro esquemas en `docs/04-Data/schemas`, validados contra sesiones generadas por el código (R-98) |
| Reproceso determinista verificado en CI | ⚠️ la prueba existe y pasa en local y en un clon limpio (R-91, R-105): mismo `raw.log` + mismas reglas = mismo `samples.csv`, byte a byte. En la CI de GitHub pasa desde el 2026-12-03 (R-169) en Windows; TC-REG-02 pide además Linux, no probado |

| Cambio previsto | Estado en la rama |
|---|---|
| `raw.log` + `samples.csv` v1 + `manifest.json` + `events.jsonl` | ✅ con la columna `quality` de motivos. En lugar de la carpeta `.partial`, el manifiesto dice `state: open` hasta el cierre ordenado |
| Reglas configurables (Hampel, tasa, rangos por perfil) | ✅ sección `quality` de la configuración, con esquema; ventana 21 y k = 4 elegidos midiendo el algoritmo (R-88). ⚠️ Valores pendientes de validar con datos reales |
| `ReplaySource` con velocidad y `mode=replay` | ✅ reloj, velocidad, pausa, control de flujo, lectura fila a fila (R-94…R-96) |
| Conversor de sesiones legacy | ✅ `buho_data convert` (R-92) |
| Exportación CSV/Parquet | ⚠️ CSV de 17 columnas ✅; Parquet ⏳: necesita una dependencia nueva (pyarrow o Apache Arrow) y su descarga, que requieren autorización |
| Eje temporal real en las gráficas | ✅ ventana 2D y vista 3D (R-97) |
| Capa 3 (vista): `unwrap`, ENU local, decimación | ⚠️ eje de tiempo; Este y Norte en metros desde el 2026-12-06 (R-184); decimación de la trayectoria en la Etapa 5 (REN-03) |

Hallazgos de la etapa resueltos en la rama: DAT-13, DAT-14 (falta verlo en la CI de GitHub), DAT-15, DAT-16, DAT-18 (la sesión del contrato v1 y la de disco aún no comparten identificador), DAT-19 y REN-06 (falta la sesión guiada). Riesgo de la etapa sin cerrar: **validar las reglas con sesiones reales de vuelo o de banco [PENDIENTE: obtenerlas]**.

## Etapa 4 — Modernización de interfaces

| Campo | Contenido |
|---|---|
| Objetivos | Design system, módulos, navegación, accesibilidad ([Doc 8](../07-UX-UI/UX_UI_Audit_and_Redesign.md)) |
| Hallazgos | UI-05…12, DAT-13 (vista), COD-02 (módulo Actitud nativo, ADR-0012) |
| Archivos afectados | `src/app/**`, `resources/`, `src/app/theme` |
| Cambios | Tokens → QSS; componentes (`ChartPanel`, `MetricCard`, `StatusPill`, `CameraTile`, `AlertBanner`…); módulos Operación, Cámaras, Trayectoria ENU, Actitud, Mapa, Sesiones, Configuración, Diagnóstico; atajos; tema claro/oscuro; i18n |
| Dependencias | Etapa 2 (shell), Etapa 3 (estado/calidad) |
| Riesgos | Medio: aceptación de operadores → sesiones de prueba con el equipo |
| Esfuerzo | 3–4 ps |
| Pruebas | Smoke UI offscreen (QTest), contraste automatizado de tokens, escalado 100/150/200 %, prueba de tareas con operadores |
| Resultado esperado | UI coherente que muestra solo información real |
| Criterios de finalización | Tabla de equivalencias de controles 100 % cubierta; ninguna función a > 2 clics |

**Estado (2026-12-01):** ejecutada en la rama `feature/modernizacion`, que no está fusionada, con lo pendiente que se indica abajo. Commits `bb1a199` (sistema de diseño, avisos y centro de notificaciones) y `cb11682` (ventana principal por módulos). Resultados en [Test_Results §7](../09-Testing/Test_Results.md#7-etapa-4--modernización-de-interfaces-2026-12-01).

| Criterio | Estado |
|---|---|
| Tabla de equivalencias de controles 100 % cubierta | ✅ las 17 filas del [Documento 8 §5.6](../07-UX-UI/UX_UI_Audit_and_Redesign.md#57-estado-en-la-rama-etapa-4) tienen sitio; 14 se comprueban de forma automática (R-113). «Cargar .stl» y las fuentes del mapa siguen en el visor FRECCIA_XAE, que se abre desde el módulo Visores |
| Ninguna función a > 2 clics | ✅ en la ventana principal (R-113): navegación, cabecera y barra de estado a 1 clic; menús a 2. ⚠️ La ventana principal es opcional (`ui.shell`) hasta que la acepten los operadores |

| Cambio previsto | Estado en la rama |
|---|---|
| Tokens → QSS | ✅ `Theme`: paleta clara y oscura, QSS generada, contraste medido (R-109, R-110) |
| Componentes | ✅ `ChartPanel` (insignia de alerta, tema), `AlertBanner`, tarjetas y estados por propiedades de la QSS, `AttitudeIndicator`. No se crearon clases `MetricCard`, `StatusPill` ni `CameraTile`: son estilos (`role`, `level`) sobre los widgets que ya había |
| Módulos | ✅ Operación, Trayectoria, Actitud, Visores (visor FRECCIA_XAE y mapa), Sesiones, Configuración y Diagnóstico. ⏳ Cámaras sigue dentro de Trayectoria (decisión del equipo); Trayectoria en longitud, latitud y altura con el cohete desde el 2026-12-06 (R-184, R-188, R-189); Mapa en su ventana (ADR-0005) |
| Atajos | ✅ `Ctrl+R`, `Ctrl+O`, `F5`, `Ctrl+Q`, `F11`, `F1`, `Ctrl+1…7`, `Espacio` en las gráficas |
| Tema claro/oscuro | ✅ conmutador en la cabecera y en Configuración; se guarda en `ui.theme` (no en `QSettings`: el resto de la configuración ya está en ese archivo) |
| i18n | ⏳ textos en español, sin `tr()` ni `.ts` (UI-11) |
| Accesibilidad | ✅ nombres accesibles en controles y segmentos, foco visible, estado con icono y texto. ⏳ Sin prueba con lector de pantalla |

Hallazgos de la etapa: UI-06, UI-09, UI-10 y UI-12 resueltos en la rama; UI-02, UI-05, UI-07, UI-08 y COD-02 parciales; UI-11 abierto. Riesgo de la etapa sin cerrar: **aceptación de los operadores [PENDIENTE: sesiones de prueba con el equipo]**.

## Etapa 5 — Optimización

| Campo | Contenido |
|---|---|
| Objetivos | Cumplir RAS-02 con datos medidos |
| Hallazgos | REN-02/03/05/07/08/09, COM-07/08 |
| Cambios | Ring buffers y decimación en gráficas, refresco agrupado 10–20 Hz, sin animaciones; trayectoria incremental; video con buzón y render moderno (ADR-0011); Cesium `requestRenderMode`; perfilado según [Doc 9 §7](../01-Audit/Performance_Audit.md#7-plan-de-perfilado-etapa-5) |
| Dependencias | Etapas 2–4 |
| Riesgos | Bajo-medio |
| Esfuerzo | 1–2 ps |
| Pruebas | Soak 2 h (memoria estable), 4×30 fps + 50 Hz (frame time), latencia extremo a extremo |
| Criterios de finalización | Métricas objetivo cumplidas y documentadas en `Test_Results.md` |

**Estado (2026-12-02):** ejecutada en la rama `feature/modernizacion`, que no está fusionada, con lo pendiente que se indica abajo. Commits `d41ac2d` (optimizaciones y mediciones). Resultados en [Test_Results §8](../09-Testing/Test_Results.md#8-etapa-5--optimización-2026-12-02).

| Criterio o métrica | Estado |
|---|---|
| Frame time p95 < 16 ms a 50 Hz | ✅ 7,3–8,6 ms offscreen (R-125). ⚠️ Sin las 4 cámaras dibujándose ni en pantalla real |
| Latencia de extremo a extremo p95 < 100 ms | ✅ 77–82 ms (R-126) |
| Soak 2 h, memoria estable | ✅ +21,9 MB a las 2 h, +1,6 MB en la segunda hora; 0 muestras perdidas (R-127) |
| CPU estable (± 10 %) entre el minuto 1 y el 120 (REN-02) | ⚠️ no crece (36,8 % en los minutos 2–10, 32,9 % en los 111–120), pero hubo episodios de hasta 89 % en los minutos 4–40 y 52–54 sin causa comprobada (R-127). Repetir en un equipo controlado |
| 4×30 fps, descartes = 0 con la interfaz libre | ⚠️ 30 fps mostrados por cámara, pero 4–6 descartes por segundo de frames que llegan en el mismo lote (R-130) |
| Memoria acotada con la interfaz bloqueada 5 s (REN-05) | ✅ +4 MB (+396 MB antes) y +6 MB con 4 flujos reales (R-129, R-130) |
| Cesium: uso en reposo | ⏳ `requestRenderMode` y estela acotada comprobados (R-131); CPU sin medir |

| Cambio previsto | Estado en la rama |
|---|---|
| Ring buffers y decimación en gráficas | ✅ `SeriesBuffer`: recientes a resolución completa y resumen por segundo (mínimo y máximo reales) de toda la sesión; se dibuja como mucho 2 puntos por columna de píxeles |
| Refresco agrupado 10–20 Hz | ✅ con un cambio medido: 40 Hz como máximo (25 ms), porque a 20 Hz la latencia p95 era de 116 ms (R-126) |
| Sin animaciones | ✅ |
| Trayectoria incremental | ✅ `TrajectoryBuffer` acotado y carga por partes a 10 Hz. ⚠️ Coste de dibujo sin medir (OpenGL) |
| Video con buzón y render moderno (ADR-0011) | ⚠️ buzón ✅, textura solo con frame nuevo ✅; render sin `glBegin`, libav en proceso y Qt Multimedia ⏳ |
| Cesium `requestRenderMode` | ✅ y muestras más antiguas que la estela retiradas |
| Perfilado según Documento 9 §7 | ⚠️ CPU por proceso, memoria, frame time, latencia y video medidos (offscreen); por hilo con WPR o `perf` y Cesium con navegador, no |

Hallazgos de la etapa: REN-02, REN-05 y REN-07 resueltos en la rama (REN-07 sin medir la CPU del navegador); REN-03 resuelto en la lógica, sin medir el dibujo; REN-08 ya estaba resuelto (Etapas 1 y 2); REN-09 pasa a la Etapa 6; COM-07 sin cambios (Etapa 2); COM-08 abierto (modo biblioteca no compilado).

## Etapa 6 — Distribución

| Campo | Contenido |
|---|---|
| Objetivos | Instalador de Windows ([Doc 13](../08-Deployment/Main_Build_Plan.md)) y Docker ([Doc 14](../08-Deployment/Develop_Docker_Plan.md)) automatizados |
| Hallazgos | BLD-01…04, DKR-01, DEP-01…04, SEG-02/06/08 |
| Cambios | CPack Inno Setup + ZIP; notices y SBOM; sidecar del mapa congelado (*onedir*) o retirado; teselas raster; compose con perfiles; CI de release |
| Dependencias | Etapas 1–2 (mínimo); ADR-0010 resuelto |
| Riesgos | Medio: diferencias en equipos limpios → Windows Sandbox/VM en el pipeline de validación |
| Esfuerzo | 2–3 ps |
| Pruebas | Instalación/desinstalación en equipo limpio, 0 procesos residuales, `docker compose up` desde clon limpio con servicios *healthy* |
| Criterios de finalización | Artefactos de release reproducibles con hash; checklist de equipo limpio aprobada |

**Estado (2026-12-02):** ejecutada en la rama `feature/modernizacion`, que no está fusionada, con lo pendiente que se indica abajo. Commits `0477e32` (paquetes, autodiagnóstico y Docker), `625d594` (longitud de ruta y verificación de instalación) y `9190b7b` (semilla de hash de PyInstaller). Resultados en [Test_Results §9](../09-Testing/Test_Results.md#9-etapa-6--distribución-2026-12-02). **Dependencia sin cumplir: ADR-0010 no está resuelto**, así que los paquetes son internos.

| Criterio | Estado |
|---|---|
| Artefactos de release reproducibles con hash | ⚠️ el ZIP es reproducible bit a bit desde dos clones del mismo commit; el instalador no (Inno Setup guarda metadatos de compilación), aunque instala los mismos archivos (R-138). Ambos llevan SHA-256 y SBOM |
| Checklist de equipo limpio aprobada | ⚠️ `verify_install.ps1` correcto en el equipo de desarrollo (R-140) y, desde el 2026-12-03, en Windows Sandbox sin Qt, Python ni FFmpeg (R-167): instalación sin elevación, integridad contra el SBOM, autodiagnóstico, visor y desinstalación sin restos. Con un usuario normal (R-171) también instalación por defecto, menú Inicio, los dos modos de interfaz y el visor, tras corregir tres fallos que solo se veían allí. Pendiente: Smart App Control bloquea el instalador sin firmar |

| Cambio previsto | Estado en la rama |
|---|---|
| CPack Inno Setup + ZIP | ✅ preset `win-package` y `tools/package_windows.ps1` (R-137) |
| Notices y SBOM | ✅ `THIRD_PARTY_NOTICES.md` (borrador sin validación jurídica) y SBOM CycloneDX en cada paquete |
| Sidecar del mapa congelado o retirado | ⚠️ el visor FRECCIA_XAE se congela (onedir) y va en el paquete; el mapa offline no (necesita TileServer-GL y el MBTiles) |
| Teselas raster | ⏳ ADR-0005 sin hacer |
| Compose con perfiles | ⚠️ TileServer-GL y backend del mapa, validados con `docker compose config`, sin arrancar; perfiles sim, bridge, tiles y ci sin crear |
| CI de release | ⚠️ `release-windows.yml` escrito, sin ejecutar; no publica release (la rama no está fusionada) |

Hallazgos de la etapa: BLD-01, BLD-04 y REN-09 resueltos en la rama; DEP-01, DEP-02, SEG-02, SEG-08 y DKR-01 parciales; SEG-12 verificado (instalación por usuario sin elevación).

## Etapa 7 — Documentación

| Campo | Contenido |
|---|---|
| Objetivos | Paquete documental definitivo ([Doc 16](Documentation_Plan.md)) |
| Cambios | SAD (42010), SDD, ICD v1, manuales de usuario/despliegue/desarrollo, plan y resultados de pruebas, CHANGELOG, guía de contribución |
| Dependencias | Se actualiza en cada etapa; consolidación final aquí |
| Esfuerzo | 1 ps de consolidación + mantenimiento continuo |
| Criterios de finalización | Revisión cruzada código↔documentos sin discrepancias; diagramas TO-BE pasan a AS-IS |

**Estado (2026-12-02):** ejecutada en la rama `feature/modernizacion`, que no está fusionada. Estado de cada documento previsto en el [Documento 16 §2.1](Documentation_Plan.md#21-estado-tras-la-etapa-7-2026-12-02); resultados en [Test_Results §10](../09-Testing/Test_Results.md#10-etapa-7--documentación-2026-12-02).

| Criterio | Estado |
|---|---|
| Revisión cruzada código↔documentos sin discrepancias | ✅ en lo comprobable de forma automática: `tools/check_docs.py` da 0 discrepancias en los documentos vigentes y `test_docs.py` lo ejecuta con cada `pytest`; la configuración, el sistema de diseño, el inventario de clases y la deuda técnica se generan desde el código. ⚠️ La exactitud de la prosa (manual de usuario, SAD) se revisó leyendo el código, no de forma automática |
| Diagramas TO-BE pasan a AS-IS | ✅ las vistas del SAD son AS-IS de la rama; la propuesta (Documento 11) queda rotulada como tal y con un aviso que remite al SAD |

Pendiente: validar el manual de usuario con operadores. `Threat_Model`, `Permissions_Matrix` y la política de versiones, escritos el 2026-12-05 (R-174).

## Matriz hallazgo → etapa

| Etapa | Hallazgos |
|---|---|
| E0 | GIT-01/02/03, SEG-07, PRU-01/02, BLD-03, DOC-01 (mínimo), DEP-02 (inventario) |
| E1 | DAT-01…12, DAT-17, COM-01/02, SEG-01, UI-01/03/04/10, REN-01, COD-02, ARQ-04/08 |
| E2 | ARQ-01/02/03/05/06/07/09, COD-01/03/04/05/06/07/08/09/10, COM-03/04/05/06/09/10/13, REN-04, SEG-04/05 |
| E3 | DAT-13/14/15/16/18/19, REN-06 |
| E4 | UI-02/05/06/07/08/09/11/12, COD-11 |
| E5 | REN-02/03/05/07/08/09, COM-07/08/11/12 |
| E6 | BLD-01/02/04, DKR-01, DEP-01/03/04, SEG-02/03/06/08/09/10 |
| E7 | DOC-02, ARQ-10, GIT-04 |
