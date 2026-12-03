"""Genera docs/11-Roadmap/Technical_Debt.md: lo que queda abierto (Etapa 7).

Fuentes, para que la lista no se desincronice:
  - docs/01-Audit/Findings_Register.md: la tabla principal (todos los hallazgos,
    con su severidad) y la de seguimiento (estado en la rama). Un hallazgo sin
    fila de seguimiento sigue abierto; uno «Parcial» o «Resuelto en el código»
    (sin prueba que lo cubra) también se lista.
  - docs/09-Testing/Test_Results.md: las listas «Pendiente de validación» de
    cada etapa, sin los puntos anotados después como «**Hecho después**».

Uso:
    python tools/gen_pending.py           # reescribe el documento
    python tools/gen_pending.py --check   # código 1 si está desactualizado
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REGISTER = ROOT / "docs" / "01-Audit" / "Findings_Register.md"
RESULTS = ROOT / "docs" / "09-Testing" / "Test_Results.md"
OUT = ROOT / "docs" / "11-Roadmap" / "Technical_Debt.md"
SEVERITIES = ["CRÍTICO", "ALTO", "MEDIO", "BAJO", "INFORMATIVO"]
ID = r"[A-Z]{2,4}-\d{2}"


def cells(line):
    return [c.strip() for c in line.strip().strip("|").split("|")]


def section(text, title):
    start = text.index(title)
    nxt = re.search(r"^## ", text[start + len(title):], re.M)
    return text[start:start + len(title) + (nxt.start() if nxt else len(text))]


def register():
    text = REGISTER.read_text(encoding="utf-8")
    tracking = {}
    for line in section(text, "## Seguimiento de la modernización").splitlines():
        c = cells(line)
        if len(c) >= 4 and re.fullmatch(ID, c[0]):
            tracking[c[0]] = c[2]   # la última fila de un ID manda
    catalog = []
    for line in section(text, "## Tabla principal").splitlines():
        c = cells(line)
        if len(c) >= 8 and re.fullmatch(ID, c[0]):
            catalog.append({"id": c[0], "area": c[1], "finding": c[4], "severity": c[6]})
    return catalog, tracking


def state(status):
    if status is None:
        return "Abierto", ""
    plain = re.sub(r"\*\*", "", status)
    m = re.match(r"(Resuelto en la rama|Resuelto en el código|Resuelto en la lógica|Resuelto|Verificado|Parcial)[^:]*:?\s*(.*)", plain)
    if not m:
        return "Ver registro", plain
    return m.group(1), m.group(2)


def short(text, limit=200):
    text = " ".join(text.split())
    return text if len(text) <= limit else text[:limit].rsplit(" ", 1)[0] + "…"


def pending_validations():
    text = RESULTS.read_text(encoding="utf-8")
    out = []
    for m in re.finditer(r"^## (\d+\. .+)$", text, re.M):
        start = m.end()
        nxt = re.search(r"^## ", text[start:], re.M)
        body = text[start:start + (nxt.start() if nxt else len(text))]
        p = body.find("**Pendiente de validación")
        if p < 0:
            continue
        items = []
        for line in body[p:].splitlines()[1:]:
            if line.startswith("- "):
                # Anotado más tarde como hecho («**Hecho después**»): ya no es deuda.
                if "**Hecho después**" not in line:
                    items.append(line[2:].strip())
            elif line.strip() and not line.startswith("  ") and items:
                break
        if items:
            out.append((m.group(1), items))
    return out


def render():
    catalog, tracking = register()
    rows = {s: [] for s in SEVERITIES}
    closed = 0
    for f in catalog:
        st, detail = state(tracking.get(f["id"]))
        if st in ("Resuelto en la rama", "Resuelto", "Verificado"):
            closed += 1
            continue
        rows.setdefault(f["severity"], []).append(
            f"| {f['id']} | {f['area']} | {short(f['finding'], 140)} | {st} | {short(detail) or '—'} |")
    lines = [
        "# Deuda técnica y pendientes",
        "",
        "> **Generado** por `tools/gen_pending.py` desde el [registro de hallazgos](../01-Audit/Findings_Register.md)",
        "> y los resultados de pruebas ([Test_Results](../09-Testing/Test_Results.md)). No se edita a mano: se cambia",
        "> la fuente y se regenera. Estado en la rama `feature/modernizacion`; en `develop` y `main` siguen abiertos",
        "> todos los hallazgos mientras la rama no se fusione.",
        "",
        f"De {len(catalog)} hallazgos, {closed} están resueltos en la rama con prueba o verificación; "
        f"{len(catalog) - closed} siguen abiertos, parciales o resueltos sin prueba que los cubra.",
        "",
        "## 1. Hallazgos abiertos o parciales",
        "",
    ]
    for sev in SEVERITIES:
        if not rows.get(sev):
            continue
        lines += [f"### {sev.capitalize()} ({len(rows[sev])})", "",
                  "| ID | Área | Hallazgo | Estado | Qué falta |", "|---|---|---|---|---|"] + rows[sev] + [""]
    lines += ["## 2. Pendiente de validación, por etapa", ""]
    for title, items in pending_validations():
        lines += [f"### {title}", ""] + [f"- {i}" for i in items] + [""]
    return "\n".join(lines).rstrip("\n") + "\n"


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args(argv)
    text = render()
    if args.check:
        current = OUT.read_text(encoding="utf-8") if OUT.exists() else ""
        if current != text:
            print(f"{OUT.relative_to(ROOT)} está desactualizado: python tools/gen_pending.py")
            return 1
        print("Technical_Debt.md al día")
        return 0
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"escrito {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
