"""Suscriptor de prueba del tópico TCP de telemetría (versión parametrizada de verify_topic.py).

Se conecta al publicador (DataTopic de la aplicación C++, por defecto
127.0.0.1:5000), reensambla las líneas aunque lleguen partidas entre lecturas
TCP y las imprime. Termina con código 0 si recibió al menos una línea.

Con --v1 se conecta al contrato de telemetría v1 (JSON por línea, puerto 5010
por defecto; ICD §5) y comprueba cada mensaje con parse_v1: es el consumidor de
referencia del contrato (Etapa 2, COM-03/COD-04). Un consumidor nuevo no
necesita su propio parser de la trama: json.loads y los nombres de campo.

El original (verify_topic.py, en la raíz) se retiró en la Etapa 2 (ARQ-05); queda en
la etiqueta local archive/legacy-2026-11.

Ejemplos:
    python tools/telemetry_subscriber.py
    python tools/telemetry_subscriber.py --port 5000 --count 10 --timeout 15
    python tools/telemetry_subscriber.py --v1 --count 5
"""
import argparse
import json
import socket
import sys

V1_TYPES = ("hello", "session_started", "telemetry", "heartbeat", "flight")
V1_FIELDS = ("lat", "lon", "sats", "hdop", "roll", "pitch", "yaw", "servo", "alt_rel_m", "press_hpa", "temp_c")


def parse_v1(line):
    """Mensaje del contrato v1 como dict; ValueError si no lo es.

    Comprueba lo que un consumidor necesita para no equivocarse: versión 1, un
    tipo conocido y, en la telemetría, todos los campos (null = sin dato) con su
    calidad. Los campos nuevos que añada una versión compatible se aceptan.
    """
    try:
        message = json.loads(line)
    except json.JSONDecodeError as exc:
        raise ValueError(f"no es JSON: {exc}") from exc
    if not isinstance(message, dict) or message.get("v") != 1:
        raise ValueError("no es un mensaje del contrato v1")
    if not isinstance(message.get("type"), str):
        raise ValueError(f"tipo no válido: {message.get('type')!r}")
    if message["type"] not in V1_TYPES:
        return message      # un tipo que añada una versión compatible se ignora, no es un error
    if message["type"] == "telemetry":
        fields, quality = message.get("fields"), message.get("quality")
        if not isinstance(fields, dict) or not isinstance(quality, dict):
            raise ValueError("telemetry sin fields o quality")
        missing = [f for f in V1_FIELDS if f not in fields or f not in quality]
        if missing:
            raise ValueError(f"faltan campos: {missing}")
        if not isinstance(message.get("seq"), int) or message["seq"] < 1:
            raise ValueError("seq no válida")
    return message


def iter_lines(sock):
    """Devuelve líneas completas (sin '\\n') aunque una trama llegue en varios recv()."""
    buffer = b""
    while True:
        chunk = sock.recv(4096)
        if not chunk:
            if buffer.strip():
                yield buffer.decode("utf-8", errors="replace").strip()
            return
        buffer += chunk
        while b"\n" in buffer:
            line, buffer = buffer.split(b"\n", 1)
            text = line.decode("utf-8", errors="replace").strip()
            if text:
                yield text


def collect(host, port, count=0, timeout=5.0):
    """Recibe hasta `count` líneas (0 = hasta que el emisor cierre)."""
    lines = []
    with socket.create_connection((host, port), timeout=timeout) as sock:
        sock.settimeout(timeout)
        for line in iter_lines(sock):
            lines.append(line)
            if count and len(lines) >= count:
                break
    return lines


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--host", default="127.0.0.1")
    p.add_argument("--port", type=int, default=None, help="5000 (texto) o 5010 (--v1)")
    p.add_argument("--v1", action="store_true", help="contrato v1: valida cada mensaje JSON")
    p.add_argument("--count", type=int, default=0, help="líneas a recibir; 0 = sin límite")
    p.add_argument("--timeout", type=float, default=5.0, help="segundos de espera por conexión y por lectura")
    args = p.parse_args(argv)
    if args.port is None:
        args.port = 5010 if args.v1 else 5000
    received = 0
    try:
        with socket.create_connection((args.host, args.port), timeout=args.timeout) as sock:
            sock.settimeout(args.timeout)
            print(f"Conectado a {args.host}:{args.port}", file=sys.stderr)
            for line in iter_lines(sock):
                if args.v1:
                    parse_v1(line)   # ValueError si no cumple el contrato
                print(line, flush=True)
                received += 1
                if args.count and received >= args.count:
                    break
    except ValueError as exc:
        print(f"Mensaje fuera del contrato v1: {exc}", file=sys.stderr)
        return 2
    except (OSError, KeyboardInterrupt) as exc:
        print(f"Fin: {exc!r}", file=sys.stderr)
    print(f"Líneas recibidas: {received}", file=sys.stderr)
    return 0 if received else 1


if __name__ == "__main__":
    sys.exit(main())
