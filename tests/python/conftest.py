"""Utilidades comunes de las pruebas de caracterización Python (Etapa 0).

Las pruebas ejecutan el código REAL del repositorio. Cuando un módulo no se
puede importar sin efectos laterales (p. ej. Source_Py/client_viewer.py importa
PyQt6/WebEngine y crea ventanas), se extrae la función concreta con `ast` y se
ejecuta en un espacio de nombres controlado: el código probado es el del
archivo, no una copia.
"""
import ast
import importlib.util
import socket
import sys
from pathlib import Path

import pytest

sys.dont_write_bytecode = True  # no generar __pycache__ junto al código de producción

REPO = Path(__file__).resolve().parents[2]
FIXTURES = REPO / "tests" / "fixtures"
sys.path.insert(0, str(REPO / "Source_Files" / "PyWindow"))
sys.path.insert(0, str(REPO / "Source_Py"))

# Trama de telemetría de referencia (17 campos, el formato que publica DataTopic).
TELEMETRY_LINE = (
    "4.62834567,-74.06412345,2026-11-20,15:00:00.000,1.00,9,0.90,1.50,-2.25,10.00,"
    "45.00,45.00,45.00,45.00,123.45,752.00,18.00\n"
)


def load_functions(source_path: Path, names, namespace: dict):
    """Compila solo las funciones `names` de `source_path` dentro de `namespace`."""
    tree = ast.parse(source_path.read_text(encoding="utf-8"), filename=str(source_path))
    body = []
    for name in names:
        matches = [n for n in ast.walk(tree) if isinstance(n, ast.FunctionDef) and n.name == name]
        assert len(matches) == 1, f"se esperaba una única función {name} en {source_path}"
        body.append(matches[0])
    module = ast.Module(body=body, type_ignores=[])
    exec(compile(module, str(source_path), "exec"), namespace)  # noqa: S102 - código del propio repo
    return [namespace[n] for n in names]


def load_function(source_path: Path, name: str, namespace: dict):
    """Compila solo la función `name` de `source_path` dentro de `namespace`."""
    return load_functions(source_path, [name], namespace)[0]


def import_from_path(module_name: str, path: Path):
    spec = importlib.util.spec_from_file_location(module_name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class Recorder:
    """Sustituto de pyqtSignal: registra cada emit()."""

    def __init__(self):
        self.calls = []

    def emit(self, *args):
        self.calls.append(args)


@pytest.fixture
def loopback_server():
    """Servidor TCP en 127.0.0.1 con puerto asignado por el SO (nunca 0.0.0.0)."""
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.bind(("127.0.0.1", 0))
    srv.listen(4)
    srv.settimeout(10)
    yield srv
    srv.close()
