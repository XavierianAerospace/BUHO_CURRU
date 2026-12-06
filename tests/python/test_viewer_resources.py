"""Recursos del visor XAE_003_Telemetry_Visor (antes FRECCIA_XAE) (Etapa 7, ARQ-04): el modelo STL por defecto
se encuentra aunque el visor se lance desde otra carpeta o esté congelado."""
import sys
from pathlib import Path

from conftest import REPO, import_from_path

viewer = import_from_path("client_viewer_resources", REPO / "Source_Py" / "client_viewer.py")


def test_stl_next_to_the_program_when_not_in_the_working_directory(tmp_path, monkeypatch):
    monkeypatch.chdir(tmp_path)   # antes: sin modelo
    monkeypatch.delattr(sys, "_MEIPASS", raising=False)
    found = viewer.default_stl_path()
    assert found is not None
    assert Path(found) == (REPO / "Source_Py" / "CoheteGUI.STL").resolve()


def test_working_directory_first_as_before(tmp_path, monkeypatch):
    (tmp_path / "CoheteGUI.STL").write_bytes(b"solid x\nendsolid x\n")
    monkeypatch.chdir(tmp_path)
    assert Path(viewer.default_stl_path()).resolve() == (tmp_path / "CoheteGUI.STL").resolve()


def test_frozen_viewer_uses_its_bundled_model(tmp_path, monkeypatch):
    bundle = tmp_path / "_internal"
    bundle.mkdir()
    (bundle / "CoheteGUI.STL").write_bytes(b"solid x\nendsolid x\n")
    monkeypatch.chdir(tmp_path)
    monkeypatch.setattr(sys, "_MEIPASS", str(bundle), raising=False)
    assert Path(viewer.default_stl_path()) == bundle / "CoheteGUI.STL"


def test_missing_model_is_none(tmp_path, monkeypatch):
    monkeypatch.chdir(tmp_path)
    monkeypatch.delattr(sys, "_MEIPASS", raising=False)
    assert viewer.default_stl_path("no-existe.STL") is None
