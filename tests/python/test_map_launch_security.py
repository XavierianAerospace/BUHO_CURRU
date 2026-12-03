"""SEG-06 (Etapa 7): el mapa offline no ejecuta lo primero que encuentre en el PATH.

Código bajo prueba: Source_Files/PyWindow/main.py::resolve_tileserver_command,
con carpetas de npm y del PATH simuladas en un directorio temporal.
"""
import pytest

from conftest import REPO, import_from_path

main = import_from_path("pywindow_main_seg06", REPO / "Source_Files" / "PyWindow" / "main.py")


@pytest.fixture
def dirs(tmp_path, monkeypatch):
    appdata = tmp_path / "appdata"
    npm = appdata / "npm"
    on_path = tmp_path / "bin"
    npm.mkdir(parents=True)
    on_path.mkdir()
    monkeypatch.setenv("APPDATA", str(appdata))
    monkeypatch.delenv("TILESERVER_GL_BIN", raising=False)
    monkeypatch.setenv("PATH", str(on_path))
    monkeypatch.setenv("PATHEXT", ".COM;.EXE;.BAT;.CMD;.PS1")
    return npm, on_path


def touch(path):
    path.write_text("@echo off\n", encoding="utf-8")
    return path


def test_configured_binary_wins(dirs, monkeypatch, tmp_path):
    npm, on_path = dirs
    touch(npm / "tileserver-gl.cmd")
    exact = touch(tmp_path / "mi-tileserver.cmd")
    monkeypatch.setenv("TILESERVER_GL_BIN", str(exact))
    assert main.resolve_tileserver_command() == [str(exact)]


def test_user_npm_folder_before_path(dirs):
    npm, on_path = dirs
    touch(on_path / "tileserver-gl.cmd")
    installed = touch(npm / "tileserver-gl.cmd")
    assert main.resolve_tileserver_command() == [str(installed)]


def test_ps1_on_path_is_never_run_with_bypass(dirs, monkeypatch):
    npm, on_path = dirs
    touch(on_path / "tileserver-gl.ps1")   # un script cualquiera en el PATH
    # Con PowerShell disponible: si el código aceptara el .ps1, lo ejecutaría.
    real_which = main.shutil.which
    monkeypatch.setattr(main.shutil, "which",
                        lambda name: r"C:\Windows\powershell.exe" if name in ("powershell.exe", "pwsh.exe") else real_which(name))
    with pytest.raises(FileNotFoundError):
        main.resolve_tileserver_command()


def test_ps1_from_npm_folder_runs_without_profile(dirs, monkeypatch):
    npm, on_path = dirs
    script = touch(npm / "tileserver-gl.ps1")
    monkeypatch.setattr(main.shutil, "which", lambda name: r"C:\Windows\powershell.exe" if name == "powershell.exe" else None)
    command = main.resolve_tileserver_command()
    assert command[-1] == str(script)
    assert "-NoProfile" in command and "Bypass" in command


def test_npx_never_downloads(dirs):
    npm, on_path = dirs
    npx = touch(npm / "npx.cmd")
    assert main.resolve_tileserver_command() == [str(npx), "--no", "tileserver-gl"]
