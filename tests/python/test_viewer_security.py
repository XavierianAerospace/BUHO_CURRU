"""Ajustes de seguridad de los visores Python (Etapa 2, SEG-04 y SEG-05).

  SEG-04  el visor heredado activaba contenido inseguro, ventanas emergentes y
          portapapeles desde JavaScript, suplantaba el agente de usuario y cargaba
          Leaflet desde la CDN sin comprobación de integridad;
  SEG-05  el visor alternativo de PyWindow desactivaba el sandbox de Chromium y
          forzaba WebGL inseguro aunque ya no usa WebEngine.

Se comprueba el texto de los visores (importarlos abriría ventanas). Los hashes
SRI se calculan sobre el Leaflet 1.9.4 incluido en el repositorio, con fines de
línea LF como lo sirve la CDN (la copia de trabajo de Windows puede tener CRLF).
"""
import base64
import hashlib
import re

from conftest import REPO

LEGACY_VIEWER = REPO / "Source_Py" / "client_viewer.py"
PYWINDOW_VIEWER = REPO / "Source_Files" / "PyWindow" / "client_viewer.py"
LEAFLET = REPO / "Source_Py" / "Map" / "assets"

RISKY = ("AllowRunningInsecureContent", "AllowWindowActivationFromJavaScript",
         "JavascriptCanOpenWindows", "JavascriptCanAccessClipboard")


def _sri_variants(path):
    """SRI del archivo tal cual y con fines de línea LF o CRLF: el CSS oficial de
    Leaflet usa CRLF y el JS LF, y la copia de trabajo puede haberlos cambiado."""
    raw = path.read_bytes()
    lf = raw.replace(b"\r\n", b"\n")
    crlf = lf.replace(b"\n", b"\r\n")
    return {"sha256-" + base64.b64encode(hashlib.sha256(data).digest()).decode() for data in (raw, lf, crlf)}


def test_cdn_leaflet_has_integrity_matching_the_bundled_copy():
    source = LEGACY_VIEWER.read_text(encoding="utf-8")
    found = re.findall(r'integrity="(sha256-[A-Za-z0-9+/=]+)"', source)
    assert len(found) == 2
    assert found[0] in _sri_variants(LEAFLET / "leaflet.css")
    assert found[1] in _sri_variants(LEAFLET / "leaflet.js")
    assert source.count('crossorigin=""') == 2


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
