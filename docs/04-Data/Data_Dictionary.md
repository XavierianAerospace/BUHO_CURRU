# Diccionario de datos (AS-IS, con propuesta v1)

> Reconstruido desde el código y el simulador. Los elementos marcados **[PENDIENTE]** requieren confirmación del equipo de aviónica (especificación del firmware).

## 1. Campos de la trama de telemetría

| # | Nombre actual | Nombre v1 propuesto | Descripción | Tipo | Unidad | Rango permitido (regla actual) | Origen | Transformaciones actuales | Destinos | Posibles errores |
|---|---|---|---|---|---|---|---|---|---|---|
| 0 | `latitude` | `lat` | Latitud del receptor GNSS | double | ° (WGS84 [PENDIENTE]) | [−90, 90]; fuera → **0,0** | GNSS | 3σ (si σ>1e-4); 3 decimales en sesión | Gráfica Latitud, scatter 3D (eje Z, float32), mapas, CSV, TCP | Null Island (DAT-04), cuantización ~111 m (DAT-02), conversión fallida → 0 |
| 1 | `longitude` | `lon` | Longitud | double | ° | [−180, 180]; fuera → **0,0** | GNSS | Ídem | Ídem (eje X 3D) | Ídem; 4 decimales en raw (≈11 m) |
| 2 | `date` | `gps_date` | Fecha GNSS | string | — | Sin validar | GNSS | Ninguna; **se pierde** en sesión | Tarjeta "Satélital" (rótulo erróneo), CSV raw/REC | Formato desconocido [PENDIENTE] |
| 3 | `utc_time` | `gps_time` | Hora UTC GNSS | string | — | Sin validar | GNSS | Ninguna; **se pierde** en sesión | CSV raw/REC | Ídem |
| 4 | `secs` | `t_rel_s` [PENDIENTE] | Segundos (semántica no documentada; simulador: (i·0,1) mod 60) | float | s | Sin validar | Firmware | Primera columna "Hora" de la sesión | CSV | Ambigüedad semántica |
| 5 | `satellites` | `sats` | Satélites en uso | int | — | ≤0 o >100 → **4** | GNSS | Fabricación | Gráfica, alerta (aviso <5,5; crítico <3,5) | "9.0" → 0 con `toInt` |
| 6 | `hdop` | `hdop` | Dilución horizontal de la precisión | float | adimensional (UI: "°" ✗) | ≤0 o >20 → **1,5** | GNSS | Fabricación | Gráfica, alerta (aviso >2; crítico >5) | Unidad errónea en UI |
| 7 | `Roll` | `roll` | Alabeo | float | ° | \|x\|>360 → 0; \|x\|<0,001 → 0 | IMU | 3σ | Gráfica, visor 3D | Convención de ejes [PENDIENTE]; orden Euler invertido en visor (COD-02) |
| 8 | `Pitch` | `pitch` | Cabeceo | float | ° | Ídem | IMU | 3σ | Ídem | Ídem |
| 9 | `Yaw` | `yaw` | Guiñada / rumbo | float | ° | Ídem | IMU/magnetómetro | 3σ lineal | Ídem | Cruce 360→0 tratado como atípico (DAT-06) |
| 10–13 | `Servo1..4` | `servo[0..3]` | Posición/comando de servos | float | ° | <0 o >180 → 90; \|x\|<0,001 → **90** | Controlador | — | Tarjetas Servo 1–4, CSV | 0° válido convertido en 90° (DAT-05) |
| 14 | `AltDiff` | `alt_rel_m` | Altitud relativa (referencia [PENDIENTE]) | float | m | \|x\|>50.000 → 0 | Barómetro/GNSS [PENDIENTE] | 3σ | Gráfica, alerta (aviso fuera de −10…500; crítico −20…1000), mapas (como altitud absoluta en Cesium) | Ascenso congelado (DAT-01); Cesium la usa como altura elipsoidal |
| 15 | `pressure` | `press_hpa` | Presión estática | float | hPa | ≤0 o >2000 → **1013,25** | Barómetro | 3σ | Gráfica, alerta (aviso fuera de 800–1200) | Alerta permanente a 2.600 m (DAT-17); opcional en trama |
| 16 | `temperature` | `temp_c` | Temperatura | float | °C | <−50 o >85 → **25** | Sensor | 3σ | Gráfica, alerta (aviso 0–45; crítico −10–60) | Opcional en trama |

### Campos v1 adicionales (propuesta)

| Nombre | Tipo | Descripción |
|---|---|---|
| `session` | UUID | Identificador de sesión |
| `seq` | uint64 | Secuencia de recepción por sesión |
| `t_rx_utc` | ISO-8601 ms | Hora de recepción (reloj del PC sincronizado) |
| `t_rx_mono_ns` | int64 | Reloj monótono de recepción |
| `mode` | enum | `live`, `replay`, `simulated` |
| `quality.<campo>` | enum | `ok`, `missing`, `parse_error`, `out_of_range`, `rate_exceeded`, `suspect`, `no_fix` |
| `raw` | string | Línea recibida sin modificar |

### Elementos de UI que no provienen de la trama

| Elemento | Valor actual | Origen real |
|---|---|---|
| Servo 5, Servo 6 | "0°" fijo | No existen en la trama |
| Conexión | "Estable: 3" fijo | Ninguno (UI-01) |
| T. Inicio | "Inicializado" fijo | Ninguno |
| Paracaídas | "N/A" fijo | No existe en la trama [PENDIENTE: ¿hay telemetría de paracaídas?] |
| F. Local / H. Local | Fecha/hora del PC | `QDate/QTime::currentDate/Time` |
| Calidad Imagen / Señal (cámaras) | `95 + rand()%50/10` | Aleatorio (UI-01) |

## 2. Reglas de alerta actuales (`RangeChecker.h:24-31`)

| Campo (clave = texto de UI) | Aviso | Crítico | Lógica especial |
|---|---|---|---|
| Roll, Pitch | fuera de ±30° | fuera de ±45° | — |
| Yaw | fuera de ±45° | fuera de ±60° | No contempla rumbos 0–360 (todo rumbo > 60° es crítico) |
| Satélites | < 5,5 | < 3,5 | Solo mínimos |
| HDOP | > 2 | > 5 | Solo máximos |
| Temperatura | fuera de 0–45 °C | fuera de −10–60 °C | — |
| Presión | fuera de 800–1200 hPa | fuera de 700–1300 hPa | Inadecuado a 2.600 m |
| AltDiff | fuera de −10…500 m | fuera de −20…1000 m | — |
| Latitud, Longitud, Servos | — | — | Sin reglas |

Observación: con el simulador (yaw 0–360) la gráfica de Yaw está casi siempre en estado crítico parpadeante.

## 3. Formatos de archivo (AS-IS)

| Archivo | Ruta (relativa al CWD del proceso) | Escritor | Encabezado | Columnas | Precisión | Ciclo de vida |
|---|---|---|---|---|---|---|
| `raw_telemetry.csv` | `../Source_Py/` | `FileHelper::appendRawData` | `Latitud,Longitud,Fecha,HoraUTC,Segundos,Satélites,HDOP,Roll,Pitch,Yaw,Servo1,Servo2,Servo3,Servo4,AltDiff,Presion,Temperatura` | 17 | 6 cifras significativas | Crece indefinidamente (todas las sesiones) |
| `processed_telemetry.csv` | `../Source_Py/` | `FileHelper::appendCleanData` | **Ninguno** | 17 | 6 cifras significativas | Ídem |
| `clean_session_<AAAA-MM-DD>_<hh_mm_ss_mmm>.csv` | `../data/` | `FileHelper::escribirLimpioDuranteSesion` | `Hora,Latitud,Longitud,Fecha,Hora,Segundos,…,Presión,Temperatura` (**`Hora` duplicada**) | 18 | **3 decimales fijos** | Uno por sesión (se abre en la primera muestra, se cierra solo con "Reiniciar") |
| `rec_Date_<dd_MMMM_yyyy>_Time_<HH_mm_ss>.csv` | `../data/` | `FileHelper` (REC) | Primera línea `Tiempo de grabación: hh:mm:ss`, luego encabezado de 17 columnas | 17 | 6 cifras | Uno por grabación; solo con ventana 2D |
| `errores_sensores.csv` | `../data/` | `FileHelper::appendErrorData` | `Latitud,Longitud,Fecha,HoraCompleta,Satélites,HDOP,ERROR` | 7 | 6 cifras | Acumulativo |
| `raw_telemetry_py.csv` | Junto a `client_viewer.py` (o `_MEI*` en el .exe) | Visor heredado | `raw_line` | 1 | Texto tal cual (ya limpio) | Acumulativo / se pierde en .exe |
| `processed_telemetry_py.csv` | Ídem | Visor heredado | `lat,lon,roll,pitch,yaw` | 5 | `repr` de float | Ídem |

Compatibilidad de lectura de "Ver antiguos" (`SensorManager::loadFromCsv`): solo archivos con ≥ 18 columnas cuyo primer renglón empiece por `Hora,` → **únicamente `clean_session_*`**. Los REC, raw y processed se aceptan en el diálogo pero producen 0 filas sin aviso.

Datos versionados en el repo: `build/Source_Py/raw_telemetry.csv` y `processed_telemetry.csv` (1.888 filas del simulador, fecha fija 2025-06-24, latitudes −0,35…9,65) — no son datos de vuelo.

## 4. Correspondencia con el contrato v1 (propuesta)

| CSV AS-IS (columna) | v1 | Notas de migración |
|---|---|---|
| `Latitud`/`Longitud` | `lat`/`lon` | Las sesiones históricas solo tienen 3 decimales: el lector legacy debe marcar `precision_m≈111` |
| `Fecha`,`HoraUTC` | `gps_date`,`gps_time` → `t_gps` | En `clean_session_*` no existen por muestra |
| `Segundos` | `t_rel_s` | Confirmar semántica |
| `Presion`/`Presión` | `press_hpa` | Unificar |
| (no existe) | `seq`, `t_rx_*`, `quality.*`, `raw` | Nuevos |
