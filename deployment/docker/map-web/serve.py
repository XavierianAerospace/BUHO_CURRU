"""Punto de entrada WSGI del mapa en contenedor (Etapa 6; Documento 14).

El mismo backend que lanza Source_Files/PyWindow/main.py, sin la ventana de
pywebview ni el arranque de TileServer-GL (otro contenedor). El MBTiles no se
usa aquí: create_app() lo ignora y las teselas las sirve TileServer-GL.
"""
from pathlib import Path

from backend.server import create_app

BASE = Path(__file__).resolve().parent
app = create_app("", str(BASE / "cesium_app" / "static"), str(BASE / "cesium_app" / "templates"))
