# Documento 15 — Estrategia y plan de pruebas (Fase XV)

## 1. Principios

1. **Caracterizar antes de cambiar:** la Etapa 0 fija el comportamiento actual (incluidos los defectos medidos E1–E8) en pruebas; la Etapa 1 invierte las aserciones de los defectos.
2. **Pirámide:** muchas pruebas unitarias del núcleo (sin GUI), integración por adaptador, pocas pruebas de UI.
3. **Hardware opcional:** todo el pipeline se prueba con fuentes simuladas (serie virtual, TCP, archivos de sesión); el hardware real se usa en pruebas de aceptación.
4. **Mismo conjunto de pruebas para `main` y `develop`** (Doc 10).

## 2. Herramientas

| Ámbito | Herramienta |
|---|---|
| C++ unitarias/integración | Qt Test (o Catch2) + CTest |
| Python | pytest (+ `pytest-qt` para el visor mientras exista) |
| Serie virtual | com0com (Windows) · `socat` PTY (Linux/Docker) |
| Video de prueba | `ffmpeg -f lavfi -i testsrc=size=640x360:rate=30 -c:v libx264 -tune zerolatency -f mpegts udp://127.0.0.1:<p>` |
| UI | Qt Test con `QT_QPA_PLATFORM=offscreen` + capturas de referencia |
| Rendimiento | Benchmarks Qt Test (`QBENCHMARK`), arnés de evidencias, WPR/`perf` |
| Seguridad | `Get-NetTCPConnection`/`ss`, `pip-audit`, `npm audit`, `trivy`, revisión de licencias (SBOM) |
| Distribución | Windows Sandbox/VM limpia; `docker compose` en runner limpio |
| CI | GitHub Actions: `windows-latest` (build, pruebas, instalador) y `ubuntu-latest` (Docker, pruebas Linux) |

## 3. Pruebas unitarias

| ID | Objeto | Caso | Criterio de aceptación |
|---|---|---|---|
| TC-UNIT-01 | Parser v1 | Trama válida de 15 y 17 campos | Todos los campos con valor exacto; estado `ok` |
| TC-UNIT-02 | Parser | Campo corrupto (`4.6X83`) | Campo con `parse_error`; **nunca** 0 implícito (DAT-08) |
| TC-UNIT-03 | Parser | Línea truncada / vacía / > 1 KB / con prefijo `#ID:` | `incomplete`/descartada con contador; prefijo normalizado |
| TC-UNIT-04 | Calidad | Rampa +3 m/muestra tras ruido | 100 % de las muestras conservan su valor; 0 imputaciones (DAT-01) |
| TC-UNIT-05 | Calidad | Escalón sostenido | El nuevo nivel se acepta tras ≤ N muestras configuradas |
| TC-UNIT-06 | Calidad | Yaw 358→2 | Sin bandera `suspect`; diferencia circular 4° (DAT-06) |
| TC-UNIT-07 | Calidad | Servo 0° y 180° | Valor conservado (DAT-05) |
| TC-UNIT-08 | Calidad | lat 95 / sats 0 / HDOP 0 | Valor original + bandera `out_of_range`; sin constantes fabricadas (DAT-04) |
| TC-UNIT-09 | Serialización CSV v1 | Ida y vuelta | lat/lon con ≥ 8 decimales; resto sin pérdida (DAT-02) |
| TC-UNIT-10 | Sesión | Manifiesto | Campos obligatorios, hash de reglas, versión de esquema |
| TC-UNIT-11 | Reglas de alerta | Perfil "Bogotá 2600 m" con 752 hPa | Estado OK (DAT-17) |
| TC-UNIT-12 | Actitud | Matriz ZYX para (0,30,90) y (20,30,90) | Coincide con referencia (tol. 1e-3) (COD-02) |
| TC-UNIT-13 | Configuración | Esquema inválido / valores fuera de rango | Error claro con ruta del campo |
| TC-UNIT-14 | Reloj de replay | Velocidad ×1, ×4, pausa | Tiempos simulados exactos |

## 4. Pruebas de integración

| ID | Interfaz | Caso | Criterio de aceptación |
|---|---|---|---|
| TC-INT-01 | Serie | Simulador a 5, 50 y 200 Hz por puerto virtual | 0 tramas perdidas; contadores = tramas enviadas |
| TC-INT-02 | Serie | Desconexión y reconexión del puerto | Estado `Disconnected`→`Opening`→`Streaming`; notificación visible; reanudación < 5 s |
| TC-INT-03 | Contrato v1 | Cliente Python recibe `hello`, `heartbeat` y muestras | Esquema JSON válido; `seq` sin huecos |
| TC-INT-04 | Contrato v1 | Corte de cada mensaje en todos los offsets de bytes (equivalente a E8) | 0 registros corruptos |
| TC-INT-05 | Contrato v1 | Cliente que no lee durante 60 s | Memoria del servidor acotada; contador `dropped` |
| TC-INT-06 | Persistencia | Cierre por botón X, `quit`, y terminación forzada a mitad de sesión | Archivo completo (cierre limpio) o `.partial` recuperable (forzado); nunca 0 bytes (DAT-03) |
| TC-INT-07 | Replay | Sesión legacy `clean_session_*` y sesión v1 | Se reproducen; `mode=replay`; la recepción en vivo vuelve a su estado previo (UI-04) |
| TC-INT-08 | Video | 4 flujos `testsrc` en los puertos configurados | 4 cámaras `CONECTADO`; fps mostrados ≈ fps de entrada con GUI libre |
| TC-INT-09 | Video | GUI bloqueada 5 s artificialmente | Memoria acotada (buzón de último frame) |
| TC-INT-10 | Supervisor | Sidecar del mapa muere | Reinicio con *backoff*; notificación |
| TC-INT-11 | Mapa | TileServer/teselas ausentes | Mensaje visible en el módulo Mapa (COM-11) |

## 5. Pruebas de interfaz

| ID | Caso | Criterio de aceptación |
|---|---|---|
| TC-UI-01 | Arranque offscreen del shell con cada módulo | Sin errores; captura de referencia estable |
| TC-UI-02 | Solo módulo Mapa al iniciar | La app permanece abierta (UI-03) |
| TC-UI-03 | Indicadores de estado sin datos | Muestran "—", nunca valores fijos/aleatorios (UI-01) |
| TC-UI-04 | Grabar con cualquier combinación de módulos abiertos | Archivo con datos (ARQ-02) |
| TC-UI-05 | Escalado 100/150/200 % | Sin recortes ni solapamientos |
| TC-UI-06 | Navegación solo con teclado y atajos | Todas las funciones alcanzables |
| TC-UI-07 | Contraste de tokens | Texto ≥ 4,5:1; gráficos ≥ 3:1 (script automatizado) |

## 6. Pruebas funcionales y de regresión

| ID | Caso | Criterio de aceptación |
|---|---|---|
| TC-FUN-01 | Inventario de funcionalidades de [Doc 2 §6](../01-Audit/Repository_Audit.md#6-inventario-de-funcionalidades) | Cada funcionalidad "Funciona" sigue funcionando; las "Parcial/Defectuosa" pasan a funcionar |
| TC-REG-01 | Sesión dorada (simulador, 10 min, semilla fija) | `samples.csv` idéntico byte a byte al de referencia para la misma versión de reglas |
| TC-REG-02 | Reproceso determinista de `raw.log` | Mismo resultado en Windows y Linux |
| TC-REG-03 | Datos versionados del simulador (`build/Source_Py/raw_telemetry.csv`, 1.888 filas) como *fixture* | Conversión legacy sin errores |

Estado tras la Etapa 3 (rama `feature/modernizacion`): **TC-REG-02** se cumple en Windows (`tst_session_tools`: `raw.log` y `samples.csv` idénticos byte a byte; las reglas no usan funciones trigonométricas, para que el resultado no dependa de la biblioteca matemática), Linux sin probar. **TC-REG-03** se cumple: las 1.888 filas se convierten con todos sus valores idénticos bit a bit. **TC-REG-01** está cubierto en parte: las sesiones de referencia `tests/fixtures/session_v1` son deterministas y se comparan byte a byte, pero son cortas (40 líneas) y no salen del simulador. Ver [Test_Results §6](Test_Results.md#6-etapa-3--modernización-de-datos-2026-11-22).

## 7. Pruebas de rendimiento

| ID | Caso | Criterio de aceptación |
|---|---|---|
| TC-PERF-01 | Coste por muestra en el hilo GUI | ≤ 0,2 ms (hoy 7,4–8,4 ms medidos) |
| TC-PERF-02 | 50 Hz + 4×30 fps durante 2 h | Frame time p95 < 16 ms; memoria estable (±5 %) tras la primera hora |
| TC-PERF-03 | Latencia trama→pantalla | p95 < 100 ms |
| TC-PERF-04 | Cesium en reposo | CPU < 2 % (con `requestRenderMode`) |
| TC-PERF-05 | Arranque en frío | Presupuesto a fijar con la línea base de la Etapa 0 |

## 8. Pruebas de distribución

| ID | Caso | Criterio de aceptación |
|---|---|---|
| TC-DIST-01 | Compilación de `main` en CI (runner sin Docker) | Éxito sin pasos manuales |
| TC-DIST-02 | Instalación por usuario en Windows Sandbox/VM limpia (sin Qt/Python/Node/FFmpeg) | Instala sin elevación; la app arranca y muestra el shell |
| TC-DIST-03 | Ejecución completa en equipo limpio con simulador | Adquisición, grabación, replay, cámaras de prueba y mapa funcionan |
| <a id="tc-dist-04"></a>TC-DIST-04 | Cierre de la app (normal y forzado) | `Get-Process ffmpeg,node,FRECCIA_XAE,python -ErrorAction SilentlyContinue` vacío; puertos 5000/5001/5600–5603/8080 libres (`Get-NetTCPConnection`/`Get-NetUDPEndpoint`) |
| TC-DIST-05 | Desinstalación | Sin procesos residuales; binarios eliminados; datos del usuario conservados salvo elección |
| TC-DIST-06 | Persistencia | Sesiones y configuración sobreviven a reinstalación/actualización |
| TC-DIST-07 | Logs | Se crean, rotan y contienen arranque/apagado |
| TC-DIST-08 | Recuperación | Tras terminación forzada, la sesión `.partial` se ofrece para recuperar |
| TC-DIST-09 | Docker desde clon limpio | `docker compose up -d` → servicios `healthy`; `down` deja 0 contenedores |
| TC-DIST-10 | Compatibilidad de dependencias | SBOM generado; `pip-audit`/`trivy` sin vulnerabilidades críticas abiertas |

## 9. Pruebas de seguridad

| ID | Caso | Criterio de aceptación |
|---|---|---|
| TC-SEC-01 | Puertos en escucha con configuración por defecto | Solo 127.0.0.1 (TCP) e interfaz configurada (UDP video) |
| TC-SEC-02 | Modo LAN sin token / con token inválido | Conexión rechazada |
| TC-SEC-03 | Escritura de datos con instalación en carpeta protegida | Datos en `%LOCALAPPDATA%`; sin elevación |
| TC-SEC-04 | Binarios externos | Ruta absoluta del paquete; hash verificado |
| TC-SEC-05 | Ajustes WebEngine | Sin `LocalContentCanAccessRemoteUrls`, contenido inseguro ni sandbox desactivado |
| TC-SEC-06 | Licencias | `THIRD_PARTY_NOTICES` completo; atribución de mapas visible |
| TC-SEC-07 | Repositorio | Sin binarios, IDE, logs ni rutas personales (`git ls-files` + búsqueda de patrones) |

## 10. Criterios de entrada/salida y evidencias

- **Entrada a una etapa:** pruebas de la etapa anterior en verde en CI.
- **Salida:** criterios de aceptación de los hallazgos de la etapa ([Findings_Register](../01-Audit/Findings_Register.md)) cumplidos y registrados en [Test_Results.md](Test_Results.md) con fecha, commit y entorno.
- **Cobertura:** objetivo ≥ 80 % de líneas en `buho_core`; sin objetivo numérico para la GUI (se cubre con escenarios).
