"""ADR-0010 / SEG-02: licencia del proyecto GPL-3.0-or-later.

Comprueba que el texto de la licencia está en la raíz, que el paquete lo instala
y lo muestra en el instalador, y que la versión y el nombre del ejecutable son
los decididos (2.0.0, BUHO_CURRU_XAE_003). No sustituye la validación jurídica.
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def test_license_is_the_gplv3_text():
    text = (ROOT / "LICENSE").read_text(encoding="utf-8")
    assert text.lstrip().startswith("GNU GENERAL PUBLIC LICENSE")
    assert "Version 3, 29 June 2007" in text
    assert "END OF TERMS AND CONDITIONS" in text


def test_package_installs_and_shows_the_license():
    cmake = (ROOT / "cmake" / "BuhoPackaging.cmake").read_text(encoding="utf-8")
    assert 'install(FILES "${CMAKE_SOURCE_DIR}/LICENSE" DESTINATION . RENAME LICENSE.txt)' in cmake
    assert "CPACK_RESOURCE_FILE_LICENSE" in cmake
    assert not re.search(r"^set\(CPACK_INNOSETUP_IGNORE_LICENSE_PAGE ON\)", cmake, re.M)


def test_version_and_executable_name():
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    assert re.search(r"^project\(BUHO_CURRU VERSION 2\.0\.0 ", cmake, re.M)
    assert "qt_add_executable(BUHO_CURRU_XAE_003 " in cmake


def test_readme_states_the_license():
    readme = (ROOT / "README.md").read_text(encoding="utf-8")
    assert "GPL-3.0-or-later" in readme
    assert "Semillero XavierianAerospace" in readme


def test_packaging_script_uses_the_package_name():
    # package_windows.ps1 busca los paquetes por su nombre: si no coincide con
    # CPACK_PACKAGE_FILE_NAME, falla al final de una compilación entera.
    cmake = (ROOT / "cmake" / "BuhoPackaging.cmake").read_text(encoding="utf-8")
    ps1 = (ROOT / "tools" / "package_windows.ps1").read_text(encoding="utf-8-sig")
    base = re.search(r'^\$packageBase = "([^"]+)"', ps1, re.M).group(1)
    assert f'set(CPACK_PACKAGE_FILE_NAME "{base}-${{PROJECT_VERSION}}-win64")' in cmake
    assert "BUHO_CURRU-" not in ps1


def test_signing_is_optional_and_never_takes_the_password_as_a_parameter():
    ps1 = (ROOT / "tools" / "package_windows.ps1").read_text(encoding="utf-8-sig")
    assert "$sign = [bool]($SignThumbprint -or $SignPfx)" in ps1
    assert "$env:BUHO_SIGN_PFX_PASSWORD" in ps1
    params = ps1[ps1.index("param("):ps1.index("\n)", ps1.index("param("))]
    assert "Password" not in params
