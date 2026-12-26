# Deuda técnica y pendientes

> **Generado** por `tools/gen_pending.py` desde el [registro de hallazgos](../01-Audit/Findings_Register.md)
> y los resultados de pruebas ([Test_Results](../09-Testing/Test_Results.md)). No se edita a mano: se cambia
> la fuente y se regenera. Estado en la rama `feature/modernizacion`; en `develop` y `main` siguen abiertos
> todos los hallazgos mientras la rama no se fusione.

De 105 hallazgos, 94 están resueltos en la rama con prueba o verificación; 11 siguen abiertos, parciales o resueltos sin prueba que los cubra.

## 1. Hallazgos abiertos o parciales

### Alto (6)

| ID | Área | Hallazgo | Estado | Avance y pendiente |
|---|---|---|---|---|
| COD-02 | Código | Orden de rotaciones de Euler invertido (`Rx·Ry·Rz` en vez de `Rz·Ry·Rx`): con yaw = 90° el pitch se muestra como roll. | Parcial | ZYX en ambos visores (tolerancia 1e-3). Desde la Etapa 4, módulo Actitud nativo (ADR-0012) con horizonte artificial y convención comprobada; el modelo 3D va en el visor, junto al mapa 3D, por decisión del equipo (2026-12-05, R-172). Falta validar la convención con el computador de vuelo |
| SEG-02 | Seguridad | Licenciamiento no resuelto: sin `LICENSE`; Qt Charts/Data Visualization y PyQt6 (GPLv3/comercial), FFmpeg (builds GPL), Cesium (Apache-2.0… | Parcial | licencia GPL-3.0-or-later (ADR-0010), avisos de terceros, SBOM, página de licencia del instalador y atribución visible del mapa. Falta la validación jurídica institucional |
| UI-02 | Interfaz | Fallos solo en `qDebug`/consola: ejecutable del mapa ausente, escritura fallida, desconexión serie, TileServer caído. | Parcial | si OpenGL falla, el visor muestra la misma malla y orientación con QPainter y envía un aviso. Si no puede guardar su registro, mantiene la conexión y avisa. Falta probar la presentación durante una sesión con operadores |
| DEP-01 | Dependencias | Dependencias de ejecución no declaradas ni empaquetadas: Python 3.13 + PyQt6/WebEngine, pyqtgraph, numpy, trimesh/numpy-stl, Flask,… | Parcial | el paquete con visor incorpora el servidor del mapa, su Python y Waitress. El usuario proporciona el MBTiles; los mapas vectoriales requieren TileServer-GL y el video CLI requiere ffmpeg. Falta verificar el instalador firmado en Smart App Control |
| GIT-02 | Repositorio | `origin/main` carece del subsistema de video y de 23 commits; `main` local tiene un merge no publicado (`c5bd8d1`); sin tags; la misma rama… | Parcial | tags locales `baseline-2026-11-develop` y `baseline-2026-11-main`, sin publicar. La sincronización de `main` por PR queda pendiente: el usuario pidió no tocar las ramas principales hasta revisar todo |
| DOC-01 | Documentación | README de una línea (`# Atenea_UI`). | Parcial | README con compilación, ejecución, pruebas, paquetes y estructura; desde la Etapa 7, manual de usuario, de instalación, guía de desarrollo, SAD y SDD. El criterio de aceptación exige que lo valide un integrante nuevo instalando desde cero |

### Medio (4)

| ID | Área | Hallazgo | Estado | Avance y pendiente |
|---|---|---|---|---|
| SEG-08 | Seguridad | Dependencias sin fijar: sin `requirements`/lock, `tileserver-gl` global sin versión, ffmpeg del sistema, sin SBOM. | Parcial | dependencias Python bloqueadas con hashes, SBOM y auditoría Python en el flujo de release. Docker exige digests y se probó con imágenes fijadas. Falta auditar el conjunto actual de binarios Qt y MinGW y el CesiumJS del paquete, y revisar los hallazgos de TileServer-GL |
| REN-02 | Rendimiento | 10 series sin límite y `SeriesAnimations` activas en streaming. | Parcial | memoria y puntos dibujados acotados, refresco agrupado hasta 40 Hz y precarga reducida al seguir datos. Con 120 min acumulados, la vista de 60 s dio 5,5 ms p95. «Máx» dio 16,8 ms p95 en la última repetición. Queda validar TC-PERF-02 con 50 Hz y cuatro cámaras durante dos horas. |
| UI-07 | Interfaz | Navegación multiventana; funciones en menú hamburguesa; ítem deshabilitado pintado de verde como "pantalla actual"; calibraciones sin… | Parcial | ventana principal con navegación por módulos, cabecera y barra de estado; todo a ≤ 2 clics; «pantalla actual» marcada; calibraciones ocultas tras `ui.showCalibration`. Opcional (`ui.shell`) hasta la prueba con operadores |
| UI-08 | Interfaz | Tamaños fijos en píxeles y fuentes en px. | Parcial | las gráficas clásicas y los módulos en la ventana principal disponen de desplazamiento cuando su contenido supera el área disponible. Falta la validación con operadores y pantalla a escala 200 % |

### Bajo (1)

| ID | Área | Hallazgo | Estado | Avance y pendiente |
|---|---|---|---|---|
| SEG-09 | Seguridad | Se confía en cualquier proceso que escuche en 127.0.0.1:8080/5000. | Parcial | el supervisor pasa los puertos v1 y CSV de la propia instancia. El mapa vectorial exige que su proceso TileServer-GL confirme la apertura del puerto antes de consultar su salud por HTTP. Queda validar la identidad del servidor de la página en el visor |

## 2. Pendiente de validación, por etapa

### 4. Etapa 1 — corrección de problemas críticos (2026-11-21)

- **Interfaz real:**
  - UI-03 («solo mapa»), UI-01 (indicadores), UI-04 (botones de recepción tras «Ver antiguos») y UI-10 (confirmación de reinicio) están verificados leyendo el código y con las pruebas de `SensorManager`. Falta la sesión guiada de GUI con el equipo.
  - REC está cubierto por `tst_app_services` sin ventanas y por las pruebas del escritor. Queda validar con operadores y provocar un fallo de almacenamiento durante la grabación.
- **Rendimiento con clientes TCP reales y con hardware.**

### 5. Etapa 2 — reorganización arquitectónica (2026-11-22)

- **Hardware real:** quedan pendientes la desconexión y reconexión física del USB (COM-05) y la adquisición a 200 Hz con el computador de vuelo. La prueba posterior con com0com verificó `SerialReader::onReadyRead` para tramas fragmentadas, excesivas y válidas en COM4/COM5. [Resultados de la auditoría](../09-Testing/Test_Results.md#22-auditoría-de-robustez-cobertura-y-rendimiento-2026-12-12).
- **Interfaz:** el tiempo de cuadro en el equipo real (R-81 es offscreen) y la sesión guiada de GUI con el equipo, también con `ui.shell` y la vista 3D.
- **Visores con ventana:** el mapa offline con su ventana pywebview y el visor heredado (WebEngine) tras los cambios de SEG-04 no se abrieron: no se abren ventanas en el equipo del usuario sin una sesión guiada. Están probados por código, con `--headless` el mapa y con pruebas de texto el visor. **Después:** el visor con WebEngine y el mapa 3D se abrieron en este equipo y en Windows Sandbox (R-171, R-172); el mapa ya no usa pywebview cuando lo muestra el visor.
- **Cola hacia la interfaz:** las muestras viajan al hilo de la interfaz por la cola de eventos de Qt, que no está acotada. Si la interfaz se bloquea mucho tiempo, esa cola crece (a 200 Hz, unas 12.000 muestras por minuto). La adquisición y el disco no se ven afectados. No se ha medido el consumo de memoria en ese caso.

### 6. Etapa 3 — modernización de datos (2026-11-22)

- **Reglas con datos reales:** los valores por defecto (rangos, tasas, escala mínima de Hampel, 4 satélites) no se han contrastado con sesiones reales de vuelo ni de banco. Con el simulador, que genera valores aleatorios en cada trama, muchas muestras salen con `rate_exceeded`.
- **Interfaz:** los controles de reproducción y el eje de tiempo de la vista 3D (OpenGL) no se han usado con una persona ni con pantalla; la vista 3D no se prueba offscreen.
- **Parquet:** no implementado (dependencia nueva, requiere autorización).

### 7. Etapa 4 — modernización de interfaces (2026-12-01)

- **Operadores:** el riesgo de la etapa (aceptación) sigue abierto. Falta la prueba de tareas con el equipo y la sesión guiada de GUI. Por eso la ventana principal sigue siendo opcional (`ui.shell`, por defecto `false`).
- **Cámaras como módulo propio:** siguen dentro de Trayectoria, con el modo foco y el PiP de antes.
- **Docks y segundo monitor:** no implementados.
- **i18n (UI-11):** los textos están en español, pero no pasan por `tr()` (1 llamada en `Source_Files`) ni hay archivos `.ts`. **Después:** los botones y diálogos de Qt salen en español con su traducción (R-178); `tr()` y archivos `.ts` siguen sin hacer, y no hacen falta mientras la interfaz sea solo en español.
- **UI-02:** los avisos del visor y del mapa se procesan en la aplicación (R-205). Falta verificar la presentación de los avisos con operadores.
- **Calibraciones:** ocultas tras `ui.showCalibration` hasta que exista el protocolo de comandos hacia el firmware.
- La vista 3D (OpenGL) y el video no se prueban offscreen.

### 8. Etapa 5 — optimización (2026-12-02)

- **Equipo real con pantalla y GPU:** todas las cifras de interfaz son offscreen. RAS-02 (p95 < 16 ms con 50 Hz y 4×30 fps a la vez) no se ha medido con las cámaras dibujándose: el video OpenGL no funciona offscreen.
- **Vista 3D y video dibujados:** coste de la trayectoria 3D y de la subida de texturas (ahora solo con frame nuevo) sin medir.
- **Mapa Cesium:** CPU y GPU en reposo y a 10 Hz con el mapa abierto 30 min (Documento 9 §7), sin medir.
- **ADR-0011:** libav compila y pasa la prueba de video sintético (R-206). El renderizador usa shaders de Qt (R-214). Falta comparar con Qt Multimedia y medir el costo de presentación con las cámaras reales.
- **REN-09** (tamaño del paquete) pasa a la Etapa 6 (distribución), donde se valida en un equipo limpio.

### 9. Etapa 6 — distribución (2026-12-02)

- **Docker:** `docker compose up` con las imágenes fijadas por digest (TC-DIST-09); el *healthcheck* de TileServer-GL supone `wget` y `/health` en la imagen. Los servicios sim, bridge, tiles-job y builder del Documento 14 quedan sin crear. **Después:** arrancado con las imágenes fijadas y el *healthcheck* corregido (R-164); siguen sin crear sim, bridge, tiles-job y builder.
- **Firma Authenticode:** sin certificado; el instalador mostrará la advertencia de SmartScreen. **Después:** firma opcional en el script de paquetes (R-166); falta el certificado. Sin firma no es solo un aviso: Smart App Control bloquea el instalador (R-171).
- **ffmpeg y mapas vectoriales:** el video CLI requiere ffmpeg y los mapas vectoriales requieren TileServer-GL. El paquete con visor incorpora el servidor para MBTiles raster (R-204).

### 10. Etapa 7 — documentación (2026-12-02)

- **Manual de usuario con operadores:** nadie del equipo lo ha seguido con la aplicación instalada.
- **Exactitud de la prosa:** la comprobación automática cubre referencias, no afirmaciones; el SAD, el SDD y los manuales se revisaron leyendo el código.

### 12. Licencia, versión 2.0.0, firma, Docker y trivy (2026-12-03)

- Validación jurídica de la licencia y de los avisos de terceros (ADR-0010, SEG-02).
- Firma con un certificado real de la institución (R-166).
- **Smart App Control** (R-171): sin firma, el instalador no se puede instalar en equipos que lo tengan activado. Falta comprobar con el paquete firmado (R-166) que lo deja pasar: `sandbox_verify.ps1 -Ui` lo dice en `out/sandbox/sac.txt`.
- La vista de actitud recupera la misma malla y los mismos ángulos en modo software al fallar OpenGL (R-212). Queda probar el paquete en Windows Sandbox.
- Una imagen de TileServer-GL sin las vulnerabilidades de R-165, cuando MapTiler la publique.
- `release-windows.yml` en GitHub (solo se lanza a mano o con una etiqueta `v*`).

### 13. Visor: mapa 3D y ángulo de ataque (2026-12-05)

- Comprobar el modo software de la vista de actitud con Windows Sandbox y escritorio remoto (R-212).
- El mapa raster se sirve con el proceso autónomo del paquete (R-204). Falta generar y validar un MBTiles regional con los datos escogidos por el equipo.
- Probar el visor con el computador de vuelo: la convención de ángulos (COD-02) y el ritmo real de la telemetría.

### 15. Ventana «Trayectoria 3D y cámaras» (2026-12-06)

- El origen es la primera posición válida de la sesión, no un punto de lanzamiento confirmado: si esa primera posición es errónea, todo el recorrido se desplaza.
- El cambio de tamaño mantiene el zoom elegido con OpenGL en Windows (R-214). Falta probar la interacción completa con un operador y pantalla.

### 16. Trayectoria en longitud, latitud y altura, el cohete y la cámara del computador (2026-12-06)

- Con las cámaras del cohete: la cámara del computador prueba la recepción, los fps y la resolución, pero no el enlace real (bitrate, pérdidas, distancia).
- La referencia de `AltDiff` (altura relativa a qué) sigue **[PENDIENTE]** con el equipo de aviónica (Data_Dictionary).
- El cohete se orienta con las dos últimas posiciones, como se pidió, no con la actitud medida (roll, pitch, yaw).

### 17. Nombre XAE_003_Telemetry e instalador limpio (2026-12-06)

- Actualizar sobre una instalación 2.0.0 con el nombre anterior (`BUHO_CURRU_XAE_003`): las reglas de `upgrade.iss` están probadas en la actualización desde 0.6.0 (R-176), no con estos nombres.
- La firma del instalador: sin certificado, Smart App Control lo bloquea en los equipos que lo tienen activado (en este equipo está apagado).

### 19. Revisión completa (2026-12-12)

- Hardware real: computador de vuelo, desconexión física del USB y las cámaras del cohete.
- Operadores: sesión de uso con el manual. La hace el equipo.
- Probar el desplazamiento de la interfaz con operadores al 200 % (R-213).

### 20. Cierre de hallazgos de modernización (2026-12-12)

- Validar en campo la escala al 200 %, la estabilidad con pantalla y GPU, y la convención de ángulos con el computador de vuelo.
- Confirmar el origen de `AltDiff` y las reglas de calidad con el equipo de aviónica y datos reales identificados.
- Generar el conjunto raster regional de operaciones y revisar su cobertura y atribución.
- Ejecutar con un certificado institucional el ciclo de actualización desde el instalador con nombre anterior y la prueba de Smart App Control.

### 22. Auditoría de robustez, cobertura y rendimiento (2026-12-12)

- **Fiabilidad de adquisición y grabación:** retirada física de USB, 200 Hz con el computador de vuelo, disco lleno en mitad de REC, desaparición de un volumen y recuperación ante E/S detenida. El cierre y varias acciones interactivas aún utilizan llamadas síncronas hacia adquisición.
- **Presión prolongada de telemetría en vivo:** medir y acotar las señales pendientes del hilo gráfico cuando la interfaz queda ocupada durante más tiempo que el bloqueo sintético. Verificar que la captura y los consumidores mantienen el orden y el volumen requeridos.
- **Rendimiento operativo:** completar TC-PERF-02 con 50 Hz y cuatro cámaras a 30 fps durante 2 h en la misma aplicación, p95 < 16 ms y estabilidad de memoria ±5 % tras la primera hora. Medir el consumo de Cesium en un navegador real y el comportamiento del modo «Máx» con pantalla activa.
- **Cobertura de entorno:** validar la experiencia completa con operadores, hardware de vuelo, cámaras reales e instalador firmado. La compilación y las ejecuciones de esta auditoría se hicieron en Windows; las ejecuciones Linux de otras secciones corresponden a revisiones anteriores.

### 23. Modo vuelo, recuperación, video grabado e inglés (2026-12-26)

- Vuelos de menos de unos 40 m: con los valores por defecto (`flight.liftoffHeightM`, 15 m) pueden no detectarse.
- Todo el modo vuelo con un vuelo real: los umbrales vienen de vuelos calculados, no de sesiones de vuelo.
- La trama ampliada y las órdenes (ICD §2.3 y §2.4) con el equipo de aviónica: hoy solo las habla el simulador.
- La vista del celular con teléfonos reales en la red del lanzamiento, y la voz con el ruido del campo.
- La exportación de OpenRocket con archivos del equipo: probada con su formato documentado, no con un proyecto real.
