"""Protocolo de telemetría TCP compartido por los visores Python."""

import json
import math
import os
from pathlib import Path
import socket
import sys


# Nombre en la vista, posición en el CSV heredado, nombre en el contrato v1.
FIELDS = (
    ("latitude", 0, "lat"), ("longitude", 1, "lon"), ("seconds", 4, None),
    ("satellites", 5, "sats"), ("hdop", 6, "hdop"), ("roll", 7, "roll"),
    ("pitch", 8, "pitch"), ("yaw", 9, "yaw"), ("altitude", 14, "alt_rel_m"),
    ("pressure", 15, "press_hpa"), ("temperature", 16, "temp_c"),
)


def env_port(name):
    try:
        value = int(os.environ.get(name, ""))
    except ValueError:
        return None
    return value if 1 <= value <= 65535 else None


def topic_port(*legacy_env):
    for name in (*legacy_env, "BUHO_TOPIC_PORT"):
        port = env_port(name)
        if port is not None:
            return port
    explicit = os.environ.get("BUHO_CONFIG", "").strip()
    if explicit:
        path = Path(explicit)
    elif sys.platform == "win32":
        root = Path(os.environ.get("APPDATA") or Path.home() / "AppData" / "Roaming")
        path = root / "BUHO_CURRU" / "config.json"
    else:
        root = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local" / "share")
        path = root / "BUHO_CURRU" / "config.json"
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        port = data.get("topic", {}).get("port") if data.get("version", 1) == 1 else None
    except (OSError, ValueError, AttributeError):
        port = None
    return port if type(port) is int and 1 <= port <= 65535 else 5000


def iter_lines(sock, max_line=65536):
    """Entrega líneas UTF-8 completas. Descarta hasta el LF de una línea demasiado larga."""
    buffer = b""
    discarding = False
    while True:
        try:
            chunk = sock.recv(4096)
        except socket.timeout:
            continue
        if not chunk:
            return
        buffer += chunk
        while b"\n" in buffer:
            raw, buffer = buffer.split(b"\n", 1)
            if not discarding and len(raw) <= max_line:
                line = raw.decode("utf-8", errors="replace").strip()
                if line:
                    yield line
            discarding = False
        if len(buffer) > max_line or discarding:
            discarding = True
            buffer = b""


def _number(value, key):
    if type(value) not in (int, float, str):
        return None
    try:
        value = float(value)
    except (ValueError, OverflowError):
        return None
    if not math.isfinite(value):
        return None
    return int(value) if key == "satellites" else value


def decode_message(line):
    """Devuelve (tipo, contenido), u otro par vacío ante datos desconocidos."""
    line = line.strip()
    payload = {}
    if line.startswith("{"):
        try:
            message = json.loads(line)
        except (ValueError, RecursionError):
            return None, None
        if not isinstance(message, dict) or type(message.get("v")) is not int or message["v"] != 1:
            return None, None
        kind = message.get("type")
        if kind == "session_started" and isinstance(message.get("session"), str):
            return kind, message["session"]
        # Modo vuelo: rampa, última posición y caída estimada, tal cual para el mapa.
        if kind == "flight" and isinstance(message.get("phase"), str):
            return kind, {key: message.get(key) for key in ("phase", "pad", "last_position", "landing")}
        fields = message.get("fields")
        if kind != "telemetry" or not isinstance(fields, dict):
            return None, None
        for key, _, wire_key in FIELDS:
            value = fields.get(wire_key)
            if type(value) in (int, float) and (number := _number(value, key)) is not None:
                payload[key] = number
        if isinstance(fields.get("servo"), list):
            for index, value in enumerate(fields["servo"][:4], start=1):
                if type(value) in (int, float) and (number := _number(value, "")) is not None:
                    payload[f"servo{index}"] = number
    else:
        prefix, colon, rest = line.partition(":")
        if colon and "," not in prefix:
            line = rest.strip()
        parts = line.split(",")
        if len(parts) < 10:
            return None, None
        for key, index, _ in FIELDS:
            if index < len(parts) and (number := _number(parts[index], key)) is not None:
                payload[key] = number
        payload.update(date=parts[2], utc_time=parts[3])
        for index, value in enumerate(parts[10:14], start=1):
            if (number := _number(value, "")) is not None:
                payload[f"servo{index}"] = number
    return "telemetry", payload


def coordinates(payload, *keys):
    values = tuple(payload.get(key) for key in keys)
    return values if None not in values else None


