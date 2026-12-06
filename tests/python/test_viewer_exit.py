"""Salida del visor sin el desmontaje de WebEngine (R-172).

Con el mapa 3D cargado, el visor terminaba en 0xC0000409 al cerrarlo (Chromium
falla en DLL_PROCESS_DETACH) y la aplicación lo reiniciaba por «fallo». Ahora sale
con TerminateProcess en Windows: el código y lo escrito tienen que llegar igual.
"""
import subprocess
import sys
import textwrap

from conftest import REPO

SOURCE = REPO / "Source_Py" / "client_viewer.py"


def run_exit(code):
    script = textwrap.dedent(f"""
        import ast, os, sys
        src = open(r"{SOURCE}", encoding="utf-8").read()
        tree = ast.parse(src)
        fn = next(n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == "_exit_without_teardown")
        ns = {{"sys": sys, "os": os}}
        exec(compile(ast.Module(body=[fn], type_ignores=[]), "visor", "exec"), ns)
        sys.stdout.write("salida pendiente")      # sin salto de línea: queda en el búfer
        ns["_exit_without_teardown"]({code})
        print("no debería llegar aquí")
    """)
    return subprocess.run([sys.executable, "-c", script], capture_output=True, text=True, timeout=30)


def test_exit_code_and_pending_output_survive():
    result = run_exit(0)
    assert result.returncode == 0
    assert result.stdout == "salida pendiente"


def test_a_failure_code_is_kept():
    assert run_exit(3).returncode == 3


def test_viewer_window_is_not_deleted_inside_the_event_loop():
    source = SOURCE.read_text(encoding="utf-8")
    assert "WA_DeleteOnClose, True" not in source
    assert "_exit_without_teardown(code)" in source
