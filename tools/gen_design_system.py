"""Genera docs/07-UX-UI/Design_System.md desde Source_Files/Theme.cpp (Etapa 7).

Documento 16: «Tokens = QSS generado». Los tokens, la escala tipográfica, los
niveles de estado y las propiedades de estilo (role, variant, level) se leen del
código; el contraste WCAG 2.x se calcula con la misma fórmula que
Theme::contrast (y que comprueba tst_theme).

Uso:
    python tools/gen_design_system.py           # reescribe el documento
    python tools/gen_design_system.py --check   # código 1 si está desactualizado
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CPP = ROOT / "Source_Files" / "Theme.cpp"
HEADER = ROOT / "Header_Files" / "Theme.h"
OUT = ROOT / "docs" / "07-UX-UI" / "Design_System.md"
FAMILIES = ["Actitud", "GNSS", "Ambiente", "Actuadores"]   # orden de Palette::family (Theme.h)


def palettes(cpp: str):
    result = {}
    for mode, fn in (("Oscuro", "makeDark"), ("Claro", "makeLight")):
        body = re.search(fn + r"\(\)\s*\{(.*?)\n\}", cpp, re.S).group(1)
        tokens = {}
        for name, color, comment in re.findall(r'p\.(\w+) = QColor\("(#[0-9A-Fa-f]{6})"\);\s*(?://\s*(.*))?', body):
            tokens[name] = (color.upper(), (comment or "").strip())
        fam = re.search(r"p\.family = \{(.*?)\};", body).group(1)
        tokens["family"] = [c.upper() for c in re.findall(r'"(#[0-9A-Fa-f]{6})"', fam)]
        result[mode] = tokens
    return result


def lum(hex_color: str) -> float:
    def ch(c):
        c /= 255.0
        return c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4
    r, g, b = (int(hex_color[i:i + 2], 16) for i in (1, 3, 5))
    return 0.2126 * ch(r) + 0.7152 * ch(g) + 0.0722 * ch(b)


def contrast(a: str, b: str) -> float:
    la, lb = sorted((lum(a), lum(b)), reverse=True)
    return (la + 0.05) / (lb + 0.05)


def render():
    cpp = CPP.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    pal = palettes(cpp)
    types = re.findall(r"constexpr double (\w+) = ([0-9.]+);", header)
    glyphs = dict(re.findall(r"case Level::(\w+): return QStringLiteral\(\"(.)\"\);", cpp))
    names = dict(re.findall(r"case Level::(\w+): return QStringLiteral\(\"([^\"]{2,})\"\);", cpp))
    off_glyph = re.search(r'levelGlyph.*?return QStringLiteral\("(.)"\);\s*\}', cpp, re.S)
    off_name = re.search(r'levelName.*?return QStringLiteral\("([^"]+)"\);\s*\}', cpp, re.S)
    props = {}
    for kind, value in re.findall(r'\[(role|variant|level)="(\w+)"\]', cpp):
        props.setdefault(kind, set()).add(value)

    lines = [
        "# Sistema de diseño",
        "",
        "> **Generado** por `tools/gen_design_system.py` desde `Source_Files/Theme.cpp` y `Header_Files/Theme.h`.",
        "> No se edita a mano. La hoja de estilo (QSS) de toda la aplicación se construye con estos tokens",
        "> (`Theme::styleSheet`); la propuesta original está en el [Documento 8 §3](UX_UI_Audit_and_Redesign.md#3-design-system-propuesto).",
        "",
        "## Tokens de color",
        "",
        "| Token | Oscuro | Claro | Nota |",
        "|---|---|---|---|",
    ]
    for token in [t for t in pal["Oscuro"] if t != "family"]:
        dark, note_d = pal["Oscuro"][token]
        light, note_l = pal["Claro"][token]
        note = "; ".join(n for n in (note_d and f"oscuro: {note_d}", note_l and f"claro: {note_l}") if n)
        lines.append(f"| `{token}` | `{dark}` | `{light}` | {note} |")
    lines += ["", "### Familias de las gráficas", "", "| Familia | Oscuro | Claro |", "|---|---|---|"]
    for i, fam in enumerate(FAMILIES):
        lines.append(f"| {fam} | `{pal['Oscuro']['family'][i]}` | `{pal['Claro']['family'][i]}` |")

    lines += ["", "## Contraste (WCAG 2.x, calculado de los tokens)", "",
              "Texto normal: mínimo 4,5:1. Series de las gráficas: mínimo 3:1 sobre la superficie.", "",
              "| Par | Oscuro | Claro |", "|---|---|---|"]
    pairs = [("text", "bg"), ("text", "surface"), ("text", "surface2"), ("textMuted", "surface"), ("textMuted", "surface2"),
             ("ok", "surface2"), ("warn", "surface2"), ("crit", "surface2"), ("onAccent", "accent"), ("onCrit", "crit")]
    for fg, bg in pairs:
        cells = [f"{contrast(pal[m][fg][0], pal[m][bg][0]):.2f}:1".replace(".", ",") for m in ("Oscuro", "Claro")]
        lines.append(f"| `{fg}` sobre `{bg}` | {cells[0]} | {cells[1]} |")
    for i, fam in enumerate(FAMILIES):
        cells = [f"{contrast(pal[m]['family'][i], pal[m]['surface'][0]):.2f}:1".replace(".", ",") for m in ("Oscuro", "Claro")]
        lines.append(f"| {fam} sobre `surface` | {cells[0]} | {cells[1]} |")

    lines += ["", "## Tipografía (puntos)", "",
              "Tamaños en puntos (escalan con los ppp de la pantalla; UI-08). Ningún archivo de la interfaz fija fuentes en píxeles (lo comprueba `tst_theme`).",
              "", "| Uso | Tamaño |", "|---|---|"]
    lines += [f"| `{name}` | {value} pt |" for name, value in types]

    lines += ["", "## Niveles de estado", "",
              "El estado nunca va solo con color (UI-06): cada nivel tiene icono y nombre.", "",
              "| Nivel | Icono | Nombre | Color |", "|---|---|---|---|"]
    color_of = {"Ok": "ok", "Warn": "warn", "Crit": "crit"}
    for level in ("Ok", "Warn", "Crit"):
        lines.append(f"| `{level}` | {glyphs.get(level, '')} | {names.get(level, '')} | `{color_of[level]}` |")
    lines.append(f"| `Off` | {off_glyph.group(1) if off_glyph else ''} | {off_name.group(1) if off_name else ''} | `textMuted` |")

    lines += ["", "## Propiedades de estilo de los widgets", "",
              "Los componentes no son clases nuevas: son widgets de Qt con una propiedad que la QSS reconoce "
              "(`setProperty(\"role\", \"card\")`).", "",
              "| Propiedad | Valores |", "|---|---|"]
    for kind in ("role", "variant", "level"):
        lines.append(f"| `{kind}` | {', '.join(f'`{v}`' for v in sorted(props.get(kind, ())))} |")
    lines += ["", "Tema: oscuro por defecto; claro con `ui.theme` (o el botón de la cabecera, que lo guarda). "
              "Ver [la referencia de configuración](../08-Deployment/Configuration.md)."]
    return "\n".join(lines) + "\n"


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args(argv)
    text = render()
    if args.check:
        current = OUT.read_text(encoding="utf-8") if OUT.exists() else ""
        if current != text:
            print(f"{OUT.relative_to(ROOT)} está desactualizado: python tools/gen_design_system.py")
            return 1
        print("Design_System.md al día")
        return 0
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"escrito {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
