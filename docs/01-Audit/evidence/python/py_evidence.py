"""Python-side evidence for the BUHO_CURRU audit (runs against the exported develop snapshot).

E8  - Source_Py/client_viewer.py framing: replicates lines 1185-1214 verbatim in logic
      (recv -> decode -> splitlines per chunk, no carry-over buffer).
E9  - Source_Files/PyWindow/main.py framing (buffered) for comparison, imported from the snapshot.
E10 - Flask app (backend/server.py) routes via the Flask test client.
E11 - AST scan: unused imports / modules never imported anywhere.
"""
import ast
import os
import socket
import sys
from pathlib import Path

SNAP = Path(sys.argv[1]).resolve()
LINE = "4.62834567,-74.06412345,2026-11-20,15:00:00.000,1.00,9,0.90,1.50,-2.25,10.00,45.00,45.00,45.00,45.00,123.45,752.00,18.00\n"


def legacy_viewer_parse(chunks):
    """Same algorithm as Source_Py/client_viewer.py::_client_worker (no buffering between recv calls)."""
    results = []
    for data in chunks:
        lines = data.decode("utf-8", errors="ignore").splitlines()
        for line in lines:
            line = line.strip()
            if not line:
                continue
            parts = line.split(',')
            if len(parts) < 10:
                results.append(("skipped", line[:40]))
                continue
            try:
                lat = float(parts[0]); lon = float(parts[1])
                roll = float(parts[7]) if parts[7] != '' else 0.0
                pitch = float(parts[8]) if parts[8] != '' else 0.0
                yaw = float(parts[9]) if parts[9] != '' else 0.0
                results.append(("emitted", (lat, lon, roll, pitch, yaw)))
            except Exception as e:  # noqa: BLE001 - mirrors production
                results.append(("parse_error", str(e)))
    return results


def real_socket_chunks(split_at):
    """Send one telemetry line through a real TCP loopback pair, split in two writes."""
    srv = socket.socket(); srv.bind(("127.0.0.1", 0)); srv.listen(1)
    cli = socket.create_connection(srv.getsockname()); conn, _ = srv.accept()
    payload = LINE.encode()
    conn.sendall(payload[:split_at]);
    first = cli.recv(4096)
    conn.sendall(payload[split_at:])
    second = cli.recv(4096)
    for s in (conn, cli, srv):
        s.close()
    return [first, second]


print("=== E8: legacy viewer (Source_Py/client_viewer.py) with a line split across two TCP reads ===")
for split_at in (5, 60):
    chunks = real_socket_chunks(split_at)
    print(f"  split at byte {split_at}: recv sizes = {[len(c) for c in chunks]}")
    for r in legacy_viewer_parse(chunks):
        print("   ", r)
print("  expected single record: ('emitted', (4.62834567, -74.06412345, 1.5, -2.25, 10.0))")

print("\n=== E9: PyWindow/main.py buffered parser on the same split ===")
sys.path.insert(0, str(SNAP / "Source_Files" / "PyWindow"))
import main as pywindow_main  # noqa: E402  (only stdlib at import time)
buf = ""
for chunk in real_socket_chunks(5):
    buf += chunk.decode("utf-8", errors="ignore")
    while "\n" in buf:
        line, buf = buf.split("\n", 1)
        p = pywindow_main.parse_telemetry_line(line)
        print("   parsed:", {k: p[k] for k in ("latitude", "longitude", "altitude", "roll")} if p else p)

print("\n=== E10: Flask routes (backend/server.py) ===")
from backend.server import create_app  # noqa: E402
static = SNAP / "Source_Files" / "PyWindow" / "cesium_app" / "static"
templ = SNAP / "Source_Files" / "PyWindow" / "cesium_app" / "templates"
app = create_app("unused.mbtiles", str(static), str(templ))
c = app.test_client()
for url in ["/", "/tile/3/2/1", "/static/Cesium/Cesium.js", "/static/Cesium/../script.js",
            "/static/Cesium/..%2F..%2Ftemplates%2Findex.html", "/static/script.js"]:
    r = c.get(url)
    loc = r.headers.get("Location", "")
    print(f"  GET {url:50s} -> {r.status_code} {('-> ' + loc) if loc else ''} ({len(r.data)} bytes)")
print("  URL rules:", sorted(str(r) for r in app.url_map.iter_rules()))

print("\n=== E11: AST scan of Python sources (unused imports) ===")
py_files = [p for p in SNAP.rglob("*.py")
            if not ({"static", "build", "docs"} & set(p.relative_to(SNAP).parts))]
for p in sorted(py_files):
    try:
        tree = ast.parse(p.read_text(encoding="utf-8", errors="replace"))
    except SyntaxError as e:
        print(f"  {p.relative_to(SNAP)}: SYNTAX ERROR {e}")
        continue
    imported = {}
    for node in ast.walk(tree):
        if isinstance(node, ast.Import):
            for a in node.names:
                imported[(a.asname or a.name).split(".")[0]] = node.lineno
        elif isinstance(node, ast.ImportFrom):
            for a in node.names:
                imported[a.asname or a.name] = node.lineno
    names = {n.id for n in ast.walk(tree) if isinstance(n, ast.Name)} | \
            {n.value.id for n in ast.walk(tree) if isinstance(n, ast.Attribute) and isinstance(n.value, ast.Name)}
    unused = sorted(f"{k}(L{v})" for k, v in imported.items() if k not in names and k != "*")
    print(f"  {str(p.relative_to(SNAP)):45s} lines={len(p.read_text(encoding='utf-8', errors='replace').splitlines()):5d} unused_imports={unused}")
