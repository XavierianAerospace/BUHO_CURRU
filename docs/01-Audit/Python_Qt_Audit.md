# Documento 5 — Auditoría Python y Qt (Fase IV)

> No existen archivos `.ui` en el repositorio: toda la interfaz C++ se construye por código. `resources.qrc` existe pero no se compila (ARQ-08).

## 1. Inventario de ventanas y componentes visuales

| # | Ventana / componente | Tecnología | Archivo | Clase principal | Dependencias | Función | Estado |
|---|---|---|---|---|---|---|---|
| 1 | Inicio | Qt Widgets (C++) | `InicioWindow.cpp/.h` | `InicioWindow` | `WindowManager`, `QProcess`, `QMovie` | Lanzador con casillas 2D/3D/Mapa | Activa — rediseñar |
| 2 | Gráficas 2D | Qt Widgets + Charts | `widget.cpp/.h` | `Widget` | `SensorManager`, `WindowManager`, `TopToolbar`, `DataTopic`, `RangeChecker` | 10 gráficas, 6 servos, 8 indicadores, paquete crudo | Activa — refactorizar |
| 3 | Gráfica con hover/paneo/alerta | `QChartView` | `widget.h:37-149` | `HoverChartView` | `QTimer` | Cursor, paneo, parpadeo de alerta | Activa |
| 4 | Configurar puerto serie | `QDialog` local | `widget.cpp:643-758` | (anónima) | `QSerialPortInfo` | Puerto/baudios | Activa (solo desde ventana 2D) |
| 5 | Gráficas 3D y OSM | Qt Widgets + Data Visualization | `Graph3DWindow.cpp/.h` | `Graph3DWindow` | `VideoSubsystem`, `DataTopic`, `WindowManager`, `CameraWidget` | 4 cámaras + trayectoria 3D + modos de maximizado | Activa |
| 6 | Contenedor PiP | `QFrame` | `Graph3DWindow.h:36-97` | `PiPContainer` | — | Miniaturas arrastrables | Activa |
| 7 | Cámara | `QWidget` + `QOpenGLWidget` | `CameraWidget.cpp/.h` | `CameraWidget`, `VideoRenderer` | OpenGL | Video + estado + watchdog 3 s | Activa |
| 8 | Barra superior | `QWidget` | `TopToolbar.cpp/.h` | `TopToolbar` | `WindowManager`, `Widget`, `Graph3DWindow` | Grabar, Ver antiguos, Rx, Reiniciar, menú | Activa (una instancia por ventana) |
| 9 | Menú principal | `QMenu` | `TopToolbar.cpp:99-131` | — | — | Cambiar pantalla, COM, calibrar, salir | Activa (calibración sin acción) |
| 10 | Confirmación de salida | `QMessageBox` | `TopToolbar.cpp:275-286` | — | — | Salir | Activa (en inglés) |
| 11 | Abrir sesión CSV | `QFileDialog` | `TopToolbar.cpp:230-238` | — | — | Replay | Activa |
| 12 | Scatter 3D | `Q3DScatter` en `createWindowContainer` | `Graph3DWindow.cpp:88-119` | — | — | Trayectoria (lon, índice, lat) | Activa |
| 13 | Mapa + actitud (heredado) | PyQt6 + QtWebEngine + pyqtgraph.opengl | `Source_Py/client_viewer.py` | `SensorClientWindow` | Leaflet online, trimesh/numpy-stl | Mapa, modelo STL, 4 placeholders de cámara | Activa (lanzada por C++) |
| 14 | Seleccionar STL | `QFileDialog` (Python) | `client_viewer.py:1048-1051` | — | — | Cargar modelo | Activa |
| 15 | Mapa 3D Cesium | pywebview + Flask | `PyWindow/main.py` | (ventana webview) | TileServer-GL, MBTiles | Globo offline con trayectoria | Activa (manual) |
| 16 | "Ángulo de ataque" sin mapa | PyQt6 + pyqtgraph | `PyWindow/client_viewer.py` | `SensorClientWindow` | — | Modelo STL + actitud | Experimental (nadie la lanza) |
| 17 | Visor PyVista | PyQt6 + PyVista | `Source_Py/client_viewer2.py` | `SensorClientWindow` | `pyvista` (no instalado) | Variante antigua | Obsoleta |
| 18 | Ventana extra | PySide2 | `Source_Files/ventana_extra.py` | `VentanaExtra` | — | Prueba de concepto | Obsoleta |
| 19 | Rotador STL | pyglet | `Source_Py/stl_rotator_pyglet.py` | — | — | Prueba de concepto | Experimental |
| 20 | MapViewer QML | Qt Quick / QtLocation (ejemplo de Qt) | `PyWindow/MapViewer/**` | `ApplicationWindow` | — | Ejemplo oficial copiado | Obsoleta (no se carga) |
| 21 | Mapa Leaflet independiente | HTML/JS | `Source_Py/Map/Map.html` | — | — | Página suelta | No utilizada |

**Elementos ocultos o engañosos:** tarjetas Servo 5 y 6 (nunca se actualizan), tarjeta "Paracaídas" (siempre "N/A"), indicadores "Conexión"/"T. Inicio" (valores fijos), etiquetas de calidad de cámara (aleatorias), acciones "Calibrar Acelerómetro/Giroscopio" (sin efecto).

## 2. Auditoría por ventana (aplicación C++)

| Aspecto | Inicio | Gráficas 2D (`Widget`) | 3D + cámaras (`Graph3DWindow`) | `CameraWidget` | `TopToolbar` |
|---|---|---|---|---|---|
| 1 Responsabilidad | Lanzar ventanas y proceso Python (mezcla UI + gestión de procesos) | Excesiva: UI, parseo, alertas, cronómetro, diálogo serie, disparo de REC | UI + suscripción a datos + arranque del video en puertos fijos | Adecuada | Barra + navegación + lógica de "ver antiguos" |
| 2 Clase principal | `InicioWindow : QWidget` | `Widget : QWidget` | `Graph3DWindow : QWidget` | `CameraWidget : QWidget` | `TopToolbar : QWidget` |
| 3 Inicialización | Constructor; `setFixedSize(600,400)` contradice `resize(300,150)` de `main.cpp:13` | Constructor de ~540 líneas (`widget.cpp:44-587`) | Constructor arranca 4 canales de video (`:82-85`) | `handleTimeout()` inicial → estado desconectado | `setupUI` + `setupConnections` + sincroniza estado |
| 4 Ciclo de vida | Se cierra tras iniciar; si no hay otras ventanas, termina la app (UI-03) | Top-level sin padre, nunca se destruye (oculta al cerrar) | `WA_DeleteOnClose`; los canales de video siguen vivos | Hijo del contenedor | Hijo de cada ventana |
| 5 Dependencias | `WindowManager`, `QProcess` | 6 clases + 2 singletons | 5 clases + 3 singletons | OpenGL | `WindowManager` + ventanas concretas (ciclo) |
| 6 Señales | `iniciar(bool,bool)` | — | — | `clicked(CameraWidget*)` | — |
| 7 Slots | `checkSelection`; `onError`/`onFinished` **nunca conectados** | `abrirDialogoSerial`, `resetCharts` | `resetData`, `toggleCameraMaximize` | `handleTimeout` | 13 slots; `updateSerialConfig` vacío y sin conectar |
| 8 Eventos | — | Hover, paneo, doble clic (en `HoverChartView`) | `eventFilter` doble clic en 3D | `mousePressEvent`, `resizeEvent`, `paintEvent` | — |
| 9 Procesamiento de datos | — | `SensorData::deserialize` + reglas + escalado de ejes en la vista | `deserialize` + reconstrucción completa del scatter | Conversión/repack de `QImage` | Lanza `loadFromCsv` síncrono |
| 10 Comunicación | `QProcess` | Suscripción encolada a `DataTopic`; `WindowManager` | Suscripción directa a `DataTopic`; `VideoSubsystem` | Recibe frames | `WindowManager` |
| 11 Estado | Casillas | `static int t`, `tiempoIniciado`, `modoArchivo_`, propiedades `fileMode` en etiquetas | `m_maximizeMode`, `pointHistory` | `m_connectionLost` | `m_pantalla1Activa` |
| 12 Errores | Solo `qDebug` | `QMessageBox` en puerto serie; resto silencioso | Ninguno | Overlay "CONNECTION LOST" | Ninguno para CSV inválido |
| 13 Memoria | `QMovie` y `QProcess` sin padre (fuga) | Series sin límite; overlays borrados manualmente (correcto) | `pointHistory` sin límite | Copia de frame por actualización | — |
| 14 Cierre de recursos | No detiene el proceso lanzado | No cierra timers ni datos | No detiene video | — | — |
| 15 Actualización | — | Por muestra (10 series × `append` + `setName` + ejes) | Por muestra (O(n)) | Por frame | Por señal |
| 16 Rendimiento | `waitForStarted()` bloquea | Animaciones activas (REN-02) | O(n²) acumulado (REN-03) | OpenGL inmediato + `glTexImage2D` por *paint* (REN-05) | — |
| 17 Consistencia visual | Negro/blanco/naranja | Negro/#2c2c2c, colores Qt básicos | Tema "Retro" + rojos | #111 | Negro/rojo/verde |
| 18 Accesibilidad | Sin atajos | Alertas solo por color, parpadeo 2 Hz | Sin teclado | Texto rojo/verde | Sin atajos ni nombres accesibles |
| 19 Reutilización | — | `crearGrafica` lambda reutilizable (bien), pero no extraída | `PiPContainer` reutilizable | Buena | Duplicada por ventana |
| 20 Calidad del código | Media | Baja (God class) | Media | Media-alta | Media |
| **Decisión** | Reemplazar por panel de conexión en el shell | Dividir: `ChartPanel` + `TelemetryDashboard` + ViewModel | Separar `CameraWall` y `TrajectoryView` | Mantener; renderer moderno | Sustituir por `QToolBar` + navegación del shell |

## 3. Auditoría por ventana (Python)

| Aspecto | Visor heredado `Source_Py/client_viewer.py` | Mapa Cesium `PyWindow/main.py` | Visor `PyWindow/client_viewer.py` |
|---|---|---|---|
| Responsabilidad | UI + generación de ~600 líneas de HTML en un f-string + carga STL + cliente TCP + CSV | Orquestación de TileServer + Flask + pywebview + cliente TCP | Visor de actitud |
| Ciclo de vida | `WA_DeleteOnClose`; hilo daemon TCP sin reconexión | Para TileServer en `finally` (solo el *wrapper*) | Hilo TCP con reconexión |
| Errores | `print("DEBUG …")` | Mensajes claros en consola | `except Exception: pass` en cada mensaje (`AttributeError` por `self.webview` inexistente, `:351`) |
| Concurrencia | Señales PyQt desde hilo (patrón correcto) | `evaluate_js` desde hilo | Correcto |
| Datos | CSV junto a `__file__` (DAT-12) | — | — |
| Seguridad | Ajustes WebEngine permisivos, UA falsificado (SEG-04) | Puertos configurables, bind 127.0.0.1 (bien) | Sandbox de Chromium desactivado (SEG-05) |
| Actitud 3D | Orden de Euler invertido (COD-02) | — | Mismo defecto |
| Decisión | Retirar tras migrar el mapa y la actitud | Mantener como *sidecar* transitorio | Integrar su lógica en el módulo Actitud (C++) |

## 4. Auditoría específica de Qt

| Tema | Situación | Evaluación |
|---|---|---|
| Jerarquía de widgets | Ventanas top-level `QWidget` independientes; no se usa `QMainWindow`, docks ni barra de estado | Navegación fragmentada; sin estado global visible |
| `QThread` | Patrón *worker* + `moveToThread`, pero el slot `start()` ejecuta un bucle infinito (`VideoManager.cpp:45,165`) | El *event loop* del hilo nunca corre; `stop()` depende de un atómico; no se usa `requestInterruption` ni `QThread::wait` al salir |
| `QThreadPool`/`QRunnable` | No usados | Candidatos para escritura de archivos/replay |
| Signals/slots | Mayoritariamente sintaxis moderna con contexto (`this`) | Correcto; problemas: señales sin receptor (`serialConfigChanged`, `connectionStatusChanged`), señal nunca emitida (`rawPacketReceived`), punteros FFmpeg crudos como argumentos (COM-08), conexión mixta directa/encolada al mismo emisor (`DataTopic`) que provoca el orden incorrecto de DAT-10 |
| `QTimer` | Cronómetro 1 s, timeout 30 s, watchdog 3 s, parpadeo 500 ms, `singleShot(200)` | Adecuado; el cronómetro cuenta segundos de pared sin relación con datos |
| `QProcess` | Visor (sin padre, sin parada) y ffmpeg (en pila de un hilo bloqueado) | Sin supervisión ni Job Object (COM-07, COM-10) |
| Model/View | No usado | Para tablas de sesiones/diagnóstico en el TO-BE |
| QRC | No compilado | ARQ-08 |
| `.ui` | No existen | Aceptable; se recomienda mantener UI por código con componentes reutilizables |
| Event loop | Bloqueado por E/S por muestra (REN-01), `waitForStarted`, replay CSV síncrono (REN-06) | Riesgo de congelamientos |
| Ownership | `new` sin padre en `main.cpp`, `InicioWindow` (`QProcess`, `QMovie`); series 3D eliminadas tras `removeSeries` (correcto) | Fugas menores y ausencia de apagado ordenado (ARQ-07) |
| OpenGL | `VideoRenderer` usa pipeline fijo (`glBegin/glEnd`, `GL_QUADS`) | Solo funciona en perfiles de compatibilidad; migrar a shaders o `QVideoWidget`/`QRhi` |
| Escalado DPI | Qt 6 activa high-DPI por defecto, pero tamaños fijos en px (UI-08) | — |

## 5. Auditoría específica de Python

| Tema | Hallazgo |
|---|---|
| Organización | Scripts sueltos; solo `PyWindow/backend` es paquete (sin `__init__.py`, funciona como *namespace package*). Sin `pyproject.toml`/`requirements.txt`. |
| Importaciones sin uso (AST) | `Source_Py/client_viewer.py`: `pg`, `QWebEnginePermission`, `QPainter`, `QSize`; `PyWindow/client_viewer.py`: `QSplitter`, `QTimer`, `QUrl`, `QWebEngineView`, `QWebEngineProfile`, `QWebEngineSettings`; `mock_telemetry.py`: `random`; `client_viewer2.py`: `np`, `trimesh`, `npstl_mesh`; `verify_topic.py`: `time`. |
| Tipado | Mínimo (algunas anotaciones en firmas). |
| Excepciones | Capturas amplias (`except Exception`) que ocultan errores; `print` en lugar de `logging`. |
| Hilos | Hilos *daemon* + señales PyQt (patrón correcto); sin `multiprocessing`/`asyncio`. |
| Variables globales | Constantes de módulo configurables por entorno en `PyWindow/main.py` (buena práctica). |
| Funciones extensas | `_create_enhanced_map` (~630 líneas, HTML+CSS+JS embebido). |
| Clases con demasiadas responsabilidades | `SensorClientWindow` (UI + mapa + STL + TCP + CSV). |
| Código repetido | Carga de STL, brújula, ejes y cubo duplicados entre los dos `client_viewer.py`; parseo de trama duplicado 3 veces. |
| Archivos | Apertura/cierre por línea; HTML temporal borrado en `closeEvent` (correcto). |
| Dependencias incompatibles | Instrucciones mezclan PyQt5 y PyQt6; prototipos con PySide2 y PySide6 (QML). |
| Interoperabilidad con C++ | Solo por TCP de texto y lanzamiento de proceso: formato posicional duplicado, puertos/rutas fijos, ciclo de vida no gestionado. Dos runtimes de Qt distintos en la misma máquina (C++ Qt 6.7.3; PyQt6 trae Qt 6.11) — sin conflicto por estar en procesos separados, pero duplica el tamaño de distribución. |

## 6. Código obsoleto, muerto o redundante

| Elemento | Ubicación | Tipo | Evidencia | Certeza |
|---|---|---|---|---|
| `Widget::abrirVentana3DDesdeExterno()` | `widget.cpp:637` | Muerto (vacío, sin llamadas) | `git grep` | Alta |
| `TopToolbar::updateSerialConfig()` | `TopToolbar.cpp:219-220` | Muerto (vacío, sin conectar) | grep + warning `-Wunused-parameter` | Alta |
| `InicioWindow::onError/onFinished`, miembro `process` | `InicioWindow.cpp:147-161`; `.h:32` | Muerto (slots nunca conectados) | grep | Alta |
| `VideoDecoder::decodeRawPacket` (generador de frames de colores) | `VideoDecoder.cpp:114-124` | Muerto: `rawPacketReceived` nunca se emite | grep | Alta |
| Señales `serialConfigChanged`, `connectionStatusChanged` | `WindowManager.h:69`; `VideoManager.h:29` | Sin receptores | grep | Alta |
| `SensorManager::getVectorData` + `vectorData` | `SensorManager.h:23,42` | Sin uso (memoria creciente) | grep | Alta |
| `WindowManager::isMapActive` | `WindowManager.cpp:123-125` | Sin llamadas | grep | Alta |
| `nowTimestamp()` | `FileHelper.cpp:18-33` | Sin uso | warning `-Wunused-function` | Alta |
| `Widget::xIndex`, `t_`, `m_graph3DWindow` | `widget.h:166,170,181` | Miembros sin uso | grep | Alta |
| `Graph3DWindow::rootEntity`, `rocketTransform`, `view3D`, `container3DModel` | `Graph3DWindow.h:143-146` | Miembros no inicializados sin uso | grep | Alta |
| Acciones "Calibrar Acelerómetro/Giroscopio" | `TopToolbar.cpp:123-124` | Funcionalidad inexistente | Sin `connect` | Alta |
| Tolerancia a prefijo `#…:` en la vista | `widget.cpp:453-457` | Lógica inalcanzable (la línea viene de `serialize()`) | Análisis de flujo | Alta |
| `if (i >= 6) continue;` dentro de bucle `i < 6` | `widget.cpp:303` | Condición imposible | Lectura | Alta |
| Bucle de color por ítem del *trail* | `Graph3DWindow.cpp:153-158` | Ineficaz (cambia el color base de la serie en cada iteración) | Lectura + API Q3DScatter | Alta |
| `#include <QUdpSocket>`, `<QNetworkDatagram>` | `VideoManager.cpp:6-7` | Includes sin uso | grep | Alta |
| 6 módulos Qt 3D | `CMakeLists.txt` | Dependencias sin uso | windeployqt: 0 DLL | Alta |
| `src/`, `include/`, `data/gps_log.csv` | — | Prototipo obsoleto con bug | No en CMake | Alta |
| `Source_Py/client_viewer2.py`, `stl_rotator_pyglet.py`, `Source_Files/ventana_extra.py`, `PyWindow/MapViewer/**`, `Source_Py/Map/Map.{html,js,css}` | — | Experimentales/obsoletos sin referencias | grep de nombres y de carga dinámica (`QUrl`, `load`, `glob`) | Alta |
| `PyWindow/backend/mbtiles_server.py` | — | Sin referencias en código (solo README) — **conservar**: reutilizable para teselas raster (ADR-0005) | grep | Alta |
| `PyWindow/client_viewer.py` | — | No lanzado por nada; contiene la versión corregida del cliente TCP | grep | Media (puede usarse manualmente) |
| `Others/tempCodeRunnerFile.py` | — | Temporal de VS Code (copia antigua del simulador) | Nombre + contenido | Alta |
| `Source_Py/build.spec` vs `FRECCIA_XAE.spec` | — | Duplicados con parámetros contradictorios | Lectura | Media (no se sabe cuál usa el equipo) |
| `.pyc`, `tileserver-gl.log`, `build/**` | — | Generados/temporales | — | Alta |

Ninguno de estos elementos se ha eliminado: la eliminación está planificada en la Etapa 2 tras la red de pruebas de la Etapa 0 (regla "no eliminar funcionalidades sin comprobar referencias y comportamiento").
