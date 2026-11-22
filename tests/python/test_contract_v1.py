"""Contrato de telemetría v1, lado Python (Etapa 2, COM-03 y COD-04).

Los mensajes de tests/fixtures/contract_v1/messages.jsonl los genera el código
C++ (core/telemetry/TelemetryV1.cpp; tst_telemetry_v1 comprueba que siguen
siendo los mismos). Aquí se validan contra el esquema publicado
(docs/05-Communication/schemas/telemetry-v1.schema.json) y con el consumidor de
referencia (tools/telemetry_subscriber.py::parse_v1). El validador es mínimo, de
la biblioteca estándar, y cubre lo que usa el esquema.
"""
import copy
import importlib.util
import json
import re

import pytest

from conftest import REPO

SCHEMA = REPO / "docs" / "05-Communication" / "schemas" / "telemetry-v1.schema.json"
MESSAGES = REPO / "tests" / "fixtures" / "contract_v1" / "messages.jsonl"
SUBSCRIBER = REPO / "tools" / "telemetry_subscriber.py"


def _schema():
    return json.loads(SCHEMA.read_text(encoding="utf-8"))


def _messages():
    return [json.loads(line) for line in MESSAGES.read_text(encoding="utf-8").splitlines() if line.strip()]


def _is_type(value, kind):
    return {
        "object": isinstance(value, dict),
        "array": isinstance(value, list),
        "string": isinstance(value, str),
        "null": value is None,
        "boolean": isinstance(value, bool),
        "integer": isinstance(value, int) and not isinstance(value, bool),
        "number": isinstance(value, (int, float)) and not isinstance(value, bool),
    }[kind]


def _errors(schema, value, root, path="$"):
    if "$ref" in schema:
        name = schema["$ref"].split("/")[-1]
        return _errors(root["$defs"][name], value, root, path)
    if "oneOf" in schema:
        matches = [s for s in schema["oneOf"] if not _errors(s, value, root, path)]
        return [] if len(matches) == 1 else [f"{path}: cumple {len(matches)} alternativas de oneOf"]
    errors = []
    kinds = schema.get("type")
    if kinds is not None:
        kinds = kinds if isinstance(kinds, list) else [kinds]
        if not any(_is_type(value, k) for k in kinds):
            return [f"{path}: tipo {kinds}"]
    if "const" in schema and value != schema["const"]:
        errors.append(f"{path}: debe valer {schema['const']!r}")
    if "enum" in schema and value not in schema["enum"]:
        errors.append(f"{path}: {value!r} no está en {schema['enum']}")
    if "pattern" in schema and isinstance(value, str) and not re.match(schema["pattern"], value):
        errors.append(f"{path}: {value!r} no cumple el patrón")
    if "minimum" in schema and _is_type(value, "number") and value < schema["minimum"]:
        errors.append(f"{path}: menor que {schema['minimum']}")
    if isinstance(value, dict):
        for key in schema.get("required", []):
            if key not in value:
                errors.append(f"{path}.{key}: falta")
        for key, sub in schema.get("properties", {}).items():
            if key in value:
                errors += _errors(sub, value[key], root, f"{path}.{key}")
    if isinstance(value, list):
        if len(value) < schema.get("minItems", 0) or len(value) > schema.get("maxItems", len(value)):
            errors.append(f"{path}: {len(value)} elementos")
        for i, item in enumerate(value):
            if "items" in schema:
                errors += _errors(schema["items"], item, root, f"{path}[{i}]")
    return errors


@pytest.fixture(scope="module")
def parse_v1():
    spec = importlib.util.spec_from_file_location("buho_telemetry_subscriber", SUBSCRIBER)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.parse_v1


def test_reference_messages_cover_every_type():
    assert {m["type"] for m in _messages()} == {"hello", "session_started", "telemetry", "heartbeat"}


@pytest.mark.parametrize("index", range(8))
def test_messages_generated_by_cpp_satisfy_the_schema(index):
    message = _messages()[index]
    assert _errors(_schema(), message, _schema()) == []


@pytest.mark.parametrize("mutate", [
    lambda m: m.update(v=2),
    lambda m: m.pop("seq"),
    lambda m: m["quality"].update(lat="mal"),
    lambda m: m["fields"].update(lat="4.62"),
    lambda m: m["fields"].update(servo=[45, 45, 45]),
    lambda m: m.update(t_rx_utc="2026-11-18 11:06:40"),
    lambda m: m.update(mode="simulated"),
])
def test_the_schema_rejects_broken_telemetry(mutate):
    telemetry = next(m for m in _messages() if m["type"] == "telemetry")
    broken = copy.deepcopy(telemetry)
    mutate(broken)
    assert _errors(_schema(), broken, _schema()) != []


def test_missing_and_invalid_values_are_null_with_their_quality():
    degraded = [m for m in _messages() if m["type"] == "telemetry"][1]
    assert degraded["fields"]["lat"] is None and degraded["quality"]["lat"] == "out_of_range"
    assert degraded["fields"]["press_hpa"] is None and degraded["quality"]["press_hpa"] == "missing"
    assert degraded["quality"]["yaw"] == "suspect" and degraded["fields"]["yaw"] == 10
    assert degraded["t_gps"] is None


def test_reference_consumer_accepts_the_contract(parse_v1):
    for line in MESSAGES.read_text(encoding="utf-8").splitlines():
        assert parse_v1(line)["v"] == 1


@pytest.mark.parametrize("line", [
    "4.62834567,-74.06412345,2001-02-03",                 # el CSV del puerto 5000 no es v1
    '{"v": 2, "type": "telemetry"}',
    '{"v": 1, "type": "otro"}',
    '{"v": 1, "type": "telemetry", "seq": 1, "fields": {}, "quality": {}}',
    "[1, 2]",
])
def test_reference_consumer_rejects_other_messages(parse_v1, line):
    with pytest.raises(ValueError):
        parse_v1(line)
