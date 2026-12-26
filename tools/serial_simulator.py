"""Simulador de telemetría por puerto serie (versión parametrizada de Others/simulador_serial.py).

Genera la misma trama que el simulador original: trayectoria circular de 5° de
radio centrada en Bogotá, actitud suave y servos/presión/temperatura aleatorios,
con 17 campos terminados en CRLF. Novedades: puerto, velocidad, intervalo,
número de tramas y semilla configurables; modo --stdout sin puerto serie; y
--fields 15 para emular un firmware sin presión ni temperatura. Con --mission
orbital, una misión completa: despegue desde la Javeriana, órbita de 400 km, dos
vueltas a la Tierra y aterrizaje en el mismo sitio (para verla entera en la app,
abra XAE_003_Telemetry con --profile mision_orbital, que admite esa altura). Con
--mission sounding, un vuelo de cohete sonda a tiempo real, con paracaídas, para
probar el modo vuelo.

El original (Others/simulador_serial.py) se retiró en la Etapa 2 (ARQ-05); queda en
la etiqueta local archive/legacy-2026-11.

Ejemplos:
    python tools/serial_simulator.py --port COM5
    python tools/serial_simulator.py --stdout --count 5 --seed 1
    python tools/serial_simulator.py --port COM4 --mission orbital
    python tools/serial_simulator.py --port COM4 --mission sounding --crc
"""
import argparse
import datetime
import math
import random
import sys
import threading
import time

FECHA = "2025-06-24"
HORA = "12:34:56"


def generate_lines(seed=None, fields=17, radius=5.0, climb=0.0):
    """Genera tramas indefinidamente con la misma lógica que el simulador original.

    radius: radio de la trayectoria circular en grados (original: 5°, unos 555 km).
    climb: metros que sube AltDiff en cada trama, sobre el ruido de ±5 m
    (original: 0; con --climb en m/s, climb = m/s × intervalo).
    """
    if fields not in (15, 17, 21):
        raise ValueError("fields debe ser 15, 17 o 21")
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
            if fields >= 17:
                values += [pressure, temperature]
            if fields == 21:
                values += link_values(rng, trama - 1, 0.0, False, False)
            yield ",".join(str(v) for v in values) + "\r\n"


# --- Misión orbital (--mission orbital) -------------------------------------------
#
# Simulación «a lo SpaceX» para probar la aplicación de punta a punta (no es un
# modelo de vuelo): despegue desde la Pontificia Universidad Javeriana (Bogotá),
# ascenso a una órbita de 400 km con 51,6° de inclinación, dos vueltas completas
# a la Tierra y regreso con aterrizaje vertical en el mismo sitio. Sin la rotación
# de la Tierra, para que tras dos vueltas la traza pase de nuevo por Bogotá.
# La altura va en AltDiff (metros sobre el punto de despegue).

JAVERIANA = (4.6286, -74.0646)      # campus de Bogotá (grados)
JAVERIANA_ELEVATION_M = 2600.0      # sobre el nivel del mar
EARTH_RADIUS_M = 6371000.0
ORBIT_ALTITUDE_M = 400000.0
ORBIT_SPEED_M_S = 7670.0
INCLINATION_DEG = 51.6
PAD_S = 10.0                        # cuenta regresiva en la plataforma
ASCENT_S = 540.0                    # hasta la inserción en órbita (~9 min)
REENTRY_S = 900.0                   # del encendido de reentrada al aterrizaje
LANDED_S = 20.0                     # en tierra tras aterrizar (a tiempo real: la app confirma el aterrizaje)


def crc16(text):
    """CRC-16/CCITT-FALSE, como telemetryCrc16 de la aplicación ("123456789" -> 0x29B1)."""
    crc = 0xFFFF
    for byte in text.encode("ascii"):
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def with_crc(line):
    body = line.rstrip("\r\n")
    return f"{body}*{crc16(body):04X}\r\n"


def _great_circle(lat0, lon0, azimuth, theta):
    """Punto a una distancia angular theta (rad) por el círculo máximo que sale
    de (lat0, lon0) con rumbo azimuth (rad). Devuelve (lat, lon) en grados."""
    p1, l1 = math.radians(lat0), math.radians(lon0)
    lat = math.asin(math.sin(p1) * math.cos(theta) + math.cos(p1) * math.sin(theta) * math.cos(azimuth))
    lon = l1 + math.atan2(math.sin(azimuth) * math.sin(theta) * math.cos(p1),
                          math.cos(theta) - math.sin(p1) * math.sin(lat))
    lon = (math.degrees(lon) + 180.0) % 360.0 - 180.0
    return math.degrees(lat), lon


def _bearing(lat1, lon1, lat2, lon2):
    p1, p2 = math.radians(lat1), math.radians(lat2)
    dl = math.radians(lon2 - lon1)
    y = math.sin(dl) * math.cos(p2)
    x = math.cos(p1) * math.sin(p2) - math.sin(p1) * math.cos(p2) * math.cos(dl)
    return (math.degrees(math.atan2(y, x)) + 360.0) % 360.0


def _smoothstep(u):
    u = min(max(u, 0.0), 1.0)
    return u * u * (3.0 - 2.0 * u)


def mission_profile():
    """Fases de la misión: (nombre, duración en s) y ángulos del recorrido."""
    azimuth = math.asin(min(1.0, math.cos(math.radians(INCLINATION_DEG)) / math.cos(math.radians(JAVERIANA[0]))))
    theta_insertion = ORBIT_SPEED_M_S * ASCENT_S / 2.0 / EARTH_RADIUS_M
    theta_reentry = ORBIT_SPEED_M_S * REENTRY_S / 3.0 / EARTH_RADIUS_M
    omega = ORBIT_SPEED_M_S / (EARTH_RADIUS_M + ORBIT_ALTITUDE_M)
    theta_deorbit = 4.0 * math.pi - theta_reentry          # dos vueltas completas al aterrizar
    coast_s = (theta_deorbit - theta_insertion) / omega
    return {
        "azimuth": azimuth, "theta_insertion": theta_insertion, "theta_deorbit": theta_deorbit,
        "theta_reentry": theta_reentry, "omega": omega, "coast_s": coast_s,
        "total_s": PAD_S + ASCENT_S + coast_s + REENTRY_S + LANDED_S,
    }


def mission_state(t, prof=None):
    """Estado a los t segundos de misión: fase, ángulo recorrido (rad), altura
    (m sobre el despegue), cabeceo (° sobre el horizonte) y velocidad horizontal."""
    prof = prof or mission_profile()
    if t < PAD_S:
        return "plataforma", 0.0, 0.0, 90.0, 0.0
    t -= PAD_S
    if t < ASCENT_S:
        u = t / ASCENT_S
        theta = ORBIT_SPEED_M_S * t * t / (2.0 * ASCENT_S) / EARTH_RADIUS_M
        return "ascenso", theta, ORBIT_ALTITUDE_M * _smoothstep(u), 90.0 * (1.0 - u) ** 1.5, ORBIT_SPEED_M_S * u
    t -= ASCENT_S
    if t < prof["coast_s"]:
        return "orbita", prof["theta_insertion"] + prof["omega"] * t, ORBIT_ALTITUDE_M, 0.0, ORBIT_SPEED_M_S
    t -= prof["coast_s"]
    if t < REENTRY_S:
        tau = t / REENTRY_S
        travelled = ORBIT_SPEED_M_S * REENTRY_S * (1.0 - (1.0 - tau) ** 3) / 3.0
        theta = prof["theta_deorbit"] + travelled / EARTH_RADIUS_M
        pitch = 90.0 * _smoothstep((tau - 0.85) / 0.15)     # se pone vertical para aterrizar
        return "reentrada", theta, ORBIT_ALTITUDE_M * (1.0 - tau) ** 2, pitch, ORBIT_SPEED_M_S * (1.0 - tau) ** 2
    return "en tierra", 4.0 * math.pi, 0.0, 90.0, 0.0


def generate_mission_lines(seed=None, fields=17, interval=0.2, speed=5.0, orbit_speed=60.0, start=None, log=None):
    """Tramas de la misión orbital, de la cuenta regresiva al aterrizaje (finito).

    Cada trama avanza interval × speed segundos de misión (interval × orbit_speed
    en órbita): con los valores por defecto, unos 8 minutos en total."""
    if fields not in (15, 17, 21):
        raise ValueError("fields debe ser 15, 17 o 21")
    rng = random.Random(seed)
    prof = mission_profile()
    packet = 0
    start = start or datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0)
    lat0, lon0 = JAVERIANA
    t = 0.0
    last_phase = None
    lap = 0
    while True:
        phase, theta, alt, pitch, v_h = mission_state(t, prof)
        if theta >= 2.0 * math.pi * (lap + 1) and lap < 2 and log:
            lap += 1
            log(f"Vuelta {lap} completada")
        if phase != last_phase and log:
            log({"plataforma": "Cuenta regresiva en la Javeriana",
                 "ascenso": "Despegue",
                 "orbita": "Inserción en órbita: 400 km, 7,67 km/s",
                 "reentrada": "Encendido de reentrada",
                 "en tierra": "Aterrizaje en la Javeriana"}[phase])
            last_phase = phase
        lat, lon = _great_circle(lat0, lon0, prof["azimuth"], theta)
        ahead = _great_circle(lat0, lon0, prof["azimuth"], theta + 1e-4)
        heading = _bearing(lat, lon, *ahead)
        altitude_sea = JAVERIANA_ELEVATION_M + alt
        # Un barómetro no mide por debajo de ~0,1 hPa (y 0,01 es el límite inválido de las reglas).
        pressure = max(0.1, 1013.25 * math.exp(-altitude_sea / 8434.0))
        heating = 25.0 * math.exp(-((alt - 70000.0) / 25000.0) ** 2) if phase == "reentrada" else 0.0
        temperature = 22.0 + heating + rng.uniform(-0.3, 0.3)
        roll = 3.0 * math.sin(t / 40.0) + rng.uniform(-0.2, 0.2)
        grid_fins = 90.0 if phase != "reentrada" else 90.0 + 25.0 * math.sin(t / 7.0)
        servos = [round(grid_fins + rng.uniform(-0.5, 0.5), 2) for _ in range(4)]
        stamp = start + datetime.timedelta(seconds=t)
        values = [f"{lat:.7f}", f"{lon:.7f}", stamp.strftime("%Y-%m-%d"), stamp.strftime("%H:%M:%S"),
                  f"{t % 60.0:.2f}", rng.randint(9, 12), f"{rng.uniform(0.6, 1.2):.2f}",
                  f"{roll:.2f}", f"{pitch:.2f}", f"{heading:.2f}", *servos, f"{alt + rng.uniform(-1, 1):.1f}"]
        if fields >= 17:
            values += [f"{pressure:.3f}", f"{temperature:.2f}"]
        if fields == 21:
            values += link_values(rng, packet, t / prof["total_s"], phase == "reentrada" and alt < 5000.0,
                                  phase == "en tierra" or (phase == "reentrada" and alt < 1000.0))
            packet += 1
        yield ",".join(str(v) for v in values) + "\r\n"
        if phase == "en tierra" and t >= prof["total_s"]:
            return
        t += interval * (orbit_speed if phase == "orbita" else 1.0 if phase == "en tierra" else speed)


def link_values(rng, packet, progress, drogue, main):
    """Los 4 campos de la trama ampliada (ICD §2.3): batería, señal, recuperación y contador."""
    battery = 8.3 - 1.0 * progress + rng.uniform(-0.02, 0.02)
    deploy = 3 if main else 2 if drogue else 1
    return [f"{battery:.2f}", rng.randint(-95, -70), deploy, packet]


# --- Vuelo de cohete sonda (--mission sounding) -------------------------------------
#
# El vuelo típico de un cohete de semillero, a tiempo real: rampa, motor, subida
# balística, apogeo, descenso con piloto y con principal, y aterrizaje a la deriva
# del viento. Ecuaciones del movimiento vertical, sin rozamiento en la subida.

SOUNDING = {"pad_s": 15.0, "burn_s": 3.0, "burn_acc": 40.0, "drogue_mps": 22.0, "main_mps": 6.0,
            "main_height_m": 200.0, "wind_mps": 4.0, "wind_to_deg": 70.0, "landed_s": 20.0}


def sounding_state(t, p=SOUNDING):
    """(fase, altura en m, velocidad vertical en m/s, segundos de deriva) a los t segundos."""
    g = 9.80665
    if t < p["pad_s"]:
        return "rampa", 0.0, 0.0, 0.0
    t -= p["pad_s"]
    v_end = p["burn_acc"] * p["burn_s"]
    h_end = p["burn_acc"] * p["burn_s"] ** 2 / 2
    if t < p["burn_s"]:
        return "motor", p["burn_acc"] * t * t / 2, p["burn_acc"] * t, 0.0
    t -= p["burn_s"]
    coast = v_end / g
    if t < coast:
        return "subida", h_end + v_end * t - g * t * t / 2, v_end - g * t, 0.0
    t -= coast
    apogee = h_end + v_end * v_end / (2 * g)
    drogue = (apogee - p["main_height_m"]) / p["drogue_mps"]
    if t < drogue:
        return "piloto", apogee - p["drogue_mps"] * t, -p["drogue_mps"], t
    main = p["main_height_m"] / p["main_mps"]
    if t < drogue + main:
        return "principal", p["main_height_m"] - p["main_mps"] * (t - drogue), -p["main_mps"], t
    return ("fin" if t > drogue + main + p["landed_s"] else "en tierra"), 0.0, 0.0, drogue + main


def generate_sounding_lines(seed=None, fields=21, interval=0.2, start=None, log=None):
    """Tramas de un vuelo de cohete sonda desde la Javeriana, a tiempo real (finito)."""
    if fields not in (15, 17, 21):
        raise ValueError("fields debe ser 15, 17 o 21")
    rng = random.Random(seed)
    start = start or datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0)
    names = {"rampa": "En la rampa", "motor": "Despegue", "subida": "Fin del motor", "piloto": "Apogeo: paracaídas piloto",
             "principal": "Paracaídas principal", "en tierra": "Aterrizaje"}
    n, last = 0, None
    while True:
        t = n * interval
        phase, height, speed, drift_s = sounding_state(t)
        if phase == "fin":
            return
        if phase != last and log:
            log(names[phase])
        last = phase
        theta = SOUNDING["wind_mps"] * drift_s / EARTH_RADIUS_M
        lat, lon = _great_circle(*JAVERIANA, math.radians(SOUNDING["wind_to_deg"]), theta)
        lat += rng.gauss(0, 1.0) / 111320.0                    # GPS: 1 m de ruido
        lon += rng.gauss(0, 1.0) / (111320.0 * math.cos(math.radians(lat)))
        under_chute = phase in ("piloto", "principal")
        pitch = 90.0 - (3.0 if height > 0 else 0.0) * rng.random() if not under_chute else rng.uniform(-60, 60)
        if phase == "en tierra":
            pitch = 2.0
        roll = 40.0 * t % 360.0 - 180.0 if phase in ("motor", "subida") else rng.uniform(-3, 3)
        altitude = height + rng.gauss(0, 0.4)
        pressure = 1013.25 * math.exp(-(JAVERIANA_ELEVATION_M + height) / 8434.0)
        stamp = start + datetime.timedelta(seconds=t)
        values = [f"{lat:.7f}", f"{lon:.7f}", stamp.strftime("%Y-%m-%d"), stamp.strftime("%H:%M:%S"),
                  f"{t % 60.0:.2f}", rng.randint(9, 12), f"{rng.uniform(0.7, 1.1):.2f}",
                  f"{roll:.2f}", f"{pitch:.2f}", "35.00", 90.0, 90.0, 90.0, 90.0, f"{altitude:.2f}"]
        if fields >= 17:
            values += [f"{pressure:.2f}", f"{18.0 - 0.0065 * height + rng.uniform(-0.1, 0.1):.2f}"]
        if fields == 21:
            values += link_values(rng, n, t / 200.0, under_chute, phase in ("principal", "en tierra"))
        yield ",".join(str(v) for v in values) + "\r\n"
        n += 1



def command_reply(line):
    """Respuesta a una orden de la aplicación (ICD §2.4), como haría la aviónica; None si no lo es."""
    body, _, crc = line.strip().rpartition("*")
    parts = body.split(",")
    if not body.startswith("$XAE,") or len(parts) != 3 or crc.upper() != f"{crc16(body):04X}":
        return None
    known = parts[2] in ("PING", "CAL_ACC", "CAL_GYRO")
    return with_crc(f"#ACK,{parts[1]},{parts[2]},{'OK' if known else 'ERR'}")


def parse_args(argv=None):
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    out = p.add_mutually_exclusive_group(required=True)
    out.add_argument("--port", help="puerto serie de salida (p. ej. COM5 o /dev/pts/3)")
    out.add_argument("--stdout", action="store_true", help="imprimir las tramas en lugar de enviarlas")
    p.add_argument("--baud", type=int, default=115200)
    p.add_argument("--interval", type=float, default=0.2, help="segundos entre tramas (original: 0.2)")
    p.add_argument("--count", type=int, default=0, help="número de tramas; 0 = sin límite")
    p.add_argument("--seed", type=int, default=None, help="semilla para resultados reproducibles")
    p.add_argument("--fields", type=int, choices=(15, 17, 21), default=None,
                   help="campos de la trama: 21 añade batería, señal, recuperación y contador (defecto 17; sounding, 21)")
    p.add_argument("--crc", action="store_true", help="termina cada trama en *HHHH (CRC-16), que la aplicación comprueba")
    p.add_argument("--open-delay", type=float, default=2.0, help="espera tras abrir el puerto (original: 2 s)")
    p.add_argument("--radius", type=float, default=5.0,
                   help="radio de la trayectoria en grados (original: 5; 0.005 son unos 550 m)")
    p.add_argument("--climb", type=float, default=0.0,
                   help="subida de AltDiff en m/s, además del ruido de ±5 m (original: 0)")
    p.add_argument("--answer-commands", action="store_true",
                   help="responde a las órdenes de la aplicación (commands.enabled), como la aviónica")
    p.add_argument("--mission", choices=("orbital", "sounding"), default=None,
                   help="misión completa en lugar del círculo: orbital = Javeriana, órbita, dos vueltas y aterrizaje; "
                        "sounding = cohete sonda a unos 914 m, con paracaídas y viento, a tiempo real")
    p.add_argument("--speed", type=float, default=5.0,
                   help="misión: segundos de vuelo por segundo real en despegue y regreso (defecto 5)")
    p.add_argument("--orbit-speed", type=float, default=60.0,
                   help="misión: segundos de vuelo por segundo real en órbita (defecto 60)")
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
        if args.answer_commands:
            def answer():
                while ser.is_open:
                    try:
                        reply = command_reply(ser.readline().decode("ascii", "replace"))
                        if reply:
                            ser.write(reply.encode())
                    except (serial.SerialException, TypeError, OSError):
                        return
            threading.Thread(target=answer, daemon=True).start()
    try:
        def log(text):
            print(text, file=sys.stderr, flush=True)
        if args.fields is None:
            args.fields = 21 if args.mission == "sounding" else 17
        if args.mission == "sounding":
            lines = generate_sounding_lines(args.seed, args.fields, args.interval, log=log)
        elif args.mission:
            lines = generate_mission_lines(args.seed, args.fields, args.interval, args.speed, args.orbit_speed, log=log)
        else:
            lines = generate_lines(args.seed, args.fields, args.radius, args.climb * args.interval)
        for n, line in enumerate(lines, start=1):
            write(with_crc(line) if args.crc else line)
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
