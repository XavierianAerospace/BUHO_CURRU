# Hook de arranque de PyInstaller para el visor congelado FRECCIA_XAE.
#
# Sin GPU (máquinas virtuales, escritorio remoto, Windows Sandbox) Qt recurre a
# OpenGL por software y carga opengl32sw.dll por nombre con LoadLibrary, que solo
# busca junto al .exe, en System32 y en PATH. En el visor congelado la DLL está en
# _internal/PyQt6/Qt6/bin y no la encontraba: la ventana quedaba en blanco
# (Test_Results R-171). QT_OPENGL_DLL le da la ruta; solo se usa cuando Qt elige
# OpenGL por software y no pisa un valor puesto por el usuario.
import os
import sys

_dll = os.path.join(getattr(sys, "_MEIPASS", ""), "PyQt6", "Qt6", "bin", "opengl32sw.dll")
if os.path.isfile(_dll):
    os.environ.setdefault("QT_OPENGL_DLL", _dll)
