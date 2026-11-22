"""Suscriptor de prueba del tópico TCP de telemetría (versión parametrizada de verify_topic.py).

Se conecta al publicador (DataTopic de la aplicación C++, por defecto
127.0.0.1:5000), reensambla las líneas aunque lleguen partidas entre lecturas
TCP y las imprime. Termina con código 0 si recibió al menos una línea.

El original (verify_topic.py, en la raíz) se retiró en la Etapa 2 (ARQ-05); queda en
la etiqueta local archive/legacy-2026-11.

Ejemplos:
    python tools/telemetry_subscriber.py
    python tools/telemetry_subscriber.py --port 5000 --count 10 --timeout 15
"""
import argparse
import socket
import sys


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
    p.add_argument("--port", type=int, default=5000)
    p.add_argument("--count", type=int, default=0, help="líneas a recibir; 0 = sin límite")
    p.add_argument("--timeout", type=float, default=5.0, help="segundos de espera por conexión y por lectura")
    args = p.parse_args(argv)
    received = 0
    try:
        with socket.create_connection((args.host, args.port), timeout=args.timeout) as sock:
            sock.settimeout(args.timeout)
            print(f"Conectado a {args.host}:{args.port}", file=sys.stderr)
            for line in iter_lines(sock):
                print(line, flush=True)
                received += 1
                if args.count and received >= args.count:
                    break
    except (OSError, KeyboardInterrupt) as exc:
        print(f"Fin: {exc!r}", file=sys.stderr)
    print(f"Líneas recibidas: {received}", file=sys.stderr)
    return 0 if received else 1


if __name__ == "__main__":
    sys.exit(main())
