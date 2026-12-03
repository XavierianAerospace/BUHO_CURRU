"""REN-07 (Etapa 5): el mapa Cesium dibuja solo cuando cambia algo y no guarda
la trayectoria entera.

Se ejecuta `script.js` real en Node con un Cesium simulado (solo lo que el
script usa): se comprueba que el visor se crea con `requestRenderMode`, que
cada dato pide un dibujo y que las muestras más antiguas que la estela
(900 s) se retiran. No mide la CPU ni la GPU del navegador: eso queda
pendiente de validación con el mapa abierto.
"""
import json
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "Source_Files" / "PyWindow" / "cesium_app" / "static" / "script.js"

HARNESS = r"""
const fs = require("fs");
const vm = require("vm");
let clock = 0;                       // segundos simulados
const renders = { count: 0 };
const created = {};
class JulianDate {
  constructor(s = 0) { this.s = s; }
  static now() { return new JulianDate(clock); }
  static addSeconds(d, n, out) { out.s = d.s + n; return out; }
  static fromIso8601() { return new JulianDate(-1e12); }
}
class SampledPositionProperty {
  constructor() { this.samples = []; }
  addSample(t, p) { this.samples.push(t.s); }
  removeSamples(i) {
    this.samples = this.samples.filter(s => !(s >= i.start.s && (i.isStopIncluded ? s <= i.stop.s : s < i.stop.s)));
  }
}
const Cesium = {
  Ion: {}, JulianDate, SampledPositionProperty,
  TimeInterval: class { constructor(o) { Object.assign(this, o); } },
  Cartesian3: { fromDegrees: (a, b, c) => [a, b, c] },
  Cartesian2: class {}, HeadingPitchRange: class {},
  Color: { CYAN: { withAlpha: () => ({}) }, WHITE: {}, BLACK: { withAlpha: () => ({}) } },
  VerticalOrigin: {}, Math: { toRadians: x => x },
  UrlTemplateImageryProvider: class {
    constructor(o) {
      this.url = o.url;
      created.credit = o.credit;
      this.errorEvent = { addEventListener: fn => { created.tileListeners.push(fn); } };
    }
  },
  Viewer: class {
    constructor(id, options) {
      created.options = options;
      this.scene = { requestRender: () => { renders.count += 1; }, globe: {} };
      this.entities = { add: e => e, remove: () => {} };
      this.camera = { setView: () => {} };
      this.clock = {};
      this.imageryLayers = { addImageryProvider: () => {} };
      this.cesiumWidget = { creditContainer: { style: {} } };
      created.viewer = this;
    }
    flyTo() {}
  },
};
created.tileListeners = [];
const errors = [];
const elements = {};
const document = {
  body: { appendChild: el => { elements[el.id] = el; } },
  getElementById: id => elements[id] || null,
  createElement: tag => ({ tag, style: {}, attrs: {}, setAttribute(k, v) { this.attrs[k] = v; } }),
};
const window = {};
const context = { window, Cesium, console: { log() {}, error: (...a) => errors.push(a.map(String).join(" ")) }, document };
vm.createContext(context);
// La trayectoria es una variable del script: se expone para la prueba.
vm.runInContext(fs.readFileSync(process.argv[2], "utf8") + ";globalThis.__path = () => flightPath;", context);
if (errors.some(e => e.includes("startup failed"))) { console.log(JSON.stringify({ startupError: errors })); process.exit(0); }
// COM-11: dos teselas que fallan (TileServer-GL caído).
const rendersBeforeError = renders.count;
created.tileListeners.forEach(fn => { fn({ message: "404" }); fn({ message: "404" }); });
const problem = elements["map-problem"] || null;
const tile = {
  listeners: created.tileListeners.length,
  shown: !!problem,
  role: problem ? problem.attrs.role : null,
  text: problem ? problem.textContent : null,
  rendered: renders.count > rendersBeforeError,
  consoleErrors: errors.length,
};
const before = renders.count;
const n = 2000;                       // 2000 s a 1 Hz
for (let i = 0; i < n; i++) {
  clock = i;
  window.updateTelemetryFromPython({ latitude: 4.6, longitude: -74.0, altitude: i });
}
const samples = context.__path().samples;
console.log(JSON.stringify({
  requestRenderMode: created.options.requestRenderMode === true,
  infiniteRenderTimeChange: created.options.maximumRenderTimeChange === Infinity,
  rendersPerSample: (renders.count - before) / n,
  samples: samples.length,
  oldest: Math.min(...samples),
  tile,
  credit: created.credit || null,
  creditDisplay: created.viewer.cesiumWidget.creditContainer.style.display || null,
}));
"""


@pytest.fixture(scope="module")
def node():
    exe = shutil.which("node")
    if not exe:
        pytest.skip("Node.js no está instalado")
    return exe


def run_harness(node, tmp_path):
    harness = tmp_path / "harness.js"
    harness.write_text(HARNESS, encoding="utf-8")
    out = subprocess.run([node, str(harness), str(SCRIPT)], capture_output=True, text=True, timeout=60)
    assert out.returncode == 0, out.stderr
    return json.loads(out.stdout.strip().splitlines()[-1])


def test_viewer_renders_on_demand(node, tmp_path):
    r = run_harness(node, tmp_path)
    assert r["requestRenderMode"] is True
    assert r["infiniteRenderTimeChange"] is True
    assert r["rendersPerSample"] == 1.0


def test_old_samples_are_pruned(node, tmp_path):
    r = run_harness(node, tmp_path)
    # 2000 s de datos y una estela de 900 s: se guardan ~905 s más lo que
    # se acumula entre dos limpiezas (200 muestras), no las 2000.
    assert r["samples"] <= 905 + 200 + 1
    assert r["oldest"] >= 2000 - 905 - 200 - 1


def test_missing_tiles_are_shown_on_the_page(node, tmp_path):
    """COM-11: sin TileServer-GL el mapa lo dice en la página (antes, un globo azul
    y el error solo en la consola). Un solo aviso aunque fallen muchas teselas."""
    r = run_harness(node, tmp_path)
    assert "startupError" not in r
    tile = r["tile"]
    assert tile["listeners"] == 1
    assert tile["shown"] and tile["role"] == "alert"
    assert "TileServer-GL" in tile["text"] and "127.0.0.1:8080" in tile["text"]
    assert tile["rendered"]
    assert tile["consoleErrors"] == 1


def test_map_attribution_is_visible(node, tmp_path):
    # SEG-02: los datos del mapa (OpenStreetMap, ODbL; OpenMapTiles/MapTiler)
    # exigen atribución visible; antes se ocultaba el contenedor de créditos.
    r = run_harness(node, tmp_path)
    assert r["creditDisplay"] != "none"
    assert "OpenStreetMap contributors" in r["credit"]
    assert "OpenMapTiles" in r["credit"]
