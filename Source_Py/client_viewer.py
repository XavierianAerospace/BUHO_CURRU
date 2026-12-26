import sys
import os
import json
import socket
import threading
import time
from contextlib import ExitStack, suppress
from pathlib import Path

if not getattr(sys, "frozen", False):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Source_Files" / "PyWindow"))
from telemetry_wire import coordinates, decode_message, env_port, iter_lines, topic_port
from attitude_render import AttitudeOpenGlView, SoftwareAttitudeView

# Qt6
from PyQt6.QtWidgets import (
    QApplication, QWidget, QHBoxLayout, QVBoxLayout, QLabel, QPushButton, QFileDialog, QStackedWidget,
    QSplitter, QSizePolicy
)
from PyQt6.QtCore import pyqtSignal, QObject, QUrl, Qt, QTimer
from PyQt6.QtGui import QCloseEvent, QIcon

# Web engine
from PyQt6.QtWebEngineWidgets import QWebEngineView
from PyQt6.QtWebEngineCore import QWebEnginePage, QWebEngineSettings

# 3D viewer
import numpy as np
import pyqtgraph as pg
import pyqtgraph.opengl as gl

_trimesh = None
_npstl = None
try:
    import trimesh as _trimesh
except Exception:
    _trimesh = None
try:
    from stl import mesh as npstl_mesh
    _npstl = npstl_mesh
except Exception:
    _npstl = None


def _t(spanish, english):
    """Texto en el idioma de la interfaz: la aplicación pasa BUHO_UI_LANGUAGE."""
    return english if os.environ.get("BUHO_UI_LANGUAGE") == "en" else spanish


def _report_warning(message):
    text = " ".join(str(message).split())[:300]
    if sys.stdout is not None:
        print(f"BUHO_WARNING {text}", flush=True)


class MapPage(QWebEnginePage):
    def javaScriptConsoleMessage(self, level, message, line_number, source_id):
        if message.startswith("BUHO_MAP_TILES:"):
            _report_warning(_t("El mapa 3D no pudo cargar las teselas. Revise el servidor del mapa.",
                               "The 3D map could not load its tiles. Check the map server."))
        elif message.startswith("BUHO_MAP_RENDER:"):
            _report_warning(_t("Cesium no pudo iniciar el mapa 3D. Revise la disponibilidad de WebGL.",
                               "Cesium could not start the 3D map. Check that WebGL is available."))
        super().javaScriptConsoleMessage(level, message, line_number, source_id)

def resource_path(relative_path):
    """Obtiene la ruta absoluta para recursos, funciona para desarrollo y para PyInstaller"""
    try:
        # PyInstaller crea una carpeta temporal y almacena la ruta en _MEIPASS
        base_path = sys._MEIPASS
    except Exception:
        base_path = os.path.abspath(".")
    
    return os.path.join(base_path, relative_path)

def default_stl_path(name="CoheteGUI.STL"):
    """Modelo STL por defecto (Etapa 7, ARQ-04).

    Antes solo se buscaba relativo al directorio de trabajo, así que el visor
    congelado (o lanzado desde otra carpeta) arrancaba sin modelo. Orden: el
    directorio de trabajo (como antes), junto al programa (o dentro del visor
    congelado, sys._MEIPASS). None si no está.
    """
    candidates = [Path(name)]
    if hasattr(sys, "_MEIPASS"):
        candidates.append(Path(sys._MEIPASS) / name)
    candidates.append(Path(__file__).resolve().parent / name)
    for c in candidates:
        if c.is_file():
            return str(c)
    return None


def get_logo_paths():
    """Obtiene las rutas de logos compatibles con PyInstaller"""
    paths = []
    
    if hasattr(sys, '_MEIPASS'):
        # Estamos en el ejecutable de PyInstaller
        base_dir = Path(sys._MEIPASS)
        paths.extend([
            base_dir / "Map" / "assets" / "logo_xae.png",   # antes "Map / assets": nunca existía
            base_dir / "logo_xae.png"
        ])
    else:
        # Estamos en desarrollo
        base_dir = Path(__file__).resolve().parent
        paths.extend([
            base_dir / "assets" / "logo_xae.png",
            base_dir / ".." / "assets" / "logo_xae.png",
            Path("Map/assets/logo_xae.png")
        ])
    
    return paths


def _viewer_data_dir():
    """Carpeta donde el visor guarda lo que recibe (Etapa 1, DAT-12).

    Antes los CSV se escribían junto a este archivo; en el .exe de PyInstaller
    eso es la carpeta temporal _MEI*, que se borra al cerrar. Ahora se usa la
    misma raíz de datos que la aplicación C++: BUHO_DATA_DIR o
    %LOCALAPPDATA%\\BUHO_CURRU (Linux: ~/.local/share/BUHO_CURRU).
    """
    base = os.environ.get("BUHO_DATA_DIR")
    if base:
        return Path(base) / "visor"
    if sys.platform == "win32":
        root = os.environ.get("LOCALAPPDATA") or str(Path.home() / "AppData" / "Local")
    else:
        root = os.environ.get("XDG_DATA_HOME") or str(Path.home() / ".local" / "share")
    return Path(root) / "BUHO_CURRU" / "visor"


def _exit_without_teardown(code):
    """Termina el proceso con `code` sin el desmontaje de las bibliotecas.

    Con el mapa 3D cargado, Chromium (WebEngine) falla al recibir el aviso de
    salida del proceso (DLL_PROCESS_DETACH) mientras sus hilos siguen vivos: el
    visor terminaba en 0xC0000409 incluso con os._exit, la aplicación lo tomaba por
    un fallo y lo volvía a abrir al cerrarlo (R-172). Ya no queda nada por guardar
    (los CSV se escriben línea a línea): se vacían las salidas y, en Windows, se
    termina con TerminateProcess, que no envía ese aviso y conserva el código."""
    for stream in (sys.stdout, sys.stderr):
        if stream is not None:
            stream.flush()
    if sys.platform == "win32":
        import ctypes
        kernel32 = ctypes.WinDLL("kernel32")
        kernel32.GetCurrentProcess.restype = ctypes.c_void_p
        kernel32.TerminateProcess.argtypes = (ctypes.c_void_p, ctypes.c_uint)
        kernel32.TerminateProcess(kernel32.GetCurrentProcess(), code & 0xFFFFFFFF)
    os._exit(code)


def _map_url():
    """Dirección del mapa 3D (el backend de Source_Files/PyWindow en modo
    --headless). La pone la aplicación al lanzar el visor; vacía si no hay mapa."""
    return os.environ.get("BUHO_MAP_URL", "").strip()


class DataSignals(QObject):
    gps_update = pyqtSignal(float, float)
    map_update = pyqtSignal(object)
    session_changed = pyqtSignal()
    flight_update = pyqtSignal(object)
    attitude_update = pyqtSignal(float, float, float)
    status = pyqtSignal(str)

class SensorClientWindow(QWidget):
    def __init__(self, host="127.0.0.1", port=5000, stl_fixed_path=None, map_url=None, attitude_only=False):
        super().__init__()
        self.attitude_only = attitude_only
        self._map_loaded = False
        self._map_pending = None
        self._flight_pending = None
        self.setWindowTitle(_t("XAE_003_Telemetry - Actitud", "XAE_003_Telemetry - Attitude") if attitude_only else
                            _t("XAE_003_Telemetry - Mapa 3D y ángulo de ataque", "XAE_003_Telemetry - 3D map and angle of attack"))
        self.resize(640 if attitude_only else 1200, 720)
        self.map_url = map_url if map_url is not None else _map_url()

        # CONFIGURAR EL LOGO DE LA VENTANA
        try:
            logo_paths = get_logo_paths()
            logo_set = False
            
            for logo_path in logo_paths:
                if logo_path.exists():
                    self.setWindowIcon(QIcon(str(logo_path)))
                    print(f"DEBUG: Logo de ventana cargado desde: {logo_path}")
                    logo_set = True
                    break

            if not logo_set:
                print("DEBUG: No se encontró el archivo de logo, usando icono por defecto")
                self.setWindowIcon(self._create_default_icon())
                
        except Exception as e:
            print(f"DEBUG: Error cargando icono: {e}")
            self.setWindowIcon(self._create_default_icon())

        # Sin WA_DeleteOnClose: destruir la ventana con el mapa 3D (WebEngine) y la
        # vista OpenGL dentro del bucle de eventos daba un acceso inválido
        # (0xC0000409). Al cerrarla termina el bucle y el proceso sale sin ese
        # desmontaje (final de este archivo; R-172).

        # Señales internas
        self.signals = DataSignals()
        self.signals.gps_update.connect(self.on_gps_update)
        self.signals.attitude_update.connect(self.on_attitude_update)
        self.signals.map_update.connect(self.on_map_update)
        self.signals.session_changed.connect(self._reset_map_session)
        self.signals.flight_update.connect(self._on_flight_update)
        self.signals.status.connect(self.on_status)

        # Estado
        self.current_lat = None
        self.current_lon = None
        self.current_roll = 0.0
        self.current_pitch = 0.0
        self.current_yaw = 0.0
        self._attitude_error_reported = False

        # Ruta fija del STL
        self.fixed_stl_path = stl_fixed_path or default_stl_path()

        # Configurar UI
        self._setup_ui()

        if not self.attitude_only:
            self._init_map()

        # Inicializar escena 3D
        self._init_3d_scene()

        # Cargar STL fijo si existe
        if self.fixed_stl_path and os.path.exists(self.fixed_stl_path):
            self.load_stl(self.fixed_stl_path)
        else:
            self.signals.status.emit(_t("STL no encontrado en ruta fija.", "STL not found in its fixed path."))

        # Iniciar cliente TCP en hilo
        self.client_thread = threading.Thread(target=self._client_worker, args=(host, port), daemon=True)
        self.client_thread.start()

    def _create_default_icon(self):
        """Crea un icono por defecto si no se encuentra el archivo de icono"""
        from PyQt6.QtGui import QPixmap, QPainter
        from PyQt6.QtCore import QSize
        
        # Crear un pixmap de 64x64
        pixmap = QPixmap(64, 64)
        pixmap.fill(Qt.GlobalColor.blue)  # Fondo azul
        
        return QIcon(pixmap)

    def _setup_ui(self):
        """Mapa 3D a la izquierda (2/3) y ángulo de ataque / actitud a la derecha (1/3).

        El mapa 2D (Leaflet) y las cámaras ya no están aquí: el mapa 2D no va en la
        aplicación y las cámaras están en la ventana «Trayectoria 3D y cámaras»."""
        root = QVBoxLayout()

        top_controls = QHBoxLayout()
        self.lbl_status = QLabel(_t("Estado: desconectado", "Status: disconnected"))
        # Un mensaje largo (p. ej. el error de conexión) no ensancha la ventana.
        self.lbl_status.setSizePolicy(QSizePolicy.Policy.Ignored, QSizePolicy.Policy.Preferred)
        top_controls.addWidget(self.lbl_status, stretch=1)
        top_controls.addStretch(1)
        btn_load = QPushButton(_t("Cargar modelo .stl…", "Load .stl model…"))
        btn_load.clicked.connect(self.select_stl)
        top_controls.addWidget(btn_load)
        root.addLayout(top_controls)

        # 2/3 mapa, 1/3 ángulo de ataque; el divisor se puede mover.
        self.splitter = QSplitter(Qt.Orientation.Horizontal)

        if not self.attitude_only:
            # Mapa 3D (Cesium) o el motivo por el que no está
            self.map_view = QWebEngineView()
            self.map_message = QLabel()
            self.map_message.setAlignment(Qt.AlignmentFlag.AlignCenter)
            self.map_message.setWordWrap(True)
            self.map_message.setStyleSheet("background-color: #1e1e1e; color: #d0d0d0; padding: 24px;")
            self.map_stack = QStackedWidget()
            self.map_stack.addWidget(self.map_message)
            self.map_stack.addWidget(self.map_view)
            self.map_stack.setSizePolicy(QSizePolicy.Policy.Ignored, QSizePolicy.Policy.Expanding)
            self.splitter.addWidget(self.map_stack)

        # Ángulo de ataque / actitud
        right_panel = QWidget()
        right_col = QVBoxLayout(right_panel)
        right_col.setContentsMargins(0, 0, 0, 0)
        title = QLabel(_t("Ángulo de ataque y actitud", "Angle of attack and attitude"))
        title.setStyleSheet("font-weight: bold;")
        right_col.addWidget(title)
        self.view3d = AttitudeOpenGlView()
        self.view3d.opts['distance'] = 200
        self.view3d.setCameraPosition(distance=200, elevation=30, azimuth=45)
        self.software_attitude = SoftwareAttitudeView()
        self.attitude_stack = QStackedWidget()
        self.attitude_stack.setMinimumWidth(200)
        self.attitude_stack.addWidget(self.view3d)
        self.attitude_stack.addWidget(self.software_attitude)
        self.view3d.renderFailed.connect(self._use_software_attitude, Qt.ConnectionType.QueuedConnection)
        right_col.addWidget(self.attitude_stack, stretch=1)
        self.lbl_coords = QLabel("Lat: -, Lon: -")
        self.lbl_att = QLabel("Roll: - Pitch: - Yaw: -")
        right_col.addWidget(self.lbl_coords)
        right_col.addWidget(self.lbl_att)
        right_panel.setSizePolicy(QSizePolicy.Policy.Ignored, QSizePolicy.Policy.Expanding)
        self.splitter.addWidget(right_panel)
        if not self.attitude_only:
            self.splitter.setStretchFactor(0, 2)
            self.splitter.setStretchFactor(1, 1)
            self.splitter.setSizes([2000, 1000])

        root.addWidget(self.splitter, stretch=1)
        self.setLayout(root)

    def showEvent(self, event):
        super().showEvent(event)
        QTimer.singleShot(0, self._check_attitude_context)

    def _check_attitude_context(self):
        if self.isVisible() and self.attitude_stack.currentWidget() is self.view3d and not self.view3d.isValid():
            self._use_software_attitude("No se pudo crear el contexto OpenGL")

    def _use_software_attitude(self, reason):
        if self.attitude_stack.currentWidget() is self.view3d:
            self.attitude_stack.setCurrentWidget(self.software_attitude)
            _report_warning(f"La vista de actitud pasó a renderizado por software. {reason}")

    # ------------------------------------------------------------------ mapa 3D
    def _init_map(self):
        """Mapa 3D Cesium servido por el backend del mapa (Source_Files/PyWindow,
        en modo --headless). La aplicación pasa su dirección en BUHO_MAP_URL; si
        no está disponible se explica en su lugar y se reintenta solo."""
        self.map_view.setPage(MapPage(self.map_view))
        settings = self.map_view.settings()
        # Página http://127.0.0.1 propia: no necesita leer archivos locales ni
        # abrir ventanas, ni el portapapeles (SEG-04).
        settings.setAttribute(QWebEngineSettings.WebAttribute.LocalContentCanAccessRemoteUrls, False)
        settings.setAttribute(QWebEngineSettings.WebAttribute.AllowRunningInsecureContent, False)
        settings.setAttribute(QWebEngineSettings.WebAttribute.AllowWindowActivationFromJavaScript, False)
        settings.setAttribute(QWebEngineSettings.WebAttribute.JavascriptCanOpenWindows, False)
        settings.setAttribute(QWebEngineSettings.WebAttribute.JavascriptCanAccessClipboard, False)
        self._map_loaded = False
        self._map_attempts = 0
        self._map_pending = None
        self.map_view.loadFinished.connect(self._on_map_loaded)
        self.map_view.renderProcessTerminated.connect(self._on_map_renderer_terminated)
        self._map_retry = QTimer(self)
        self._map_retry.setSingleShot(True)
        self._map_retry.timeout.connect(self._load_map)
        # A lo sumo 10 envíos por segundo a la página (REN-07): solo la última muestra.
        self._map_flush = QTimer(self)
        self._map_flush.setInterval(100)
        self._map_flush.timeout.connect(self._flush_map)
        self._map_flush.start()
        if self.map_url:
            self._load_map()
        else:
            problem = os.environ.get("BUHO_MAP_PROBLEM", "").strip()
            self._show_map_message(
                "Mapa 3D no disponible.\n\n" + (problem or
                "Abra el visor desde XAE_003_Telemetry (opción «Mapa 3D y ángulo de ataque»): "
                "la aplicación arranca el servidor del mapa y le pasa su dirección."))

    def _show_map_message(self, text):
        self.map_message.setText(text)
        self.map_stack.setCurrentWidget(self.map_message)

    def _load_map(self):
        self._show_map_message(_t(f"Conectando con el mapa 3D en {self.map_url}…", f"Connecting to the 3D map at {self.map_url}…"))
        self.map_view.load(QUrl(self.map_url + (_t("", "?lang=en") if "?" not in self.map_url else "")))

    def _on_map_loaded(self, ok):
        self._map_loaded = bool(ok)
        if ok:
            self._map_attempts = 0
            self.map_stack.setCurrentWidget(self.map_view)
        else:
            self._map_attempts += 1
            if self._map_attempts == 6:
                _report_warning(_t("El visor sigue esperando al servidor del mapa 3D. Revise logs\\mapa.log.",
                                   "The viewer is still waiting for the 3D map server. Check logs\\mapa.log."))
            # El servidor del mapa (TileServer-GL y Flask) tarda unos segundos en arrancar.
            self._show_map_message(_t(f"Esperando el servidor del mapa 3D en {self.map_url}…\n"
                                      "Se reintenta solo. Su registro está en logs\\mapa.log.",
                                      f"Waiting for the 3D map server at {self.map_url}…\n"
                                      "It retries on its own. Its log is in logs\\mapa.log."))
            self._map_retry.start(2000)

    def _on_map_renderer_terminated(self, _status, _code):
        self._map_loaded = False
        self._show_map_message(_t("El proceso que dibuja el mapa 3D se detuvo. Se reintentará la carga.",
                                  "The process that draws the 3D map stopped. It will be loaded again."))
        _report_warning(_t("Se detuvo el proceso que dibuja el mapa 3D.", "The process that draws the 3D map stopped."))
        self._map_retry.start(2000)

    def on_map_update(self, payload):
        if self.attitude_only:
            altitude = payload.get("altitude")
            suffix = f"{altitude:.2f} m" if altitude is not None else "—"
            self.lbl_coords.setText(f"Lat: {payload['latitude']:.6f}  Lon: {payload['longitude']:.6f}  Alt: {suffix}")
        else:
            self._map_pending = payload

    def _on_flight_update(self, flight):
        self._flight_pending = flight

    def _reset_map_session(self):
        self._map_pending = None
        self._flight_pending = None
        if self._map_loaded:
            self.map_view.page().runJavaScript("window.resetTelemetryFromPython?.();")

    def _flush_map(self):
        if self._map_loaded and self._flight_pending:
            flight, self._flight_pending = self._flight_pending, None
            self.map_view.page().runJavaScript(f"window.updateFlightFromPython?.({json.dumps(flight)});")
        if not (self._map_loaded and self._map_pending):
            return
        payload, self._map_pending = self._map_pending, None
        data = json.dumps(payload, ensure_ascii=True, separators=(",", ":"))
        self.map_view.page().runJavaScript(
            f"if (window.updateTelemetryFromPython) {{ window.updateTelemetryFromPython({data}); }}")


    def _init_3d_scene(self):
        """Inicializa la escena 3D"""
        try:
            # Ejes de referencia
            axis = gl.GLAxisItem()
            axis.setSize(50, 50, 50)
            self.view3d.addItem(axis)

            # Agregar puntos cardinales y direcciones verticales
            self._add_compass_directions()
            
            # Cubo placeholder inicial
            self._create_placeholder_cube()
            
        except Exception as e:
            _report_warning(f"No se pudo iniciar la vista de actitud 3D: {e}")

    def _add_compass_directions(self):
        """Agrega etiquetas para los puntos cardinales y direcciones verticales"""
        try:
            # Radio para las direcciones - aumentado para mejor visibilidad
            radius = 70
            
            # Norte (N) - eje Y positivo - Rojo brillante
            north_text = gl.GLTextItem(pos=np.array([0, radius, 0]), text='NORTE', 
                                    color=(1, 0, 0, 1))
            self.view3d.addItem(north_text)
            
            # Sur (S) - eje Y negativo - Verde brillante
            south_text = gl.GLTextItem(pos=np.array([0, -radius, 0]), text='SUR', 
                                    color=(0, 1, 0, 1))
            self.view3d.addItem(south_text)
            
            # Este (E) - eje X positivo - Azul brillante
            east_text = gl.GLTextItem(pos=np.array([radius, 0, 0]), text='ESTE', 
                                    color=(0, 0, 1, 1))
            self.view3d.addItem(east_text)
            
            # Oeste (W) - eje X negativo - Amarillo brillante
            west_text = gl.GLTextItem(pos=np.array([-radius, 0, 0]), text='OESTE', 
                                    color=(1, 1, 0, 1))
            self.view3d.addItem(west_text)
            
            # Arriba (UP) - eje Z positivo - Magenta brillante
            up_text = gl.GLTextItem(pos=np.array([0, 0, radius]), text='ARRIBA', 
                                color=(1, 0, 1, 1))
            self.view3d.addItem(up_text)
            
            # Abajo (DOWN) - eje Z negativo - Cian brillante
            down_text = gl.GLTextItem(pos=np.array([0, 0, -radius]), text='ABAJO', 
                                    color=(0, 1, 1, 1))
            self.view3d.addItem(down_text)
            
            # Líneas de referencia para mejor orientación
            self._add_reference_lines()
            
        except Exception as e:
            print(f"Error agregando direcciones de brújula: {e}")

    def _add_reference_lines(self):
        """Agrega líneas de referencia para mejor orientación visual"""
        try:
            # Líneas para los ejes principales (más largas y visibles)
            size = 80
            
            # Eje X (Este-Oeste) - Rojo
            x_axis = gl.GLLinePlotItem(pos=np.array([[-size, 0, 0], [size, 0, 0]]), 
                                    color=(1, 0, 0, 0.7), width=2)
            self.view3d.addItem(x_axis)
            
            # Eje Y (Norte-Sur) - Verde
            y_axis = gl.GLLinePlotItem(pos=np.array([[0, -size, 0], [0, size, 0]]), 
                                    color=(0, 1, 0, 0.7), width=2)
            self.view3d.addItem(y_axis)
            
            # Eje Z (Arriba-Abajo) - Azul
            z_axis = gl.GLLinePlotItem(pos=np.array([[0, 0, -size], [0, 0, size]]), 
                                    color=(0, 0, 1, 0.7), width=2)
            self.view3d.addItem(z_axis)
            
            # Círculo de horizonte (plano XY)
            theta = np.linspace(0, 2*np.pi, 100)
            circle_radius = 50
            x_circle = circle_radius * np.cos(theta)
            y_circle = circle_radius * np.sin(theta)
            z_circle = np.zeros_like(theta)
            circle_points = np.vstack([x_circle, y_circle, z_circle]).T
            horizon_circle = gl.GLLinePlotItem(pos=circle_points, color=(1, 1, 1, 0.5), width=1)
            self.view3d.addItem(horizon_circle)
            
            # Agregar etiquetas en las puntas de los ejes con mejor visibilidad
            label_offset = 10  # Offset aumentado para mejor separación
            
            # Eje X - Rojo
            x_plus_label = gl.GLTextItem(pos=np.array([size + label_offset, 0, 0]), text='X+', 
                                        color=(1, 0.5, 0.5, 1))
            x_minus_label = gl.GLTextItem(pos=np.array([-size - label_offset, 0, 0]), text='X-', 
                                        color=(1, 0.5, 0.5, 1))
            self.view3d.addItem(x_plus_label)
            self.view3d.addItem(x_minus_label)
            
            # Eje Y - Verde
            y_plus_label = gl.GLTextItem(pos=np.array([0, size + label_offset, 0]), text='Y+', 
                                        color=(0.5, 1, 0.5, 1))
            y_minus_label = gl.GLTextItem(pos=np.array([0, -size - label_offset, 0]), text='Y-', 
                                        color=(0.5, 1, 0.5, 1))
            self.view3d.addItem(y_plus_label)
            self.view3d.addItem(y_minus_label)
            
            # Eje Z - Azul
            z_plus_label = gl.GLTextItem(pos=np.array([0, 0, size + label_offset]), text='Z+', 
                                        color=(0.5, 0.5, 1, 1))
            z_minus_label = gl.GLTextItem(pos=np.array([0, 0, -size - label_offset]), text='Z-', 
                                        color=(0.5, 0.5, 1, 1))
            self.view3d.addItem(z_plus_label)
            self.view3d.addItem(z_minus_label)
            
        except Exception as e:
            print(f"Error agregando líneas de referencia: {e}")

    def _create_placeholder_cube(self):
        """Crea un cubo placeholder"""
        verts = np.array([
            [-5,-5,-5], [5,-5,-5], [5,5,-5], [-5,5,-5],
            [-5,-5,5], [5,-5,5], [5,5,5], [-5,5,5]
        ], dtype=float)
        faces = np.array([
            [0,1,2],[0,2,3],
            [4,5,6],[4,6,7],
            [0,1,5],[0,5,4],
            [2,3,7],[2,7,6],
            [1,2,6],[1,6,5],
            [0,3,7],[0,7,4]
        ], dtype=int)
        meshdata = gl.MeshData(vertexes=verts, faces=faces)
        self.mesh_item = gl.GLMeshItem(meshdata=meshdata, smooth=False, shader='shaded', 
                                      drawEdges=True, edgeColor=(1,1,1,1))
        self.view3d.addItem(self.mesh_item)
        self.software_attitude.set_model(verts, faces)

    def select_stl(self):
        path, _ = QFileDialog.getOpenFileName(self, "Seleccionar modelo STL", "", "Modelos STL (*.stl);;Todos los archivos (*)")
        if path:
            self.load_stl(path)

    def load_stl(self, path: str) -> bool:
        if not os.path.exists(path):
            self.signals.status.emit(_t(f"No existe: {path}", f"Not found: {path}"))
            return False
        try:
            verts, faces = self._load_mesh_vertices_faces(path)
            if (verts is None or faces is None or not len(verts) or not len(faces)
                    or not np.isfinite(verts).all() or faces.min() < 0 or faces.max() >= len(verts)):
                raise ValueError("El STL no contiene una malla válida")
            
            # Centrar el modelo
            center = verts.mean(axis=0)
            verts = verts - center
            
            # Escalar el modelo para que quepa bien en la vista
            max_dim = np.max(np.ptp(verts, axis=0))
            if max_dim > 0:
                scale = 50.0 / max_dim  # Escalar a aproximadamente 50 unidades
                verts = verts * scale
            
            meshdata = gl.MeshData(vertexes=verts, faces=faces)
            try:
                self.view3d.removeItem(self.mesh_item)
            except Exception:
                pass   # aún no estaba en la escena: no hay nada que quitar
            
            self.mesh_item = gl.GLMeshItem(meshdata=meshdata, smooth=True, shader='shaded', 
                                          drawEdges=True, edgeColor=(0.2,0.2,0.2,1))
            self.view3d.addItem(self.mesh_item)
            self.software_attitude.set_model(verts, faces)
            self.on_attitude_update(self.current_roll, self.current_pitch, self.current_yaw)
            self.signals.status.emit(_t(f"STL cargado: {Path(path).name}", f"STL loaded: {Path(path).name}"))
            return True
        except Exception as e:
            self.signals.status.emit(_t(f"Error cargando STL: {e}", f"Error loading STL: {e}"))
            _report_warning(f"No se pudo cargar el modelo STL: {e}")
            return False

    def _load_mesh_vertices_faces(self, path):
        if _trimesh is not None:
            try:
                tm = _trimesh.load(path, force='mesh')
                verts = np.array(tm.vertices, dtype=float)
                faces = np.array(tm.faces, dtype=int)
                return verts, faces
            except Exception as exc:   # COD-05: se informa y se prueba el siguiente lector
                print(f"STL: trimesh no pudo leer {path}: {exc!r}")
        if _npstl is not None:
            try:
                stl_mesh = _npstl.Mesh.from_file(path)
                all_triangles = stl_mesh.vectors.reshape(-1, 3)
                verts, inv = np.unique(all_triangles, axis=0, return_inverse=True)
                faces = inv.reshape(-1, 3)
                return verts.astype(float), faces.astype(int)
            except Exception as exc:   # COD-05: se informa y se prueba el siguiente lector
                print(f"STL: numpy-stl no pudo leer {path}: {exc!r}")
        try:
            faces_tris = []
            with open(path, 'r', errors='ignore') as f:
                lines = f.readlines()
            pts = []
            for ln in lines:
                ln = ln.strip()
                if ln.lower().startswith('vertex'):
                    parts = ln.split()
                    if len(parts) >= 4:
                        x, y, z = float(parts[1]), float(parts[2]), float(parts[3])
                        pts.append((x, y, z))
                        if len(pts) == 3:
                            faces_tris.append((pts[0], pts[1], pts[2]))
                            pts = []
            if not faces_tris:
                raise RuntimeError("No triangles detectados en STL ASCII")
            flattened = np.vstack(faces_tris)
            verts, inv = np.unique(flattened, axis=0, return_inverse=True)
            faces = inv.reshape(-1, 3)
            return verts.astype(float), faces.astype(int)
        except Exception as e:
            raise RuntimeError(f"No pudo cargar STL: {e}")

    def on_status(self, msg: str):
        self.lbl_status.setText(_t("Estado: ", "Status: ") + msg)
        self.lbl_status.setToolTip(msg)

    def on_gps_update(self, lat: float, lon: float):
        self.current_lat = lat
        self.current_lon = lon
        self.lbl_coords.setText(f"Lat: {lat:.6f} Lon: {lon:.6f}")

    def on_attitude_update(self, roll: float, pitch: float, yaw: float):
        self.current_roll = roll
        self.current_pitch = pitch
        self.current_yaw = yaw
        self.lbl_att.setText(f"Roll: {roll:.2f} Pitch: {pitch:.2f} Yaw: {yaw:.2f}")
        try:
            # Método mejorado: usar transformación directa sin recrear el mesh
            # Resetear transformación
            self.mesh_item.resetTransform()
            
            # Convención aeroespacial ZYX: R = Rz(yaw) · Ry(pitch) · Rx(roll).
            # Con local=True cada giro se compone a la derecha (T = T · R), así que
            # yaw -> pitch -> roll en ejes del cuerpo da exactamente Rz·Ry·Rx.
            # Antes se usaba local=False (T = R · T), que invertía el orden: con
            # yaw = 90° el pitch se veía como roll (COD-02). Convención pendiente de
            # validar con el equipo del computador de vuelo.
            self.mesh_item.rotate(yaw, 0, 0, 1, local=True)
            self.mesh_item.rotate(pitch, 0, 1, 0, local=True)
            self.mesh_item.rotate(roll, 1, 0, 0, local=True)
            self.software_attitude.set_transform(self.mesh_item.transform())
            
        except Exception as e:
            if not self._attitude_error_reported:
                self._attitude_error_reported = True
                _report_warning(f"No se pudo actualizar la actitud: {e}")

    def _client_worker(self, host, port):
        """Recibe v1 o CSV y mantiene las trazas aunque cambie el emisor."""
        self.signals.status.emit(_t("conectando...", "connecting..."))
        data_dir = _viewer_data_dir()
        writers = {}
        disabled = set()
        session = None
        with ExitStack() as output:

            def save(name, line, header=None):
                if name in disabled:
                    return
                try:
                    if name not in writers:
                        data_dir.mkdir(parents=True, exist_ok=True)
                        path = data_dir / name
                        empty = not path.exists() or path.stat().st_size == 0
                        writer = output.enter_context(path.open("a", encoding="utf-8", buffering=1))
                        writers[name] = writer
                        if empty and header:
                            writer.write(header + "\n")
                    writers[name].write(line + "\n")
                except OSError as exc:
                    disabled.add(name)
                    writer = writers.pop(name, None)
                    if writer is not None:
                        with suppress(OSError):
                            writer.close()
                    _report_warning(f"No se puede guardar {name}: {exc}")

            while True:
                try:
                    with socket.create_connection((host, port), timeout=5.0) as connection:
                        connection.settimeout(None)
                        self.signals.status.emit(_t(f"Conectado a {host}:{port}", f"Connected to {host}:{port}"))
                        for line in iter_lines(connection):
                            if line.startswith("{"):
                                save("visor_tcp_v1.jsonl", line)
                            else:
                                save("visor_lineas_tcp.csv", line, "linea_tcp")
                            kind, payload = decode_message(line)
                            if kind == "session_started" and payload != session:
                                session = payload
                                self.signals.session_changed.emit()
                            if kind == "flight":
                                self.signals.flight_update.emit(payload)
                            if kind != "telemetry":
                                continue
                            gps = coordinates(payload, "latitude", "longitude")
                            attitude = coordinates(payload, "roll", "pitch", "yaw")
                            if gps or attitude:
                                values = (*(gps or ("", "")), *(attitude or ("", "", "")))
                                save("visor_posicion_actitud.csv", ",".join(map(str, values)), "lat,lon,roll,pitch,yaw")
                            if gps:
                                self.signals.gps_update.emit(*gps)
                                self.signals.map_update.emit(payload)
                            if attitude:
                                self.signals.attitude_update.emit(*attitude)
                    self.signals.status.emit(_t("Conexión cerrada; reintentando...", "Connection closed; retrying..."))
                except OSError as exc:
                    self.signals.status.emit(_t(f"Sin conexión ({exc}); reintentando...", f"No connection ({exc}); retrying..."))
                time.sleep(1.0)

    def closeEvent(self, ev: QCloseEvent):
        if not self.attitude_only:
            self._map_flush.stop()
            self._map_retry.stop()
        super().closeEvent(ev)

def main(attitude_only=False):
    # El mapa 3D (WebEngine, que dibuja con Qt Quick) y la vista de actitud
    # (QOpenGLWidget de pyqtgraph) comparten ventana: los dos tienen que usar
    # OpenGL. En Windows Qt Quick usa Direct3D por defecto y entonces la vista 3D
    # se quedaba sin contexto; con QT_QUICK_BACKEND=software (lo de antes) la vista
    # 3D funcionaba, pero WebEngine perdía WebGL y Cesium no arrancaba (R-172).
    os.environ.setdefault("QSG_RHI_BACKEND", "opengl")
    
    # Configurar el icono de la aplicación (para la barra de tareas también)
    app = QApplication(sys.argv)
    
    # BUSCAR Y ESTABLECER EL LOGO PARA TODA LA APLICACIÓN
    try:
        logo_paths = get_logo_paths()
        logo_set = False
        
        for logo_path in logo_paths:
            if logo_path.exists():
                app.setWindowIcon(QIcon(str(logo_path)))
                print(f"DEBUG: Logo de aplicación cargado desde: {logo_path}")
                logo_set = True
                break
        
        if not logo_set:
            print("DEBUG: No se encontró el logo para la aplicación")
            
    except Exception as e:
        print(f"DEBUG: Error cargando logo de aplicación: {e}")
    
    # La aplicación pasa el puerto v1 de su propia instancia. Los argumentos
    # y el puerto CSV siguen disponibles para la ejecución manual.
    host = "127.0.0.1"
    port = topic_port()
    if len(sys.argv) >= 2:
        host = sys.argv[1]
    if len(sys.argv) >= 3:
        port = int(sys.argv[2])
    port = env_port("BUHO_VIEWER_V1_PORT") or port
    map_url = sys.argv[3] if len(sys.argv) >= 4 else None   # si no, BUHO_MAP_URL

    win = SensorClientWindow(host=host, port=port, map_url=map_url, attitude_only=attitude_only)
    win.show()
    
    # Forzar la actualización del icono
    app.processEvents()
    
    code = app.exec()
    if attitude_only:
        return code
    _exit_without_teardown(code)


if __name__ == "__main__":
    main()
