"""Herramientas de empaquetado (Etapa 6): bloqueo con hashes y SBOM."""
import hashlib
import importlib.util
import json
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]


def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


lock = load("lock_requirements")
sbom = load("make_sbom")


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def test_lock_lists_every_download_with_its_hash(tmp_path):
    wheels = tmp_path / "w"
    wheels.mkdir()
    files = {
        "Flask-3.1.3-py3-none-any.whl": b"flask",
        "MarkupSafe-3.0.4-cp313-cp313-win_amd64.whl": b"ms",
        "proxy_tools-0.1.0.tar.gz": b"sdist",
    }
    for name, data in files.items():
        (wheels / name).write_bytes(data)
    out = tmp_path / "req.lock.txt"
    assert lock.main([str(wheels), "--source", "req.txt", "--out", str(out)]) == 0
    lines = [l for l in out.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")]
    assert lines == [
        f"flask==3.1.3 --hash=sha256:{sha(b'flask')}",
        f"markupsafe==3.0.4 --hash=sha256:{sha(b'ms')}",
        f"proxy-tools==0.1.0 --hash=sha256:{sha(b'sdist')}",
    ]


def test_lock_rejects_two_versions_and_unknown_files(tmp_path):
    wheels = tmp_path / "w"
    wheels.mkdir()
    (wheels / "a-1.0-py3-none-any.whl").write_bytes(b"1")
    (wheels / "a-2.0-py3-none-any.whl").write_bytes(b"2")
    with pytest.raises(SystemExit, match="Dos versiones"):
        lock.main([str(wheels), "--source", "x", "--out", str(tmp_path / "o")])
    (wheels / "a-2.0-py3-none-any.whl").unlink()
    (wheels / "notas.txt").write_bytes(b"?")
    with pytest.raises(SystemExit, match="no reconocido"):
        lock.main([str(wheels), "--source", "x", "--out", str(tmp_path / "o")])


@pytest.fixture
def staged(tmp_path):
    root = tmp_path / "stage"
    (root / "platforms").mkdir(parents=True)
    (root / "XAE_003_Telemetry.exe").write_bytes(b"exe")
    (root / "Qt6Core.dll").write_bytes(b"core")
    (root / "Qt6Charts.dll").write_bytes(b"charts")
    (root / "libwinpthread-1.dll").write_bytes(b"wp")
    (root / "platforms" / "qwindows.dll").write_bytes(b"qw")
    viewer = root / "viewers" / "XAE_003_Visor"
    viewer.mkdir(parents=True)
    (viewer / "XAE_003_Visor.exe").write_bytes(b"v")
    lockfile = tmp_path / "lock.txt"
    lockfile.write_text("# c\nnumpy==2.4.6 --hash=sha256:" + "a" * 64 + "\n", encoding="utf-8")
    return root, lockfile


def run_sbom(root, lockfile, out, monkeypatch, epoch=None):
    if epoch is None:
        monkeypatch.delenv("SOURCE_DATE_EPOCH", raising=False)
    else:
        monkeypatch.setenv("SOURCE_DATE_EPOCH", epoch)
    args = ["--root", str(root), "--version", "2.0.0", "--commit", "abc123", "--qt-version", "6.7.3",
            "--python-lock", str(lockfile), "--out", str(out)]
    assert sbom.main(args) == 0
    return json.loads(out.read_text(encoding="utf-8"))


def test_sbom_inventories_components_licenses_and_files(staged, tmp_path, monkeypatch):
    root, lockfile = staged
    out = root / "licenses" / "sbom.cdx.json"
    bom = run_sbom(root, lockfile, out, monkeypatch)
    assert bom["bomFormat"] == "CycloneDX" and bom["specVersion"] == "1.5"
    app = bom["metadata"]["component"]
    assert app["version"] == "2.0.0"
    assert app["licenses"] == [{"expression": "GPL-3.0-or-later"}]   # ADR-0010
    assert "Semillero XavierianAerospace" in app["copyright"]
    assert {"name": "buho:git-commit", "value": "abc123"} in app["properties"]
    assert "timestamp" not in bom["metadata"]   # sin SOURCE_DATE_EPOCH: reproducible
    comps = {c["name"]: c for c in bom["components"]}
    assert comps["qt6-core"]["licenses"][0]["expression"].startswith("LGPL-3.0-only")
    assert comps["qt6-charts"]["licenses"][0]["expression"].startswith("GPL-3.0-only")   # no LGPL
    assert comps["winpthreads:libwinpthread-1.dll"]["licenses"][0]["license"]["id"] == "MIT"
    assert comps["numpy"]["purl"] == "pkg:pypi/numpy@2.4.6"
    assert comps["XAE_003_Telemetry.exe"]["hashes"][0]["content"] == sha(b"exe")
    assert comps["platforms/qwindows.dll"]["hashes"][0]["content"] == sha(b"qw")
    assert "licenses/sbom.cdx.json" not in comps   # no se incluye a sí mismo
    assert "cesium" not in comps                   # este árbol de prueba no lleva el mapa


def test_executables_and_installer_use_the_xae_icon():
    """Sin icono propio, el .exe, sus accesos directos y el instalador salían con el genérico de Windows."""
    ico = (ROOT / "assets" / "logo_xae.ico").read_bytes()
    assert ico[:4] == b"\x00\x00\x01\x00"
    sizes = {ico[6 + 16 * i] or 256 for i in range(ico[4])}
    assert {16, 32, 48, 256} <= sizes
    for path in ("packaging/windows/app_version.rc.in", "packaging/windows/XAE_003_Visor_onedir.spec",
                 "cmake/BuhoPackaging.cmake"):
        assert "logo_xae.ico" in (ROOT / path).read_text(encoding="utf-8"), path


def test_sbom_and_notices_cover_cesium(staged, tmp_path, monkeypatch):
    """El paquete lleva CesiumJS desde que incluye PyWindow: licencia y versión a la vista."""
    root, lockfile = staged
    source = ROOT / "Source_Files" / "PyWindow" / "cesium_app" / "static" / "Cesium"
    target = root / "PyWindow" / "cesium_app" / "static" / "Cesium"
    target.mkdir(parents=True)
    (target / "Cesium.js").write_bytes((source / "Cesium.js").read_bytes()[:4000])
    bom = run_sbom(root, lockfile, tmp_path / "s.json", monkeypatch)
    cesium = next(c for c in bom["components"] if c["name"] == "cesium")
    assert cesium["version"] == "1.141.0" and cesium["licenses"] == [{"license": {"id": "Apache-2.0"}}]
    assert "Apache License" in (source / "LICENSE-Apache-2.0.txt").read_text(encoding="utf-8")
    assert "1.141.0" in (source / "MANIFIESTO.md").read_text(encoding="utf-8")
    notices = (ROOT / "THIRD_PARTY_NOTICES.md").read_text(encoding="utf-8")
    included, excluded = notices.split("## 4. Lo que el paquete NO incluye")
    assert "CesiumJS" in included and "CesiumJS" not in excluded
    # DEP-04: un solo bundle.
    assert not (source / "index.js").exists() and not (source / "index.cjs").exists()


def test_sbom_is_deterministic_and_dated_by_source_date_epoch(staged, tmp_path, monkeypatch):
    root, lockfile = staged
    a = tmp_path / "a.json"
    b = tmp_path / "b.json"
    run_sbom(root, lockfile, a, monkeypatch)
    run_sbom(root, lockfile, b, monkeypatch)
    assert a.read_bytes() == b.read_bytes()
    dated = run_sbom(root, lockfile, tmp_path / "c.json", monkeypatch, epoch="1764633600")
    assert dated["metadata"]["timestamp"] == "2025-12-02T00:00:00Z"


def test_sbom_without_viewer_ignores_the_lock(staged, tmp_path, monkeypatch):
    root, lockfile = staged
    import shutil
    shutil.rmtree(root / "viewers")
    bom = run_sbom(root, lockfile, tmp_path / "s.json", monkeypatch)
    assert "numpy" not in {c["name"] for c in bom["components"]}


def test_package_preset_is_reproducible_and_without_source_paths():
    presets = json.loads((ROOT / "CMakePresets.json").read_text(encoding="utf-8"))
    pkg = next(p for p in presets["configurePresets"] if p["name"] == "win-package")
    assert pkg["cacheVariables"]["BUHO_EMBED_SOURCE_DIR"] == "OFF"
    assert pkg["cacheVariables"]["BUHO_REPRODUCIBLE"] == "ON"
    assert pkg["cacheVariables"]["BUHO_BUILD_TESTS"] == "OFF"
    assert pkg["cacheVariables"]["BUHO_VIDEO_BACKEND"] == "CLI"   # el modo de video probado (BLD-02)
    names = {p["name"] for p in presets["packagePresets"]}
    assert {"win-package", "ci-package"} <= names


def test_sandbox_verify_never_reads_a_failure_as_success():
    """R-167: el resultado del Sandbox solo es correcto con código 0 y la línea final."""
    text = (ROOT / "tools" / "sandbox_verify.ps1").read_text(encoding="utf-8-sig")
    assert "wsb.Source exec" in text and "-r System" in text      # sin depender de una sesión de usuario
    assert "wsb.Source stop" in text                              # el Sandbox se cierra siempre (finally)
    assert "$c = 1" in text and "catch" in text                   # una excepción cuenta como fallo
    assert "RESULTADO: correcto" in text
    assert "<Networking>Disable</Networking>" in text


def test_verify_install_survives_an_account_without_start_menu():
    """SYSTEM sin sesión no tiene carpeta de menú Inicio: se anota, no aborta (R-167)."""
    text = (ROOT / "packaging" / "windows" / "verify_install.ps1").read_text(encoding="utf-8-sig")
    assert 'if ($programs)' in text
    assert 'Join-Path ([Environment]::GetFolderPath("Programs"))' not in text


def test_ui_check_presses_the_real_controls():
    """verify_ui.ps1 (R-171) usa los textos reales de la ventana de inicio y los títulos reales."""
    ui = (ROOT / "packaging" / "windows" / "verify_ui.ps1").read_text(encoding="utf-8-sig")
    inicio = (ROOT / "Source_Files" / "InicioWindow.cpp").read_text(encoding="utf-8")
    for name in ("Gráficas principales 2D (Operación)", "Iniciar adquisición"):
        assert f'"{name}"' in ui and f'"{name}"' in inicio, name
    assert '"XAE_003_Telemetry - Gráficas 2D"' in (ROOT / "Source_Files" / "widget.cpp").read_text(encoding="utf-8")
    assert "XAE_003_Telemetry · %1" in (ROOT / "Source_Files" / "MainShell.cpp").read_text(encoding="utf-8")
    assert '-match "Gráficas 2D"' in ui and '-match "Operación"' in ui
    assert "RESULTADO: correcto" in ui and "exit $(if ($ok)" in ui
    assert "Failed to load opengl32sw" in ui            # el visor en blanco cuenta como fallo


def test_sandbox_ui_mode_checks_smart_app_control_first():
    text = (ROOT / "tools" / "sandbox_verify.ps1").read_text(encoding="utf-8-sig")
    assert "<vGPU>Disable</vGPU>" in text               # con vGPU la sesión no llega a iniciarse
    assert "-r ExistingLogin" in text and "verify_ui.ps1" in text
    assert "sac_check.ps1" in text and "BLOQUEADO" in text


def test_upgrade_removes_what_the_previous_version_left():
    """R-176: actualizar desde 0.6.0 dejaba GUI_FRECCIA.exe y un acceso que lo abría."""
    cmake = (ROOT / "cmake" / "BuhoPackaging.cmake").read_text(encoding="utf-8")
    assert "packaging/windows/upgrade.iss" in cmake and "CPACK_INNOSETUP_EXTRA_SCRIPTS" in cmake
    iss = (ROOT / "packaging" / "windows" / "upgrade.iss").read_text(encoding="utf-8")
    assert "[InstallDelete]" in iss
    for target in (r'"{app}\GUI_FRECCIA.exe"', r'"{group}\BUHO_CURRU.lnk"', r'"{app}\viewers\FRECCIA_XAE"'):
        assert target in iss, target
    assert "{localappdata}" not in iss and "{userappdata}" not in iss   # nunca los datos del usuario


def test_package_includes_the_map_server():
    """El paquete lleva el servidor del mapa 3D (antes faltaba y el visor decía
    «No se encontró el mapa offline (PyWindow/main.py)»), sin cachés ni registros."""
    cmake = (ROOT / "cmake" / "BuhoPackaging.cmake").read_text(encoding="utf-8")
    assert 'Source_Files/PyWindow/" DESTINATION PyWindow' in cmake
    for excluded in ('"__pycache__" EXCLUDE', '"*.log" EXCLUDE', '"maps" EXCLUDE'):
        assert excluded in cmake
    # La aplicación lo busca justo ahí: <carpeta del ejecutable>/PyWindow/main.py.
    assert 'filePath("PyWindow/main.py")' in (ROOT / "Source_Files" / "ExternalViewers.cpp").read_text(encoding="utf-8")
