"""Ajustes de seguridad de los visores Python (Etapa 2, SEG-04 y SEG-05).

  SEG-04  el visor heredado activaba contenido inseguro, ventanas emergentes y
          portapapeles desde JavaScript, suplantaba el agente de usuario y cargaba
          Leaflet desde la CDN sin comprobación de integridad;
  SEG-05  el visor alternativo de PyWindow desactivaba el sandbox de Chromium y
          forzaba WebGL inseguro aunque ya no usa WebEngine.

Se comprueba el texto de los visores (importarlos abriría ventanas). Desde el
2026-12-05 el visor ya no tiene el mapa 2D: la prueba de integridad (SRI) de
Leaflet se sustituyó por la de que no carga nada de Internet.
"""
import re

from conftest import REPO

LEGACY_VIEWER = REPO / "Source_Py" / "client_viewer.py"
PYWINDOW_VIEWER = REPO / "Source_Files" / "PyWindow" / "client_viewer.py"

RISKY = ("AllowRunningInsecureContent", "AllowWindowActivationFromJavaScript",
         "JavascriptCanOpenWindows", "JavascriptCanAccessClipboard")


def test_viewer_has_no_2d_map_and_loads_nothing_from_the_internet():
    """El mapa 2D (Leaflet, teselas en línea) no va en la aplicación (equipo,
    2026-12-05): el visor muestra el mapa 3D local y el ángulo de ataque."""
    source = LEGACY_VIEWER.read_text(encoding="utf-8")
    code = "\n".join(l for l in source.splitlines() if not l.lstrip().startswith("#"))
    for banned in ("L.map(", "L.tileLayer", "unpkg.com", "tile.openstreetmap", "cartocdn", "stadiamaps",
                   "setHtml(", "LocalContentCanAccessRemoteUrls, True"):
        assert banned not in code, banned
    assert "BUHO_MAP_URL" in source


def test_legacy_viewer_does_not_enable_risky_webengine_settings():
    source = LEGACY_VIEWER.read_text(encoding="utf-8")
    for attribute in RISKY:
        assert re.search(rf"WebAttribute\.{attribute},\s*False\)", source), attribute
        assert not re.search(rf"WebAttribute\.{attribute},\s*True\)", source), attribute
    assert "setHttpUserAgent" not in source


def test_pywindow_viewer_keeps_the_chromium_sandbox():
    source = PYWINDOW_VIEWER.read_text(encoding="utf-8")
    assert "QTWEBENGINE_DISABLE_SANDBOX" not in source
    assert "--enable-unsafe-webgl" not in source
    assert not re.search(r"^\s*from PyQt6\.QtWebEngine", source, re.MULTILINE)


def test_map_server_uses_waitress_when_installed(monkeypatch):
    """SEG-10: el servidor del mapa usa waitress (WSGI de producción), no el de
    desarrollo de Werkzeug; sin waitress, el de Flask con un aviso."""
    import sys
    import types
    from conftest import load_function

    calls = {}
    fake = types.ModuleType("waitress")
    fake.serve = lambda app, **kw: calls.update(kw, app=app)
    monkeypatch.setitem(sys.modules, "waitress", fake)
    run_flask = load_function(PYWINDOW_VIEWER.parent / "main.py", "run_flask",
                              {"TILESERVER_HOST": "127.0.0.1", "FLASK_PORT": 5099})

    class App:
        def run(self, **kw):
            calls["dev"] = True
    app = App()
    run_flask(app)
    assert calls["app"] is app and calls["host"] == "127.0.0.1" and calls["port"] == 5099
    assert "dev" not in calls

    monkeypatch.setitem(sys.modules, "waitress", None)   # ImportError
    calls.clear()
    run_flask(app)
    assert calls == {"dev": True}
