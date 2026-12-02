"""Inventario de clases del SDD (Etapa 7; Documento 16: «cada clase pública
documentada con responsabilidad»).

Lee las cabeceras de src/ y Header_Files/ y, para cada clase o estructura de
primer nivel, toma el comentario que la precede en el código. Escribe la tabla
entre las marcas `<!-- clases:inicio -->` y `<!-- clases:fin -->` de
docs/02-Architecture/SDD.md; el resto del documento se escribe a mano.

Uso:
    python tools/gen_class_index.py           # actualiza la tabla
    python tools/gen_class_index.py --check   # código 1 si está desactualizada
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "docs" / "02-Architecture" / "SDD.md"
BEGIN, END = "<!-- clases:inicio -->", "<!-- clases:fin -->"
LAYERS = [
    ("src/core/", "Núcleo (`buho_core`): solo QtCore, sin interfaz ni E/S (ADR-0001)"),
    ("src/infrastructure/", "Infraestructura (`buho_storage`, `buho_serial`, `buho_publish`, `buho_process`)"),
    ("Header_Files/", "Aplicación (`buho_app`): interfaz, coordinación y video"),
]


def headers():
    out = subprocess.run(["git", "ls-files", "*.h"], cwd=ROOT, capture_output=True, text=True, encoding="utf-8")
    files = [f for f in out.stdout.split() if f.startswith(("src/", "Header_Files/"))]
    # También las cabeceras nuevas aún sin commit.
    for base in ("src", "Header_Files"):
        for p in (ROOT / base).rglob("*.h"):
            rel = p.relative_to(ROOT).as_posix()
            if rel not in files:
                files.append(rel)
    return sorted(files)


def classes(rel):
    lines = (ROOT / rel).read_text(encoding="utf-8").splitlines()
    for i, line in enumerate(lines):
        m = re.match(r"^(class|struct)\s+(\w+)\s*(?:final\s*)?(?::\s*([^{]+))?\{?\s*$", line)
        if not m or line.rstrip().endswith(";"):
            continue
        j = i - 1
        comment = []
        while j >= 0 and lines[j].strip().startswith("//"):
            comment.insert(0, lines[j].strip()[2:].strip())
            j -= 1
        base = (m.group(3) or "").replace("public ", "").strip().rstrip("{").strip()
        yield m.group(2), base, " ".join(c for c in comment if c)


def summary(text, limit=260):
    text = text.replace("|", "\\|")
    if len(text) <= limit:
        return text
    cut = text[:limit]
    dot = cut.rfind(". ")
    return (cut[:dot + 1] if dot > 80 else cut.rstrip() + "…")


def render():
    rows = {prefix: [] for prefix, _ in LAYERS}
    missing = []
    for rel in headers():
        prefix = next((p for p, _ in LAYERS if rel.startswith(p)), None)
        if not prefix:
            continue
        for name, base, comment in classes(rel):
            if not comment:
                missing.append(f"`{name}` ({rel})")
            link = f"[{Path(rel).name}](../../{rel})"
            rows[prefix].append(f"| `{name}` | {base or '—'} | {link} | {summary(comment) or '*(sin descripción en el código)*'} |")
    lines = [BEGIN, "",
             "> Tabla **generada** por `tools/gen_class_index.py` desde los comentarios de las cabeceras.", ""]
    for prefix, title in LAYERS:
        lines += [f"### {title}", "", "| Clase | Hereda de | Cabecera | Responsabilidad (comentario del código) |",
                  "|---|---|---|---|"] + rows[prefix] + [""]
    total = sum(len(r) for r in rows.values())
    lines.append(f"{total} clases y estructuras de primer nivel; {len(missing)} sin comentario"
                 + (": " + ", ".join(missing) + " (estructuras de resultado cuyos campos sí están comentados)." if missing else "."))
    lines += ["", END]
    return "\n".join(lines)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args(argv)
    doc = OUT.read_text(encoding="utf-8")
    if BEGIN not in doc or END not in doc:
        print(f"{OUT.relative_to(ROOT)} no tiene las marcas {BEGIN} / {END}")
        return 2
    new = doc[:doc.index(BEGIN)] + render() + doc[doc.index(END) + len(END):]
    if args.check:
        if new != doc:
            print("El inventario de clases del SDD está desactualizado: python tools/gen_class_index.py")
            return 1
        print("Inventario de clases al día")
        return 0
    OUT.write_text(new, encoding="utf-8", newline="\n")
    print(f"actualizado {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
