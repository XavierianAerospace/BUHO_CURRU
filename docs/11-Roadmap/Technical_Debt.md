# Deuda técnica y pendientes

> **Generado** por `tools/gen_pending.py` desde el [registro de hallazgos](../01-Audit/Findings_Register.md)
> y los resultados de pruebas ([Test_Results](../09-Testing/Test_Results.md)). No se edita a mano: se cambia
> la fuente y se regenera. Estado en la rama `feature/modernizacion`; en `develop` y `main` siguen abiertos
> todos los hallazgos mientras la rama no se fusione.

De 105 hallazgos, 73 están resueltos en la rama con prueba o verificación; 32 siguen abiertos, parciales o resueltos sin prueba que los cubra.

## 1. Hallazgos abiertos o parciales

### Alto (10)

| ID | Área | Hallazgo | Estado | Qué falta |
|---|---|---|---|---|
| ARQ-03 | Arquitectura | El C++ lanza el visor heredado `Source_Py/dist/FRECCIA_XAE.exe` (Leaflet online); el mapa 3D offline Cesium (`PyWindow/main.py`) no está… | Parcial | el mapa 3D está dentro del visor (2/3 de su ventana, con el ángulo de ataque), por decisión del equipo (2026-12-05); la app arranca el servidor del mapa sin ventana y lo detiene con el visor,… |
| COD-02 | Código | Orden de rotaciones de Euler invertido (`Rx·Ry·Rz` en vez de `Rz·Ry·Rx`): con yaw = 90° el pitch se muestra como roll. | Parcial | ZYX en ambos visores (tolerancia 1e-3). Desde la Etapa 4, módulo Actitud nativo (ADR-0012) con horizonte artificial y convención comprobada; el modelo 3D va en el visor, junto al mapa 3D, por… |
| SEG-02 | Seguridad | Licenciamiento no resuelto: sin `LICENSE`; Qt Charts/Data Visualization y PyQt6 (GPLv3/comercial), FFmpeg (builds GPL), Cesium (Apache-2.0… | Parcial | licencia decidida, GPL-3.0-or-later (ADR-0010); `LICENSE` en la raíz y en el paquete, página de licencia en el instalador, SBOM con la licencia, `THIRD_PARTY_NOTICES.md` con los textos de Qt, GCC y… |
| UI-01 | Interfaz | Indicadores falsos: "Estable: 3", "Inicializado", "N/A" fijos; calidad de imagen/señal de cámaras generada con `rand()` incluso sin video. | Resuelto en el código | indicadores medidos o «—». Las tarjetas de cámara, que seguían con «--%» fijo, muestran desde el 2026-12-06 los fps y la resolución medidos, con prueba (R-183). Falta la sesión guiada de GUI |
| UI-02 | Interfaz | Fallos solo en `qDebug`/consola: ejecutable del mapa ausente, escritura fallida, desconexión serie, TileServer caído. | Parcial | centro de notificaciones con franja, agrupación y reconocimiento; recibe enlace serie, escritura, señal, reproducción, configuración y procesos supervisados. Los fallos internos del visor y del mapa… |
| UI-03 | Interfaz | Marcar solo "Graficas Map" cierra la aplicación (última ventana cerrada) y deja el visor sin fuente de datos. | Resuelto en el código | «solo mapa» mantiene la app viva hasta cerrar el visor. Falta la sesión guiada de GUI |
| DEP-01 | Dependencias | Dependencias de ejecución no declaradas ni empaquetadas: Python 3.13 + PyQt6/WebEngine, pyqtgraph, numpy, trimesh/numpy-stl, Flask,… | Parcial | el paquete lleva la aplicación con sus DLL y el visor congelado con su Python. ffmpeg y el mapa offline (Node.js, TileServer-GL, MBTiles) siguen siendo requisitos externos. Instalación y uso… |
| GIT-02 | Repositorio | `origin/main` carece del subsistema de video y de 23 commits; `main` local tiene un merge no publicado (`c5bd8d1`); sin tags; la misma rama… | Parcial | tags locales `baseline-2026-11-develop` y `baseline-2026-11-main`, sin publicar. La sincronización de `main` por PR queda pendiente: el usuario pidió no tocar las ramas principales hasta revisar todo |
| DOC-01 | Documentación | README de una línea (`# Atenea_UI`). | Parcial | README con compilación, ejecución, pruebas, paquetes y estructura; desde la Etapa 7, manual de usuario, de instalación, guía de desarrollo, SAD y SDD. El criterio de aceptación exige que lo valide un… |
| PRU-01 | Pruebas | Sin pruebas automatizadas (0 tests C++/Python), sin CTest/pytest, sin CI. | Parcial | la Etapa 0 dejó 100 pruebas (72 C++, 28 Python); tras la Etapa 6 pasan en local 362 casos C++, 2 comprobaciones de arquitectura, el autodiagnóstico del ejecutable y 119 pruebas Python. La CI pasa en… |

### Medio (13)

| ID | Área | Hallazgo | Estado | Qué falta |
|---|---|---|---|---|
| ARQ-05 | Arquitectura | Implementaciones paralelas: 3 visores Python, 2 pilas de mapa, 2 `DataCleaner`/`FileHelper`, 2 simuladores, 2 `.spec` de PyInstaller. | Parcial | retirados del árbol, sin referencias y archivados en `archive/legacy-2026-11`: los originales de las herramientas de `tools/`, `client_viewer2.py`, `ventana_extra.py`, `stl_rotator_pyglet.py`,… |
| COD-04 | Código | Cuatro parsers distintos del mismo formato, sin verificación de conversión. | Parcial | en C++ un solo parser (`TelemetryParser`) y un contrato v1 con pruebas en C++ y Python. Los visores Python siguen leyendo el CSV con su propio parser hasta pasarse a v1 |
| COD-07 | Código | QSS en línea duplicado y números mágicos (puertos, timeouts, tamaños, umbrales). | Parcial | puertos, rutas, umbrales y plazos en la configuración con esquema. Los estilos QSS en línea y los *design tokens* son de la Etapa 4 |
| COM-08 | Comunicación | Modo biblioteca FFmpeg: `stimeout` no aplica a UDP (bloqueo sin timeout); punteros `AVPacket*`/`AVCodecParameters*` emitidos por señal solo… | Abierto | — |
| COM-11 | Comunicación | Si TileServer no está activo, el mapa muestra un globo azul y los errores solo van a la consola (verificado en navegador). | Resuelto en el código | aviso visible en la página del mapa sin teselas, comprobado ejecutando `script.js`. Falta verlo con el mapa abierto en el navegador |
| SEG-04 | Seguridad | WebEngine con acceso de contenido local a URLs remotas, contenido inseguro, portapapeles y ventanas desde JS; Leaflet por CDN sin SRI; UA… | Resuelto en el código | ajustes seguros de WebEngine (solo se mantiene lo que el mapa en línea necesita), sin agente de usuario falso y Leaflet de la CDN con SRI. Desde el 2026-12-05 el visor ya no tiene el mapa 2D ni carga… |
| SEG-07 | Seguridad | Binario ELF `build/Atenea`, `.obj` y archivos IDE/log versionados con rutas personales (`C:\Users\…`, `/home/…`, Escritorio en… | Parcial | binarios, IDE y logs fuera del índice. Siguen en el historial, que no se reescribe por regla del encargo |
| SEG-08 | Seguridad | Dependencias sin fijar: sin `requirements`/lock, `tileserver-gl` global sin versión, ffmpeg del sistema, sin SBOM. | Parcial | bloqueos con hashes de los visores, SBOM con el hash de cada archivo y versiones fijadas en el visor congelado; `pip-audit` sin vulnerabilidades conocidas en 63 paquetes Python (2026-12-03) y en el… |
| REN-03 | Rendimiento | Reconstrucción completa del scatter 3D por muestra (O(n), O(n²) acumulado). | Resuelto en la lógica | trayectoria 3D acotada y cargada por partes (antes, reconstruida entera con cada muestra). El coste de dibujo de la vista 3D (OpenGL) no se ha medido |
| UI-07 | Interfaz | Navegación multiventana; funciones en menú hamburguesa; ítem deshabilitado pintado de verde como "pantalla actual"; calibraciones sin… | Parcial | ventana principal con navegación por módulos, cabecera y barra de estado; todo a ≤ 2 clics; «pantalla actual» marcada; calibraciones ocultas tras `ui.showCalibration`. Opcional (`ui.shell`) hasta la… |
| UI-08 | Interfaz | Tamaños fijos en píxeles y fuentes en px. | Parcial | fuentes en puntos, ningún tamaño fijo de ventana, mínimo 1058×664 lógico. La ventana de inicio quedaba por debajo de su contenido y se recortaba a 125 % (regresión de la Etapa 4, corregida con… |
| DEP-02 | Dependencias | Instrucciones contradictorias (PyQt5 y PyQt6, pyvista/vtk sin uso en el visor principal; PySide2/PySide6 en prototipos). | Parcial | `requirements.txt` por componente con versiones observadas; desde la Etapa 6, bloqueos con hashes de los dos visores (y del contenedor del mapa) que se instalan con `--require-hashes`. `tools/` y… |
| DEP-03 | Dependencias | Qt Charts y Qt Data Visualization: el kit Qt 6.10.2 instalado en la máquina auditada no incluye Data Visualization (el proyecto no compila… | Abierto | — |

### Bajo (6)

| ID | Área | Hallazgo | Estado | Qué falta |
|---|---|---|---|---|
| COD-10 | Código | 6 warnings con `-Wall -Wextra`; QObjects con lógica en headers; `SensorData` sin inicializadores por defecto. | Parcial | `-Wall -Wextra` en todos los objetivos con 0 avisos, y `-Werror` en el preset de CI. De lo demás del hallazgo (QObjects con lógica en cabeceras), la de `PiPContainer` (Graph3DWindow.h:36-97) pasó a… |
| COD-11 | Código | Mezcla español/inglés en identificadores, UI y logs. | Abierto | — |
| SEG-09 | Seguridad | Se confía en cualquier proceso que escuche en 127.0.0.1:8080/5000. | Abierto | — |
| SEG-10 | Seguridad | Servidor de desarrollo Werkzeug en ejecución normal (127.0.0.1). | Abierto | — |
| REN-07 | Rendimiento | Cesium con `requestRenderMode=false` (verificado) y muestras de trayectoria sin límite. | Resuelto en el código | Cesium con `requestRenderMode` y estela acotada a 900 s, comprobado ejecutando `script.js`. Falta medir la CPU en reposo con el mapa abierto |
| DEP-04 | Dependencias | CesiumJS 1.141.0 y Leaflet 1.9.4 vendorizados sin manifiesto; Cesium en 3 variantes de bundle (`Cesium.js`, `index.js`, `index.cjs` ≈ 15… | Abierto | — |

### Informativo (3)

| ID | Área | Hallazgo | Estado | Qué falta |
|---|---|---|---|---|
| SEG-11 | Seguridad | Sin autenticación/autorización de usuarios. | Abierto | — |
| REN-10 | Rendimiento | `DataCleaner::clean` cuesta ~38 µs/muestra (medido). | Abierto | — |
| BLD-05 | Compilación | Positivo: `develop` y `origin/main` compilan desde cero sin errores (26 s / 16 s, 0 warnings por defecto) con Qt 6.7.3 + MinGW 11.2; el… | Abierto | — |

## 2. Pendiente de validación, por etapa

### 4. Etapa 1 — corrección de problemas críticos (2026-11-21)

- **Interfaz real:**
- **Rendimiento con clientes TCP reales y con hardware.**

### 5. Etapa 2 — reorganización arquitectónica (2026-11-22)

- **Hardware real:** desconexión y reconexión física del USB (COM-05) y adquisición a 200 Hz con el computador de vuelo. Sin un par de puertos virtuales (com0com) tampoco se probó la lectura real de datos (`SerialReader::onReadyRead`).
- **Interfaz:** el tiempo de cuadro en el equipo real (R-81 es offscreen) y la sesión guiada de GUI con el equipo, también con `ui.shell` y la vista 3D.
- **Visores con ventana:** el mapa offline con su ventana pywebview y el visor heredado (WebEngine) tras los cambios de SEG-04 no se abrieron: no se abren ventanas en el equipo del usuario sin una sesión guiada. Están probados por código, con `--headless` el mapa y con pruebas de texto el visor. **Después:** el visor con WebEngine y el mapa 3D se abrieron en este equipo y en Windows Sandbox (R-171, R-172); el mapa ya no usa pywebview cuando lo muestra el visor.
- **Cola hacia la interfaz:** las muestras viajan al hilo de la interfaz por la cola de eventos de Qt, que no está acotada. Si la interfaz se bloquea mucho tiempo, esa cola crece (a 200 Hz, unas 12.000 muestras por minuto). La adquisición y el disco no se ven afectados. No se ha medido el consumo de memoria en ese caso.

### 6. Etapa 3 — modernización de datos (2026-11-22)

- **Reglas con datos reales:** los valores por defecto (rangos, tasas, escala mínima de Hampel, 4 satélites) no se han contrastado con sesiones reales de vuelo ni de banco. Con el simulador, que genera valores aleatorios en cada trama, muchas muestras salen con `rate_exceeded`.
- **CI y Linux:** el reproceso determinista y el validador de esquemas corren en `ctest` y `pytest`, pero la CI de GitHub no se ha ejecutado (rama sin publicar) y TC-REG-02 pide también Linux. **Después:** la CI de GitHub ya pasa en Windows (R-169); Linux: CI en Ubuntu desde el 2026-12-06 (R-180).
- **Interfaz:** los controles de reproducción y el eje de tiempo de la vista 3D (OpenGL) no se han usado con una persona ni con pantalla; la vista 3D no se prueba offscreen.
- **Parquet:** no implementado (dependencia nueva, requiere autorización).
- **Identificador de sesión:** la sesión del contrato v1 (puerto 5010) y la de disco aún no comparten identificador.

### 7. Etapa 4 — modernización de interfaces (2026-12-01)

- **Operadores:** el riesgo de la etapa (aceptación) sigue abierto. Falta la prueba de tareas con el equipo y la sesión guiada de GUI. Por eso la ventana principal sigue siendo opcional (`ui.shell`, por defecto `false`).
- **Escalado real a 150 % y 200 %:** solo se ha medido el tamaño lógico offscreen (R-118). Falta verlo en pantallas reales con esos factores.
- **Cámaras como módulo propio:** siguen dentro de Trayectoria, con el modo foco y el PiP de antes.
- **Docks y segundo monitor:** no implementados.
- **i18n (UI-11):** los textos están en español, pero no pasan por `tr()` (1 llamada en `Source_Files`) ni hay archivos `.ts`. **Después:** los botones y diálogos de Qt salen en español con su traducción (R-178); `tr()` y archivos `.ts` siguen sin hacer, y no hacen falta mientras la interfaz sea solo en español.
- **UI-02 completo:** el visor y el mapa Python no envían sus fallos al centro de notificaciones; solo se ve si su proceso cae.
- **Calibraciones:** ocultas tras `ui.showCalibration` hasta que exista el protocolo de comandos hacia el firmware.
- La vista 3D (OpenGL) y el video no se prueban offscreen.

### 8. Etapa 5 — optimización (2026-12-02)

- **Equipo real con pantalla y GPU:** todas las cifras de interfaz son offscreen. RAS-02 (p95 < 16 ms con 50 Hz y 4×30 fps a la vez) no se ha medido con las cámaras dibujándose: el video OpenGL no funciona offscreen.
- **Vista 3D y video dibujados:** coste de la trayectoria 3D y de la subida de texturas (ahora solo con frame nuevo) sin medir.
- **Mapa Cesium:** CPU y GPU en reposo y a 10 Hz con el mapa abierto 30 min (Documento 9 §7), sin medir.
- **ADR-0011:** el buzón está hecho; la evaluación de libav en proceso o de Qt Multimedia (que sí está instalado: `Qt6Multimedia` y el plugin `ffmpegmediaplugin`) y el render moderno (sin `glBegin`) siguen pendientes. COM-08 (modo biblioteca, no compilado) sigue abierto.
- **REN-09** (tamaño del paquete) pasa a la Etapa 6 (distribución), donde se valida en un equipo limpio.

### 9. Etapa 6 — distribución (2026-12-02)

- **Uso real del paquete instalado:** el autodiagnóstico no abre ventanas; abrir la interfaz instalada y adquirir con el simulador (TC-DIST-03), cierre forzado (TC-DIST-04), reinstalación y actualización (TC-DIST-06) no se probaron. **Después:** la interfaz instalada se abrió con un usuario normal en Windows Sandbox (R-171) y el paquete completo (aplicación, visor y servidor del mapa) en este equipo (R-172); cierre forzado (R-177) y actualización desde 0.6.0 y reinstalación (R-176) hechos después; sigue pendiente adquirir con el simulador.
- **Docker:** `docker compose up` con las imágenes fijadas por digest (TC-DIST-09); el *healthcheck* de TileServer-GL supone `wget` y `/health` en la imagen. Los servicios sim, bridge, tiles-job y builder del Documento 14 quedan sin crear. **Después:** arrancado con las imágenes fijadas y el *healthcheck* corregido (R-164); siguen sin crear sim, bridge, tiles-job y builder.
- **Firma Authenticode:** sin certificado; el instalador mostrará la advertencia de SmartScreen. **Después:** firma opcional en el script de paquetes (R-166); falta el certificado. Sin firma no es solo un aviso: Smart App Control bloquea el instalador (R-171).
- **ffmpeg y mapa offline:** fuera del paquete (licencias y dependencias externas); siguen siendo requisitos del equipo.

### 10. Etapa 7 — documentación (2026-12-02)

- **Manual de usuario con operadores:** nadie del equipo lo ha seguido con la aplicación instalada.
- **Exactitud de la prosa:** la comprobación automática cubre referencias, no afirmaciones; el SAD, el SDD y los manuales se revisaron leyendo el código.

### 12. Licencia, versión 2.0.0, firma, Docker y trivy (2026-12-03)

- Validación jurídica de la licencia y de los avisos de terceros (ADR-0010, SEG-02).
- Firma con un certificado real de la institución (R-166).
- **Smart App Control** (R-171): sin firma, el instalador no se puede instalar en equipos que lo tengan activado. Falta comprobar con el paquete firmado (R-166) que lo deja pasar: `sandbox_verify.ps1 -Ui` lo dice en `out/sandbox/sac.txt`.
- La vista 3D de actitud del visor (pyqtgraph) queda en negro con OpenGL por software: `GLError 1282` en `glClearColor` (R-171). Con GPU no se revisó en esta tanda.
- Una imagen de TileServer-GL sin las vulnerabilidades de R-165, cuando MapTiler la publique.
- `release-windows.yml` en GitHub (solo se lanza a mano o con una etiqueta `v*`).

### 13. Visor: mapa 3D y ángulo de ataque (2026-12-05)

- El ángulo de ataque sin GPU (máquinas virtuales, escritorio remoto, Windows Sandbox): con OpenGL por software Qt y PyOpenGL usan bibliotecas distintas.
- El paquete instalado no trae el servidor del mapa (Python con Flask, TileServer-GL, `.mbtiles`): en un equipo de campo hay que instalarlo o indicar `map.url`.
- Probar el visor con el computador de vuelo: la convención de ángulos (COD-02) y el ritmo real de la telemetría.

### 14. Actualización, cierre forzado, idioma, pantallas pequeñas y Linux (2026-12-06)

- Adquirir con el simulador en el paquete instalado (TC-DIST-03): en Windows Sandbox no hay puerto serie.
- Los avisos como errores en Linux (la CI de Linux compila sin `-Werror` todavía).

### 15. Ventana «Trayectoria 3D y cámaras» (2026-12-06)

- El origen es la primera posición válida de la sesión, no un punto de lanzamiento confirmado: si esa primera posición es errónea, todo el recorrido se desplaza.
- Al cambiar el tamaño de la vista 3D se recalcula el zoom y se pierde el de la rueda del ratón.

### 16. Trayectoria en longitud, latitud y altura, el cohete y la cámara del computador (2026-12-06)

- Con las cámaras del cohete: la cámara del computador prueba la recepción, los fps y la resolución, pero no el enlace real (bitrate, pérdidas, distancia).
- La referencia de `AltDiff` (altura relativa a qué) sigue **[PENDIENTE]** con el equipo de aviónica (Data_Dictionary).
- El cohete se orienta con las dos últimas posiciones, como se pidió, no con la actitud medida (roll, pitch, yaw).

### 17. Nombre XAE_003_Telemetry e instalador limpio (2026-12-06)

- Actualizar sobre una instalación 2.0.0 con el nombre anterior (`BUHO_CURRU_XAE_003`): las reglas de `upgrade.iss` están probadas en la actualización desde 0.6.0 (R-176), no con estos nombres.
- La firma del instalador: sin certificado, Smart App Control lo bloquea en los equipos que lo tienen activado (en este equipo está apagado).
