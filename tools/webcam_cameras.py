"""Envía la cámara del computador a los puertos de video de la aplicación.

Sirve para probar las tarjetas de cámara de «Trayectoria 3D y cámaras» (imagen,
fps y resolución) sin las cámaras del cohete. Abre la cámara UNA vez con ffmpeg,
la codifica UNA vez en H.264 y la envía en MPEG-TS por UDP a cada puerto (el
mismo formato con el que se probó la recepción, R-130), por defecto los 4 de
`video.ports` en `config/defaults.json` (5600–5603) en 127.0.0.1.

Ejemplos:
    python tools/webcam_cameras.py --list                 # cámaras disponibles
    python tools/webcam_cameras.py                        # primera cámara a las 4 tarjetas
    python tools/webcam_cameras.py --device "Integrated Camera" --ports 5600
    python tools/webcam_cameras.py --dry-run              # muestra la orden sin ejecutarla

Necesita ffmpeg con libx264 (FRECCIA_FFMPEG_PATH, --ffmpeg o en el PATH). En
Windows usa DirectShow; en Linux, Video4Linux2 (/dev/video0 por defecto).
Ctrl+C lo detiene. Solo biblioteca estándar.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def default_ports():
    try:
        cfg = json.loads((ROOT / "config" / "defaults.json").read_text(encoding="utf-8"))
        return [int(p) for p in cfg["video"]["ports"]]
    except (OSError, KeyError, ValueError, TypeError):
        return [5600, 5601, 5602, 5603]


def find_ffmpeg(explicit=None):
    for candidate in (explicit, os.environ.get("FRECCIA_FFMPEG_PATH"), shutil.which("ffmpeg")):
        if candidate and Path(candidate).exists():
            return candidate
    return None


def parse_dshow_devices(text):
    """Nombres de las cámaras en la salida de `ffmpeg -list_devices true -f dshow`."""
    return re.findall(r'"([^"]+)"\s+\(video\)', text)


def list_devices(ffmpeg):
    if sys.platform == "win32":
        out = subprocess.run([ffmpeg, "-hide_banner", "-list_devices", "true", "-f", "dshow", "-i", "dummy"],
                             capture_output=True, text=True, errors="replace")
        return parse_dshow_devices(out.stderr)
    return sorted(str(p) for p in Path("/dev").glob("video*"))


def build_command(ffmpeg, device, ports, host="127.0.0.1", size=None, framerate=None):
    """Orden de ffmpeg: una captura, una codificación, una salida UDP por puerto."""
    cmd = [ffmpeg, "-hide_banner", "-loglevel", "warning"]
    if sys.platform == "win32":
        cmd += ["-f", "dshow"]
        if size:
            cmd += ["-video_size", size]
        if framerate:
            cmd += ["-framerate", str(framerate)]
        cmd += ["-i", f"video={device}"]
    else:
        cmd += ["-f", "v4l2"]
        if size:
            cmd += ["-video_size", size]
        if framerate:
            cmd += ["-framerate", str(framerate)]
        cmd += ["-i", device]
    cmd += ["-an", "-c:v", "libx264", "-preset", "ultrafast", "-tune", "zerolatency",
            "-pix_fmt", "yuv420p", "-g", "30", "-map", "0:v"]
    outputs = "|".join(f"[f=mpegts]udp://{host}:{p}?pkt_size=1316" for p in ports)
    cmd += ["-f", "tee", outputs]
    return cmd


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--device", help="cámara (nombre en Windows, /dev/videoN en Linux); por defecto, la primera")
    p.add_argument("--ports", type=int, nargs="+", default=None, help="puertos UDP (por defecto los de video.ports)")
    p.add_argument("--host", default="127.0.0.1", help="destino (la app escucha en video.bind, 127.0.0.1)")
    p.add_argument("--size", help="resolución de captura, p. ej. 1280x720 (por defecto, la de la cámara)")
    p.add_argument("--framerate", type=int, help="fps de captura (por defecto, los de la cámara)")
    p.add_argument("--ffmpeg", help="ruta de ffmpeg")
    p.add_argument("--list", action="store_true", help="lista las cámaras y sale")
    p.add_argument("--dry-run", action="store_true", help="muestra la orden de ffmpeg y sale")
    a = p.parse_args(argv)

    ffmpeg = find_ffmpeg(a.ffmpeg)
    if not ffmpeg:
        print("No se encontró ffmpeg (FRECCIA_FFMPEG_PATH, --ffmpeg o PATH).", file=sys.stderr)
        return 2
    if a.list:
        for name in list_devices(ffmpeg):
            print(name)
        return 0
    device = a.device
    if not device:
        devices = list_devices(ffmpeg)
        if not devices:
            print("No se encontró ninguna cámara.", file=sys.stderr)
            return 2
        device = devices[0]
    ports = a.ports or default_ports()
    cmd = build_command(ffmpeg, device, ports, a.host, a.size, a.framerate)
    if a.dry_run:
        print(subprocess.list2cmdline(cmd))
        return 0
    print(f"Cámara «{device}» -> {a.host}, puertos {', '.join(map(str, ports))}. Ctrl+C para terminar.")
    try:
        return subprocess.call(cmd)
    except KeyboardInterrupt:
        return 0


if __name__ == "__main__":
    sys.exit(main())
