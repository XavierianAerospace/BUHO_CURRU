"""Configuración compartida entre la aplicación C++ y los visores Python.

Etapa 2 (ADR-0008, COM-09): antes el puerto de la telemetría se configuraba por
variables distintas en cada programa (BUHO_TOPIC_PORT en la app y en el visor
heredado, FRECCIA_TCP_PORT en el mapa offline) y un cambio podía dejarlos
desalineados. Ahora los tres leen topic.port del mismo archivo de configuración
del usuario (BUHO_CONFIG o %APPDATA%/BUHO_CURRU/config.json).

  - config/defaults.json cumple config/config.schema.json (validador mínimo con
    la biblioteca estándar: tipos, claves obligatorias y desconocidas, límites,
    tamaño de listas);
  - _topic_port() de ambos visores: variable de entorno > archivo compartido >
    valor por defecto de defaults.json; un archivo inválido se ignora.

El visor heredado importa PyQt6/WebEngine: su función se extrae con ast. El mapa
offline se importa (a nivel de módulo solo usa la biblioteca estándar).
"""
import copy
import json
import os
import sys
from pathlib import Path

import pytest

from conftest import REPO, import_from_path, load_function

SCHEMA = REPO / "config" / "config.schema.json"
DEFAULTS = REPO / "config" / "defaults.json"
LEGACY_VIEWER = REPO / "Source_Py" / "client_viewer.py"
OFFLINE_MAP = REPO / "Source_Files" / "PyWindow" / "main.py"

PORT_VARIABLES = ("BUHO_TOPIC_PORT", "FRECCIA_TCP_PORT")


def _resolve(schema):
    """Resuelve una referencia interna (#/$defs/...); las claves junto a $ref se conservan."""
    ref = schema.get("$ref")
    if not ref:
        return schema
    target = dict(_schema()["$defs"][ref.split("/")[-1]])
    target.update({k: v for k, v in schema.items() if k != "$ref"})
    return target


def _validate(schema, value, path, errors):
    schema = _resolve(schema)
    kind = schema.get("type")
    if kind == "integer":
        ok = isinstance(value, int) and not isinstance(value, bool)
    elif kind == "number":
        ok = isinstance(value, (int, float)) and not isinstance(value, bool)
    elif kind == "boolean":
        ok = isinstance(value, bool)
    else:
        ok = isinstance(value, {"object": dict, "array": list, "string": str}[kind])
    if not ok:
        errors.append(f"{path}: debe ser {kind}")
        return
    if "const" in schema and value != schema["const"]:
        errors.append(f"{path}: debe valer {schema['const']}")
    if "minimum" in schema and value < schema["minimum"]:
        errors.append(f"{path}: menor que {schema['minimum']}")
    if "maximum" in schema and value > schema["maximum"]:
        errors.append(f"{path}: mayor que {schema['maximum']}")
    if kind == "object":
        properties = schema.get("properties", {})
        for key in schema.get("required", []):
            if key not in value:
                errors.append(f"{path}.{key}: falta")
        for key, item in value.items():
            if key in properties:
                _validate(properties[key], item, f"{path}.{key}", errors)
            elif schema.get("additionalProperties") is False:
                errors.append(f"{path}.{key}: no está en el esquema")
    if kind == "array":
        if len(value) < schema.get("minItems", 0) or len(value) > schema.get("maxItems", len(value)):
            errors.append(f"{path}: tamaño {len(value)} fuera de [{schema.get('minItems')}, {schema.get('maxItems')}]")
        for i, item in enumerate(value):
            _validate(schema.get("items", {}), item, f"{path}[{i}]", errors)
        if schema.get("x-ascending") and len(value) == 2 and not value[0] < value[1]:
            errors.append(f"{path}: debe ser [mín, máx] con mín < máx")


def _schema():
    return json.loads(SCHEMA.read_text(encoding="utf-8"))


def _defaults():
    return json.loads(DEFAULTS.read_text(encoding="utf-8"))


def test_defaults_satisfy_the_schema():
    errors = []
    _validate(_schema(), _defaults(), "$", errors)
    assert errors == []


def test_the_validator_detects_violations():
    bad = copy.deepcopy(_defaults())
    bad["topic"]["port"] = 70000
    bad["extra"] = 1
    del bad["serial"]["baud"]
    bad["video"]["ports"] = [5600, 5601]
    bad["alerts"]["pressure"]["warn"] = [900, 800]
    errors = []
    _validate(_schema(), bad, "$", errors)
    assert len(errors) == 5, errors


@pytest.fixture(params=["visor heredado", "mapa offline"])
def topic_port(request):
    if request.param == "visor heredado":
        namespace = {"os": os, "sys": sys, "json": json, "Path": Path}
        return load_function(LEGACY_VIEWER, "_topic_port", namespace)
    return import_from_path("buho_pywindow_main_config", OFFLINE_MAP)._topic_port


@pytest.fixture
def clean_environment(monkeypatch, tmp_path):
    for variable in PORT_VARIABLES:
        monkeypatch.delenv(variable, raising=False)
    config = tmp_path / "config.json"
    monkeypatch.setenv("BUHO_CONFIG", str(config))
    return config


def test_without_configuration_the_default_matches_defaults_json(topic_port, clean_environment):
    assert not clean_environment.exists()
    assert topic_port() == _defaults()["topic"]["port"]


def test_viewers_read_the_file_shared_with_the_app(topic_port, clean_environment, monkeypatch):
    clean_environment.write_text(json.dumps({"version": 1, "topic": {"port": 5099}}), encoding="utf-8")
    assert topic_port() == 5099
    monkeypatch.setenv("BUHO_TOPIC_PORT", "5100")   # la app lo fija al lanzarlos
    assert topic_port() == 5100


@pytest.mark.parametrize("content", [
    "{ roto",
    json.dumps({"version": 2, "topic": {"port": 5099}}),
    json.dumps({"version": 1, "topic": {"port": "5099"}}),
    json.dumps({"version": 1, "topic": {"port": 0}}),
    json.dumps({"version": 1, "topic": {"port": True}}),
    json.dumps([1, 2]),
])
def test_invalid_shared_files_are_ignored(topic_port, clean_environment, content):
    clean_environment.write_text(content, encoding="utf-8")
    assert topic_port() == 5000


def test_invalid_environment_values_are_ignored(topic_port, clean_environment, monkeypatch):
    monkeypatch.setenv("BUHO_TOPIC_PORT", "cinco mil")
    clean_environment.write_text(json.dumps({"version": 1, "topic": {"port": 5099}}), encoding="utf-8")
    assert topic_port() == 5099
