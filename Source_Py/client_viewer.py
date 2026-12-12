import sys
import os
import json
import socket
import threading
import time
from pathlib import Path

# Qt6
from PyQt6.QtWidgets import (
    QApplication, QWidget, QHBoxLayout, QVBoxLayout, QLabel, QPushButton, QFileDialog, QStackedWidget,
    QSplitter, QSizePolicy
)
from PyQt6.QtCore import pyqtSignal, QObject, QUrl, Qt, QTimer
from PyQt6.QtGui import QCloseEvent, QIcon

# Web engine
from PyQt6.QtWebEngineWidgets import QWebEngineView
from PyQt6.QtWebEngineCore import QWebEngineSettings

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


def _topic_port():
    """Puerto de la telemetría TCP: el mismo que la aplicación C++ (Etapa 2, COM-09).

    Orden: variable BUHO_TOPIC_PORT; si no, la clave topic.port del archivo de
    configuración que comparte con la aplicación (BUHO_CONFIG, o
    %APPDATA%\\BUHO_CURRU\\config.json; en Linux ~/.local/share/BUHO_CURRU);
    si no, 5000, el valor de config/defaults.json. Un valor no válido se ignora.
    """
    for variable in ("BUHO_TOPIC_PORT",):
        text = os.environ.get(variable, "").strip()
        if text:
            try:
                port = int(text)
            except ValueError:
                continue
            if 1 <= port <= 65535:
                return port
    explicit = os.environ.get("BUHO_CONFIG", "").strip()
    if explicit:
        path = Path(explicit)
    elif sys.platform == "win32":
        path = Path(os.environ.get("APPDATA") or Path.home() / "AppData" / "Roaming") / "BUHO_CURRU" / "config.json"
    else:
        path = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local" / "share") / "BUHO_CURRU" / "config.json"
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        port = data.get("topic", {}).get("port") if data.get("version", 1) == 1 else None
    except (OSError, ValueError, AttributeError):
        port = None
    if isinstance(port, int) and not isinstance(port, bool) and 1 <= port <= 65535:
        return port
    return 5000


def _parse_viewer_line(line):
    """Posición y actitud de una línea del tópico TCP.

    Devuelve ((lat, lon) o None, (roll, pitch, yaw) o None). Un campo vacío
    significa "sin dato válido" (Etapa 1): no se sustituye por 0.
    """
    parts = line.split(',')
    if len(parts) < 10:
        return None, None
    try:
        gps = (float(parts[0]), float(parts[1]))
    except ValueError:
        gps = None
    try:
        attitude = (float(parts[7]), float(parts[8]), float(parts[9]))
    except ValueError:
        attitude = None
    return gps, attitude


def _exit_without_teardown(code):
    """Termina el proceso con `code` sin el desmontaje de las bibliotecas.

    Con el mapa 3D cargado, Chromium (WebEngine) falla al recibir el aviso de
    salida del proceso (DLL_PROCESS_DETACH) mientras sus hilos siguen vivos: el
    visor terminaba en 0xC0000409 incluso con os._exit, la aplicación lo tomaba por
    un fallo y lo volvía a abrir al cerrarlo (R-172). Ya no queda nada por guardar
    (los CSV se escriben línea a línea): se vacían las salidas y, en Windows, se
    termina con TerminateProcess, que no envía ese aviso y conserva el código."""
    sys.stdout.flush()
    sys.stderr.flush()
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


def _num(parts, i, cast=float):
    """Campo i de la trama, o None si falta o está vacío (sin dato, Etapa 1)."""
    try:
        text = parts[i].strip()
        return cast(float(text)) if text else None
    except (IndexError, ValueError):
        return None


def _map_payload(line):
    """Datos de una trama para el mapa 3D (window.updateTelemetryFromPython de
    cesium_app/static/script.js). Sin latitud y longitud válidas, None. Los
    campos sin dato no se envían."""
    parts = line.split(",")
    lat, lon = _num(parts, 0), _num(parts, 1)
    if lat is None or lon is None:
        return None
    payload = {"latitude": lat, "longitude": lon}
    for key, index, cast in (("satellites", 5, int), ("hdop", 6, float), ("roll", 7, float),
                             ("pitch", 8, float), ("yaw", 9, float), ("altitude", 14, float)):
        value = _num(parts, index, cast)
        if value is not None:
            payload[key] = value
    return payload


class DataSignals(QObject):
    gps_update = pyqtSignal(float, float)
    map_update = pyqtSignal(object)
    attitude_update = pyqtSignal(float, float, float)
    status = pyqtSignal(str)

class SensorClientWindow(QWidget):
    def __init__(self, host="127.0.0.1", port=5000, stl_fixed_path: str = None, map_url: str = None):
        super().__init__()
        self.setWindowTitle("XAE_003_Telemetry - Mapa 3D y ángulo de ataque")
        self.resize(1200, 720)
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
        self.signals.status.connect(self.on_status)

        # Estado
        self.current_lat = None
        self.current_lon = None
        self.current_roll = 0.0
        self.current_pitch = 0.0
        self.current_yaw = 0.0

        # Ruta fija del STL
        self.fixed_stl_path = stl_fixed_path or default_stl_path()

        # Configurar UI
        self._setup_ui()

        # Mapa 3D (Cesium)
        self._init_map()

        # Inicializar escena 3D
        self._init_3d_scene()

        # Cargar STL fijo si existe
        if self.fixed_stl_path and os.path.exists(self.fixed_stl_path):
            self.load_stl(self.fixed_stl_path)
            self.signals.status.emit(f"STL cargado: {Path(self.fixed_stl_path).name}")
        else:
            self.signals.status.emit("STL no encontrado en ruta fija.")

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
        self.lbl_status = QLabel("Estado: desconectado")
        # Un mensaje largo (p. ej. el error de conexión) no ensancha la ventana.
        self.lbl_status.setSizePolicy(QSizePolicy.Policy.Ignored, QSizePolicy.Policy.Preferred)
        top_controls.addWidget(self.lbl_status, stretch=1)
        top_controls.addStretch(1)
        btn_load = QPushButton("Cargar modelo .stl…")
        btn_load.clicked.connect(self.select_stl)
        top_controls.addWidget(btn_load)
        root.addLayout(top_controls)

        # 2/3 mapa, 1/3 ángulo de ataque; el divisor se puede mover.
        self.splitter = QSplitter(Qt.Orientation.Horizontal)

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
        title = QLabel("Ángulo de ataque y actitud")
        title.setStyleSheet("font-weight: bold;")
        right_col.addWidget(title)
        self.view3d = gl.GLViewWidget()
        self.view3d.opts['distance'] = 200
        self.view3d.setMinimumWidth(200)
        self.view3d.setCameraPosition(distance=200, elevation=30, azimuth=45)
        right_col.addWidget(self.view3d, stretch=1)
        self.lbl_coords = QLabel("Lat: -, Lon: -")
        self.lbl_att = QLabel("Roll: - Pitch: - Yaw: -")
        right_col.addWidget(self.lbl_coords)
        right_col.addWidget(self.lbl_att)
        right_panel.setSizePolicy(QSizePolicy.Policy.Ignored, QSizePolicy.Policy.Expanding)
        self.splitter.addWidget(right_panel)
        self.splitter.setStretchFactor(0, 2)
        self.splitter.setStretchFactor(1, 1)
        self.splitter.setSizes([2000, 1000])

        root.addWidget(self.splitter, stretch=1)
        self.setLayout(root)


    # ------------------------------------------------------------------ mapa 3D
    def _init_map(self):
        """Mapa 3D Cesium servido por el backend del mapa (Source_Files/PyWindow,
        en modo --headless). La aplicación pasa su dirección en BUHO_MAP_URL; si
        no está disponible se explica en su lugar y se reintenta solo."""
        settings = self.map_view.settings()
        # Página http://127.0.0.1 propia: no necesita leer archivos locales ni
        # abrir ventanas, ni el portapapeles (SEG-04).
        settings.setAttribute(QWebEngineSettings.WebAttribute.LocalContentCanAccessRemoteUrls, False)
        settings.setAttribute(QWebEngineSettings.WebAttribute.AllowRunningInsecureContent, False)
        settings.setAttribute(QWebEngineSettings.WebAttribute.AllowWindowActivationFromJavaScript, False)
        settings.setAttribute(QWebEngineSettings.WebAttribute.JavascriptCanOpenWindows, False)
        settings.setAttribute(QWebEngineSettings.WebAttribute.JavascriptCanAccessClipboard, False)
        self._map_loaded = False
        self._map_pending = None
        self.map_view.loadFinished.connect(self._on_map_loaded)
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
        self._show_map_message(f"Conectando con el mapa 3D en {self.map_url}…")
        self.map_view.load(QUrl(self.map_url))

    def _on_map_loaded(self, ok):
        self._map_loaded = bool(ok)
        if ok:
            self.map_stack.setCurrentWidget(self.map_view)
        else:
            # El servidor del mapa (TileServer-GL y Flask) tarda unos segundos en arrancar.
            self._show_map_message(f"Esperando el servidor del mapa 3D en {self.map_url}…\n"
                                   "Se reintenta solo. Su registro está en logs\\mapa.log.")
            self._map_retry.start(2000)

    def on_map_update(self, payload):
        self._map_pending = payload

    def _flush_map(self):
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
            print(f"Error inicializando escena 3D: {e}")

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

    def select_stl(self):
        path, _ = QFileDialog.getOpenFileName(self, "Seleccionar modelo STL", "", "Modelos STL (*.stl);;Todos los archivos (*)")
        if path:
            self.load_stl(path)

    def load_stl(self, path: str) -> bool:
        if not os.path.exists(path):
            self.signals.status.emit(f"No existe: {path}")
            return False
        try:
            verts, faces = self._load_mesh_vertices_faces(path)
            if verts is None or faces is None:
                raise RuntimeError("No se obtuvieron vértices/caras")
            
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
            self.signals.status.emit(f"STL cargado: {Path(path).name}")
            return True
        except Exception as e:
            self.signals.status.emit(f"Error cargando STL: {e}")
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
        self.lbl_status.setText("Estado: " + msg)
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
            
        except Exception as e:
            print("Error aplicando rotación:", e)

    def _client_worker(self, host, port):
        """Cliente del tópico TCP de telemetría (Etapa 1: COM-01, COM-02, DAT-12).

        - Reensambla las líneas aunque una trama llegue partida entre lecturas
          TCP (antes cada recv() se partía por separado y se emitían registros
          corruptos, p. ej. lat=34567.0).
        - Se reconecta cada segundo si el emisor no está o se reinicia.
        - Guarda lo recibido en la carpeta de datos del usuario.
        """
        self.signals.status.emit("conectando...")

        lines_file = parsed_file = None
        data_dir = _viewer_data_dir()
        try:
            data_dir.mkdir(parents=True, exist_ok=True)
            lines_path = data_dir / "visor_lineas_tcp.csv"
            parsed_path = data_dir / "visor_posicion_actitud.csv"
            new_lines, new_parsed = not lines_path.exists(), not parsed_path.exists()
            lines_file = open(lines_path, "a", encoding="utf-8", buffering=1)
            parsed_file = open(parsed_path, "a", encoding="utf-8", buffering=1)
            if new_lines:
                lines_file.write("linea_tcp\n")
            if new_parsed:
                parsed_file.write("lat,lon,roll,pitch,yaw\n")
        except OSError as e:
            print(f"Aviso: no se pueden guardar los CSV del visor en {data_dir}: {e}")

        def handle(line):
            if lines_file:
                lines_file.write(line + "\n")
            gps, attitude = _parse_viewer_line(line)
            if gps is None and attitude is None:
                return
            if parsed_file:
                lat, lon = gps if gps else ("", "")
                roll, pitch, yaw = attitude if attitude else ("", "", "")
                parsed_file.write(f"{lat},{lon},{roll},{pitch},{yaw}\n")
            if gps:
                self.signals.gps_update.emit(*gps)
                payload = _map_payload(line)
                if payload:
                    self.signals.map_update.emit(payload)
            if attitude:
                self.signals.attitude_update.emit(*attitude)

        while True:
            try:
                with socket.create_connection((host, port), timeout=5.0) as s:
                    s.settimeout(None)
                    self.signals.status.emit(f"Conectado a {host}:{port}")
                    buffer = b""
                    while True:
                        data = s.recv(4096)
                        if not data:
                            break
                        buffer += data
                        while b"\n" in buffer:
                            raw, buffer = buffer.split(b"\n", 1)
                            line = raw.decode("utf-8", errors="replace").strip()
                            if line:
                                handle(line)
                        if len(buffer) > 65536:   # datos sin fin de línea: se descartan
                            buffer = b""
                self.signals.status.emit("Conexión cerrada; reintentando...")
            except OSError as e:
                self.signals.status.emit(f"Sin conexión ({e}); reintentando...")
            time.sleep(1.0)

    def closeEvent(self, ev: QCloseEvent):
        self._map_flush.stop()
        self._map_retry.stop()
        super().closeEvent(ev)

if __name__ == "__main__":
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
    
    # Mismo puerto que la aplicación C++ (_topic_port: BUHO_TOPIC_PORT o la
    # configuración compartida); los argumentos de línea de comandos tienen prioridad.
    host = "127.0.0.1"
    port = _topic_port()
    if len(sys.argv) >= 2:
        host = sys.argv[1]
    if len(sys.argv) >= 3:
        port = int(sys.argv[2])
    map_url = sys.argv[3] if len(sys.argv) >= 4 else None   # si no, BUHO_MAP_URL

    win = SensorClientWindow(host=host, port=port, stl_fixed_path=None, map_url=map_url)
    win.show()
    
    # Forzar la actualización del icono
    app.processEvents()
    
    code = app.exec()
    _exit_without_teardown(code)
