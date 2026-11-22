# Documento 6 — Auditoría de datos: pipeline, limpieza, validación, almacenamiento y trazabilidad (Fase V)

> La limpieza y el tratamiento de datos son capacidades **que se conservan**. Este documento demuestra que hoy **degradan** la información y propone cómo hacerlas reproducibles, trazables y no destructivas.

## 1. Reconstrucción del pipeline (AS-IS)

| # | Etapa | Implementación | Ubicación | Problemas |
|---|---|---|---|---|
| 1 | Entrada | Trama CSV ASCII del computador de vuelo | — | Formato no especificado por escrito (DAT-18) |
| 2 | Recepción | `QSerialPort::readyRead` | `SerialReader.cpp:35-44` | Sin manejo de errores de enlace (COM-05); buffer sin límite (COM-13) |
| 3 | Lectura | Corte por `\n`, `QString::fromUtf8().trimmed()` | `SerialReader.cpp:39-43`; `SensorManager.cpp:51` | Sin timestamp de recepción ni número de secuencia |
| 4 | Decodificación | `split(',')`, ≥15 campos, `toDouble/toFloat/toInt` sin `ok` | `SensorManager.cpp:54-81` | Líneas descartadas sin registro (DAT-07); campos inválidos → 0 (DAT-08) |
| 5 | "Raw" | `FileHelper::appendRawData` | `SensorManager.cpp:84` | No es crudo: valores ya convertidos con 6 cifras significativas (DAT-07) |
| 6 | Validación | `isValid` (lat, lon, satélites, HDOP) | `DataCleaner.cpp:67-74` | Incompleta (DAT-15); se ejecuta **después** de convertir: no distingue "0 real" de "no se pudo leer" |
| 7 | Normalización | — | — | No existe (unidades/convenciones implícitas) |
| 8 | Limpieza 1 | `correctIfNeeded`: valores fuera de rango → constantes | `DataCleaner.cpp:76-91` | Fabricación de datos (DAT-04) |
| 9 | Limpieza 2 | `statisticalClean`: 3σ sobre 50 muestras, imputa la media | `DataCleaner.cpp:106-137` | Congela tendencias (DAT-01), rompe ángulos (DAT-06) |
| 10 | Limpieza 3 | `approximateZeroOrInvalids`: \|x\|<0,001 → 0 (actitud) / 90 (servos) | `DataCleaner.cpp:93-104` | Servo 0° → 90° (DAT-05) |
| 11 | Historial | `updateHistory` con el valor **ya imputado** | `DataCleaner.cpp:139-153` | Realimentación que perpetúa la imputación (DAT-01) |
| 12 | Almacenamiento | `clean_session_*.csv` (3 decimales), `processed_telemetry.csv` (sin encabezado), REC | `FileHelper.cpp` | DAT-02, DAT-03, DAT-09, DAT-11, DAT-14 |
| 13 | Publicación | `DataTopic::publish(serialize())` | `SensorManager.cpp:98` | Texto; cada consumidor re-parsea (REN-04) |
| 14 | Visualización | `Widget` y `Graph3DWindow` deserializan y grafican por índice de muestra | `widget.cpp:459-519`; `Graph3DWindow.cpp:129-160` | Eje temporal falso (DAT-13) |
| 15 | Exportación | No existe (solo los CSV anteriores) | — | — |
| 16 | Reproducción | `loadFromCsv` publica cada fila síncronamente | `SensorManager.cpp:111-174` | Solo `clean_session_*`; sin reloj; se mezcla con "live" (DAT-16, REN-06) |

**Etapas desordenadas o redundantes:** la validación ocurre después de una conversión que ya perdió información; se "corrige" antes de detectar atípicos y se vuelve a "corregir" después; el historial estadístico se alimenta de valores imputados; cada consumidor repite el parseo; la "copia cruda" se escribe después de convertir.

## 2. Evidencia medida (código de producción sin modificar)

Arnés: [`evidence/cpp/main.cpp`](../01-Audit/evidence/cpp/main.cpp). Salida completa: [`evidence/outputs/evidence-output.txt`](../01-Audit/evidence/outputs/evidence-output.txt).

| Prueba | Entrada | Resultado observado | Hallazgo |
|---|---|---|---|
| E1 | 20 muestras en plataforma (ruido σ=0,05 m) + ascenso +3 m/muestra | Muestra 50: entrada 90,00 m → **−0,01 m**; muestra 110: 269,99 → **−0,01**; 1/120 muestras pasan | DAT-01 |
| E1b | Plataforma exactamente constante + mismo ascenso | Entrada 360 → **0,17 m**; 1/120 pasan | DAT-01 |
| E2 | Yaw de 250° a +2°/muestra cruzando 360° | Entrada 2,00 → **309,98**; 22,00 → **318,59** | DAT-06 |
| E3 | Servo1 = 0° | **90°** | DAT-05 |
| E4 | lat 95, lon 200, sats 0, HDOP 0, presión 0 | **0,0 / 0,0 / 4 / 1,5 / 1013,25** sin bandera | DAT-04 |
| E5 | lat 4,62834567, lon −74,06412345 | Sesión: `0.000,4.628,-74.064,2026-11-20,23:45:10.248,…` (3 decimales; hora del PC, no GPS; encabezado con `Hora` duplicada) | DAT-02, DAT-09, DAT-14 |
| E6 | Ídem | raw: `4.62835,-74.0641,…`; processed sin encabezado | DAT-07, DAT-14 |
| E7 | Campo `4.6X83`; línea de 3 campos | lat = **0,000000**; registro completo en ceros | DAT-08 |
| exit-test | 3 muestras y salida sin destruir objetos (como la app) | Archivo de sesión de **0 bytes** | DAT-03 |

## 3. Auditoría de calidad de datos

| Problema | Regla actual | Regla faltante / correcta |
|---|---|---|
| Nulos / valores faltantes | Trama de 15 campos → presión y temperatura 0 → luego 1013,25 / 25 | Marcar `missing`; no imputar en el registro persistido |
| Duplicados | Ninguna | Detección por `seq` del emisor (si existe) o por `(t_gps, payload)` |
| Atípicos | 3σ con imputación por la media y realimentación | Hampel (mediana/MAD) sobre ventana de valores **crudos**, solo para marcar; límites de tasa físicos por campo |
| Formatos incorrectos | Conversión silenciosa a 0 | Parser estricto por campo con estado `parse_error` |
| Tipos incompatibles | `satellites` como `int` (`toInt` de "9.0" → 0) | Parseo tolerante documentado (`int(float(x))` como hace `main.py:303`) con verificación |
| Precisión | 3 decimales en sesión; 6 cifras significativas en raw; `QVector3D` (float32) en 3D | `double` extremo a extremo; ≥ 8 decimales en lat/lon al persistir |
| Unidades | Implícitas; HDOP rotulado "°" | Diccionario con unidades; constantes de unidad en el esquema |
| Timestamps | Fecha/hora GPS como texto; hora del PC en la sesión; eje X por índice | `t_gps`, `t_rx_utc`, `t_rx_mono` por muestra |
| Desincronización temporal | No se detecta | Diferencia `t_gps − t_rx_utc` monitorizada; aviso si deriva |
| Datos corruptos | Ninguna | Longitud máxima de línea, juego de caracteres, número de campos exacto por versión |
| Registros incompletos | <15 campos: descartados sin rastro | Bitácora cruda conserva todo; parser marca `incomplete` |
| Codificación | UTF-8 implícito | ASCII esperado; bytes no imprimibles contados |
| Coordenadas | Rango ±90/±180 → 0,0 | Rango + calidad de *fix* (satélites ≥ 4, HDOP ≤ umbral configurable) + salto máximo por distancia/tiempo |
| Valores fuera de rango | Sustitución por constantes | Bandera `out_of_range`; rangos configurables por vehículo/sitio |
| Ángulos | Lineales (rompe en 0/360) | Estadística circular / *unwrap*; convención documentada (±180 vs 0–360) |
| Umbrales de alerta | Presión 800–1200 hPa (nivel del mar) | Configurables; perfil "Bogotá 2.600 m" (DAT-17) |

## 4. Propuesta de arquitectura de datos (TO-BE)

```mermaid
flowchart LR
    RAW["Capa 0 — Bitácora cruda inmutable<br/>seq, t_rx_utc, t_rx_mono, bytes"] --> PAR["Capa 1 — Parseada (esquema vN)<br/>valores tipados + estado de parseo"]
    PAR --> VAL["Capa 2 — Validada<br/>valor original + banderas + motivo"]
    VAL --> DER["Capa 3 — Derivada / visualización<br/>filtros, unwrap, ENU, decimación"]
    VAL --> STO[("Sesión: samples.csv / SQLite<br/>+ manifest.json + events.jsonl")]
    RAW --> STO
    DER --> UI["Vistas"]
    VAL --> BUS["Bus / contrato v1"]
```

| Elemento | Decisión | Justificación |
|---|---|---|
| Modelo centralizado | `TelemetrySample` (C++, `double`, `std::optional` por campo, banderas) en `buho_core` | Un solo modelo para todos los consumidores (COD-04) |
| Validación por esquema | Tabla de reglas por `FieldId` cargada de configuración versionada | Reglas auditables y ajustables sin recompilar |
| DTO | `TelemetryMessageV1` (JSON) para clientes externos | Desacopla el modelo interno del contrato |
| Repository | `SessionRepository` (implementaciones: CSV v1 ahora; SQLite evaluable en Etapa 3) | Almacenamiento sustituible |
| Pipeline | Etapas como estrategias encadenadas (`Parser → Validator → Flagger → DisplayFilter`) | Orden explícito y probado |
| Adaptadores | Fuente serie, fuente replay, fuente simulada (misma interfaz) | Pruebas y reproducción idénticas a vuelo real |
| Normalizadores | Unidades, ángulos (`unwrap`), coordenadas → ENU local para la vista 3D | Visualización físicamente significativa |
| Datos originales | Capa 0 **nunca** se modifica | Requisito explícito del encargo |
| Registro de transformaciones | `quality[field]` + `events.jsonl` con versión de reglas | Trazabilidad |
| Trazabilidad | `manifest.json`: versión de app, esquema, hash de configuración de reglas, puerto, baudios, inicio/fin, operador | Reproducibilidad |
| Versionado de esquemas | `schema_version` en manifiesto y mensajes; migradores de lectura para CSV AS-IS (lector "legacy" de `clean_session_*`) | Compatibilidad con datos existentes |

### 4.1 Algoritmo de limpieza propuesto (sustituye a DAT-01/04/05/06)

1. **Plausibilidad** por campo (rango configurable) → bandera `out_of_range`; el valor original se conserva.
2. **Límite de tasa** (|Δx|/Δt > máx. físico configurable) → bandera `rate_exceeded`.
3. **Detección de picos** (Hampel: |x − mediana| > k·1,4826·MAD sobre los últimos N valores **crudos**, k≈3) → bandera `suspect`. Nunca se realimenta con valores imputados.
4. **Ángulos**: diferencias circulares (`atan2(sin Δ, cos Δ)`) para yaw/roll.
5. **Posición**: válida solo con *fix* suficiente; si no, `no_fix`.
6. **Visualización**: política configurable por campo — mostrar valor con bandera, o mantener último válido con indicador "obsoleto". **Nada imputado se persiste como dato**.
7. Pruebas obligatorias: rampa, escalón, ruido, cruce 360°, servo 0°, valores faltantes, línea corrupta (ver [Test_Strategy](../09-Testing/Test_Strategy.md)).

### 4.2 Almacenamiento propuesto

```
<DataRoot>/sessions/2026-11-20T150000Z_6f1c2a/
├── manifest.json        # versión, esquema, reglas (hash), puerto, baudios, operador, inicio/fin
├── raw.log              # seq \t t_rx_utc \t t_rx_mono_ns \t línea recibida (sin modificar)
├── samples.csv          # esquema v1: valores con precisión completa + columnas de calidad
└── events.jsonl         # conexión, errores, acciones del usuario, cambios de config
```

`<DataRoot>` = `QStandardPaths::AppLocalDataLocation` (Windows: `%LOCALAPPDATA%\BUHO_CURRU`) o ruta elegida por el usuario. Escritura en hilo dedicado, archivo abierto durante la sesión, `flush` cada ≤ 1 s, cierre en `aboutToQuit`, nombre `.partial` hasta el cierre limpio. Exportación a CSV "legacy" (compatibilidad con herramientas actuales) y, opcionalmente, Parquet.

### 4.3 Estado tras la Etapa 3 (rama `feature/modernizacion`, sin fusionar)

| Elemento de §4 | Estado |
|---|---|
| Capas 0–2 persistidas | ✅ `raw.log` (capa 0) y `samples.csv` con valor original, marcas y motivo (capa 2). La capa 3 (filtros para la vista, ENU) no se persiste, como pide el ADR |
| Reglas por campo de configuración versionada | ✅ sección `quality` de la configuración; hash y versión del algoritmo en el manifiesto |
| Algoritmo §4.1 | ✅ plausibilidad, tasa, Hampel sobre valores crudos, ángulos circulares, `no_fix`. El punto 6 (mantener el último válido con indicador «obsoleto») no se implementó: las vistas no dibujan lo inválido |
| `manifest.json` + `events.jsonl` | ✅ con una diferencia: en lugar de renombrar la carpeta `.partial`, el manifiesto dice `state: open` hasta el cierre ordenado (en Windows no se puede renombrar una carpeta con archivos abiertos) |
| Fuente replay con la misma interfaz que la serie | ✅ `ReplaySource` publica en el mismo bus; la fuente simulada sigue siendo `tools/serial_simulator.py` |
| Lectores legacy y conversor | ✅ `TelemetryCsv::Reader` y `buho_data convert` |
| Exportación CSV legacy / Parquet | ✅ CSV de 17 columnas / ⏳ Parquet pendiente (dependencia nueva, requiere autorización) |
| `TelemetrySample` con `std::optional`, `SessionRepository` y SQLite | ⏳ No se hizo: `SensorData` (NaN = sin dato, máscaras de calidad) cubre el uso actual y el CSV v1 es suficiente; se reevaluará si aparece una necesidad (consultas, varios clientes) |
| Escritura en hilo dedicado, `flush` ≤ 1 s, cierre en `aboutToQuit` | ✅ (Etapas 1 y 2) |

Detalle en el [diccionario](Data_Dictionary.md) §1.2 y §3.2.

## 5. Diccionario de datos

Ver [Data_Dictionary.md](Data_Dictionary.md).
