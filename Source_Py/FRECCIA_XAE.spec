# -*- mode: python ; coding: utf-8 -*-

from pathlib import Path

ROOT = Path(SPECPATH).resolve().parent
SRC = ROOT / "Source_Py"
a = Analysis(
    [str(SRC / "client_viewer.py")],
    pathex=[str(ROOT / "Source_Files" / "PyWindow")],
    binaries=[],
    datas=[(str(SRC / "Map" / "assets"), "Map/assets"), (str(SRC / "CoheteGUI.STL"), ".")],
    hiddenimports=[],
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=[],
    noarchive=False,
    optimize=0,
)
pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    a.binaries,
    a.datas,
    [],
    name='FRECCIA_XAE',
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=True,
    upx_exclude=[],
    runtime_tmpdir=None,
    console=globals().get("VIEWER_CONSOLE", True),
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch=None,
    codesign_identity=None,
    entitlements_file=None,
    icon=str(ROOT / "assets" / "logo_xae.ico"),
)
