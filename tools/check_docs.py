"""Revisión cruzada documentos ↔ código (Etapa 7; Documento 16 §3).

Comprueba en los Markdown del repositorio que lo que citan existe:
  - enlaces relativos y anclas (#encabezado) a otros Markdown;
  - rutas de archivo entre comillas invertidas (`src/core/...`, `tools/x.py`);
  - claves de configuración (`serial.port`) frente a config/defaults.json;
  - variables de entorno BUHO_* y FRECCIA_* frente al código;
  - presets de CMake (`--preset x`) frente a CMakePresets.json;
  - pruebas (`tst_x`, `test_x.py`) frente a tests/.

Los documentos de la auditoría (docs/01-Audit, salvo el registro y las
secciones de estado) describen el código de 2026-11-20 (AS-IS): ahí las rutas
de archivos que ya no existen son históricas y se informan aparte, sin fallar.

Uso: python tools/check_docs.py [--verbose]     (código 1 si hay discrepancias)
"""
import argparse
import json
import re
import sys
import unicodedata
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SKIP_DIRS = {"out", "build", "archive", ".git", "node_modules", "Cesium", "__pycache__", ".pytest_cache"}
# Documentos que describen el estado de la auditoría (código anterior a la
# modernización): sus rutas desaparecidas son históricas.
HISTORICAL = {
    "docs/01-Audit/Current_Architecture.md", "docs/01-Audit/Repository_Audit.md",
    "docs/01-Audit/Python_Qt_Audit.md", "docs/01-Audit/Branch_Comparison_and_Strategy.md",
    "docs/01-Audit/Performance_Audit.md", "docs/01-Audit/evidence/README.md",
    "docs/04-Data/Data_Audit.md", "docs/05-Communication/Communications_Audit.md",
    "docs/06-Security/Security_Audit.md", "docs/07-UX-UI/UX_UI_Audit_and_Redesign.md",
    "docs/00-Overview/Executive_Summary.md", "docs/01-Audit/Findings_Register.md",
    "Source_Files/PyWindow/README_MAPA.md",
}
# Rutas dentro de lo instalado o generado, no del repositorio.
INSTALLED_PREFIXES = ("out/", "build/", "%", "licenses/", "viewers/", "sessions/", "recordings/", "logs/")
# Documentos con rutas de archivos que se planifican (todavía no existen).
PLANNED_PATHS_DOCS = {"docs/11-Roadmap/Documentation_Plan.md"}
FILE_EXT = r"(?:cpp|h|py|json|md|ya?ml|ps1|cmake|spec|txt|qrc|js|html|csv|log|bat|sh|in|iss|wsb)"
PATH_RE = re.compile(r"`([A-Za-z0-9_.\-]+(?:/[A-Za-z0-9_.\-<>*]+)+\." + FILE_EXT + r")(?::[0-9,\-]+)?`")
LINK_RE = re.compile(r"(?<!\!)\[[^\]]*\]\(([^)\s]+)\)")
KEY_RE = re.compile(r"`([a-z][A-Za-z0-9]*\.[A-Za-z0-9.]*[A-Za-z0-9])`")
ENV_RE = re.compile(r"\b((?:BUHO|FRECCIA)_[A-Z0-9_]+)\b")
PRESET_RE = re.compile(r"--preset[ =]([a-z][a-z0-9\-]*)")
TEST_RE = re.compile(r"\b(tst_[a-z0-9_]+|test_[a-z0-9_]+\.py)\b")


def markdown_files():
    for p in sorted(ROOT.rglob("*.md")):
        rel = p.relative_to(ROOT)
        if any(part in SKIP_DIRS for part in rel.parts):
            continue
        yield p


def slug(heading: str) -> str:
    """Ancla al estilo de GitHub: minúsculas, sin puntuación, espacios -> guiones."""
    text = re.sub(r"<[^>]+>", "", heading).strip().lower()
    text = re.sub(r"[^\w\- ]", "", text, flags=re.UNICODE)
    return text.replace(" ", "-")


def anchors(path: Path):
    found = set()
    counts = {}
    in_code = False
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.startswith("```"):
            in_code = not in_code
            continue
        if in_code:
            continue
        m = re.match(r"^#{1,6}\s+(.*)$", line)
        if m:
            s = slug(m.group(1))
            n = counts.get(s, 0)
            counts[s] = n + 1
            found.add(s if n == 0 else f"{s}-{n}")
        for a in re.findall(r'<a id="([^"]+)"', line):
            found.add(a)
    return found


def tracked_files(ref=None):
    """Archivos versionados (o los de la etiqueta `ref`, p. ej. el archivo histórico)."""
    import subprocess
    cmd = ["git", "ls-tree", "-r", "--name-only", ref] if ref else ["git", "ls-files"]
    out = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, encoding="utf-8")
    return [l for l in out.stdout.splitlines() if l] if out.returncode == 0 else []


# Lo retirado en la Etapa 2 se conserva en esta etiqueta (COD-09, ARQ-05).
ARCHIVE_TAG = "archive/legacy-2026-11"
ARCHIVE_LIST = ROOT / "docs" / "01-Audit" / "evidence" / "archived_paths.txt"


def archived_from_evidence():
    """Sin la etiqueta (no se ha publicado; p. ej. en la CI), la lista guardada."""
    if not ARCHIVE_LIST.exists():
        return []
    return [l.strip() for l in ARCHIVE_LIST.read_text(encoding="utf-8").splitlines()
            if l.strip() and not l.startswith("#")]


def path_exists(p: str, doc: Path, tracked) -> bool:
    """Relativa al documento, a la raíz, o el final único de una ruta versionada
    (`PyWindow/main.py` = `Source_Files/PyWindow/main.py`)."""
    if (doc.parent / p).exists() or (ROOT / p).exists():
        return True
    return any(f == p or f.endswith("/" + p) for f in tracked)


def config_keys():
    data = json.loads((ROOT / "config" / "defaults.json").read_text(encoding="utf-8"))
    keys = set()

    def walk(prefix, obj):
        for k, v in obj.items():
            full = f"{prefix}.{k}" if prefix else k
            keys.add(full)
            if isinstance(v, dict):
                walk(full, v)
    walk("", data)
    return keys, set(data)


def code_text():
    chunks = []
    for folder in ("src", "Source_Files", "Header_Files", "Source_Py", "tools", "tests", "config", "cmake",
                   "deployment", "packaging", ".github"):
        for p in (ROOT / folder).rglob("*"):
            if p.is_file() and p.suffix in {".cpp", ".h", ".py", ".json", ".ps1", ".yml", ".yaml", ".cmake", ".txt", ".spec", ".js"}:
                if any(part in SKIP_DIRS for part in p.relative_to(ROOT).parts):
                    continue
                try:
                    chunks.append(p.read_text(encoding="utf-8", errors="ignore"))
                except OSError:
                    pass
    for name in ("CMakeLists.txt", "CMakePresets.json"):
        chunks.append((ROOT / name).read_text(encoding="utf-8"))
    return "\n".join(chunks)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args(argv)

    keys, sections = config_keys()
    code = code_text()
    presets = {p["name"] for kind in ("configurePresets", "buildPresets", "testPresets", "packagePresets")
               for p in json.loads((ROOT / "CMakePresets.json").read_text(encoding="utf-8")).get(kind, [])}
    tests_cmake = (ROOT / "tests" / "CMakeLists.txt").read_text(encoding="utf-8")
    python_tests = {p.name for p in (ROOT / "tests" / "python").glob("test_*.py")}
    tracked = tracked_files()
    archived = tracked_files(ARCHIVE_TAG) or archived_from_evidence()
    anchor_cache = {}
    problems, historical = [], []

    for md in markdown_files():
        rel = md.relative_to(ROOT).as_posix()
        text = md.read_text(encoding="utf-8")
        is_hist = rel in HISTORICAL
        # Sin los bloques de código: los ejemplos de comandos no son referencias.
        prose = re.sub(r"```.*?```", "", text, flags=re.S)
        for lineno, line in enumerate(prose.splitlines(), 1):
            for target in LINK_RE.findall(line):
                if re.match(r"^[a-z]+:", target) or target.startswith("#") and False:
                    continue
                if target.startswith(("http://", "https://", "mailto:")):
                    continue
                path_part, _, anchor = target.partition("#")
                dest = (md.parent / path_part).resolve() if path_part else md
                if path_part and not dest.exists():
                    problems.append(f"{rel}: enlace roto -> {target}")
                    continue
                if anchor and dest.suffix == ".md":
                    if dest not in anchor_cache:
                        anchor_cache[dest] = anchors(dest)
                    if anchor not in anchor_cache[dest]:
                        problems.append(f"{rel}: ancla inexistente -> {target}")
            for p in PATH_RE.findall(line):
                if "<" in p or "*" in p or p.startswith(INSTALLED_PREFIXES):
                    continue
                if rel in PLANNED_PATHS_DOCS:
                    continue   # columna «ruta prevista»: aún no existen por definición
                if not path_exists(p, md, tracked):
                    if any(f == p or f.endswith("/" + p) for f in archived):
                        historical.append(f"{rel}: `{p}` retirado (está en la etiqueta {ARCHIVE_TAG})")
                    else:
                        (historical if is_hist else problems).append(f"{rel}: ruta inexistente `{p}`")
            for k in KEY_RE.findall(line):
                if k.split(".")[0] in sections and k not in keys:
                    (historical if is_hist else problems).append(f"{rel}: clave de configuración desconocida `{k}`")
            for env in ENV_RE.findall(line):
                if env not in code:
                    (historical if is_hist else problems).append(f"{rel}: variable de entorno sin uso en el código {env}")
            for preset in PRESET_RE.findall(line):
                if preset not in presets:
                    problems.append(f"{rel}: preset inexistente {preset}")
            for t in TEST_RE.findall(line):
                exists = (t in python_tests) if t.endswith(".py") else (f"buho_add_qtest({t}" in tests_cmake or f"NAME {t}" in tests_cmake)
                if not exists:
                    (historical if is_hist else problems).append(f"{rel}: prueba inexistente {t}")

    for p in problems:
        print("DISCREPANCIA", p)
    if args.verbose:
        for h in historical:
            print("histórico   ", h)
    print(f"{len(problems)} discrepancias; {len(historical)} referencias históricas (documentos AS-IS de la auditoría)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
