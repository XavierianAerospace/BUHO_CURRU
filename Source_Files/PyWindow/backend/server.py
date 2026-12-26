from flask import Flask, Response, abort, redirect, render_template, send_from_directory
import os


def create_app(mbtiles_path, static_folder, template_folder):
    raster = None
    if mbtiles_path:
        from backend.mbtiles_server import MBTilesReader

        reader = MBTilesReader(mbtiles_path)
        if reader.mime_type:
            raster = reader

    app = Flask(__name__, static_folder=static_folder, template_folder=template_folder)
    tileserver_host = os.environ.get("FRECCIA_TILESERVER_HOST", "127.0.0.1")
    tileserver_port = os.environ.get("FRECCIA_TILESERVER_PORT", "8080")
    tileserver_style = os.environ.get("FRECCIA_TILESERVER_STYLE", "basic-preview")
    tileserver_base_url = f"http://{tileserver_host}:{tileserver_port}/styles/{tileserver_style}"

    @app.route("/")
    def index():
        return render_template(
            "index.html",
            tileserver_base_url="/tile" if raster else tileserver_base_url,
            raster_max_zoom=raster.max_zoom if raster else None,
        )

    @app.route("/tile/<int:z>/<int:x>/<int:y>")
    @app.route("/tile/<int:z>/<int:x>/<int:y>.png")
    def get_tile(z, x, y):
        if raster:
            data = raster.get_tile(z, x, y)
            if data is None:
                abort(404)
            return Response(data, mimetype=raster.mime_type, headers={"Cache-Control": "public, max-age=3600"})
        return redirect(f"{tileserver_base_url}/{z}/{x}/{y}.png", code=302)

    @app.route("/static/Cesium/<path:path>")
    def serve_cesium(path):
        cesium_path = os.path.join(static_folder, "Cesium")
        return send_from_directory(cesium_path, path)

    app.config["MAP_USES_TILESERVER"] = raster is None
    return app
