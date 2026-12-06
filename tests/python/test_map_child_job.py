"""El servidor del mapa ata TileServer-GL a su propio proceso (R-177).

Con el Python de Microsoft Store, los hijos del servidor del mapa salen del Job
Object de la aplicación: tras un cierre forzado, TileServer-GL (node.exe) quedaba
vivo. popen_bound_to_this_process los mete en un Job Object propio que se cierra
con el proceso. Se prueba con procesos reales: un «servidor» que lanza, como
tileserver-gl.cmd, cmd /c con un nieto de larga duración (ping.exe, un ejecutable
normal como node.exe) y que se mata de golpe.

El nieto no puede ser un Python de Microsoft Store: Windows lo arranca a través de
su servicio de activación de aplicaciones, fuera de cualquier Job Object.
"""
import ctypes
import os
import subprocess
import sys
import textwrap
import time
from ctypes import wintypes

import pytest

from conftest import REPO

MAIN = REPO / "Source_Files" / "PyWindow" / "main.py"

pytestmark = pytest.mark.skipif(os.name != "nt", reason="Job Objects de Windows")


class _Entry(ctypes.Structure):
    _fields_ = [("dwSize", wintypes.DWORD), ("cntUsage", wintypes.DWORD), ("th32ProcessID", wintypes.DWORD),
                ("th32DefaultHeapID", ctypes.c_size_t), ("th32ModuleID", wintypes.DWORD),
                ("cntThreads", wintypes.DWORD), ("th32ParentProcessID", wintypes.DWORD),
                ("pcPriClassBase", ctypes.c_long), ("dwFlags", wintypes.DWORD), ("szExeFile", ctypes.c_wchar * 260)]


def children_of(pid, name):
    kernel32 = ctypes.WinDLL("kernel32")
    kernel32.CreateToolhelp32Snapshot.restype = ctypes.c_void_p
    snap = kernel32.CreateToolhelp32Snapshot(0x2, 0)   # TH32CS_SNAPPROCESS
    entry = _Entry()
    entry.dwSize = ctypes.sizeof(_Entry)
    found = []
    try:
        ok = kernel32.Process32FirstW(ctypes.c_void_p(snap), ctypes.byref(entry))
        while ok:
            if entry.th32ParentProcessID == pid and entry.szExeFile.lower() == name:
                found.append(entry.th32ProcessID)
            ok = kernel32.Process32NextW(ctypes.c_void_p(snap), ctypes.byref(entry))
    finally:
        kernel32.CloseHandle(ctypes.c_void_p(snap))
    return found


def alive(pid):
    kernel32 = ctypes.WinDLL("kernel32")
    kernel32.OpenProcess.restype = ctypes.c_void_p
    handle = kernel32.OpenProcess(0x1000 | 0x00100000, False, pid)   # QUERY_LIMITED | SYNCHRONIZE
    if not handle:
        return False
    try:
        return kernel32.WaitForSingleObject(ctypes.c_void_p(handle), 0) == 0x102   # WAIT_TIMEOUT: sigue vivo
    finally:
        kernel32.CloseHandle(ctypes.c_void_p(handle))


def run_server_and_kill_it(launcher):
    """Devuelve si el nieto sigue vivo tras matar de golpe al «servidor»."""
    server = textwrap.dedent(f"""
        import ast, os, subprocess, sys, time
        src = open(r"{MAIN}", encoding="utf-8").read()
        tree = ast.parse(src)
        keep = [n for n in tree.body if (isinstance(n, ast.FunctionDef) and n.name == "popen_bound_to_this_process")
                or (isinstance(n, ast.Assign) and any(getattr(t, "id", "") == "_CHILD_JOBS" for t in n.targets))]
        ns = {{"os": os, "subprocess": subprocess}}
        exec(compile(ast.Module(body=keep, type_ignores=[]), "main", "exec"), ns)
        # Como tileserver-gl.cmd: cmd /c lanza el proceso que de verdad sirve.
        p = {launcher}(["cmd", "/c", "ping", "-n", "120", "127.0.0.1"],
                                              stdout=subprocess.DEVNULL)
        print(p.pid, flush=True)
        time.sleep(120)
    """)
    parent = subprocess.Popen([sys.executable, "-c", server], stdout=subprocess.PIPE, text=True)
    grandchildren = []
    try:
        cmd_pid = int(parent.stdout.readline())
        deadline = time.monotonic() + 10
        while not grandchildren and time.monotonic() < deadline:
            grandchildren = children_of(cmd_pid, "ping.exe")
            time.sleep(0.1)
        assert grandchildren and alive(grandchildren[0])
        parent.kill()   # cierre forzado: no corre ningún código de limpieza
        parent.wait(10)
        # Con el Python de Microsoft Store, el proceso que se mata es el lanzador: el
        # intérprete real termina con él. Se espera a que desaparezca el nieto.
        deadline = time.monotonic() + 15
        while alive(grandchildren[0]) and time.monotonic() < deadline:
            time.sleep(0.1)
        return alive(grandchildren[0])
    finally:
        if parent.poll() is None:
            parent.kill()
        for pid in grandchildren:
            if alive(pid):
                subprocess.run(["taskkill", "/F", "/PID", str(pid)], capture_output=True)


def test_grandchild_dies_when_the_map_server_is_killed():
    assert not run_server_and_kill_it('ns["popen_bound_to_this_process"]'), "el nieto sobrevivió"


def test_control_plain_popen_leaves_the_grandchild_alive():
    """Lo que pasaba antes: con Popen sin más, el nieto sobrevive al cierre forzado."""
    assert run_server_and_kill_it("subprocess.Popen")


def test_tileserver_uses_the_bound_launcher():
    source = MAIN.read_text(encoding="utf-8")
    assert "process = popen_bound_to_this_process(" in source
