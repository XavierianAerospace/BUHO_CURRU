import argparse
from http.client import HTTPConnection, HTTPException
import json
import os
import shutil
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path


from telemetry_wire import coordinates, decode_message, iter_lines, topic_port


TILESERVER_HOST = os.environ.get("FRECCIA_TILESERVER_HOST", "127.0.0.1")
TILESERVER_PORT = int(os.environ.get("FRECCIA_TILESERVER_PORT", "8080"))
TILESERVER_STYLE = os.environ.get("FRECCIA_TILESERVER_STYLE", "basic-preview")
FLASK_PORT = int(os.environ.get("FRECCIA_FLASK_PORT", "5001"))
MAP_HOST = "127.0.0.1"
TELEMETRY_HOST = os.environ.get("FRECCIA_TCP_HOST", "127.0.0.1")
TELEMETRY_PORT = topic_port("FRECCIA_TCP_PORT")

DEFAULT_MBTILES_NAME = "maptiler-osm-2020-02-10-v3.11-planet.mbtiles"
TILESERVER_STARTUP_TIMEOUT_SECONDS = 120


def create_map_server(app):
    try:
        from waitress import create_server
    except ImportError as exc:
        raise RuntimeError("Falta Waitress. Instale las dependencias del mapa con "
                           "python -m pip install --require-hashes -r requirements.lock.txt.") from exc
    return create_server(app, host=MAP_HOST, port=FLASK_PORT, threads=8)


def parse_args():
    parser = argparse.ArgumentParser(description="XAE_003_Telemetry offline Cesium map viewer")
    parser.add_argument(
        "--headless",
        action="store_true",
        help="Run Flask + TileServer-GL without opening the pywebview window.",
    )
    return parser.parse_args()


def is_port_open(host, port):
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.settimeout(1)
        return sock.connect_ex((host, port)) == 0


def read_log_tail(log_path, max_lines=20):
    if not log_path.exists():
        return "No se genero archivo de log."

    try:
        lines = log_path.read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError as exc:
        return f"No se pudo leer el log: {exc}"

    if not lines:
        return "El log esta vacio."

    return "\n".join(lines[-max_lines:])


def resolve_mbtiles_path(base_dir):
    maps_dir = Path(base_dir) / "maps"
    desktop_dir = Path.home() / "Desktop"  # En español normalmente sigue siendo "Desktop"

    configured_path = os.environ.get("FRECCIA_MBTILES_PATH")

    candidates = []

    if configured_path:
        candidates.append(Path(configured_path).expanduser())

    # Buscar primero en maps
    maps_candidates = [maps_dir / DEFAULT_MBTILES_NAME]
    maps_candidates.extend(sorted(maps_dir.glob("*.mbtiles")))

    if any(p.exists() for p in maps_candidates):
        candidates.extend(maps_candidates)
    else:
        # Si no hay ninguno en maps, buscar en el Escritorio
        candidates.append(desktop_dir / DEFAULT_MBTILES_NAME)
        candidates.extend(sorted(desktop_dir.glob("*.mbtiles")))

    seen = set()
    for candidate in candidates:
        candidate = candidate.expanduser()
        if candidate in seen:
            continue
        seen.add(candidate)

        if candidate.is_file():
            return candidate.resolve()

    searched = "\n  - ".join(str(candidate) for candidate in seen)
    raise FileNotFoundError(
        "No se encontro un archivo .mbtiles valido.\n"
        f"Coloca el archivo dentro de: {maps_dir}\n"
        "Tambien puedes definir FRECCIA_MBTILES_PATH con una ruta completa.\n"
        f"Rutas revisadas:\n  - {searched}"
    )


def resolve_tileserver_command():
    """Orden de búsqueda (SEG-06, Etapa 7):

    1. TILESERVER_GL_BIN, ruta exacta indicada por el usuario.
    2. La carpeta global de npm del usuario (%APPDATA%\\npm), donde lo deja
       `npm install -g tileserver-gl`, antes que el PATH: así un tileserver-gl
       de otra carpeta del PATH no lo suplanta.
    3. El PATH, solo ejecutables .cmd o sin extensión: un .ps1 cualquiera del
       PATH no se ejecuta con -ExecutionPolicy Bypass (antes sí).
    4. `npx --no tileserver-gl`: usa el paquete instalado y nunca lo descarga
       (sin --no, npx lo bajaría de internet si faltara).
    """
    configured_path = os.environ.get("TILESERVER_GL_BIN")
    candidate_commands = []

    if configured_path:
        candidate_commands.append([configured_path])

    appdata = os.environ.get("APPDATA")
    npm_dir = Path(appdata) / "npm" if appdata else None
    if npm_dir:
        for command_name in ("tileserver-gl.cmd", "tileserver-gl", "tileserver-gl.ps1"):
            command_path = npm_dir / command_name
            if command_path.exists():
                candidate_commands.append([str(command_path)])

    for command_name in ("tileserver-gl.cmd", "tileserver-gl"):
        command_path = shutil.which(command_name)
        # Sin extensión, which() puede devolver un .ps1 si PATHEXT lo incluye.
        if command_path and Path(command_path).suffix.lower() != ".ps1":
            candidate_commands.append([command_path])

    if npm_dir and (npm_dir / "npx.cmd").exists():
        candidate_commands.append([str(npm_dir / "npx.cmd"), "--no", "tileserver-gl"])
    npx_path = shutil.which("npx.cmd") or shutil.which("npx")
    if npx_path:
        candidate_commands.append([npx_path, "--no", "tileserver-gl"])

    powershell_path = shutil.which("powershell.exe") or shutil.which("pwsh.exe")

    deduped_commands = []
    seen = set()
    for command in candidate_commands:
        normalized = tuple(command)
        if normalized in seen:
            continue
        seen.add(normalized)

        executable = Path(command[0])
        if executable.suffix.lower() == ".ps1":
            # Solo llega aquí el .ps1 de la carpeta de npm del usuario.
            if powershell_path:
                deduped_commands.append(
                    [powershell_path, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(executable)]
                )
        else:
            deduped_commands.append(command)

    if deduped_commands:
        return deduped_commands[0]

    searched_paths = []
    if appdata:
        npm_dir = Path(appdata) / "npm"
        searched_paths.extend(
            [
                npm_dir / "tileserver-gl.cmd",
                npm_dir / "tileserver-gl.ps1",
                npm_dir / "npx.cmd",
            ]
        )

    searched_text = "\n  - ".join(str(path) for path in searched_paths) or "No hubo rutas adicionales."
    raise FileNotFoundError(
        "No se encontro TileServer-GL.\n"
        "Instalalo con: npm install -g tileserver-gl\n"
        "Opcionalmente define TILESERVER_GL_BIN con la ruta exacta al ejecutable.\n"
        f"Rutas revisadas:\n  - {searched_text}"
    )


_CHILD_JOBS = []   # Job Objects vivos mientras viva este proceso


def popen_bound_to_this_process(command_line, **kwargs):
    """subprocess.Popen cuyo árbol muere con este proceso, también si lo matan.

    En Windows el proceso arranca suspendido, entra en un Job Object con
    JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE y solo entonces se reanuda: ni el node.exe
    que lanza cmd /c tileserver-gl.cmd puede escaparse. Cuando este Python termina
    de cualquier forma, Windows cierra el Job y mata lo que quede. Hacía falta con
    el Python de Microsoft Store, cuyos hijos salen del Job Object de la aplicación:
    tras un cierre forzado, TileServer-GL quedaba vivo (Test_Results R-177).
    En otros sistemas, Popen sin más."""
    if os.name != "nt":
        return subprocess.Popen(command_line, **kwargs)
    import ctypes
    from ctypes import wintypes

    class BasicLimits(ctypes.Structure):
        _fields_ = [("PerProcessUserTimeLimit", ctypes.c_int64), ("PerJobUserTimeLimit", ctypes.c_int64),
                    ("LimitFlags", wintypes.DWORD), ("MinimumWorkingSetSize", ctypes.c_size_t),
                    ("MaximumWorkingSetSize", ctypes.c_size_t), ("ActiveProcessLimit", wintypes.DWORD),
                    ("Affinity", ctypes.c_size_t), ("PriorityClass", wintypes.DWORD),
                    ("SchedulingClass", wintypes.DWORD)]

    class IoCounters(ctypes.Structure):
        _fields_ = [(name, ctypes.c_uint64) for name in (
            "ReadOperationCount", "WriteOperationCount", "OtherOperationCount",
            "ReadTransferCount", "WriteTransferCount", "OtherTransferCount")]

    class ExtendedLimits(ctypes.Structure):
        _fields_ = [("BasicLimitInformation", BasicLimits), ("IoInfo", IoCounters),
                    ("ProcessMemoryLimit", ctypes.c_size_t), ("JobMemoryLimit", ctypes.c_size_t),
                    ("PeakProcessMemoryUsed", ctypes.c_size_t), ("PeakJobMemoryUsed", ctypes.c_size_t)]

    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    ntdll = ctypes.WinDLL("ntdll")
    kernel32.CreateJobObjectW.restype = wintypes.HANDLE
    kernel32.CreateJobObjectW.argtypes = (ctypes.c_void_p, ctypes.c_wchar_p)
    kernel32.SetInformationJobObject.argtypes = (wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD)
    kernel32.AssignProcessToJobObject.argtypes = (wintypes.HANDLE, wintypes.HANDLE)
    ntdll.NtResumeProcess.argtypes = (wintypes.HANDLE,)

    kwargs["creationflags"] = kwargs.get("creationflags", 0) | 0x00000004   # CREATE_SUSPENDED
    process = subprocess.Popen(command_line, **kwargs)
    handle = wintypes.HANDLE(int(process._handle))
    job = kernel32.CreateJobObjectW(None, None)
    bound = False
    if job:
        limits = ExtendedLimits()
        limits.BasicLimitInformation.LimitFlags = 0x00002000   # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if (kernel32.SetInformationJobObject(job, 9, ctypes.byref(limits), ctypes.sizeof(limits))
                and kernel32.AssignProcessToJobObject(job, handle)):
            _CHILD_JOBS.append(job)   # el identificador se cierra al terminar este proceso
            bound = True
    ntdll.NtResumeProcess(handle)
    if not bound:
        print(f"Aviso: {command_line[0]} no se pudo atar a este proceso (error {ctypes.get_last_error()}); "
              "si se cierra de golpe podría quedar vivo.")
    return process


def build_tileserver_env():
    env = os.environ.copy()
    extra_paths = []

    appdata = env.get("APPDATA")
    if appdata:
        npm_dir = Path(appdata) / "npm"
        if npm_dir.exists():
            extra_paths.append(str(npm_dir))

    node_path = shutil.which("node.exe") or shutil.which("node")
    if node_path:
        extra_paths.append(str(Path(node_path).parent))

    if extra_paths:
        current_path = env.get("PATH", "")
        env["PATH"] = os.pathsep.join(extra_paths + [current_path])

    env["FRECCIA_TILESERVER_HOST"] = TILESERVER_HOST
    env["FRECCIA_TILESERVER_PORT"] = str(TILESERVER_PORT)
    env["FRECCIA_TILESERVER_STYLE"] = TILESERVER_STYLE
    # TileServer-GL prioriza estas variables frente a sus argumentos.
    env["BIND"] = TILESERVER_HOST
    env["PORT"] = str(TILESERVER_PORT)
    return env


def wait_for_tileserver(process, log_path):
    deadline = time.monotonic() + TILESERVER_STARTUP_TIMEOUT_SECONDS
    bound = False
    with log_path.open(encoding="utf-8", errors="replace") as output:
        while time.monotonic() < deadline:
            exit_code = process.poll()
            if exit_code is not None:
                raise RuntimeError(
                    "TileServer-GL terminó antes de estar listo.\n"
                    f"Código de salida: {exit_code}\n"
                    f"Registro:\n{read_log_tail(log_path)}"
                )
            if not bound:
                # Solo el hijo escribe en este registro de arranque. Confirma
                # su bind antes de confiar en el resultado HTTP de ese puerto.
                while True:
                    offset = output.tell()
                    line = output.readline()
                    if not line.endswith("\n"):
                        output.seek(offset)
                        break
                    if line.startswith("Listening at http://") and line.strip().endswith(f":{TILESERVER_PORT}/"):
                        bound = True
                        break
            if bound:
                connection = HTTPConnection(TILESERVER_HOST, TILESERVER_PORT, timeout=1)
                try:
                    connection.request("GET", "/health")
                    if connection.getresponse().status == 200 and process.poll() is None:
                        return
                except (OSError, HTTPException):
                    pass
                finally:
                    connection.close()
            time.sleep(1)

    raise TimeoutError(
        "TileServer-GL no quedo listo a tiempo.\n"
        f"Revisa el log en: {log_path}"
    )


def run_tileserver(base_dir, mbtiles_path):
    maps_dir = Path(base_dir) / "maps"
    log_dir = os.environ.get("BUHO_MAP_LOG_DIR")
    log_path = (Path(log_dir) / f"tileserver-gl-{TILESERVER_PORT}.log"
                if log_dir else Path(base_dir) / "tileserver-gl.log")
    endpoint = f"http://{TILESERVER_HOST}:{TILESERVER_PORT}"

    print("\n" + "=" * 60)
    print("INICIANDO TILESERVER-GL")
    print("=" * 60)
    print(f"Archivo MBTiles: {mbtiles_path}")
    print(f"Carpeta maps: {maps_dir}")
    print(f"Endpoint: {endpoint}")
    print(f"Estilo raster: {TILESERVER_STYLE}")
    print("=" * 60 + "\n")

    if is_port_open(TILESERVER_HOST, TILESERVER_PORT):
        raise RuntimeError(f"El puerto de TileServer-GL está ocupado en {endpoint}. "
                           "Use otro puerto o configure map.url para un mapa externo.")

    command = resolve_tileserver_command()
    command_line = command + [
        str(mbtiles_path),
        "--bind",
        TILESERVER_HOST,
        "--port",
        str(TILESERVER_PORT),
    ]

    creationflags = 0
    if os.name == "nt":
        creationflags = subprocess.CREATE_NO_WINDOW

    with log_path.open("w", encoding="utf-8") as log_file:
        process = popen_bound_to_this_process(
            command_line,
            cwd=base_dir,
            stdout=log_file,
            stderr=subprocess.STDOUT,
            env=build_tileserver_env(),
            creationflags=creationflags,
        )

    try:
        wait_for_tileserver(process, log_path)
    except BaseException:
        stop_background_process(process, "TileServer-GL")
        raise
    print(f"TileServer-GL iniciado en background. Log: {log_path}\n")
    return process


_JS_ERROR_REPORTED = False


def push_telemetry_to_window(window, payload):
    payload_json = json.dumps(payload, ensure_ascii=True, separators=(",", ":"))
    script = f"if (window.updateTelemetryFromPython) {{ window.updateTelemetryFromPython({payload_json}); }}"
    if "altitude" in payload:
        script += (f" else if (window.updatePosition) {{ "
                   f"window.updatePosition({payload['latitude']}, {payload['longitude']}, {payload['altitude']}); }}")

    try:
        window.evaluate_js(script)
    except Exception as exc:
        # pywebview puede estar cargando todavía: se ignora hasta la siguiente
        # trama. COD-05: se informa la primera vez, para que un fallo permanente
        # no quede oculto.
        global _JS_ERROR_REPORTED
        if not _JS_ERROR_REPORTED:
            _JS_ERROR_REPORTED = True
            print(f"Mapa: no se pudo enviar la telemetría a la página: {exc!r}")


def tcp_worker(window):
    print(f"TCP Worker: preparando conexion a {TELEMETRY_HOST}:{TELEMETRY_PORT}...")
    time.sleep(2)

    session = None
    while True:
        try:
            with socket.create_connection((TELEMETRY_HOST, TELEMETRY_PORT), timeout=5.0) as sock:
                print(f"Telemetría conectada a {TELEMETRY_HOST}:{TELEMETRY_PORT}")
                for line in iter_lines(sock):
                    kind, payload = decode_message(line)
                    if kind == "session_started" and session != payload:
                        session = payload
                        window.evaluate_js("window.resetTelemetryFromPython?.();")
                    elif kind == "flight":
                        window.evaluate_js(f"window.updateFlightFromPython?.({json.dumps(payload)});")
                    elif kind == "telemetry" and coordinates(payload, "latitude", "longitude"):
                        push_telemetry_to_window(window, payload)
        except Exception as exc:
            print(f"Telemetría: {exc}. Reintentando…")
        time.sleep(2)


def stop_background_process(process, label):
    if process is None:
        return

    if process.poll() is not None:
        return

    print(f"Cerrando {label}...")
    process.terminate()
    try:
        process.wait(timeout=5)
    except subprocess.TimeoutExpired:
        process.kill()


def main():
    args = parse_args()
    frozen = getattr(sys, "frozen", False)
    headless_mode = frozen or args.headless or os.environ.get("FRECCIA_HEADLESS") == "1"
    base_dir = Path(sys.executable if frozen else __file__).resolve().parent
    tileserver_process = None
    server = None

    print("\n" + "=" * 60)
    print("XAE_003_Telemetry - MAPA 3D CESIUM + OPENFREEMAP")
    print("=" * 60)

    try:
        from backend.server import create_app

        mbtiles_path = resolve_mbtiles_path(base_dir)
        static_folder = base_dir / "cesium_app" / "static"
        template_folder = base_dir / "cesium_app" / "templates"
        app = create_app(str(mbtiles_path), str(static_folder), str(template_folder))
        if app.config["MAP_USES_TILESERVER"]:
            tileserver_process = run_tileserver(base_dir, mbtiles_path)
        else:
            print(f"Teselas raster MBTiles: {mbtiles_path}")

        # Waitress abre el puerto al crearse. No aceptar conexiones mientras
        # TileServer-GL aún está arrancando y la página no puede servirse.
        server = create_map_server(app)
        server_thread = threading.Thread(target=server.run, daemon=True)
        server_thread.start()
        map_url = f"http://{MAP_HOST}:{server.effective_port}"
        print(f"Mapa disponible en {map_url}", flush=True)

        if headless_mode:
            print("Modo headless activo. Backend listo sin abrir pywebview.\n")
            try:
                while server_thread.is_alive():
                    if tileserver_process is not None and tileserver_process.poll() is not None:
                        raise RuntimeError("TileServer-GL se detuvo durante la sesión. Revise tileserver-gl.log.")
                    server_thread.join(timeout=1)
                raise RuntimeError("El servidor del mapa se detuvo durante la sesión.")
            except KeyboardInterrupt:
                print("Cerrando backend headless...")
            return

        import webview

        print("Abriendo ventana PyWindow...\n")
        window = webview.create_window(
            "XAE_003_Telemetry - MAPA 3D CESIUM",
            map_url,
            width=1400,
            height=900,
            background_color="#1e1e1e",
        )

        telemetry_thread = threading.Thread(target=tcp_worker, args=(window,), daemon=True)
        telemetry_thread.start()

        webview.start(debug=False)
    except Exception as exc:
        print(f"\nERROR: {exc}")
        print("BUHO_WARNING " + str(exc).split("\n", 1)[0], flush=True)
        sys.exit(1)
    finally:
        if server is not None:
            server.close()
        stop_background_process(tileserver_process, "TileServer-GL")


if __name__ == "__main__":
    main()
