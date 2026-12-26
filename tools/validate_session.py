"""Valida una carpeta de sesión de BUHO_CURRU contra sus esquemas publicados (Etapa 3, DAT-14).

Comprueba, solo con la biblioteca estándar:
  - manifest.json contra docs/04-Data/schemas/session-manifest-v1.schema.json, y que
    quality.sha256 sea el SHA-256 de quality.rules (JSON compacto, claves ordenadas);
  - samples.csv contra samples-v1.tableschema.json: encabezado exacto, tipos, valores
    permitidos y seq sin repetir;
  - raw.log contra raw-log-v1.tableschema.json (si el manifiesto lo declara);
  - cada línea de events.jsonl contra session-events-v1.schema.json (si lo declara);
  - que el recuento del manifiesto cerrado coincida con los archivos.
Un samples.csv sin la columna quality (escrito antes de la Etapa 3) se acepta con aviso.

Uso:
    python tools/validate_session.py <carpeta de sesión> [<carpeta> ...]
Código de salida: 0 si todas son válidas, 1 si alguna no lo es, 2 uso incorrecto.
"""
import argparse
import csv
import hashlib
import json
import re
import sys
from pathlib import Path

SCHEMAS = Path(__file__).resolve().parent.parent / "docs" / "04-Data" / "schemas"
NUMBER = re.compile(r"^-?(\d+(\.\d*)?|\.\d+)([eE][+-]?\d+)?$")
INTEGER = re.compile(r"^-?\d+$")


def load_schema(name):
    return json.loads((SCHEMAS / name).read_text(encoding="utf-8"))


# ---- JSON Schema (el subconjunto que usan los esquemas publicados) -------------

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


def json_errors(schema, value, root, path="$"):
    """Errores de `value` frente a `schema` (lista vacía si es válido)."""
    if "$ref" in schema:
        target = root["$defs"][schema["$ref"].split("/")[-1]]
        return json_errors(target, value, root, path)
    if "oneOf" in schema:
        matches = [s for s in schema["oneOf"] if not json_errors(s, value, root, path)]
        if len(matches) != 1:
            return [f"{path}: cumple {len(matches)} de las alternativas (debe cumplir una)"]
    errors = []
    kinds = schema.get("type")
    if kinds is not None:
        kinds = kinds if isinstance(kinds, list) else [kinds]
        if not any(_is_type(value, k) for k in kinds):
            return [f"{path}: debe ser {'/'.join(kinds)}"]
    if "const" in schema and value != schema["const"]:
        errors.append(f"{path}: debe valer {schema['const']!r}")
    if "enum" in schema and value not in schema["enum"]:
        errors.append(f"{path}: {value!r} no es uno de {schema['enum']}")
    if "pattern" in schema and isinstance(value, str) and not re.search(schema["pattern"], value):
        errors.append(f"{path}: {value!r} no tiene el formato esperado")
    if "minimum" in schema and _is_type(value, "number") and value < schema["minimum"]:
        errors.append(f"{path}: menor que {schema['minimum']}")
    if isinstance(value, dict):
        properties = schema.get("properties", {})
        for key in schema.get("required", []):
            if key not in value:
                errors.append(f"{path}.{key}: falta")
        for key, item in value.items():
            if key in properties:
                errors += json_errors(properties[key], item, root, f"{path}.{key}")
            elif schema.get("additionalProperties") is False:
                errors.append(f"{path}.{key}: clave no prevista")
    if isinstance(value, list):
        if len(value) < schema.get("minItems", 0) or len(value) > schema.get("maxItems", len(value)):
            errors.append(f"{path}: {len(value)} elementos")
        for i, item in enumerate(value):
            if "items" in schema:
                errors += json_errors(schema["items"], item, root, f"{path}[{i}]")
    return errors


# ---- Table Schema -------------------------------------------------------------

def _cell_errors(field, text, where):
    constraints = field.get("constraints", {})
    if text == "":
        return [f"{where}: obligatorio"] if constraints.get("required") else []
    kind = field.get("type", "string")
    if kind == "integer":
        if not INTEGER.match(text):
            return [f"{where}: {text!r} no es un entero"]
        value = int(text)
    elif kind == "number":
        if not NUMBER.match(text):
            return [f"{where}: {text!r} no es un número"]
        value = float(text)
    else:
        value = text
    errors = []
    if "minimum" in constraints and kind in ("integer", "number") and value < constraints["minimum"]:
        errors.append(f"{where}: {text} menor que {constraints['minimum']}")
    if "enum" in constraints and value not in constraints["enum"]:
        errors.append(f"{where}: {text!r} no es uno de {constraints['enum']}")
    if "pattern" in constraints and kind == "string" and not re.fullmatch(constraints["pattern"], text):
        errors.append(f"{where}: {text!r} no tiene el formato esperado")
    return errors


def table_errors(schema, rows, name, allow_missing=()):
    """rows: lista de filas (listas de celdas) con el encabezado en la primera."""
    errors, warnings = [], []
    if not rows:
        return [f"{name}: vacío"], warnings
    fields = schema["fields"]
    expected = [f["name"] for f in fields]
    header = rows[0]
    # Trama ampliada (ICD §2.3): las columnas del enlace, todas y al final.
    link = schema.get("x-linkFields", [])
    if link and header[len(expected):] == [f["name"] for f in link]:
        fields = fields + link
        expected = [f["name"] for f in fields]
    if header != expected:
        trimmed = [f for f in fields if f["name"] not in allow_missing]
        if header == [f["name"] for f in trimmed]:
            warnings.append(f"{name}: sin las columnas {list(allow_missing)} (archivo anterior a la Etapa 3)")
            fields = trimmed
        else:
            return [f"{name}: encabezado {header} distinto de {expected}"], warnings
    keys = set()
    key = schema.get("primaryKey")
    key_index = [f["name"] for f in fields].index(key) if key else None
    for n, row in enumerate(rows[1:], start=2):
        if len(row) != len(fields):
            errors.append(f"{name}, línea {n}: {len(row)} columnas (se esperan {len(fields)})")
            continue
        for field, cell in zip(fields, row):
            errors += _cell_errors(field, cell, f"{name}, línea {n}, {field['name']}")
        if key_index is not None:
            if row[key_index] in keys:
                errors.append(f"{name}, línea {n}: {key} {row[key_index]} repetido")
            keys.add(row[key_index])
    return errors, warnings


def read_csv(path):
    with path.open(encoding="utf-8", newline="") as f:
        return list(csv.reader(f))


def read_tsv(path):
    # Sin comillas: la línea recibida va con escape propio (nunca contiene tabuladores).
    # Un byte no ASCII (sin escapar) queda como U+FFFD y no cumple el formato de la línea.
    text = path.read_bytes().decode("ascii", errors="replace")
    return [line.split("\t") for line in text.split("\n") if line != ""]


def rules_sha256(rules):
    canonical = json.dumps(rules, sort_keys=True, separators=(",", ":"), ensure_ascii=False)
    return hashlib.sha256(canonical.encode("utf-8")).hexdigest()


# ---- Sesión -------------------------------------------------------------------

def validate(folder):
    """Devuelve (errores, avisos) de una carpeta de sesión."""
    folder = Path(folder)
    errors, warnings = [], []
    manifest_path = folder / "manifest.json"
    if not manifest_path.is_file():
        return [f"{folder}: falta manifest.json"], warnings
    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    except ValueError as e:
        return [f"manifest.json no es JSON: {e}"], warnings
    schema = load_schema("session-manifest-v1.schema.json")
    errors += json_errors(schema, manifest, schema, "manifest")
    if errors:
        return errors, warnings
    quality = manifest["quality"]
    if rules_sha256(quality["rules"]) != quality["sha256"]:
        errors.append("manifest.quality.sha256 no corresponde a quality.rules")

    files = manifest["files"]
    closed = manifest["state"] == "closed"
    counts = manifest["counts"]

    samples = folder / files["samples"]["name"]
    if not samples.is_file():
        errors.append(f"falta {samples.name}")
    else:
        rows = read_csv(samples)
        e, w = table_errors(load_schema("samples-v1.tableschema.json"), rows, samples.name, allow_missing=("quality",))
        errors += e
        warnings += w
        if closed and len(rows) - 1 != counts["samples"]:
            errors.append(f"{samples.name}: {len(rows) - 1} filas, el manifiesto dice {counts['samples']}")

    if files["raw"] is not None:
        raw = folder / files["raw"]["name"]
        if not raw.is_file():
            errors.append(f"falta {raw.name}")
        else:
            rows = read_tsv(raw)
            e, _ = table_errors(load_schema("raw-log-v1.tableschema.json"), rows, raw.name)
            errors += e
            if closed:
                if len(rows) - 1 != counts["raw_lines"]:
                    errors.append(f"{raw.name}: {len(rows) - 1} líneas, el manifiesto dice {counts['raw_lines']}")
                by_status = {}
                for row in rows[1:]:
                    if len(row) == 5:
                        by_status[row[3]] = by_status.get(row[3], 0) + 1
                if by_status != counts["raw_status"]:
                    errors.append(f"{raw.name}: estados {by_status}, el manifiesto dice {counts['raw_status']}")

    if files["events"] is not None:
        events_path = folder / files["events"]["name"]
        if not events_path.is_file():
            errors.append(f"falta {events_path.name}")
        else:
            event_schema = load_schema("session-events-v1.schema.json")
            lines = [line for line in events_path.read_text(encoding="utf-8").split("\n") if line.strip()]
            for n, line in enumerate(lines, start=1):
                try:
                    event = json.loads(line)
                except ValueError:
                    errors.append(f"{events_path.name}, línea {n}: no es JSON")
                    continue
                errors += json_errors(event_schema, event, event_schema, f"{events_path.name}, línea {n}")
                if isinstance(event, dict) and event.get("seq") != n:
                    errors.append(f"{events_path.name}, línea {n}: seq {event.get('seq')}")
            if closed and len(lines) != counts["events"]:
                errors.append(f"{events_path.name}: {len(lines)} eventos, el manifiesto dice {counts['events']}")
    if not closed:
        warnings.append("la sesión no se cerró ordenadamente (state = open): el recuento no se comprueba")
    return errors, warnings


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("sessions", nargs="+", help="carpetas de sesión")
    args = parser.parse_args(argv)
    failed = False
    for folder in args.sessions:
        errors, warnings = validate(folder)
        for w in warnings:
            print(f"aviso: {folder}: {w}")
        for e in errors:
            print(f"error: {folder}: {e}")
        print(f"{folder}: {'válida' if not errors else f'{len(errors)} errores'}")
        failed = failed or bool(errors)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
