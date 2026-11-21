"""Caracterización del cliente TCP del visor heredado.

Código bajo prueba: Source_Py/client_viewer.py :: _client_worker (el visor que
lanza la aplicación C++ como FRECCIA_XAE.exe). Se ejecuta la función real contra
un servidor TCP en 127.0.0.1.

  E8 / COM-01  cada recv() se parte en líneas sin búfer de arrastre: una trama que
               llega en dos lecturas produce un registro corrupto que se emite
  COM-02       cuando el emisor cierra la conexión, el visor no se reconecta
  DAT-12       los CSV se escriben junto al propio .py (en el .exe, dentro de _MEI)
"""
import socket
import threading
import time
from pathlib import Path
from types import SimpleNamespace

import pytest

from conftest import REPO, TELEMETRY_LINE, Recorder, load_function

SOURCE = REPO / "Source_Py" / "client_viewer.py"
LINE = TELEMETRY_LINE.encode()


def wait_for(predicate, timeout=5.0):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return True
        time.sleep(0.01)
    return False


def run_session(tmp_path, server, chunks):
    """Ejecuta el worker real y le entrega `chunks` en lecturas TCP separadas."""
    # __file__ apunta a tmp_path: el worker escribe sus CSV ahí y no en Source_Py/.
    worker = load_function(SOURCE, "_client_worker",
                           {"socket": socket, "Path": Path, "__file__": str(tmp_path / "client_viewer.py")})
    viewer = SimpleNamespace(signals=SimpleNamespace(
        status=Recorder(), gps_update=Recorder(), attitude_update=Recorder()))
    host, port = server.getsockname()
    thread = threading.Thread(target=worker, args=(viewer, host, port), daemon=True)
    thread.start()
    conn, _ = server.accept()
    raw_csv = tmp_path / "raw_telemetry_py.csv"
    try:
        for i, chunk in enumerate(chunks):
            conn.sendall(chunk)
            if i < len(chunks) - 1:
                # El worker guarda cada línea recibida en el CSV raw: se espera a que
                # procese esta lectura antes de enviar la siguiente (dos recv() distintos).
                lines_expected = 2 + i  # encabezado + fragmentos recibidos
                assert wait_for(lambda: raw_csv.exists()
                                and len(raw_csv.read_text(encoding="utf-8").splitlines()) >= lines_expected)
    finally:
        conn.close()
    thread.join(10)
    assert not thread.is_alive(), "el worker debía terminar al cerrarse la conexión"
    return viewer, (host, port)


def test_complete_line_in_one_read_is_parsed_correctly(tmp_path, loopback_server):
    viewer, _ = run_session(tmp_path, loopback_server, [LINE])
    assert viewer.signals.gps_update.calls == [(4.62834567, -74.06412345)]
    assert viewer.signals.attitude_update.calls == [(1.5, -2.25, 10.0)]


def test_line_split_at_byte_5_emits_corrupt_latitude(tmp_path, loopback_server):
    viewer, _ = run_session(tmp_path, loopback_server, [LINE[:5], LINE[5:]])
    # "4.628" se descarta (pocos campos) y "34567,-74.06…" se emite como latitud 34567.
    assert viewer.signals.gps_update.calls == [(34567.0, -74.06412345)]
    assert viewer.signals.attitude_update.calls == [(1.5, -2.25, 10.0)]


def test_line_split_at_byte_60_emits_shifted_fields(tmp_path, loopback_server):
    viewer, _ = run_session(tmp_path, loopback_server, [LINE[:60], LINE[60:]])
    # El segundo fragmento empieza en el roll: todos los campos quedan desplazados.
    assert viewer.signals.gps_update.calls == [(1.5, -2.25)]
    assert viewer.signals.attitude_update.calls == [(123.45, 752.0, 18.0)]


def test_worker_does_not_reconnect_after_sender_closes(tmp_path, loopback_server):
    viewer, (host, port) = run_session(tmp_path, loopback_server, [LINE])
    assert viewer.signals.status.calls == [("conectando...",), (f"Conectado a {host}:{port}",)]
    loopback_server.settimeout(0.5)
    with pytest.raises(socket.timeout):
        loopback_server.accept()


def test_csv_files_are_written_next_to_the_source_file(tmp_path, loopback_server):
    run_session(tmp_path, loopback_server, [LINE])
    assert (tmp_path / "raw_telemetry_py.csv").read_text(encoding="utf-8").splitlines() == [
        "raw_line", TELEMETRY_LINE.strip()]
    assert (tmp_path / "processed_telemetry_py.csv").read_text(encoding="utf-8").splitlines() == [
        "lat,lon,roll,pitch,yaw", "4.62834567,-74.06412345,1.5,-2.25,10.0"]
