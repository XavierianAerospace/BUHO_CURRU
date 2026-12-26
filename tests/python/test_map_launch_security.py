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


def test_existing_listener_is_not_reused(tmp_path, monkeypatch):
    monkeypatch.setattr(main, "is_port_open", lambda *_: True)
    with pytest.raises(RuntimeError, match="puerto de TileServer-GL está ocupado"):
        main.run_tileserver(tmp_path, tmp_path / "mapa.mbtiles")


@pytest.mark.parametrize("tiles_start", [True, False])
def test_vector_map_binds_http_only_after_tiles_are_ready(tiles_start, tmp_path, monkeypatch):
    from types import SimpleNamespace
    from backend import server

    events = []
    tiles = object()
    monkeypatch.setattr(main, "parse_args", lambda: SimpleNamespace(headless=True))
    monkeypatch.setattr(main, "resolve_mbtiles_path", lambda *_: tmp_path / "mapa.mbtiles")
    monkeypatch.setattr(server, "create_app", lambda *_: SimpleNamespace(config={"MAP_USES_TILESERVER": True}))

    def start_tiles(*_):
        events.append("tiles")
        if not tiles_start:
            raise TimeoutError("TileServer no responde")
        return tiles

    def bind_http(_):
        events.append("http")
        raise OSError("Puerto HTTP ocupado")

    monkeypatch.setattr(main, "run_tileserver", start_tiles)
    monkeypatch.setattr(main, "create_map_server", bind_http)
    monkeypatch.setattr(main, "stop_background_process", lambda process, _: events.append(process))

    with pytest.raises(SystemExit, match="1"):
        main.main()
    assert events == (["tiles", "http", tiles] if tiles_start else ["tiles", None])


@pytest.mark.parametrize("announced_port", [9052, 9053])
def test_health_is_read_only_after_child_announces_its_port(announced_port, tmp_path, monkeypatch):
    from types import SimpleNamespace

    log = tmp_path / "child.log"
    log.write_text(f"Listening at http://127.0.0.1:{announced_port}/\n", encoding="utf-8")
    child = SimpleNamespace(poll=lambda: None)
    requested = []
    connection = SimpleNamespace(request=lambda *args: requested.append(args),
                                 getresponse=lambda: SimpleNamespace(status=200),
                                 close=lambda: None)
    monkeypatch.setattr(main, "HTTPConnection", lambda *args, **kwargs: connection)
    monkeypatch.setattr(main, "TILESERVER_PORT", 9052)
    monkeypatch.setattr(main, "TILESERVER_STARTUP_TIMEOUT_SECONDS", 0.02)
    monkeypatch.setattr(main, "time", SimpleNamespace(monotonic=main.time.monotonic, sleep=lambda _: None))
    if announced_port == 9052:
        main.wait_for_tileserver(child, log)
        assert requested == [("GET", "/health")]
    else:
        with pytest.raises(TimeoutError):
            main.wait_for_tileserver(child, log)
        assert not requested
