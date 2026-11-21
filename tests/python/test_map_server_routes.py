"""Caracterización del servidor Flask del mapa offline.

Código bajo prueba: Source_Files/PyWindow/backend/server.py :: create_app.

  E10  "/" sirve la página Cesium con la URL de TileServer inyectada; /tile redirige
       a TileServer-GL en 127.0.0.1:8080; las rutas con ".." no salen de static/Cesium
"""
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
    app = server.create_app("sin-uso.mbtiles",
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
