"""Serves the exported develop snapshot's Cesium page (backend/server.py) on localhost only,
without TileServer-GL, to observe browser-side behaviour (console + network)."""
import sys
from pathlib import Path

snap = Path(sys.argv[1]).resolve() / "Source_Files" / "PyWindow"
sys.path.insert(0, str(snap))
from backend.server import create_app  # noqa: E402

app = create_app("unused.mbtiles",
                 str(snap / "cesium_app" / "static"),
                 str(snap / "cesium_app" / "templates"))
app.run(host="127.0.0.1", port=int(sys.argv[2]), debug=False, use_reloader=False)
