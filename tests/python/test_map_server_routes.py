"""Caracterización del servidor Flask del mapa offline.

Código bajo prueba: Source_Files/PyWindow/backend/server.py :: create_app.

  E10  "/" sirve la página Cesium con la URL de TileServer inyectada; /tile redirige
       a TileServer-GL en 127.0.0.1:8080; las rutas con ".." no salen de static/Cesium
"""
import os
import re
import sqlite3
import subprocess
import sys
from urllib.request import urlopen

import pytest

from conftest import REPO, import_from_path

pytest.importorskip("flask")

PYWINDOW = REPO / "Source_Files" / "PyWindow"
TILESERVER_DEFAULT = "http://127.0.0.1:8080/styles/basic-preview"


@pytest.fixture
def client(monkeypatch):
    for var in ("FRECCIA_TILESERVER_HOST", "FRECCIA_TILESERVER_PORT", "FRECCIA_TILESERVER_STYLE"):
        monkeypatch.delenv(var, raising=False)
    server = import_from_path("buho_pywindow_server", PYWINDOW / "backend" / "server.py")
    app = server.create_app("",
                            str(PYWINDOW / "cesium_app" / "static"),
                            str(PYWINDOW / "cesium_app" / "templates"))
    return app.test_client()


def test_index_injects_tileserver_url(client):
    response = client.get("/")
    assert response.status_code == 200
    assert f'"{TILESERVER_DEFAULT}"'.encode() in response.data
    assert b'<script src="/static/Cesium/Cesium.js"></script>' in response.data


def test_tile_route_redirects_to_local_tileserver(client):
    response = client.get("/tile/3/2/1")
    assert response.status_code == 302
    assert response.headers["Location"] == f"{TILESERVER_DEFAULT}/3/2/1.png"


def test_cesium_is_served_from_the_repository(client):
    response = client.get("/static/Cesium/Cesium.js")
    assert response.status_code == 200
    assert len(response.data) > 1_000_000
    response.close()


@pytest.mark.parametrize("url", [
    "/static/Cesium/../script.js",
    "/static/Cesium/..%2F..%2Ftemplates%2Findex.html",
])
def test_path_traversal_is_rejected(client, url):
    assert client.get(url).status_code == 404


def test_headless_raster_mbtiles_serves_xyz_without_tileserver(tmp_path, monkeypatch):
    pytest.importorskip("waitress")
    mbtiles = tmp_path / "Mapa regional.mbtiles"
    image = b"\x89PNG\r\n\x1a\n"
    with sqlite3.connect(mbtiles) as db:
        db.executescript("""
            CREATE TABLE metadata (name TEXT, value TEXT);
            INSERT INTO metadata VALUES ('format', 'png'), ('maxzoom', '3');
            CREATE TABLE tiles (zoom_level INTEGER, tile_column INTEGER, tile_row INTEGER, tile_data BLOB);
        """)
        db.execute("INSERT INTO tiles VALUES (3, 2, 6, ?)", (image,))
    db.close()

    monkeypatch.setenv("FRECCIA_MBTILES_PATH", str(mbtiles))
    monkeypatch.setenv("FRECCIA_FLASK_PORT", "0")
    # Un ejecutable inválido confirma que la rama raster nunca toca TileServer-GL.
    monkeypatch.setenv("TILESERVER_GL_BIN", str(tmp_path / "no-existe"))
    monkeypatch.setenv("PYTHONIOENCODING", "utf-8")
    with subprocess.Popen([sys.executable, "-u", str(PYWINDOW / "main.py"), "--headless"],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          text=True, encoding="utf-8", env=os.environ.copy()) as process:
        # Se vacía toda la salida al terminar, incluso si la prueba falla.
        from concurrent.futures import ThreadPoolExecutor

        def endpoint():
            for line in process.stdout:
                if match := re.search(r"http://127\.0\.0\.1:\d+", line):
                    return match[0]
            raise AssertionError("El servidor del mapa no anunció su dirección")

        with ThreadPoolExecutor(max_workers=1) as pool:
            try:
                url = pool.submit(endpoint).result(timeout=10)
                with urlopen(url, timeout=3) as response:
                    page = response.read()
                    assert b'"/tile"' in page and b"BUHO_RASTER_MAX_ZOOM = 3" in page
                with urlopen(url + "/tile/3/2/1.png", timeout=3) as response:
                    assert response.headers.get_content_type() == "image/png"
                    assert response.read() == image
            finally:
                process.terminate()
