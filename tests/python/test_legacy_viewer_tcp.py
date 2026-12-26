"""Cliente TCP del visor heredado — Etapa 1.

Código bajo prueba: Source_Py/client_viewer.py (_client_worker y sus funciones
auxiliares), ejecutado tal cual contra un servidor TCP en 127.0.0.1.

En la Etapa 0 estas pruebas fijaban los defectos medidos:
  E8 / COM-01  una trama partida entre dos lecturas TCP emitía un registro
               corrupto (lat=34567.0 o campos desplazados)
  COM-02       el visor no se reconectaba si el emisor cerraba
  DAT-12       los CSV se escribían junto al propio .py (en el .exe, en _MEI*)
Ahora exigen lo contrario.
"""
import os
import socket
import sys
import threading
import time
from contextlib import ExitStack, suppress
from pathlib import Path
from types import SimpleNamespace

import pytest

from conftest import REPO, TELEMETRY_LINE, Recorder, load_functions
from telemetry_wire import coordinates, decode_message, iter_lines

SOURCE = REPO / "Source_Py" / "client_viewer.py"
LINE = TELEMETRY_LINE.encode()
EXPECTED_GPS = (4.62834567, -74.06412345)
EXPECTED_ATTITUDE = (1.5, -2.25, 10.0)


class _StopWorker(BaseException):
    """Detiene el bucle de reconexión (solo captura OSError)."""


def wait_for(predicate, timeout=5.0):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return True
        time.sleep(0.005)
    return False


class ViewerHarness:
    """Ejecuta el _client_worker real en un hilo, con BUHO_DATA_DIR = tmp_path."""

    def __init__(self, tmp_path, server):
        self.stop = threading.Event()
        self.server = server
        self.data_dir = tmp_path / "visor"

        def fake_sleep(seconds):
            if self.stop.is_set():
                raise _StopWorker
            self.stop.wait(min(seconds, 0.05))
            if self.stop.is_set():
                raise _StopWorker

        self.warnings = Recorder()
        namespace = {"socket": socket, "Path": Path, "os": os, "sys": sys, "ExitStack": ExitStack,
                     "suppress": suppress, "_t": lambda spanish, english: spanish, "coordinates": coordinates, "decode_message": decode_message,
                     "iter_lines": iter_lines, "_report_warning": self.warnings.emit,
                     "time": SimpleNamespace(sleep=fake_sleep)}
        worker, self.data_dir_fn = load_functions(SOURCE, ["_client_worker", "_viewer_data_dir"], namespace)
        self.viewer = SimpleNamespace(signals=SimpleNamespace(
            status=Recorder(), gps_update=Recorder(), attitude_update=Recorder(), map_update=Recorder(),
            session_changed=Recorder()))
        host, port = server.getsockname()

        def target():
            try:
                worker(self.viewer, host, port)
            except _StopWorker:
                pass

        self.thread = threading.Thread(target=target, daemon=True)
        self.thread.start()

    @property
    def lines_csv(self):
        return self.data_dir / "visor_lineas_tcp.csv"

    def received_lines(self):
        if not self.lines_csv.exists():
            return 0
        return len(self.lines_csv.read_text(encoding="utf-8").splitlines()) - 1

    def close(self):
        self.stop.set()
        self.server.close()
        self.thread.join(15)
        assert not self.thread.is_alive()


@pytest.fixture
def harness(tmp_path, loopback_server, monkeypatch):
    monkeypatch.setenv("BUHO_DATA_DIR", str(tmp_path))
    h = ViewerHarness(tmp_path, loopback_server)
    yield h
    h.close()


def send_and_wait(harness, conn, chunks):
    """Envía una trama en varios fragmentos y espera a que el visor la registre."""
    before = harness.received_lines()
    emitted = len(harness.viewer.signals.attitude_update.calls)
    for i, chunk in enumerate(chunks):
        conn.sendall(chunk)
        if i < len(chunks) - 1:
            time.sleep(0.005)   # el visor está esperando en recv(): cada fragmento llega por separado
    assert wait_for(lambda: harness.received_lines() == before + 1)
    # La línea se escribe antes de emitir la posición y la actitud (la última): se
    # espera a que salgan. Una línea sin actitud no emite nada y agota la espera.
    wait_for(lambda: len(harness.viewer.signals.attitude_update.calls) > emitted, 1.0)


def test_complete_line_is_parsed_correctly(harness):
    conn, _ = harness.server.accept()
    with conn:
        send_and_wait(harness, conn, [LINE])
    assert harness.viewer.signals.gps_update.calls == [EXPECTED_GPS]
    assert harness.viewer.signals.attitude_update.calls == [EXPECTED_ATTITUDE]


# E8 invertida — COM-01: cortes en TODOS los bytes de una trama, 0 registros corruptos.
def test_split_at_every_byte_yields_the_exact_record(harness):
    conn, _ = harness.server.accept()
    offsets = range(1, len(LINE))
    with conn:
        for k in offsets:
            send_and_wait(harness, conn, [LINE[:k], LINE[k:]])
    assert harness.viewer.signals.gps_update.calls == [EXPECTED_GPS] * len(offsets)
    assert harness.viewer.signals.attitude_update.calls == [EXPECTED_ATTITUDE] * len(offsets)


# COM-02 invertida: si el emisor se reinicia, el visor vuelve a conectarse.
def test_worker_reconnects_after_sender_restarts(harness):
    first, _ = harness.server.accept()
    with first:
        send_and_wait(harness, first, [LINE])
    start = time.monotonic()
    second, _ = harness.server.accept()   # el servidor espera hasta 10 s
    assert time.monotonic() - start < 5.0
    with second:
        send_and_wait(harness, second, [LINE])
    assert harness.viewer.signals.gps_update.calls == [EXPECTED_GPS, EXPECTED_GPS]
    statuses = [c[0] for c in harness.viewer.signals.status.calls]
    assert statuses[0] == "conectando..."
    assert statuses.count(f"Conectado a {harness.server.getsockname()[0]}:{harness.server.getsockname()[1]}") == 2


# DAT-12 invertida: los CSV van a la carpeta de datos del usuario, con nombres correctos.
def test_csv_files_go_to_the_user_data_dir(harness, tmp_path):
    conn, _ = harness.server.accept()
    with conn:
        send_and_wait(harness, conn, [LINE])
    assert harness.data_dir_fn() == tmp_path / "visor"
    assert harness.lines_csv.read_text(encoding="utf-8").splitlines() == ["linea_tcp", TELEMETRY_LINE.strip()]
    parsed = (tmp_path / "visor" / "visor_posicion_actitud.csv").read_text(encoding="utf-8").splitlines()
    assert parsed == ["lat,lon,roll,pitch,yaw", "4.62834567,-74.06412345,1.5,-2.25,10.0"]
    # El worker ya no usa __file__: el espacio de nombres de la prueba no lo define,
    # así que cualquier ruta junto al .py habría fallado con NameError.


# Un campo vacío ("sin dato válido") no se convierte en 0.
def test_blank_fields_are_not_turned_into_zero(harness):
    fields = TELEMETRY_LINE.strip().split(",")
    no_position = ",".join([""] + fields[1:]) + "\n"
    no_roll = ",".join(fields[:7] + [""] + fields[8:]) + "\n"
    conn, _ = harness.server.accept()
    with conn:
        send_and_wait(harness, conn, [no_position.encode()])
        send_and_wait(harness, conn, [no_roll.encode()])
    assert harness.viewer.signals.gps_update.calls == [EXPECTED_GPS]          # solo la segunda
    assert harness.viewer.signals.attitude_update.calls == [EXPECTED_ATTITUDE]  # solo la primera


def test_data_dir_defaults_to_local_app_data(monkeypatch):
    (data_dir,) = load_functions(SOURCE, ["_viewer_data_dir"], {"os": os, "sys": sys, "Path": Path})
    monkeypatch.delenv("BUHO_DATA_DIR", raising=False)
    monkeypatch.setenv("LOCALAPPDATA", r"C:\Users\x\AppData\Local")
    monkeypatch.setenv("XDG_DATA_HOME", "/home/x/.local/share")
    expected = (Path(r"C:\Users\x\AppData\Local") if sys.platform == "win32"
                else Path("/home/x/.local/share")) / "BUHO_CURRU" / "visor"
    assert data_dir() == expected


def test_map_gets_position_altitude_and_attitude(harness):
    """El mapa 3D recibe posición, altitud y actitud de cada trama (2026-12-05)."""
    conn, _ = harness.server.accept()
    with conn:
        send_and_wait(harness, conn, [LINE])
    payload = harness.viewer.signals.map_update.calls[0][0]
    assert (payload["latitude"], payload["longitude"]) == EXPECTED_GPS
    assert (payload["roll"], payload["pitch"], payload["yaw"]) == EXPECTED_ATTITUDE
    assert "altitude" in payload


def test_map_payload_skips_empty_fields():
    parts = TELEMETRY_LINE.strip().split(",")
    parts[14] = ""        # altitud sin dato
    _, payload = decode_message(",".join(parts))
    assert "altitude" not in payload
    parts[0] = ""         # sin latitud no hay posición para el mapa
    _, payload = decode_message(",".join(parts))
    assert coordinates(payload, "latitude", "longitude") is None


def test_viewer_reads_v1_over_tcp_and_preserves_legacy_logs(harness):
    frames = (REPO / "tests/fixtures/contract_v1/messages.jsonl").read_bytes().splitlines(keepends=True)
    conn, _ = harness.server.accept()
    with conn:
        conn.sendall(frames[0] + frames[1] + frames[2][:9])
        conn.sendall(frames[2][9:] + frames[3])
        assert wait_for(lambda: len(harness.viewer.signals.attitude_update.calls) == 2)
        send_and_wait(harness, conn, [LINE])
    assert harness.viewer.signals.session_changed.calls == [()]
    assert harness.viewer.signals.gps_update.calls == [EXPECTED_GPS, EXPECTED_GPS]
    assert harness.viewer.signals.map_update.calls[0][0]["altitude"] == 0
    assert (harness.data_dir / "visor_tcp_v1.jsonl").read_bytes().splitlines() == [line.strip() for line in frames[:4]]
    assert harness.lines_csv.read_text(encoding="utf-8").splitlines() == ["linea_tcp", TELEMETRY_LINE.strip()]


def test_frame_tail_cannot_be_mistaken_for_a_new_message(harness):
    conn, _ = harness.server.accept()
    with conn:
        conn.sendall(b"x" * 70000 + LINE + LINE)
        assert wait_for(lambda: len(harness.viewer.signals.gps_update.calls) == 1)
    assert harness.received_lines() == 1


def test_journal_failure_does_not_disconnect_viewer(tmp_path, loopback_server, monkeypatch):
    monkeypatch.setenv("BUHO_DATA_DIR", str(tmp_path))
    (tmp_path / "visor").write_text("archivo, no carpeta", encoding="utf-8")
    harness = ViewerHarness(tmp_path, loopback_server)
    try:
        conn, _ = loopback_server.accept()
        with conn:
            conn.sendall(LINE + LINE)
            assert wait_for(lambda: len(harness.viewer.signals.gps_update.calls) == 2)
        assert len(harness.warnings.calls) == 2
    finally:
        harness.close()
