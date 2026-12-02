"""Genera docs/08-Deployment/Configuration.md (Etapa 7; Documento 16 §3 regla 4).

La referencia de configuración sale de config/config.schema.json (descripción,
tipo, límites), config/defaults.json (valor por defecto) y de la tabla de
variables de entorno de src/core/config/AppConfig.cpp. Así no puede contradecir
al código (DOC-02: puertos 5603/5616 contradictorios en la documentación
anterior).

Uso:
    python tools/gen_config_doc.py           # reescribe el documento
    python tools/gen_config_doc.py --check   # código 1 si está desactualizado
"""
import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "docs" / "08-Deployment" / "Configuration.md"


def load():
    schema = json.loads((ROOT / "config" / "config.schema.json").read_text(encoding="utf-8"))
    defaults = json.loads((ROOT / "config" / "defaults.json").read_text(encoding="utf-8"))
    code = (ROOT / "src" / "core" / "config" / "AppConfig.cpp").read_text(encoding="utf-8")
    env = {key: var for var, key in re.findall(r'\{"((?:BUHO|FRECCIA)_[A-Z_]+)",\s*"([A-Za-z.]+)"', code)}
    return schema, defaults, env


def resolve(node, schema):
    if "$ref" in node:
        name = node["$ref"].split("/")[-1]
        return schema["$defs"][name]
    return node


def fmt_value(v):
    if isinstance(v, str):
        return f"`\"{v}\"`" if v else "`\"\"` (vacío)"
    return f"`{json.dumps(v, ensure_ascii=False)}`"


def limits(node):
    parts = []
    t = node.get("type")
    if "enum" in node:
        parts.append(" · ".join(f"`{e}`" for e in node["enum"]))
    if "minimum" in node:
        parts.append(f"≥ {node['minimum']}")
    if "maximum" in node:
        parts.append(f"≤ {node['maximum']}")
    if t == "array" and node.get("x-ascending"):
        parts.append("[mín, máx] con mín ≤ máx")
    return "; ".join(parts) or "—"


def clean(text):
    return " ".join((text or "").split()).replace("|", "\\|")


def rows(prefix, node, defaults, schema, env, out, skip=()):
    node = resolve(node, schema)
    for name, child in node.get("properties", {}).items():
        key = f"{prefix}.{name}" if prefix else name
        if key in skip:
            continue
        child = resolve(child, schema)
        value = defaults.get(name) if isinstance(defaults, dict) else None
        if child.get("type") == "object" and "properties" in child:
            rows(key, child, value or {}, schema, env, out, skip)
            continue
        out.append((key, child.get("type", "—") if not isinstance(child.get("type"), list) else "/".join(child["type"]),
                    fmt_value(value) if value is not None else "—", limits(child),
                    f"`{env[key]}`" if key in env else "—", clean(child.get("description"))))


def render():
    schema, defaults, env = load()
    lines = [
        "# Referencia de configuración",
        "",
        "> **Generado** por `tools/gen_config_doc.py` desde `config/config.schema.json`, `config/defaults.json` y",
        "> `src/core/config/AppConfig.cpp`. No se edita a mano: se regenera, y la prueba `test_docs.py` falla si",
        "> está desactualizado.",
        "",
        "## Cómo se aplica",
        "",
        "Cada capa sobrescribe a la anterior (ADR-0008):",
        "",
        "1. Valores por defecto (`config/defaults.json`, compilados en la aplicación).",
        "2. Perfil: `--profile <nombre>` lee `config/profiles/<nombre>.json` junto al ejecutable.",
        "3. Archivo del usuario: `%APPDATA%\\BUHO_CURRU\\config.json` (o `--config <ruta>`, o la variable "
        "`BUHO_CONFIG`). Solo hace falta escribir las claves que cambian.",
        "4. Variables de entorno (columna «Variable» de las tablas).",
        "5. Argumentos `--set clave=valor` (se pueden repetir).",
        "",
        "Una clave desconocida, de otro tipo o fuera de sus límites se ignora con un aviso (en el registro y, "
        "desde la Etapa 4, en el centro de notificaciones) y se usa el valor de la capa anterior. Los visores "
        "Python leen el mismo archivo del usuario.",
        "",
    ]
    if schema.get("description"):
        lines += [f"Esquema: {clean(schema['description'])}", ""]
    for section, node in schema["properties"].items():
        node = resolve(node, schema)
        lines.append(f"## `{section}`")
        lines.append("")
        if node.get("description"):
            lines += [clean(node["description"]), ""]
        if node.get("type") != "object":
            lines += ["| Clave | Tipo | Por defecto | Límites | Variable | Descripción |", "|---|---|---|---|---|---|",
                      f"| `{section}` | {node.get('type')} | {fmt_value(defaults.get(section))} | {limits(node)} | — | |", ""]
            continue
        out = []
        skip = {"quality.fields"} if section == "quality" else set()
        rows(section, node, defaults.get(section, {}), schema, env, out, skip)
        if out:
            lines += ["| Clave | Tipo | Por defecto | Límites | Variable | Descripción |", "|---|---|---|---|---|---|"]
            lines += [f"| `{k}` | {t} | {d} | {l} | {e} | {desc} |" for k, t, d, l, e, desc in out]
            lines.append("")
        if section == "quality":
            fields = defaults["quality"]["fields"]
            rule = schema["$defs"]["fieldRule"]["properties"]
            lines += ["### `quality.fields.<campo>`", "",
                      f"- `range`: {clean(rule['range'].get('description'))}",
                      f"- `maxRate`: {clean(rule['maxRate'].get('description'))}",
                      f"- `spikeFloor`: {clean(rule['spikeFloor'].get('description'))}", "",
                      "| Campo | `range` | `maxRate` | `spikeFloor` |", "|---|---|---|---|"]
            for name, r in fields.items():
                lines.append(f"| `{name}` | `{json.dumps(r['range'])}` | `{r['maxRate']}` | `{r['spikeFloor']}` |")
            lines.append("")
    return "\n".join(lines).rstrip("\n") + "\n"


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args(argv)
    text = render()
    if args.check:
        current = OUT.read_text(encoding="utf-8") if OUT.exists() else ""
        if current != text:
            print(f"{OUT.relative_to(ROOT)} está desactualizado: python tools/gen_config_doc.py")
            return 1
        print("Configuration.md al día")
        return 0
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"escrito {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
