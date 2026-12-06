# Hook de arranque de PyInstaller para el visor congelado XAE_003_Telemetry_Visor.
#
# Sin GPU (máquinas virtuales, escritorio remoto, Windows Sandbox) Qt recurre a
# OpenGL por software y carga opengl32sw.dll por nombre con LoadLibrary, que solo
# busca junto al .exe, en System32 y en PATH. En el visor congelado la DLL está en
# _internal/PyQt6/Qt6/bin y no la encontraba: la ventana quedaba en blanco
# (Test_Results R-171). Se añade esa carpeta al final de PATH.
#
# No se usa QT_OPENGL_DLL: Qt la toma como LA biblioteca OpenGL aunque haya GPU, y
# entonces Qt dibujaba con opengl32sw mientras PyOpenGL (pyqtgraph) llamaba al
# opengl32.dll del sistema: la vista 3D de actitud quedaba en negro con
# GL_INVALID_OPERATION también en equipos con GPU (R-172).
import os
import sys

_bin = os.path.join(getattr(sys, "_MEIPASS", ""), "PyQt6", "Qt6", "bin")
if os.path.isfile(os.path.join(_bin, "opengl32sw.dll")):
    os.environ["PATH"] = os.environ.get("PATH", "") + os.pathsep + _bin
