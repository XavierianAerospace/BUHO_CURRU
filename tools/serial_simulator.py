"""Simulador de telemetría por puerto serie (versión parametrizada de Others/simulador_serial.py).

Genera la misma trama que el simulador original: trayectoria circular de 5° de
radio centrada en Bogotá, actitud suave y servos/presión/temperatura aleatorios,
con 17 campos terminados en CRLF. Novedades: puerto, velocidad, intervalo,
número de tramas y semilla configurables; modo --stdout sin puerto serie; y
--fields 15 para emular un firmware sin presión ni temperatura.

El original (Others/simulador_serial.py) se retiró en la Etapa 2 (ARQ-05); queda en
la etiqueta local archive/legacy-2026-11.

Ejemplos:
    python tools/serial_simulator.py --port COM5
    python tools/serial_simulator.py --stdout --count 5 --seed 1
"""
import argparse
import math
import random
import sys
import time

FECHA = "2025-06-24"
HORA = "12:34:56"


def generate_lines(seed=None, fields=17, radius=5.0, climb=0.0):
    """Genera tramas indefinidamente con la misma lógica que el simulador original.

    radius: radio de la trayectoria circular en grados (original: 5°, unos 555 km).
    climb: metros que sube AltDiff en cada trama, sobre el ruido de ±5 m
    (original: 0; con --climb en m/s, climb = m/s × intervalo).
    """
    if fields not in (15, 17):
        raise ValueError("fields debe ser 15 o 17")
    rng = random.Random(seed)
    lat_centro, lon_centro, radio, pasos = 4.65, -74.1, radius, 360
    trama = 0
    fase_roll = fase_pitch = fase_yaw = 0.0
    while True:
        for i in range(pasos):
            angulo = math.radians(i)
            latitude = lat_centro + radio * math.sin(angulo)
            longitude = lon_centro + radio * math.cos(angulo)
            roll = 25 * math.sin(math.radians(fase_roll))
            pitch = 12 * math.sin(math.radians(fase_pitch * 0.7))
            yaw = ((i + 90) % 360 + 8 * math.sin(math.radians(fase_yaw * 0.5))) % 360
            fase_roll += 3.0
            fase_pitch += 1.5
            fase_yaw += 2.0
            if fase_roll > 360:
                fase_roll -= 360
            if fase_pitch > 360:
                fase_pitch -= 360
            if fase_yaw > 360:
                fase_yaw -= 360

            secs = round((i * 0.1) % 60, 2)
            satelites = rng.randint(6, 12)
            hdop = round(rng.uniform(0.5, 2.0), 2)
            servos = [round(rng.uniform(0, 180), 2) for _ in range(4)]
            alt_diff = round(rng.uniform(-5, 5) + climb * trama, 2)
            trama += 1
            pressure = round(rng.uniform(950, 1050), 2)
            temperature = round(rng.uniform(20, 35), 2)

            values = [latitude, longitude, FECHA, HORA, secs, satelites, hdop,
                      f"{roll:.2f}", f"{pitch:.2f}", f"{yaw:.2f}", *servos, alt_diff]
            if fields == 17:
                values += [pressure, temperature]
            yield ",".join(str(v) for v in values) + "\r\n"


def parse_args(argv=None):
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    out = p.add_mutually_exclusive_group(required=True)
    out.add_argument("--port", help="puerto serie de salida (p. ej. COM5 o /dev/pts/3)")
    out.add_argument("--stdout", action="store_true", help="imprimir las tramas en lugar de enviarlas")
    p.add_argument("--baud", type=int, default=115200)
    p.add_argument("--interval", type=float, default=0.2, help="segundos entre tramas (original: 0.2)")
    p.add_argument("--count", type=int, default=0, help="número de tramas; 0 = sin límite")
    p.add_argument("--seed", type=int, default=None, help="semilla para resultados reproducibles")
    p.add_argument("--fields", type=int, choices=(15, 17), default=17)
    p.add_argument("--open-delay", type=float, default=2.0, help="espera tras abrir el puerto (original: 2 s)")
    p.add_argument("--radius", type=float, default=5.0,
                   help="radio de la trayectoria en grados (original: 5; 0.005 son unos 550 m)")
    p.add_argument("--climb", type=float, default=0.0,
                   help="subida de AltDiff en m/s, además del ruido de ±5 m (original: 0)")
    return p.parse_args(argv)


def main(argv=None):
    args = parse_args(argv)
    if args.stdout:
        write = sys.stdout.write
        close = sys.stdout.flush
    else:
        import serial  # pyserial: solo se necesita al usar un puerto real

        ser = serial.Serial(args.port, args.baud)
        time.sleep(args.open_delay)
        write = lambda line: ser.write(line.encode())  # noqa: E731
        close = ser.close
    try:
        for n, line in enumerate(generate_lines(args.seed, args.fields, args.radius, args.climb * args.interval), start=1):
            write(line)
            if args.count and n >= args.count:
                break
            time.sleep(args.interval)
    except KeyboardInterrupt:
        pass
    finally:
        close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
