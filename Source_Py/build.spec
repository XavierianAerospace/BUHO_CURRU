# -*- mode: python ; coding: utf-8 -*-
# Entrada histórica sin consola para la especificación onefile.
from pathlib import Path

VIEWER_CONSOLE = False
spec = Path(SPECPATH) / "FRECCIA_XAE.spec"
exec(compile(spec.read_bytes(), str(spec), "exec"), globals())
