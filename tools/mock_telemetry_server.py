"""Publicador TCP de telemetría simulada (versión parametrizada de
Source_Files/PyWindow/mock_telemetry.py).

Sustituye a la aplicación C++ para probar los visores Python: escucha en
127.0.0.1 (nunca en todas las interfaces salvo que se pida con --host) y envía
la misma trama de 15 campos que el original, avanzando lat/lon 0,0001° y la
altitud 0,1 m por trama.

El original se retiró en la Etapa 2 (ARQ-05); queda en la etiqueta local
archive/legacy-2026-11.

Ejemplos:
    python tools/mock_telemetry_server.py
    python tools/mock_telemetry_server.py --port 5000 --interval 0.2 --count 100
"""
import argparse
import socket
import sys
import time


def frames(lat=4.6286, lon=-74.0647, alt=2600.0):
    while True:
        yield (f"{lat:.8f},{lon:.8f},2023-10-27,12:00:00,1.0,10,1.0,0.0,0.0,0.0,"
               f"0.0,0.0,0.0,0.0,{alt:.2f}\n")
        lat += 0.0001
        lon += 0.0001
        alt += 0.1


def serve(listener, interval=1.0, count=0, once=False, log=print):
    """Atiende clientes en `listener` (socket ya enlazado y en escucha)."""
    while True:
        conn, addr = listener.accept()
        log(f"Cliente conectado: {addr}")
        with conn:
            try:
                for n, frame in enumerate(frames(), start=1):
                    conn.sendall(frame.encode("utf-8"))
                    if count and n >= count:
                        break
                    time.sleep(interval)
            except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
                log("Cliente desconectado")
        if once:
            return


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--host", default="127.0.0.1")
    p.add_argument("--port", type=int, default=5000)
    p.add_argument("--interval", type=float, default=1.0, help="segundos entre tramas (original: 1.0)")
    p.add_argument("--count", type=int, default=0, help="tramas por cliente; 0 = sin límite")
    p.add_argument("--once", action="store_true", help="atender un solo cliente y salir")
    args = p.parse_args(argv)
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.bind((args.host, args.port))
        listener.listen()
        print(f"Publicador simulado en {args.host}:{args.port}", flush=True)
        try:
            serve(listener, args.interval, args.count, args.once)
        except KeyboardInterrupt:
            pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
