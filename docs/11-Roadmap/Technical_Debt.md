# Deuda técnica y pendientes

> **Generado** por `tools/gen_pending.py` desde el [registro de hallazgos](../01-Audit/Findings_Register.md)
> y los resultados de pruebas ([Test_Results](../09-Testing/Test_Results.md)). No se edita a mano: se cambia
> la fuente y se regenera. Estado en la rama `feature/modernizacion`; en `develop` y `main` siguen abiertos
> todos los hallazgos mientras la rama no se fusione.

De 105 hallazgos, 63 están resueltos en la rama con prueba o verificación; 42 siguen abiertos, parciales o resueltos sin prueba que los cubra.

## 1. Hallazgos abiertos o parciales

### Alto (13)

| ID | Área | Hallazgo | Estado | Qué falta |
|---|---|---|---|---|
| ARQ-03 | Arquitectura | El C++ lanza el visor heredado `Source_Py/dist/FRECCIA_XAE.exe` (Leaflet online); el mapa 3D offline Cesium (`PyWindow/main.py`) no está… | Parcial | el mapa offline se inicia y se detiene desde la app, sin terminal (opción de la ventana de inicio, proceso supervisado), como decidió el usuario para la PoC. Falta el resto de ADR-0005 (teselas… |
| ARQ-04 | Arquitectura | Todas las rutas son relativas al directorio de trabajo (`../data`, `../Source_Py`, `./assets`, `./Source_Py/dist`). | Parcial | datos en `%LOCALAPPDATA%\BUHO_CURRU` o `BUHO_DATA_DIR`, recursos compilados, visor buscado sin depender del directorio de trabajo. El STL del visor heredado sigue buscándose relativo al directorio de… |
| COD-02 | Código | Orden de rotaciones de Euler invertido (`Rx·Ry·Rz` en vez de `Rz·Ry·Rx`): con yaw = 90° el pitch se muestra como roll. | Parcial | ZYX en ambos visores (tolerancia 1e-3). Desde la Etapa 4, módulo Actitud nativo (ADR-0012) con horizonte artificial y convención comprobada; el modelo 3D sigue en el visor Python (Qt Quick 3D no… |
| DAT-12 | Datos | El visor empaquetado (PyInstaller onefile) escribe sus CSV junto a `__file__`, que reside en el directorio temporal `_MEI*` borrado al… | Resuelto en el código | CSV del visor en la carpeta de datos del usuario. Falta comprobarlo con el `.exe` |
| SEG-02 | Seguridad | Licenciamiento no resuelto: sin `LICENSE`; Qt Charts/Data Visualization y PyQt6 (GPLv3/comercial), FFmpeg (builds GPL), Cesium (Apache-2.0… | Parcial | `THIRD_PARTY_NOTICES.md`, textos de licencia de Qt, GCC y winpthreads y SBOM en el paquete; señala que Qt Charts y Data Visualization son GPL o comerciales. La licencia del proyecto (ADR-0010) sigue… |
| UI-01 | Interfaz | Indicadores falsos: "Estable: 3", "Inicializado", "N/A" fijos; calidad de imagen/señal de cámaras generada con `rand()` incluso sin video. | Resuelto en el código | indicadores medidos o «—». Falta la sesión guiada de GUI |
| UI-02 | Interfaz | Fallos solo en `qDebug`/consola: ejecutable del mapa ausente, escritura fallida, desconexión serie, TileServer caído. | Parcial | centro de notificaciones con franja, agrupación y reconocimiento; recibe enlace serie, escritura, señal, reproducción, configuración y procesos supervisados. Los fallos internos del visor y del mapa… |
| UI-03 | Interfaz | Marcar solo "Graficas Map" cierra la aplicación (última ventana cerrada) y deja el visor sin fuente de datos. | Resuelto en el código | «solo mapa» mantiene la app viva hasta cerrar el visor. Falta la sesión guiada de GUI |
| DEP-01 | Dependencias | Dependencias de ejecución no declaradas ni empaquetadas: Python 3.13 + PyQt6/WebEngine, pyqtgraph, numpy, trimesh/numpy-stl, Flask,… | Parcial | el paquete lleva la aplicación con sus DLL y el visor congelado con su Python. ffmpeg y el mapa offline (Node.js, TileServer-GL, MBTiles) siguen siendo requisitos externos |
| DKR-01 | Docker | **No existe Dockerfile, compose ni `.dockerignore` en `develop`, `main` ni en todo el historial.** | Parcial | `deployment/docker` con TileServer-GL y el backend del mapa (waitress, usuario sin privilegios, sistema de archivos de solo lectura, puertos en 127.0.0.1), validado con `docker compose config`. Sin… |
| GIT-02 | Repositorio | `origin/main` carece del subsistema de video y de 23 commits; `main` local tiene un merge no publicado (`c5bd8d1`); sin tags; la misma rama… | Parcial | tags locales `baseline-2026-11-develop` y `baseline-2026-11-main`, sin publicar. La sincronización de `main` por PR queda pendiente: el usuario pidió no tocar las ramas principales hasta revisar todo |
| DOC-01 | Documentación | README de una línea (`# Atenea_UI`). | Parcial | README con compilación, ejecución, pruebas, paquetes y estructura; desde la Etapa 7, manual de usuario, de instalación, guía de desarrollo, SAD y SDD. El criterio de aceptación exige que lo valide un… |
| PRU-01 | Pruebas | Sin pruebas automatizadas (0 tests C++/Python), sin CTest/pytest, sin CI. | Parcial | la Etapa 0 dejó 100 pruebas (72 C++, 28 Python); tras la Etapa 6 pasan en local 362 casos C++, 2 comprobaciones de arquitectura, el autodiagnóstico del ejecutable y 119 pruebas Python. La CI está… |

### Medio (18)

| ID | Área | Hallazgo | Estado | Qué falta |
|---|---|---|---|---|
| ARQ-05 | Arquitectura | Implementaciones paralelas: 3 visores Python, 2 pilas de mapa, 2 `DataCleaner`/`FileHelper`, 2 simuladores, 2 `.spec` de PyInstaller. | Parcial | retirados del árbol, sin referencias y archivados en `archive/legacy-2026-11`: los originales de las herramientas de `tools/`, `client_viewer2.py`, `ventana_extra.py`, `stl_rotator_pyglet.py`,… |
| COD-04 | Código | Cuatro parsers distintos del mismo formato, sin verificación de conversión. | Parcial | en C++ un solo parser (`TelemetryParser`) y un contrato v1 con pruebas en C++ y Python. Los visores Python siguen leyendo el CSV con su propio parser hasta pasarse a v1 |
| COD-07 | Código | QSS en línea duplicado y números mágicos (puertos, timeouts, tamaños, umbrales). | Parcial | puertos, rutas, umbrales y plazos en la configuración con esquema. Los estilos QSS en línea y los *design tokens* son de la Etapa 4 |
| COM-08 | Comunicación | Modo biblioteca FFmpeg: `stimeout` no aplica a UDP (bloqueo sin timeout); punteros `AVPacket*`/`AVCodecParameters*` emitidos por señal solo… | Abierto | — |
| COM-11 | Comunicación | Si TileServer no está activo, el mapa muestra un globo azul y los errores solo van a la consola (verificado en navegador). | Abierto | — |
| SEG-03 | Seguridad | Puertos UDP de video escuchando en todas las interfaces. | Abierto | — |
| SEG-04 | Seguridad | WebEngine con acceso de contenido local a URLs remotas, contenido inseguro, portapapeles y ventanas desde JS; Leaflet por CDN sin SRI; UA… | Resuelto en el código | ajustes seguros de WebEngine (solo se mantiene lo que el mapa en línea necesita), sin agente de usuario falso y Leaflet de la CDN con SRI. Falta abrir el visor para confirmar que el mapa carga igual |
| SEG-06 | Seguridad | Ejecutables resueltos por `PATH` (ffmpeg, tileserver-gl, npx) y `.ps1` con `-ExecutionPolicy Bypass`. | Abierto | — |
| SEG-07 | Seguridad | Binario ELF `build/Atenea`, `.obj` y archivos IDE/log versionados con rutas personales (`C:\Users\…`, `/home/…`, Escritorio en… | Parcial | binarios, IDE y logs fuera del índice. Siguen en el historial, que no se reescribe por regla del encargo |
| SEG-08 | Seguridad | Dependencias sin fijar: sin `requirements`/lock, `tileserver-gl` global sin versión, ffmpeg del sistema, sin SBOM. | Parcial | bloqueos con hashes de los visores, SBOM con el hash de cada archivo y versiones fijadas en el visor congelado. Sin `pip-audit` ni `trivy`; los *digests* de las imágenes Docker se exigen en `.env`… |
| REN-03 | Rendimiento | Reconstrucción completa del scatter 3D por muestra (O(n), O(n²) acumulado). | Resuelto en la lógica | trayectoria 3D acotada y cargada por partes (antes, reconstruida entera con cada muestra). El coste de dibujo de la vista 3D (OpenGL) no se ha medido |
| UI-05 | Interfaz | Etiquetas/unidades erróneas: HDOP en "°", "Satélital" muestra la fecha, "Ángulo de ataque" para actitud, "3D y OSM" sin OSM, "Iniciar… | Parcial | en la aplicación C++, HDOP y satélites sin «°», decimales por magnitud, títulos de tarjetas corregidos, 4 servos (los de la trama) y la opción del visor como «Visor de actitud y mapa». El visor… |
| UI-07 | Interfaz | Navegación multiventana; funciones en menú hamburguesa; ítem deshabilitado pintado de verde como "pantalla actual"; calibraciones sin… | Parcial | ventana principal con navegación por módulos, cabecera y barra de estado; todo a ≤ 2 clics; «pantalla actual» marcada; calibraciones ocultas tras `ui.showCalibration`. Opcional (`ui.shell`) hasta la… |
| UI-08 | Interfaz | Tamaños fijos en píxeles y fuentes en px. | Parcial | fuentes en puntos, ningún tamaño fijo de ventana, mínimo 1058×664 lógico. Falta verlo en pantallas reales al 150 % y 200 % |
| DEP-02 | Dependencias | Instrucciones contradictorias (PyQt5 y PyQt6, pyvista/vtk sin uso en el visor principal; PySide2/PySide6 en prototipos). | Parcial | `requirements.txt` por componente con versiones observadas; desde la Etapa 6, bloqueos con hashes de los dos visores (y del contenedor del mapa) que se instalan con `--require-hashes`. `tools/` y… |
| DEP-03 | Dependencias | Qt Charts y Qt Data Visualization: el kit Qt 6.10.2 instalado en la máquina auditada no incluye Data Visualization (el proyecto no compila… | Abierto | — |
| BLD-02 | Compilación | Búsqueda manual de FFmpeg enlaza bibliotecas `-NOTFOUND` si solo `avcodec` existe; `add_definitions` global; sin opción para elegir backend. | Abierto | — |
| BLD-03 | Compilación | Reproducibilidad atada al kit local; `build.sh` solo Linux y escribe en el `build/` versionado. | Parcial | `CMakePresets.json` verificado en un clon limpio. Falta verlo en la CI de GitHub |

### Bajo (8)

| ID | Área | Hallazgo | Estado | Qué falta |
|---|---|---|---|---|
| ARQ-10 | Arquitectura | Nombre del producto inconsistente: BUHO_CURRU, GUI_FRECCIA, FRECCIA_XAE, Atenea_UI, Freccia_Proyect. | Abierto | — |
| COD-10 | Código | 6 warnings con `-Wall -Wextra`; QObjects con lógica en headers; `SensorData` sin inicializadores por defecto. | Parcial | `-Wall -Wextra` en todos los objetivos con 0 avisos, y `-Werror` en el preset de CI. Lo demás del hallazgo (QObjects con lógica en cabeceras) no se ha revisado |
| COD-11 | Código | Mezcla español/inglés en identificadores, UI y logs. | Abierto | — |
| SEG-09 | Seguridad | Se confía en cualquier proceso que escuche en 127.0.0.1:8080/5000. | Abierto | — |
| SEG-10 | Seguridad | Servidor de desarrollo Werkzeug en ejecución normal (127.0.0.1). | Abierto | — |
| REN-07 | Rendimiento | Cesium con `requestRenderMode=false` (verificado) y muestras de trayectoria sin límite. | Resuelto en el código | Cesium con `requestRenderMode` y estela acotada a 900 s, comprobado ejecutando `script.js`. Falta medir la CPU en reposo con el mapa abierto |
| UI-11 | Interfaz | Diálogos y textos en inglés en una UI en español. | Abierto | — |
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
- **SEG-01 con la aplicación completa** (`Get-NetTCPConnection` con la app en marcha): la clase real está probada. La app crea el servidor al abrir una ventana de gráficas.
- **DAT-12 con el `.exe` de PyInstaller:** el código ya no usa `__file__`, pero falta compilar `FRECCIA_XAE.exe` y comprobarlo.
- **Rendimiento con clientes TCP reales y con hardware.**
- **CI de GitHub:** sin publicar la rama.

### 5. Etapa 2 — reorganización arquitectónica (2026-11-22)

- **Hardware real:** desconexión y reconexión física del USB (COM-05) y adquisición a 200 Hz con el computador de vuelo. Sin un par de puertos virtuales (com0com) tampoco se probó la lectura real de datos (`SerialReader::onReadyRead`).
- **Interfaz:** el tiempo de cuadro en el equipo real (R-81 es offscreen) y la sesión guiada de GUI con el equipo, también con `ui.shell` y la vista 3D.
- **Visores con ventana:** el mapa offline con su ventana pywebview y el visor heredado (WebEngine) tras los cambios de SEG-04 no se abrieron: no se abren ventanas en el equipo del usuario sin una sesión guiada. Están probados por código, con `--headless` el mapa y con pruebas de texto el visor.
- **Python de Microsoft Store:** sus hijos (TileServer-GL) salen del Job Object. Al detener el mapa se terminan (R-73), pero si la aplicación se cerrara de forma anómala podrían quedar vivos. Con un Python de python.org no pasa (`map.python`).
- **Cola hacia la interfaz:** las muestras viajan al hilo de la interfaz por la cola de eventos de Qt, que no está acotada. Si la interfaz se bloquea mucho tiempo, esa cola crece (a 200 Hz, unas 12.000 muestras por minuto). La adquisición y el disco no se ven afectados. No se ha medido el consumo de memoria en ese caso.
- **CI de GitHub:** sin publicar la rama.

### 6. Etapa 3 — modernización de datos (2026-11-22)

- **Reglas con datos reales:** los valores por defecto (rangos, tasas, escala mínima de Hampel, 4 satélites) no se han contrastado con sesiones reales de vuelo ni de banco. Con el simulador, que genera valores aleatorios en cada trama, muchas muestras salen con `rate_exceeded`.
- **CI y Linux:** el reproceso determinista y el validador de esquemas corren en `ctest` y `pytest`, pero la CI de GitHub no se ha ejecutado (rama sin publicar) y TC-REG-02 pide también Linux.
- **Interfaz:** los controles de reproducción y el eje de tiempo de la vista 3D (OpenGL) no se han usado con una persona ni con pantalla; la vista 3D no se prueba offscreen.
- **Parquet:** no implementado (dependencia nueva, requiere autorización).
- **Identificador de sesión:** la sesión del contrato v1 (puerto 5010) y la de disco aún no comparten identificador.

### 7. Etapa 4 — modernización de interfaces (2026-12-01)

- **Operadores:** el riesgo de la etapa (aceptación) sigue abierto. Falta la prueba de tareas con el equipo y la sesión guiada de GUI. Por eso la ventana principal sigue siendo opcional (`ui.shell`, por defecto `false`).
- **Escalado real a 150 % y 200 %:** solo se ha medido el tamaño lógico offscreen (R-118). Falta verlo en pantallas reales con esos factores.
- **Trayectoria ENU** (Documento 8 §5.3): no implementada; la vista 3D sigue con longitud, tiempo y latitud. Es la capa 3 que quedó de la Etapa 3.
- **Cámaras como módulo propio:** siguen dentro de Trayectoria, con el modo foco y el PiP de antes.
- **Modelo 3D de actitud dentro de la aplicación:** Qt Quick 3D no está instalado y su descarga necesita autorización. El modelo `.stl` sigue en el visor FRECCIA_XAE, que se inicia desde el módulo Visores.
- **Mapa dentro de la aplicación:** sigue en su ventana (fase pendiente de ADR-0005); se inicia y se detiene desde el módulo Visores.
- **Docks y segundo monitor:** no implementados.
- **i18n (UI-11):** los textos están en español, pero no pasan por `tr()` (1 llamada en `Source_Files`) ni hay archivos `.ts`.
- **UI-02 completo:** el visor y el mapa Python no envían sus fallos al centro de notificaciones; solo se ve si su proceso cae.
- **Calibraciones:** ocultas tras `ui.showCalibration` hasta que exista el protocolo de comandos hacia el firmware.
- La vista 3D (OpenGL) y el video no se prueban offscreen.

### 8. Etapa 5 — optimización (2026-12-02)

- **Equipo real con pantalla y GPU:** todas las cifras de interfaz son offscreen. RAS-02 (p95 < 16 ms con 50 Hz y 4×30 fps a la vez) no se ha medido con las cámaras dibujándose: el video OpenGL no funciona offscreen.
- **Vista 3D y video dibujados:** coste de la trayectoria 3D y de la subida de texturas (ahora solo con frame nuevo) sin medir.
- **Mapa Cesium:** CPU y GPU en reposo y a 10 Hz con el mapa abierto 30 min (Documento 9 §7), sin medir.
- **ADR-0011:** el buzón está hecho; la evaluación de libav en proceso o de Qt Multimedia (que sí está instalado: `Qt6Multimedia` y el plugin `ffmpegmediaplugin`) y el render moderno (sin `glBegin`) siguen pendientes. COM-08 (modo biblioteca, no compilado) sigue abierto.
- **REN-09** (tamaño del paquete) pasa a la Etapa 6 (distribución), donde se valida en un equipo limpio.
- La CI de GitHub no se ha ejecutado (no se ha publicado la rama).

### 9. Etapa 6 — distribución (2026-12-02)

- **Equipo limpio de verdad (TC-DIST-02):** Windows Sandbox necesita activarse con elevación y no se usó; la prueba aísla el PATH, pero Qt, Python y FFmpeg siguen instalados en el equipo.
- **Uso real del paquete instalado:** el autodiagnóstico no abre ventanas; abrir la interfaz instalada y adquirir con el simulador (TC-DIST-03), cierre forzado (TC-DIST-04), reinstalación y actualización (TC-DIST-06) no se probaron.
- **Docker:** `docker compose up` con las imágenes fijadas por digest (TC-DIST-09); el *healthcheck* de TileServer-GL supone `wget` y `/health` en la imagen. Los servicios sim, bridge, tiles-job y builder del Documento 14 quedan sin crear.
- **Auditoría de dependencias (TC-DIST-10):** `pip-audit` y `trivy` no se ejecutaron (requieren descargas no autorizadas).
- **Licencia (ADR-0010):** bloquea publicar. El workflow `release-windows` sube los paquetes como artefactos y no crea un release; no se ha ejecutado (la rama no se ha publicado).
- **Firma Authenticode:** sin certificado; el instalador mostrará la advertencia de SmartScreen.
- **Numeración de versiones:** 0.6.0 es preliminar.
- **ffmpeg y mapa offline:** fuera del paquete (licencias y dependencias externas); siguen siendo requisitos del equipo.

### 10. Etapa 7 — documentación (2026-12-02)

- **Manual de usuario con operadores:** nadie del equipo lo ha seguido con la aplicación instalada.
- **Exactitud de la prosa:** la comprobación automática cubre referencias, no afirmaciones; el SAD, el SDD y los manuales se revisaron leyendo el código.
- **Seguridad:** `Threat_Model` y `Permissions_Matrix` sin crear.
- **Versionado:** la política depende de la decisión de numeración.
