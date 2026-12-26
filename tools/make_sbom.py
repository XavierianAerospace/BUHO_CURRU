"""SBOM CycloneDX 1.5 de una carpeta instalada (Etapa 6; SEG-02, SEG-08).

Uso (lo llama `cmake --install` / CPack, ver cmake/BuhoPackaging.cmake):
    python tools/make_sbom.py --root <carpeta> --version 2.0.0 --commit <hash>
        --qt-version 6.7.3 [--python-lock Source_Py/requirements.lock.txt] --out sbom.cdx.json

Contenido:
  - la aplicación (versión y commit);
  - cada biblioteca de Qt y del runtime de MinGW presente en la carpeta, con su
    licencia (tabla de abajo; ver THIRD_PARTY_NOTICES.md);
  - si está el visor congelado, los paquetes Python de su bloqueo, con el
    SHA-256 de los archivos descargados;
  - cada archivo de la carpeta con su SHA-256.

Sin marca de tiempo ni número de serie aleatorio: la misma carpeta da el mismo
SBOM (con SOURCE_DATE_EPOCH, la fecha de ese instante).
"""
import argparse
import hashlib
import json
import os
import re
import sys
from datetime import datetime, timezone
from pathlib import Path

# Licencias de lo que despliega windeployqt (THIRD_PARTY_NOTICES.md §1).
QT_LGPL = {"expression": "LGPL-3.0-only OR GPL-3.0-only OR LicenseRef-Qt-Commercial"}
QT_GPL = {"expression": "GPL-3.0-only OR LicenseRef-Qt-Commercial"}
QT_GPL_MODULES = {"Charts", "DataVisualization"}
RUNTIME = {
    "libgcc_s_seh-1.dll": ("gcc-runtime", {"expression": "GPL-3.0-only WITH GCC-exception-3.1"}),
    "libstdc++-6.dll": ("gcc-runtime", {"expression": "GPL-3.0-only WITH GCC-exception-3.1"}),
    "libwinpthread-1.dll": ("winpthreads", {"license": {"id": "MIT"}}),
}
LOCK_LINE = re.compile(r"^(?P<name>[A-Za-z0-9_.\-]+)==(?P<version>\S+)\s+(?P<hashes>(--hash=sha256:[0-9a-f]{64}\s*)+)$")


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def license_entry(lic):
    return [lic] if "expression" in lic else [lic]


def components(root: Path, args):
    out = []
    for dll in sorted(root.glob("Qt6*.dll")):
        module = dll.stem[len("Qt6"):]
        lic = QT_GPL if module in QT_GPL_MODULES else QT_LGPL
        out.append({"type": "library", "name": f"qt6-{module.lower()}", "version": args.qt_version,
                    "purl": f"pkg:generic/qt/qt{module.lower()}@{args.qt_version}",
                    "licenses": license_entry(lic), "hashes": [{"alg": "SHA-256", "content": sha256(dll)}]})
    for name, (component, lic) in RUNTIME.items():
        f = root / name
        if f.exists():
            out.append({"type": "library", "name": f"{component}:{name}", "version": "mingw-11.2.0",
                        "licenses": license_entry(lic), "hashes": [{"alg": "SHA-256", "content": sha256(f)}]})
    if (root / "opengl32sw.dll").exists():
        out.append({"type": "library", "name": "opengl32sw (Mesa llvmpipe de Qt)", "version": args.qt_version,
                    "hashes": [{"alg": "SHA-256", "content": sha256(root / "opengl32sw.dll")}]})
    cesium = root / "PyWindow" / "cesium_app" / "static" / "Cesium" / "Cesium.js"
    if cesium.exists():   # el servidor del mapa va en el paquete desde el 2026-12-06
        head = cesium.open(encoding="utf-8", errors="replace").read(2000)
        version = re.search(r"Version (\d+\.\d+(?:\.\d+)?)", head)
        version = version.group(1) if version else "desconocida"
        out.append({"type": "library", "name": "cesium", "version": version,
                    "purl": f"pkg:npm/cesium@{version}", "licenses": [{"license": {"id": "Apache-2.0"}}],
                    "hashes": [{"alg": "SHA-256", "content": sha256(cesium)}]})
    python_components = (
        ("viewers/XAE_003_Visor", args.python_lock),
        ("PyWindow", args.map_lock),
    )
    for location, lock in python_components:
        if not lock or not (root / location).exists():
            continue
        for line in Path(lock).read_text(encoding="utf-8").splitlines():
            m = LOCK_LINE.match(line.strip())
            if not m:
                continue
            hashes = re.findall(r"sha256:([0-9a-f]{64})", m.group("hashes"))
            out.append({"type": "library", "name": m.group("name"), "version": m.group("version"),
                        "purl": f"pkg:pypi/{m.group('name')}@{m.group('version')}",
                        "hashes": [{"alg": "SHA-256", "content": h} for h in hashes],
                        "properties": [{"name": "buho:location", "value": location}]})
    return out


def files(root: Path, exclude: Path):
    out = []
    for path in sorted(p for p in root.rglob("*") if p.is_file()):
        if path.resolve() == exclude.resolve():
            continue
        rel = path.relative_to(root).as_posix()
        out.append({"type": "file", "name": rel, "hashes": [{"alg": "SHA-256", "content": sha256(path)}]})
    return out


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--root", type=Path, required=True)
    ap.add_argument("--version", required=True)
    ap.add_argument("--commit", default="")
    ap.add_argument("--qt-version", required=True)
    ap.add_argument("--python-lock")
    ap.add_argument("--map-lock")
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args(argv)
    if not args.root.is_dir():
        print(f"No existe la carpeta {args.root}", file=sys.stderr)
        return 2
    app = {"type": "application", "name": "XAE_003_Telemetry", "version": args.version,
           "licenses": [{"expression": "GPL-3.0-or-later"}],
           "copyright": "Copyright (C) 2026 Semillero XavierianAerospace"}
    if args.commit:
        app["properties"] = [{"name": "buho:git-commit", "value": args.commit}]
    metadata = {"component": app, "tools": {"components": [{"type": "application", "name": "tools/make_sbom.py"}]}}
    epoch = os.environ.get("SOURCE_DATE_EPOCH", "")
    if epoch.isdigit():
        metadata["timestamp"] = datetime.fromtimestamp(int(epoch), tz=timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    bom = {"bomFormat": "CycloneDX", "specVersion": "1.5", "version": 1, "metadata": metadata,
           "components": components(args.root, args) + files(args.root, args.out)}
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(bom, ensure_ascii=False, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(f"SBOM: {len(bom['components'])} componentes -> {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
