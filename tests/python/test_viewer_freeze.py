"""Visor congelado: OpenGL por software sin GPU sin romper el de la GPU (R-171, R-172)."""
import os
import runpy
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HOOK = ROOT / "packaging" / "windows" / "rthook_opengl32sw.py"


def run_hook(monkeypatch, meipass):
    monkeypatch.setattr(sys, "_MEIPASS", str(meipass), raising=False)
    runpy.run_path(str(HOOK))


def bundled_dll(tmp_path):
    dll = tmp_path / "PyQt6" / "Qt6" / "bin" / "opengl32sw.dll"
    dll.parent.mkdir(parents=True)
    dll.write_bytes(b"")
    return dll


def test_hook_lets_qt_find_the_software_opengl_through_path(tmp_path, monkeypatch):
    dll = bundled_dll(tmp_path)
    system = str(tmp_path / "sistema")   # sin «C:», que en Linux es el separador de PATH
    monkeypatch.setenv("PATH", system)
    monkeypatch.delenv("QT_OPENGL_DLL", raising=False)
    run_hook(monkeypatch, tmp_path)
    parts = os.environ["PATH"].split(os.pathsep)
    assert parts[0] == system      # al final: no tapa nada del sistema
    assert parts[-1] == str(dll.parent)


def test_hook_never_sets_qt_opengl_dll(tmp_path, monkeypatch):
    """QT_OPENGL_DLL sustituye a opengl32.dll aunque haya GPU: con ella la vista 3D
    de pyqtgraph quedaba en negro en equipos con GPU (R-172)."""
    bundled_dll(tmp_path)
    monkeypatch.delenv("QT_OPENGL_DLL", raising=False)
    run_hook(monkeypatch, tmp_path)
    assert "QT_OPENGL_DLL" not in os.environ
    assert "QT_OPENGL_DLL\"" not in HOOK.read_text(encoding="utf-8").replace("# ", "")


def test_hook_does_nothing_without_the_dll(tmp_path, monkeypatch):
    monkeypatch.setenv("PATH", "x")
    run_hook(monkeypatch, tmp_path / "sin-dll")
    assert os.environ["PATH"] == "x"


def test_spec_uses_the_hook():
    spec = (ROOT / "packaging" / "windows" / "XAE_003_Telemetry_Visor_onedir.spec").read_text(encoding="utf-8")
    assert "rthook_opengl32sw.py" in spec
