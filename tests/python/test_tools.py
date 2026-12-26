"""Pruebas de las herramientas parametrizadas de tools/ (PRU-02)."""
import itertools
import json
import socket
import threading

import pytest

from conftest import FIXTURES, REPO, import_from_path
from telemetry_wire import decode_message

TOOLS = REPO / "tools"


@pytest.fixture(scope="module")
def simulator():
    return import_from_path("buho_serial_simulator", TOOLS / "serial_simulator.py")


@pytest.fixture(scope="module")
def subscriber():
    return import_from_path("buho_telemetry_subscriber", TOOLS / "telemetry_subscriber.py")


@pytest.fixture(scope="module")
def mock_server():
    return import_from_path("buho_mock_telemetry_server", TOOLS / "mock_telemetry_server.py")


def test_simulator_reproduces_original_trajectory(simulator):
    lines = list(itertools.islice(simulator.generate_lines(seed=1), 3))
    assert all(line.endswith("\r\n") and len(line.split(",")) == 17 for line in lines)
    # Primera trama del simulador original: (4.65, -69.1), roll 0, pitch 0, yaw 90.
    assert lines[0].startswith("4.65,-69.1,2025-06-24,12:34:56,0.0,")
    assert lines[0].split(",")[7:10] == ["0.00", "0.00", "90.00"]
    # La fixture raw_telemetry.csv (de build/Source_Py) empieza en el mismo punto.
    fixture_first = (FIXTURES / "legacy" / "raw_telemetry.csv").read_text(encoding="utf-8").splitlines()[1]
    assert fixture_first.split(",")[:2] == ["4.65", "-69.1"]


def test_simulator_is_reproducible_with_seed(simulator):
    a = list(itertools.islice(simulator.generate_lines(seed=7), 5))
    b = list(itertools.islice(simulator.generate_lines(seed=7), 5))
    assert a == b


def test_simulator_radius_and_climb(simulator):
    """--radius y --climb (para ver un ascenso realista en la trayectoria 3D)."""
    base = list(itertools.islice(simulator.generate_lines(seed=5), 4))
    same = list(itertools.islice(simulator.generate_lines(seed=5, radius=5.0, climb=0.0), 4))
    assert base == same   # sin opciones, lo de siempre
    small = [l.split(",") for l in itertools.islice(simulator.generate_lines(seed=5, radius=0.005, climb=8.0), 4)]
    assert float(small[0][1]) == pytest.approx(-74.095)   # 0,005° al este del centro
    noise = [float(l.split(",")[14]) for l in base]
    climb = [float(f[14]) for f in small]
    assert [c - n for c, n in zip(climb, noise)] == pytest.approx([0.0, 8.0, 16.0, 24.0], abs=0.02)


@pytest.fixture(scope="module")
def webcam():
    return import_from_path("buho_webcam_cameras", TOOLS / "webcam_cameras.py")


def test_webcam_tool_sends_one_encode_to_every_camera_port(webcam):
    assert webcam.default_ports() == [5600, 5601, 5602, 5603]
    cmd = webcam.build_command("ffmpeg", "Integrated Camera", [5600, 5601])
    assert cmd.count("-i") == 1 and cmd.count("libx264") == 1   # una captura y una codificación
    assert cmd[cmd.index("-f", cmd.index("libx264")) + 1] == "tee"
    assert cmd[-1] == "[f=mpegts]udp://127.0.0.1:5600?pkt_size=1316|[f=mpegts]udp://127.0.0.1:5601?pkt_size=1316"


def test_webcam_tool_reads_the_camera_list(webcam):
    # Salida real de ffmpeg 8.1.1 -list_devices true -f dshow (recortada).
    out = "\n".join([
        '[in#0 @ 0001] "Integrated Camera" (video)',
        r'[in#0 @ 0001]   Alternative name "@device_pnp_\\?\usb#vid_04f2"',
        '[in#0 @ 0001] "Varios micrófonos (Intel)" (audio)',
    ])
    assert webcam.parse_dshow_devices(out) == ["Integrated Camera"]


def test_simulator_frames_are_accepted_by_map_parser(simulator):
    for line in itertools.islice(simulator.generate_lines(seed=3, fields=15), 5):
        kind, record = decode_message(line)
        assert kind == "telemetry"
        assert record is not None and "pressure" not in record


def test_mock_server_and_subscriber_roundtrip(mock_server, subscriber, loopback_server):
    host, port = loopback_server.getsockname()
    thread = threading.Thread(
        target=mock_server.serve,
        kwargs={"listener": loopback_server, "interval": 0, "count": 3, "once": True, "log": lambda *_: None},
        daemon=True)
    thread.start()
    lines = subscriber.collect(host, port, count=3)
    thread.join(5)
    assert len(lines) == 3
    lats = [float(line.split(",")[0]) for line in lines]
    assert lats == pytest.approx([4.6286, 4.6287, 4.6288])
    assert all(len(line.split(",")) == 15 for line in lines)


def test_subscriber_reassembles_split_lines(subscriber, loopback_server):
    host, port = loopback_server.getsockname()
    payload = b"4.62834567,-74.06412345,2026-11-20,15:00:00.000,1.00\n"

    def send_split():
        conn, _ = loopback_server.accept()
        with conn:
            conn.sendall(payload[:5])
            conn.sendall(payload[5:])

    thread = threading.Thread(target=send_split, daemon=True)
    thread.start()
    assert subscriber.collect(host, port) == [payload.decode().strip()]
    thread.join(5)


def test_orbital_mission_goes_round_twice_and_lands_where_it_took_off(simulator):
    """--mission orbital: Javeriana, 400 km, dos vueltas y aterrizaje en el mismo sitio."""
    log = []
    lines = list(simulator.generate_mission_lines(seed=1, log=log.append))
    rows = [line.strip().split(",") for line in lines]
    assert all(line.endswith("\r\n") and len(r) == 17 for line, r in zip(lines, rows))
    assert rows[0][:2] == ["4.6286000", "-74.0646000"] and rows[-1][:2] == ["4.6286000", "-74.0646000"]
    alts = [float(r[14]) for r in rows]
    assert max(alts) == pytest.approx(400000, abs=5) and abs(alts[-1]) <= 1.0
    assert log == ["Cuenta regresiva en la Javeriana", "Despegue", "Inserción en órbita: 400 km, 7,67 km/s",
                   "Vuelta 1 completada", "Encendido de reentrada", "Vuelta 2 completada", "Aterrizaje en la Javeriana"]
    # Unos 8 minutos a 5 tramas por segundo con las velocidades por defecto.
    assert 2000 < len(rows) < 2800
    # Dentro de los rangos que admite el perfil mision_orbital (y de los normales, salvo la altura).
    assert all(0.1 <= float(r[15]) <= 2000 and -50 <= float(r[16]) <= 85 for r in rows)
    assert all(-90 <= float(r[0]) <= 90 and -180 <= float(r[1]) <= 180 for r in rows)
    # Pasa por el hemisferio sur (inclinación de 51,6°).
    assert min(float(r[0]) for r in rows) < -50


def test_orbital_profile_only_relaxes_known_quality_keys():
    import json

    defaults = json.loads((REPO / "config" / "defaults.json").read_text(encoding="utf-8"))
    profile = json.loads((REPO / "config" / "profiles" / "mision_orbital.json").read_text(encoding="utf-8"))
    assert profile["version"] == 1 and set(profile) == {"version", "quality"}
    fields = defaults["quality"]["fields"]
    for name, rules in profile["quality"]["fields"].items():
        assert name in fields, name
        for key, value in rules.items():
            kind = lambda v: "número" if isinstance(v, (int, float)) else type(v).__name__  # noqa: E731
            assert kind(value) == kind(fields[name][key]), (name, key)   # JSON: 400 y 0.05 son números
    assert profile["quality"]["fields"]["alt_rel_m"]["range"][1] >= 400000


def test_crc_matches_the_application(simulator):
    assert simulator.crc16("123456789") == 0x29B1   # el mismo valor de referencia que tst_flight_app
    line = simulator.with_crc("a,b,c\r\n")
    assert line == f"a,b,c*{simulator.crc16('a,b,c'):04X}\r\n"


def test_sounding_flight_is_physical_and_ends_on_the_ground(simulator):
    phases = []
    lines = list(simulator.generate_sounding_lines(seed=2, log=phases.append))
    assert phases == ["En la rampa", "Despegue", "Fin del motor", "Apogeo: paracaídas piloto", "Paracaídas principal",
                      "Aterrizaje"]
    rows = [line.strip().split(",") for line in lines]
    assert {len(r) for r in rows} == {21}
    heights = [float(r[14]) for r in rows]
    assert 905 < max(heights) < 920                 # 180 m con motor + 120²/2g
    assert abs(heights[-1]) < 3
    assert [int(r[20]) for r in rows] == list(range(len(rows)))
    assert [int(r[19]) for r in rows][0] == 1 and int(rows[-1][19]) == 3
    jumps = [abs(b - a) / 0.2 for a, b in zip(heights, heights[1:])]
    assert max(jumps) < 130                         # sin saltos: 120 m/s más el ruido


def test_simulator_answers_commands_like_the_avionics(simulator):
    order = simulator.with_crc("$XAE,7,PING")
    assert simulator.command_reply(order) == simulator.with_crc("#ACK,7,PING,OK")
    assert simulator.command_reply(simulator.with_crc("$XAE,8,IGNITE")) == simulator.with_crc("#ACK,8,IGNITE,ERR")
    assert simulator.command_reply("$XAE,7,PING*0000") is None
    assert simulator.command_reply("basura") is None


def test_flight_message_reaches_the_viewers():
    flight = {"v": 1, "type": "flight", "session": "s", "phase": "descent", "pad": {"lat": 4.6, "lon": -74.0},
              "last_position": None, "landing": None, "height_m": 120.0}
    kind, payload = decode_message(json.dumps(flight))
    assert kind == "flight"
    assert payload == {"phase": "descent", "pad": {"lat": 4.6, "lon": -74.0}, "last_position": None, "landing": None}


def test_english_interface_is_complete():
    assert import_from_path("update_translations", TOOLS / "update_translations.py").problems() == []


def test_v1_client_accepts_the_flight_message_and_ignores_new_types(subscriber):
    for kind in ("flight", "algo_nuevo"):
        assert subscriber.parse_v1(json.dumps({"v": 1, "type": kind}))["type"] == kind
    with pytest.raises(ValueError):
        subscriber.parse_v1('{"v": 1}')
