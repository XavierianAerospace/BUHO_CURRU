"""Caracterización del cliente de telemetría del mapa offline.

Código bajo prueba: Source_Files/PyWindow/main.py (se importa: a nivel de módulo
solo usa la biblioteca estándar). tcp_worker se ejecuta real contra un servidor
TCP en 127.0.0.1.

  E9      tcp_worker acumula en búfer: una trama partida produce un único registro correcto
  COM-02  a diferencia del visor heredado, se reconecta cuando el emisor cierra
  DAT-08  el lector compartido omite los campos corruptos
"""
import json
import re
import threading
import time
import types

import pytest

from conftest import REPO, TELEMETRY_LINE, import_from_path
from telemetry_wire import coordinates, decode_message

MAIN = REPO / "Source_Files" / "PyWindow" / "main.py"


@pytest.fixture(scope="module")
def pywindow():
    return import_from_path("buho_pywindow_main", MAIN)


class _StopWorker(BaseException):
    """Detiene tcp_worker (su bucle solo captura Exception)."""


class FakeWindow:
    def __init__(self):
        self.payloads = []
        self.resets = 0
        self.received = threading.Event()

    def evaluate_js(self, script):
        if script == "window.resetTelemetryFromPython?.();":
            self.resets += 1
            return
        match = re.search(r"updateTelemetryFromPython\((\{.*?\})\)", script)
        self.payloads.append(json.loads(match.group(1)))
        self.received.set()


@pytest.fixture
def worker(pywindow, monkeypatch, loopback_server):
    """Arranca tcp_worker apuntando al servidor de prueba y lo detiene al final."""
    stop = threading.Event()

    def fake_sleep(seconds):
        if stop.is_set():
            raise _StopWorker
        stop.wait(min(seconds, 0.05))
        if stop.is_set():
            raise _StopWorker

    host, port = loopback_server.getsockname()
    monkeypatch.setattr(pywindow, "TELEMETRY_HOST", host)
    monkeypatch.setattr(pywindow, "TELEMETRY_PORT", port)
    monkeypatch.setattr(pywindow, "time", types.SimpleNamespace(sleep=fake_sleep))
    window = FakeWindow()

    def target():
        try:
            pywindow.tcp_worker(window)
        except _StopWorker:
            pass

    thread = threading.Thread(target=target, daemon=True)
    thread.start()
    yield window, loopback_server
    stop.set()
    loopback_server.close()   # el siguiente intento de conexión falla y el worker duerme -> se detiene
    thread.join(15)
    assert not thread.is_alive()


def test_split_line_is_reassembled_into_one_record(worker):
    window, server = worker
    conn, _ = server.accept()
    with conn:
        payload = TELEMETRY_LINE.encode()
        conn.sendall(payload[:5])
        time.sleep(0.3)
        conn.sendall(payload[5:])
        assert window.received.wait(5)
        time.sleep(0.2)
    assert len(window.payloads) == 1
    record = window.payloads[0]
    assert (record["latitude"], record["longitude"], record["altitude"]) == (4.62834567, -74.06412345, 123.45)
    assert (record["roll"], record["pitch"], record["yaw"]) == (1.5, -2.25, 10.0)
    assert (record["pressure"], record["temperature"]) == (752.0, 18.0)


def test_worker_reconnects_after_sender_closes(worker):
    window, server = worker
    first, _ = server.accept()
    first.close()
    second, _ = server.accept()   # timeout del servidor: 10 s
    with second:
        second.sendall(TELEMETRY_LINE.encode())
        assert window.received.wait(5)
    assert window.payloads[0]["latitude"] == 4.62834567


def test_standalone_map_resets_and_receives_v1(worker):
    window, server = worker
    lines = (REPO / "tests/fixtures/contract_v1/messages.jsonl").read_bytes().splitlines(keepends=True)
    conn, _ = server.accept()
    with conn:
        conn.sendall(b"".join(lines[:3]))
        assert window.received.wait(5)
    assert window.resets == 1
    assert window.payloads[0]["altitude"] == 0


def test_frame_with_15_fields_has_no_pressure():
    fields = TELEMETRY_LINE.strip().split(",")[:15]
    _, record = decode_message(",".join(fields))
    assert record["altitude"] == 123.45
    assert "pressure" not in record and "temperature" not in record


@pytest.mark.parametrize("line", [
    "4.62834567,-74.06412345,2026-11-20",                       # pocos campos
    TELEMETRY_LINE.replace("4.62834567", "4.6X834567"),         # campo corrupto
    "",
])
def test_short_or_corrupt_frames_have_no_valid_position(line):
    _, payload = decode_message(line)
    assert payload is None or coordinates(payload, "latitude", "longitude") is None


def test_prefix_before_first_comma_is_stripped():
    _, record = decode_message("BUHO:" + TELEMETRY_LINE)
    assert record["latitude"] == 4.62834567
    # La hora "15:00:00.000" contiene ':' pero después de la primera coma: no se toca.
    assert record["utc_time"] == "15:00:00.000"
