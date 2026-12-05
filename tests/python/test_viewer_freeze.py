"""Visor congelado: OpenGL por software sin GPU (Test_Results R-171)."""
import runpy
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HOOK = ROOT / "packaging" / "windows" / "rthook_opengl32sw.py"


def run_hook(monkeypatch, meipass):
    monkeypatch.setattr(sys, "_MEIPASS", str(meipass), raising=False)
    runpy.run_path(str(HOOK))


def test_hook_points_qt_to_the_bundled_software_opengl(tmp_path, monkeypatch):
    dll = tmp_path / "PyQt6" / "Qt6" / "bin" / "opengl32sw.dll"
    dll.parent.mkdir(parents=True)
    dll.write_bytes(b"")
    monkeypatch.delenv("QT_OPENGL_DLL", raising=False)
    run_hook(monkeypatch, tmp_path)
    import os
    assert os.environ["QT_OPENGL_DLL"] == str(dll)


def test_hook_keeps_a_user_value_and_ignores_a_missing_dll(tmp_path, monkeypatch):
    import os
    monkeypatch.setenv("QT_OPENGL_DLL", "propio.dll")
    dll = tmp_path / "PyQt6" / "Qt6" / "bin" / "opengl32sw.dll"
    dll.parent.mkdir(parents=True)
    dll.write_bytes(b"")
    run_hook(monkeypatch, tmp_path)
    assert os.environ["QT_OPENGL_DLL"] == "propio.dll"

    monkeypatch.delenv("QT_OPENGL_DLL")
    run_hook(monkeypatch, tmp_path / "sin-dll")
    assert "QT_OPENGL_DLL" not in os.environ


def test_spec_uses_the_hook():
    spec = (ROOT / "packaging" / "windows" / "FRECCIA_XAE_onedir.spec").read_text(encoding="utf-8")
    assert "rthook_opengl32sw.py" in spec
