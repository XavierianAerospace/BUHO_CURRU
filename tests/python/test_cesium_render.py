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
  Cartesian3: { fromDegrees: (a, b, c) => { created.lastPosition = [a, b, c]; return [a, b, c]; }, distance: () => 250000 },
  Cartesian2: class {}, HeadingPitchRange: class { constructor(h, p, r) { this.range = r; } },
  Matrix4: { IDENTITY: "identidad" },
  // «visible» lo decide la prueba: latitud > 0 = a la vista; < 0 = tras la Tierra.
  EllipsoidalOccluder: class { isPointVisible(p) { return p[1] > 0; } },
  SceneTransforms: { worldToWindowCoordinates: () => created.screen },
  Color: { CYAN: { withAlpha: () => ({}) }, WHITE: {}, LIME: {}, ORANGE: { withAlpha: () => ({}) }, BLACK: { withAlpha: () => ({}) } },
  VerticalOrigin: {}, HorizontalOrigin: { LEFT: 1, RIGHT: -1, CENTER: 0 }, Math: { toRadians: x => x },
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
      this.scene = { requestRender: () => { renders.count += 1; },
                     globe: { ellipsoid: { maximumRadius: 6371000 } }, camera: {},
                     canvas: { clientWidth: 100, clientHeight: 100 } };
      this.useDefaultRenderLoop = true;
      this.container = { addEventListener: (name, fn) => { created.events[name] = fn; } };
      this.resize = () => {};
      this.render = () => { created.idleRenders += 1; };
      this.entities = { add: e => e, remove: () => {} };
      this.camera = { setView: () => {}, positionWC: [], lookAtTransform: () => {},
                      lookAt: (p, o) => { created.recentered.push(o.range); } };
      this.clock = {};
      this.imageryLayers = { addImageryProvider: () => {} };
      this.cesiumWidget = { creditContainer: { style: {} } };
      created.viewer = this;
    }
    flyTo() {}
  },
};
created.tileListeners = [];
created.events = {};
created.idleRenders = 0;
created.screen = { x: 50, y: 50 };
created.recentered = [];
// Reloj de la página: los temporizadores se disparan a mano.
let ms = 0;
const timers = { once: [], every: [] };
const errors = [];
const elements = {};
const document = {
  body: { appendChild: el => { elements[el.id] = el; } },
  getElementById: id => elements[id] || null,
  createElement: tag => ({ tag, style: {}, attrs: {}, setAttribute(k, v) { this.attrs[k] = v; } }),
};
const window = {};
const context = { window, URLSearchParams, performance: { now: () => ms },
  setTimeout: fn => { timers.once.push(fn); return timers.once.length; }, clearTimeout: id => { timers.once[id - 1] = null; },
  setInterval: (fn, every) => { timers.every.push({ fn, every }); }, Cesium, console: { log() {}, error: (...a) => errors.push(a.map(String).join(" ")) }, document };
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
// REN-07: en reposo se apaga el bucle continuo y quedan 10 revisiones por segundo.
const fire = () => { const t = timers.once; timers.once = []; t.forEach(fn => fn && fn()); };
const loop = { start: created.viewer.useDefaultRenderLoop };
timers.every[0].fn();
loop.idleWhileActive = created.idleRenders;
fire();
loop.afterStart = created.viewer.useDefaultRenderLoop;
timers.every[0].fn();
loop.idleRenders = created.idleRenders;
loop.everyMs = timers.every[0].every;
created.events.wheel({});
loop.onWheel = created.viewer.useDefaultRenderLoop;
fire();
loop.afterWheel = created.viewer.useDefaultRenderLoop;
created.events.pointermove({ buttons: 0 });
loop.onHover = created.viewer.useDefaultRenderLoop;
// Seguimiento: solo si se perdió de vista y nadie toca el mapa.
const labelText = () => vm.runInContext("rocketEntity.label.text", context);
const at = lat => window.updateTelemetryFromPython({ latitude: lat, longitude: 0, altitude: 1, roll: 1, pitch: 2, yaw: 3 });
at(4); at(5);
const follow = { visible: created.recentered.length };
at(-5);
follow.justTouched = created.recentered.length;
ms = 16000;
at(-5);
at(-6);   // sigue perdido: se recentra otra vez a la MISMA distancia
follow.lost = created.recentered.length;
follow.ranges = created.recentered.slice();
created.viewer.trackedEntity = {};
at(-5);
follow.tracked = created.recentered.length;
created.viewer.trackedEntity = undefined;
created.screen = { x: 98, y: 5 };   // en la esquina: el rótulo no cabe
at(5);
follow.corner = created.recentered.length;
created.screen = { x: 50, y: 50 };
created.viewer.trackedEntity = undefined;
const description = vm.runInContext("rocketEntity.description", context);
window.updateTelemetryFromPython({ latitude: 4, longitude: 0, altitude: null });
const missing = { label: labelText(), card: vm.runInContext("rocketEntity.description", context),
                  height: created.lastPosition[2] };
// Modo vuelo: rampa, caída estimada y, al aterrizar, la posición en tierra.
const shown = () => Object.fromEntries(Object.entries(vm.runInContext("flightEntities", context))
  .filter(([, e]) => e.show).map(([id, e]) => [id, [e.position[0], e.position[1], e.ellipse ? e.ellipse.semiMajorAxis : null]]));
const pad = { lat: 4.6286, lon: -74.0646 };
window.updateFlightFromPython({ phase: "descent", pad, last_position: { lat: 4.63, lon: -74.06 }, landing: { lat: 4.64, lon: -74.05, radius_m: 80 } });
const flight = { descent: shown() };
window.updateFlightFromPython({ phase: "landed", pad, last_position: { lat: 4.65, lon: -74.04 }, landing: null });
flight.landed = shown();
window.resetTelemetryFromPython();
flight.reset = shown();
const before = renders.count;
const n = 2000;                       // 2000 s a 1 Hz
for (let i = 0; i < n; i++) {
  clock = i;
  window.updateTelemetryFromPython({ latitude: 4.6, longitude: -74.0, altitude: i });
}
const samples = context.__path().samples;
const rendersPerSample = (renders.count - before) / n;
// Encuadre automático: del despegue al aterrizaje, en órbita y con el mapa tocado.
window.resetTelemetryFromPython();
created.recentered.length = 0;
const frame = [];
const step = (lat, lon, alt, landing) => {
  window.updateFlightFromPython({ phase: "ascent", pad, last_position: null, landing: landing || null });
  window.updateTelemetryFromPython({ latitude: lat, longitude: lon, altitude: alt });
  frame.push(created.recentered.slice());
  created.recentered.length = 0;
};
step(pad.lat, pad.lon, 0);            // en la rampa: de cerca
step(pad.lat, pad.lon, 1000);         // cabe: la cámara no se mueve
step(pad.lat, pad.lon, 3000);         // no cabe: se aleja
step(pad.lat, pad.lon, 100, { lat: pad.lat + 0.1, lon: pad.lon, radius_m: 500 });   // la caída, a 11 km
step(pad.lat, pad.lon + 90, 400000);  // en órbita: el seguimiento de siempre, si se pierde de vista
created.screen = { x: 500, y: 50 };
step(pad.lat, pad.lon + 91, 400000);
created.screen = { x: 50, y: 50 };
window.resetTelemetryFromPython();
created.screen = { x: 500, y: 50 };   // ventana muy ancha: cabe por distancia y no se ve
created.recentered.length = 0;
const wide = [];
for (let i = 0; i < 4; i++) { step(pad.lat, pad.lon, 900); wide.push(...frame.pop()); }
created.screen = { x: 50, y: 50 };
window.resetTelemetryFromPython();
created.recentered.length = 0;
step(pad.lat, pad.lon, 10);           // de vuelta: otra vez de cerca
created.events.wheel({});
step(pad.lat, pad.lon, 9000);         // la persona movió el mapa: manda ella
console.log(JSON.stringify({
  frame, wide,
  requestRenderMode: created.options.requestRenderMode === true,
  infiniteRenderTimeChange: created.options.maximumRenderTimeChange === Infinity,
  rendersPerSample,
  samples: samples.length,
  oldest: Math.min(...samples),
  loop, follow, description, missing, flight,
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
    out = subprocess.run([node, str(harness), str(SCRIPT)], capture_output=True, text=True,
                         encoding="utf-8", timeout=60)
    assert out.returncode == 0, out.stderr
    return json.loads(out.stdout.strip().splitlines()[-1])


def test_viewer_renders_on_demand(node, tmp_path):
    r = run_harness(node, tmp_path)
    assert r["requestRenderMode"] is True
    assert r["infiniteRenderTimeChange"] is True
    assert r["rendersPerSample"] == 1.0


def test_continuous_loop_only_runs_while_the_map_is_moved(node, tmp_path):
    """REN-07: requestRenderMode no bastaba; el bucle de Cesium gastaba un 13 % de
    un núcleo en reposo (medido en el equipo, 2026-12-12)."""
    loop = run_harness(node, tmp_path)["loop"]
    assert loop == {"start": True, "idleWhileActive": 0, "afterStart": False, "idleRenders": 1, "everyMs": 100,
                    "onWheel": True, "afterWheel": False, "onHover": False}


def test_map_recentres_only_when_the_rocket_is_lost(node, tmp_path):
    follow = run_harness(node, tmp_path)["follow"]
    assert follow["visible"] == 0       # a la vista: no se toca la cámara
    assert follow["justTouched"] == 0   # la persona movió el mapa hace menos de 15 s
    # La distancia que eligió la persona (la medida al mover el mapa), sin acercarse cada vez.
    assert follow["lost"] == 2 and follow["ranges"] == [250000, 250000]
    assert follow["corner"] == 3        # en el borde del mapa también
    assert follow["tracked"] == 2       # siguiéndolo con doble clic: manda Cesium


def test_missing_values_are_not_shown_as_zero(node, tmp_path):
    """Sin altura el mapa decía «Alt 0.0 m»: un dato inventado (UI-01)."""
    missing = run_harness(node, tmp_path)["missing"]
    assert missing["label"].endswith("Alt —")
    assert "<b>Altura:</b> —" in missing["card"] and "<b>Roll:</b> —" in missing["card"]
    assert missing["height"] == 1       # el punto sigue a la última altura conocida


def test_flight_markers_follow_the_phase(node, tmp_path):
    flight = run_harness(node, tmp_path)["flight"]
    assert flight["descent"] == {"pad": [-74.0646, 4.6286, None], "landing": [-74.05, 4.64, 80]}
    assert flight["landed"] == {"pad": [-74.0646, 4.6286, None], "last": [-74.04, 4.65, None]}
    assert flight["reset"] == {}


def test_map_frames_the_flight_until_someone_moves_it(node, tmp_path):
    """Un vuelo de 1 km se veía desde 1800 km: rampa, cohete y caída, en un punto."""
    frame = run_harness(node, tmp_path)["frame"]
    assert frame[0] == [3200]
    assert frame[1] == []
    assert frame[2] == [9600]
    assert len(frame[3]) == 1 and 36000 < frame[3][0] < 38000
    assert frame[4] == []
    assert frame[5] == [1800000]
    assert frame[6] == [3200]
    assert frame[7] == []


def test_map_zooms_out_when_the_rocket_does_not_fit_in_a_wide_window(node, tmp_path):
    wide = run_harness(node, tmp_path)["wide"]
    assert wide == sorted(wide) and wide[0] < wide[-1] <= 12000


def test_rocket_card_is_in_spanish(node, tmp_path):
    card = run_harness(node, tmp_path)["description"]
    for word in ("Latitud", "Longitud", "Altura", "Satélites"):
        assert word in card
    assert "Latitude" not in card and "Altitude" not in card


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
