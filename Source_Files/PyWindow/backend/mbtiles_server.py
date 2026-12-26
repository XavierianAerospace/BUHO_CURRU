"""Lectura de MBTiles raster en coordenadas XYZ, en modo de solo lectura."""

from contextlib import closing
from pathlib import Path
import sqlite3


class MBTilesReader:
    IMAGE_TYPES = {"png": "image/png", "jpg": "image/jpeg", "jpeg": "image/jpeg", "webp": "image/webp"}

    def __init__(self, path):
        self._uri = Path(path).resolve().as_uri() + "?mode=ro"
        with closing(self._connect()) as conn:
            metadata = dict(conn.execute("SELECT name, value FROM metadata"))
        image_format = metadata.get("format", "").strip().lower()
        self.mime_type = self.IMAGE_TYPES.get(image_format)
        if not self.mime_type and image_format not in ("pbf", "mvt"):
            raise ValueError(f"Formato MBTiles desconocido: {image_format or 'sin metadato format'}")
        try:
            self.max_zoom = max(0, min(24, int(metadata.get("maxzoom", "14"))))
        except ValueError:
            self.max_zoom = 14

    def _connect(self):
        return sqlite3.connect(self._uri, uri=True)

    def get_tile(self, z, x, y):
        if not (0 <= z <= self.max_zoom and 0 <= x < 1 << z and 0 <= y < 1 << z):
            return None
        tms_y = (1 << z) - 1 - y
        # Waitress atiende peticiones en varios hilos. Cada consulta abre su
        # propia conexión, también si SQLite devuelve un error.
        with closing(self._connect()) as conn:
            row = conn.execute(
                "SELECT tile_data FROM tiles WHERE zoom_level = ? AND tile_column = ? AND tile_row = ?",
                (z, x, tms_y),
            ).fetchone()
        return row[0] if row else None
