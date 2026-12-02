"""Bloqueo de dependencias Python con hashes (Etapa 6; DEP-02, SEG-08).

Uso:
    python -m pip download -r requirements.txt -d <carpeta> --prefer-binary
    python tools/lock_requirements.py <carpeta> --source requirements.txt --out requirements.lock.txt

Escribe una línea por paquete descargado (incluidas las dependencias
transitivas) con su versión exacta y el SHA-256 del archivo, para instalar con

    python -m pip install --require-hashes -r requirements.lock.txt

Los hashes son los de los archivos descargados en ESTE equipo: ruedas para
Windows x64 y la versión de Python con la que se ejecutó `pip download`. En
otra plataforma pip elegiría otros archivos y habría que regenerar el bloqueo.
"""
import argparse
import hashlib
import platform
import re
import sys
from pathlib import Path

# nombre-versión(-etiquetas).whl  o  nombre-versión.tar.gz / .zip
WHEEL = re.compile(r"^(?P<name>[A-Za-z0-9_.]+?)-(?P<version>[0-9][^-]*)-.+\.whl$")
SDIST = re.compile(r"^(?P<name>[A-Za-z0-9_.\-]+?)-(?P<version>[0-9][A-Za-z0-9_.+!]*)\.(tar\.gz|zip)$")


def canonical(name: str) -> str:
    return re.sub(r"[-_.]+", "-", name).lower()


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def entries(folder: Path):
    found = {}
    for f in sorted(folder.iterdir()):
        m = WHEEL.match(f.name) or SDIST.match(f.name)
        if not m:
            raise SystemExit(f"Archivo no reconocido en {folder}: {f.name}")
        name, version = canonical(m.group("name")), m.group("version")
        if name in found and found[name][0] != version:
            raise SystemExit(f"Dos versiones de {name}: {found[name][0]} y {version}")
        found.setdefault(name, (version, []))[1].append((f.name, sha256(f)))
    return found


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("folder", type=Path, help="carpeta de pip download")
    ap.add_argument("--source", required=True, help="requirements.txt de origen (solo para el comentario)")
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args(argv)
    found = entries(args.folder)
    lines = [
        f"# Generado por tools/lock_requirements.py a partir de {args.source}.",
        f"# Python {platform.python_version()} ({sys.platform}, {platform.machine()}): los hashes son de los",
        "# archivos descargados para esta plataforma. Instalar con:",
        "#   python -m pip install --require-hashes -r <este archivo>",
        "",
    ]
    for name in sorted(found):
        version, files = found[name]
        hashes = " ".join(f"--hash=sha256:{h}" for _, h in sorted(files))
        lines.append(f"{name}=={version} {hashes}")
    args.out.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(found)} paquetes -> {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
