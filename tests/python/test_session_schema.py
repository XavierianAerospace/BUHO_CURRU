"""Esquemas de los archivos de sesión (Etapa 3, DAT-14, DAT-18).

  - Las sesiones de referencia (tests/fixtures/session_v1: en vivo, reprocesada y
    convertida) las escribe el código C++ real en tst_session_tools, que falla si
    el código deja de producirlas. Aquí se validan contra los esquemas publicados
    en docs/04-Data/schemas con tools/validate_session.py (solo biblioteca estándar).
  - El validador detecta cada tipo de error (una mutación por caso).
  - Las reglas del manifiesto cumplen la sección quality de config/config.schema.json
    y su SHA-256 se reproduce en Python.
"""
import copy
import csv
import json
import os
import shutil
import subprocess
import sys

import pytest

from conftest import REPO, import_from_path

VALIDATOR = REPO / "tools" / "validate_session.py"
FIXTURES = REPO / "tests" / "fixtures" / "session_v1"
SCHEMAS = REPO / "docs" / "04-Data" / "schemas"


@pytest.fixture(scope="module")
def vs():
    return import_from_path("buho_validate_session", VALIDATOR)


def _read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def _write_json(path, value):
    path.write_text(json.dumps(value, ensure_ascii=False, indent=4), encoding="utf-8")


def _rows(path):
    with path.open(encoding="utf-8", newline="") as f:
        return list(csv.reader(f))


def _write_rows(path, rows):
    with path.open("w", encoding="utf-8", newline="") as f:
        csv.writer(f, lineterminator="\n").writerows(rows)


@pytest.fixture
def live_copy(tmp_path):
    target = tmp_path / "live"
    shutil.copytree(FIXTURES / "live", target)
    return target


@pytest.mark.parametrize("name", ["live", "reprocessed", "converted", "flight"])
def test_reference_sessions_satisfy_the_schemas(vs, name):
    errors, warnings = vs.validate(FIXTURES / name)
    assert errors == []
    assert warnings == []


def test_reference_session_covers_every_status_reason_and_event(vs):
    # «flight» (tst_flight_app, BUHO_KEEP_SESSION) añade la trama ampliada, el CRC, las
    # órdenes y los eventos del modo vuelo.
    raw = [line for name in ("live", "flight")
           for line in (FIXTURES / name / "raw.log").read_text(encoding="ascii").splitlines()[1:]]
    statuses = {line.split("\t")[3] for line in raw}
    assert statuses == set(_read_json(SCHEMAS / "raw-log-v1.tableschema.json")["fields"][3]["constraints"]["enum"])
    quality = " ".join(row[-1] for row in _rows(FIXTURES / "live" / "samples.csv")[1:])
    for reason in ("out_of_range", "rate_exceeded", "spike", "no_fix"):
        assert f":{reason}" in quality
    events = [json.loads(line) for name in ("live", "flight")
              for line in (FIXTURES / name / "events.jsonl").read_text(encoding="utf-8").splitlines()]
    schema = _read_json(SCHEMAS / "session-events-v1.schema.json")
    assert {e["type"] for e in events} == {ref["$ref"].split("/")[-1] for ref in schema["oneOf"]}


def test_samples_header_is_the_schema(vs):
    schema = _read_json(SCHEMAS / "samples-v1.tableschema.json")
    header = _rows(FIXTURES / "live" / "samples.csv")[0]
    assert header == [f["name"] for f in schema["fields"]]


def test_flag_columns_use_the_field_names_of_samples_csv():
    schema = _read_json(SCHEMAS / "samples-v1.tableschema.json")
    names = schema["x-fieldNames"]
    header = [f["name"] for f in schema["fields"]]
    for name in names:
        assert name in header
    for column in ("invalid", "suspect", "quality"):
        pattern = next(f for f in schema["fields"] if f["name"] == column)["constraints"]["pattern"]
        for name in names:
            assert name in pattern
    quality = next(f for f in schema["fields"] if f["name"] == "quality")["constraints"]["pattern"]
    for reason in schema["x-reasons"]:
        assert reason in quality


def test_rules_in_the_manifest_satisfy_the_config_schema(vs):
    config_schema = _read_json(REPO / "config" / "config.schema.json")
    defaults = _read_json(REPO / "config" / "defaults.json")
    for name in ("live", "reprocessed", "converted", "flight"):
        quality = _read_json(FIXTURES / name / "manifest.json")["quality"]
        assert vs.json_errors(config_schema["properties"]["quality"], quality["rules"], config_schema) == []
        assert quality["rules"] == defaults["quality"]
        assert vs.rules_sha256(quality["rules"]) == quality["sha256"]


def _mutate_samples(cell_column, value, row=1):
    def apply(folder):
        rows = _rows(folder / "samples.csv")
        rows[row][rows[0].index(cell_column)] = value
        _write_rows(folder / "samples.csv", rows)
    return apply


def _duplicate_seq(folder):
    rows = _rows(folder / "samples.csv")
    rows[2][0] = rows[1][0]
    _write_rows(folder / "samples.csv", rows)


def _raw_status(folder):
    path = folder / "raw.log"
    lines = path.read_text(encoding="ascii").split("\n")
    cols = lines[1].split("\t")
    cols[3] = "rare"
    lines[1] = "\t".join(cols)
    path.write_text("\n".join(lines), encoding="ascii")


def _raw_unescaped_byte(folder):
    path = folder / "raw.log"
    data = path.read_bytes().replace(b"\tok\t4.6", b"\tok\t\xe94.6", 1)
    path.write_bytes(data)


def _manifest(change):
    def apply(folder):
        manifest = _read_json(folder / "manifest.json")
        change(manifest)
        _write_json(folder / "manifest.json", manifest)
    return apply


def _events(change):
    def apply(folder):
        path = folder / "events.jsonl"
        events = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
        change(events)
        path.write_text("\n".join(json.dumps(e) for e in events) + "\n", encoding="utf-8")
    return apply


def _drop(key):
    return lambda d: d.pop(key)


MUTATIONS = {
    "seq repetido": _duplicate_seq,
    "número ilegible": _mutate_samples("press_hpa", "75x"),
    "entero con decimales": _mutate_samples("sats", "9.5"),
    "campo desconocido en invalid": _mutate_samples("invalid", "latitud"),
    "motivo desconocido": _mutate_samples("quality", "lat:drift"),
    "hora mal escrita": _mutate_samples("t_rx_utc", "2026-11-21 15:30:12"),
    "estado de raw.log desconocido": _raw_status,
    "byte sin escapar en raw.log": _raw_unescaped_byte,
    "manifiesto sin operador": _manifest(_drop("operator")),
    "clave de más en el manifiesto": _manifest(lambda m: m.update(extra=1)),
    "recuento de muestras": _manifest(lambda m: m["counts"].update(samples=m["counts"]["samples"] + 1)),
    "recuento por estado": _manifest(lambda m: m["counts"]["raw_status"].update(ok=1)),
    "hash de las reglas": _manifest(lambda m: m["quality"]["rules"]["spike"].update(k=5)),
    "identificador mal formado": _manifest(lambda m: m.update(session_id="sesion-1")),
    "evento desconocido": _events(lambda e: e[1].update(type="magic")),
    "evento sin su dato": _events(lambda e: e[-1].pop("reason")),
    "evento fuera de orden": _events(lambda e: e[2].update(seq=7)),
    "falta raw.log": lambda folder: (folder / "raw.log").unlink(),
}


@pytest.mark.parametrize("mutation", list(MUTATIONS))
def test_the_validator_detects(vs, live_copy, mutation):
    MUTATIONS[mutation](live_copy)
    errors, _ = vs.validate(live_copy)
    assert errors, mutation


def test_open_session_is_a_warning_not_an_error(vs, live_copy):
    _manifest(lambda m: m.update(state="open", ended_utc=None))(live_copy)
    errors, warnings = vs.validate(live_copy)
    assert errors == []
    assert any("state = open" in w for w in warnings)


def test_samples_without_quality_column_are_accepted_with_a_warning(vs, live_copy):
    rows = _rows(live_copy / "samples.csv")
    _write_rows(live_copy / "samples.csv", [r[:-1] for r in rows])
    errors, warnings = vs.validate(live_copy)
    assert errors == []
    assert any("quality" in w for w in warnings)


def test_command_line(live_copy):
    env = dict(os.environ, PYTHONIOENCODING="utf-8")
    ok = subprocess.run([sys.executable, str(VALIDATOR), str(FIXTURES / "live"), str(FIXTURES / "converted")],
                        capture_output=True, text=True, encoding="utf-8", env=env)
    assert ok.returncode == 0, ok.stdout + ok.stderr
    _duplicate_seq(live_copy)
    bad = subprocess.run([sys.executable, str(VALIDATOR), str(live_copy)], capture_output=True, text=True,
                         encoding="utf-8", env=env)
    assert bad.returncode == 1
    assert "repetido" in bad.stdout
