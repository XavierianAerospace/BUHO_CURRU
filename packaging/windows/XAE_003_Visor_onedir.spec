# -*- mode: python ; coding: utf-8 -*-
# Visor XAE_003_Visor para el paquete de Windows (Etapa 6; Documento 13 §2).
#
# Modo onedir: un ejecutable con sus bibliotecas en una carpeta. El modo
# --onefile de Source_Py/FRECCIA_XAE.spec se descartó para el paquete porque
# extrae todo a %TEMP% en cada arranque (lento, falsos positivos del antivirus;
# origen de DAT-12). Los .spec de Source_Py no se tocan.
#
#   python -m pip install --require-hashes -r Source_Py/requirements.lock.txt
#   python -m PyInstaller packaging/windows/XAE_003_Visor_onedir.spec --distpath <dist> --workpath <work>
#
# Resultado: <dist>/XAE_003_Visor/XAE_003_Visor.exe; el paquete lo instala en
# viewers/XAE_003_Visor (BUHO_VIEWER_DIST_DIR), donde la aplicación lo busca.
# Sin UPX (falsos positivos). El icono es el logo de XAE (assets/logo_xae.ico).
import os

SRC = os.path.abspath(os.path.join(SPECPATH, '..', '..', 'Source_Py'))

a = Analysis(
    [os.path.join(SRC, 'client_viewer.py')],
    pathex=[SRC, os.path.join(SRC, '..', 'Source_Files', 'PyWindow')],
    binaries=[],
    # Solo el logo: el mapa 2D (Leaflet) ya no está en el visor (2026-12-05).
    datas=[(os.path.join(SRC, 'Map', 'assets', 'logo_xae.png'), os.path.join('Map', 'assets')),
           (os.path.join(SRC, 'CoheteGUI.STL'), '.')],   # modelo por defecto (ARQ-04)
    hiddenimports=[
        'PyQt6.QtWebEngineWidgets',
        'PyQt6.QtWebEngineCore',
        'pyqtgraph.opengl',
        'trimesh',
        'stl',
    ],
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[os.path.join(SPECPATH, 'rthook_opengl32sw.py')],   # OpenGL por software sin GPU (R-171)
    excludes=['tkinter'],
    noarchive=False,
    optimize=0,
)
pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    [],
    exclude_binaries=True,
    name='XAE_003_Visor',
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=False,
    icon=os.path.join(SPECPATH, '..', '..', 'assets', 'logo_xae.ico'),
    console=True,   # como Source_Py/FRECCIA_XAE.spec: su salida va al registro del supervisor
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch=None,
    codesign_identity=None,
    entitlements_file=None,
)
coll = COLLECT(
    exe,
    a.binaries,
    a.datas,
    strip=False,
    upx=False,
    upx_exclude=[],
    name='XAE_003_Visor',
)
