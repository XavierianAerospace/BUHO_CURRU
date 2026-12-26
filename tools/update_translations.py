"""Actualiza translations/xae003_en.ts con los textos nuevos del código (UI-11).

Ejecuta lupdate (de la instalación de Qt) y muestra lo que queda sin traducir. Los
textos se traducen en el propio .ts (o con Qt Linguist); la compilación lo convierte
en :/i18n/xae003_en.qm. Los textos en español están en el código.

Uso:
    python tools/update_translations.py            # lupdate + revisión
    python tools/update_translations.py --check    # solo revisión, sin Qt (CI)
Código 1 si falta alguna traducción o no conserva los marcadores (%1, \\n, espacios).
"""
import argparse
import glob
import os
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TS = ROOT / "translations" / "xae003_en.ts"


def problems(path=TS):
    """Textos sin traducir o cuya traducción pierde un marcador, un salto o un espacio de borde."""
    out = []
    marks = re.compile(r"%L?\d|@yLabel")
    for context in ET.parse(path).getroot().iter("context"):
        for message in context.iter("message"):
            source = message.find("source").text or ""
            node = message.find("translation")
            text = node.text or ""
            where = f"{context.find('name').text}: {source!r}"
            if node.get("type") in ("unfinished", "vanished") or not text:
                out.append(f"sin traducir en {where}")
            elif (sorted(marks.findall(source)) != sorted(marks.findall(text)) or source.count("\n") != text.count("\n")
                  or source[:1].isspace() != text[:1].isspace() or source[-1:].isspace() != text[-1:].isspace()):
                out.append(f"marcadores o espacios distintos en {where}: {text!r}")
    return out


def run_lupdate():
    tool = shutil.which("lupdate") or os.path.join(os.environ.get("QT_ROOT_DIR", "C:/Qt/6.7.3/mingw_64"), "bin", "lupdate")
    sources = [*glob.glob("Source_Files/*.cpp", root_dir=ROOT), *glob.glob("Header_Files/*.h", root_dir=ROOT), "src"]
    subprocess.run([tool, "-silent", "-no-obsolete", "-locations", "none", "-source-language", "es",
                    "-target-language", "en", *sources, "-ts", str(TS)], cwd=ROOT, check=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true")
    if not parser.parse_args(argv).check:
        run_lupdate()
    found = problems()
    for line in found:
        print(line)
    print(f"{len(found)} textos por revisar")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
