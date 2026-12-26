console.log("Starting Cesium offline viewer...");

Cesium.Ion.defaultAccessToken = "";
window.CESIUM_BASE_URL = "/static/Cesium/";

const TILESERVER_BASE_URL =
    window.FRECCIA_TILESERVER_BASE_URL || "http://127.0.0.1:8080/styles/basic-preview";
// Idioma: el visor añade ?lang=en a la dirección (ui.language de la aplicación).
const ENGLISH = new URLSearchParams(window.location ? window.location.search : "").get("lang") === "en";
const tr = (spanish, english) => (ENGLISH ? english : spanish);
const rasterMaxZoom = window.BUHO_RASTER_MAX_ZOOM;

let viewer = null;
let rocketEntity = null;
let flightPath = null;
let hasInitialFix = false;

// REN-07 (Etapa 5): la trayectoria solo dibuja los últimos TRAIL_SECONDS, así
// que las muestras más antiguas se retiran (antes se guardaban todas).
const TRAIL_SECONDS = 900;
const PRUNE_EVERY = 200;   // muestras entre dos limpiezas
let samplesSincePrune = 0;

// Con requestRenderMode, Cesium solo dibuja cuando algo cambia: hay que pedirlo
// al recibir datos (antes dibujaba sin parar, también sin datos).
function requestRender() {
    if (viewer) {
        viewer.scene.requestRender();
    }
}

// REN-07: requestRenderMode evita dibujar, pero el bucle de Cesium seguía
// despertando la página 60 veces por segundo (13 % de un núcleo en reposo,
// medido). El bucle continuo solo corre mientras la persona mueve el mapa; el
// resto del tiempo basta con 10 revisiones por segundo, el ritmo de los datos.
const IDLE_STEP_MS = 100;
const ACTIVE_MS = 2000;       // bucle continuo tras la última interacción
const FOLLOW_AFTER_MS = 15000; // sin tocar el mapa, se puede recentrar
const INITIAL_RANGE_M = 1800000.0;
let lastInteraction = -Infinity;
let viewMovedByUser = false;
let followRange = INITIAL_RANGE_M;   // distancia de cámara que eligió la persona
let lastAltitude = 0;                // para situar el punto si falta la altura
let activeTimer = null;

// Encuadre automático del vuelo: la rampa, el cohete y la caída estimada, a la
// distancia justa. Con la vista inicial (media Colombia) un vuelo de un kilómetro
// eran tres rótulos uno encima de otro. Lejos (órbita) se vuelve al seguimiento de
// siempre, y en cuanto la persona mueve el mapa, manda ella hasta «Reiniciar».
const MIN_FRAME_M = 2000.0;
const MAX_FRAME_EXTENT_M = 600000.0;
let userTookControl = false;
let frameRange = 0;                  // 0: sin encuadre automático
let flightPoints = { pad: null, landing: null };
let rocketAt = null;                 // última posición recibida (grados y metros)

function keepActive() {
    lastInteraction = performance.now();
    viewMovedByUser = true;
    userTookControl = true;
    if (!viewer) {
        return;
    }
    viewer.useDefaultRenderLoop = true;
    clearTimeout(activeTimer);
    activeTimer = setTimeout(() => { viewer.useDefaultRenderLoop = false; }, ACTIVE_MS);
}

function idleStep() {
    if (viewer && !viewer.useDefaultRenderLoop) {
        viewer.resize();
        viewer.render();
    }
}

// ¿Se ve el punto? Ni detrás de la Tierra ni fuera de la ventana.
function isOnScreen(position) {
    const scene = viewer.scene;
    const occluder = new Cesium.EllipsoidalOccluder(scene.globe.ellipsoid, scene.camera.positionWC);
    if (!occluder.isPointVisible(position)) {
        return false;
    }
    const p = Cesium.SceneTransforms.worldToWindowCoordinates(scene, position);
    // Con margen: pegado al borde, el rótulo (encima del punto) queda cortado.
    const marginX = scene.canvas.clientWidth * 0.06;
    const marginY = scene.canvas.clientHeight * 0.06;
    return Boolean(p) && p.x >= marginX && p.x <= scene.canvas.clientWidth - marginX
        && p.y >= 2 * marginY && p.y <= scene.canvas.clientHeight - marginY;
}

// El cohete salía de la vista (en órbita, por detrás de la Tierra) y el mapa se
// quedaba mirando a Bogotá. Se recentra a la misma distancia, salvo que la
// persona haya movido el mapa hace poco o lo esté siguiendo (doble clic en él).
function followIfLost(position) {
    if (isOnScreen(position)) {
        if (viewMovedByUser) {
            viewMovedByUser = false;
            followRange = Math.max(Cesium.Cartesian3.distance(viewer.camera.positionWC, position), 500.0);
        }
        return;
    }
    if (viewer.trackedEntity || performance.now() - lastInteraction < FOLLOW_AFTER_MS) {
        return;
    }
    viewer.camera.lookAt(position, new Cesium.HeadingPitchRange(0.0, Cesium.Math.toRadians(-60.0), followRange));
    viewer.camera.lookAtTransform(Cesium.Matrix4.IDENTITY);   // sin atar la cámara al punto
}

function groundDistance(a, b) {
    const rad = Math.PI / 180;
    const h = Math.sin((b.lat - a.lat) * rad / 2) ** 2
        + Math.cos(a.lat * rad) * Math.cos(b.lat * rad) * Math.sin((b.lon - a.lon) * rad / 2) ** 2;
    return 2 * 6371000 * Math.asin(Math.min(1, Math.sqrt(h)));
}

// true si el encuadre automático se ocupa de la cámara.
function frameFlight() {
    const { pad, landing } = flightPoints;
    if (userTookControl || viewer.trackedEntity || !pad || !rocketAt) {
        return false;
    }
    const extent = Math.max(groundDistance(pad, rocketAt), Math.abs(rocketAt.alt),
        landing ? groundDistance(pad, landing) + numericValue(landing.radius_m) : 0);
    if (extent > MAX_FRAME_EXTENT_M) {
        frameRange = 0;
        followRange = INITIAL_RANGE_M;
        return false;
    }
    const needed = Math.max(MIN_FRAME_M, 2 * extent);
    // Con holgura: la cámara salta de vez en cuando, no con cada muestra.
    const fits = frameRange >= needed && frameRange <= 6 * needed;
    if (fits && isOnScreen(Cesium.Cartesian3.fromDegrees(rocketAt.lon, rocketAt.lat, rocketAt.alt))) {
        return true;
    }
    // Cabe por distancia, pero no se ve: la ventana es muy ancha y baja.
    frameRange = fits ? Math.min(1.3 * frameRange, 6 * needed) : 1.6 * needed;
    let turn = rocketAt.lon - pad.lon;   // el camino corto, también a los dos lados de 180°
    turn -= 360 * Math.round(turn / 360);
    const center = Cesium.Cartesian3.fromDegrees(pad.lon + turn / 2, (pad.lat + rocketAt.lat) / 2, rocketAt.alt / 2);
    viewer.camera.lookAt(center, new Cesium.HeadingPitchRange(0.0, Cesium.Math.toRadians(-35.0), frameRange));
    viewer.camera.lookAtTransform(Cesium.Matrix4.IDENTITY);
    return true;
}

// COM-11 (Etapa 7): sin TileServer-GL el mapa era un globo azul y el error solo
// iba a la consola. Ahora la página lo dice, con lo que hay que comprobar.
let tileErrors = 0;

function showMapProblem(text) {
    let box = document.getElementById("map-problem");
    if (!box) {
        box = document.createElement("div");
        box.id = "map-problem";
        box.setAttribute("role", "alert");
        box.style.cssText = "position:absolute;top:12px;left:12px;right:12px;z-index:10;padding:10px 14px;"
            + "background:#48272B;color:#E6EDF3;border:1px solid #F85149;border-radius:6px;"
            + "font:14px sans-serif";
        document.body.appendChild(box);
    }
    box.textContent = text;
}

function onTileError(error) {
    tileErrors += 1;
    if (tileErrors === 1) {
        if (rasterMaxZoom == null) {
            showMapProblem(tr("✖ Sin teselas del mapa: no responde ", "✖ No map tiles: no answer from ") + TILESERVER_BASE_URL
                + tr(". Compruebe que TileServer-GL está en marcha y que el archivo .mbtiles existe (README_MAPA).",
                    ". Check that TileServer-GL is running and that the .mbtiles file exists (README_MAPA)."));
        }
        console.error(rasterMaxZoom == null ? "BUHO_MAP_TILES:" : "Tesela raster no disponible:",
            error && error.message);
    }
    requestRender();
}

function pruneOldSamples(now) {
    samplesSincePrune += 1;
    if (samplesSincePrune < PRUNE_EVERY) {
        return;
    }
    samplesSincePrune = 0;
    const cutoff = Cesium.JulianDate.addSeconds(now, -TRAIL_SECONDS - 5, new Cesium.JulianDate());
    flightPath.removeSamples(new Cesium.TimeInterval({
        start: Cesium.JulianDate.fromIso8601("1970-01-01T00:00:00Z"),
        stop: cutoff,
        isStopIncluded: false
    }));
}

// Un dato ausente llega como null o no llega: Number(null) es 0, así que hay que
// distinguirlo antes (el mapa mostraba «Alt 0.0 m» sin tener altura).
function numericValue(value, fallback = 0) {
    if (value === null || value === undefined || value === "") {
        return fallback;
    }
    const parsed = Number(value);
    return Number.isFinite(parsed) ? parsed : fallback;
}

function formatFixed(value, digits, unit = "") {
    const parsed = numericValue(value, NaN);
    return Number.isFinite(parsed) ? parsed.toFixed(digits) + unit : "—";
}

function buildLabel(payload) {
    return [
        "XAE_003",
        `Lat ${formatFixed(payload.latitude, 5)}`,
        `Lon ${formatFixed(payload.longitude, 5)}`,
        `Alt ${formatFixed(payload.altitude, 1, " m")}`
    ].join("\n");
}

function buildDescription(payload) {
    return `
        <b>${tr("Latitud", "Latitude")}:</b> ${formatFixed(payload.latitude, 6, "°")}<br/>
        <b>${tr("Longitud", "Longitude")}:</b> ${formatFixed(payload.longitude, 6, "°")}<br/>
        <b>${tr("Altura", "Height")}:</b> ${formatFixed(payload.altitude, 2, " m")}<br/>
        <b>Roll:</b> ${formatFixed(payload.roll, 2, "°")}<br/>
        <b>Pitch:</b> ${formatFixed(payload.pitch, 2, "°")}<br/>
        <b>Yaw:</b> ${formatFixed(payload.yaw, 2, "°")}<br/>
        <b>${tr("Satélites", "Satellites")}:</b> ${formatFixed(payload.satellites, 0)}<br/>
        <b>HDOP:</b> ${formatFixed(payload.hdop, 2)}
    `;
}

function ensureRocketEntity() {
    if (!viewer || rocketEntity) {
        return;
    }

    flightPath = new Cesium.SampledPositionProperty();

    rocketEntity = viewer.entities.add({
        name: "XAE_003",
        position: flightPath,
        point: {
            pixelSize: 14,
            color: Cesium.Color.CYAN,
            outlineColor: Cesium.Color.WHITE,
            outlineWidth: 2
        },
        path: {
            resolution: 1,
            leadTime: 0,
            trailTime: TRAIL_SECONDS,
            width: 3,
            material: Cesium.Color.CYAN.withAlpha(0.65)
        },
        label: {
            text: tr("Esperando telemetría…", "Waiting for telemetry…"),
            font: "14px sans-serif",
            fillColor: Cesium.Color.WHITE,
            outlineColor: Cesium.Color.BLACK,
            outlineWidth: 3,
            showBackground: true,
            backgroundColor: Cesium.Color.BLACK.withAlpha(0.55),
            verticalOrigin: Cesium.VerticalOrigin.BOTTOM,
            pixelOffset: new Cesium.Cartesian2(0, -18)
        },
        description: tr("Esperando telemetría…", "Waiting for telemetry…")
    });
}

function resetTracking() {
    if (!viewer) {
        return;
    }

    if (rocketEntity) {
        viewer.entities.remove(rocketEntity);
    }

    for (const id of Object.keys(flightEntities)) {
        viewer.entities.remove(flightEntities[id]);
        delete flightEntities[id];
    }

    rocketEntity = null;
    flightPath = null;
    hasInitialFix = false;
    samplesSincePrune = 0;
    lastAltitude = 0;
    followRange = INITIAL_RANGE_M;
    viewMovedByUser = false;
    userTookControl = false;
    frameRange = 0;
    flightPoints = { pad: null, landing: null };
    rocketAt = null;
    ensureRocketEntity();

    viewer.camera.setView({
        destination: Cesium.Cartesian3.fromDegrees(-74.0647, 4.6286, 1500000.0)
    });
    requestRender();
}

function applyTelemetry(payload) {
    if (!viewer || !payload) {
        return;
    }

    const latitude = numericValue(payload.latitude, NaN);
    const longitude = numericValue(payload.longitude, NaN);

    if (!Number.isFinite(latitude) || !Number.isFinite(longitude)) {
        return;
    }
    // Sin altura, el punto se queda a la última conocida y el rótulo dice «—».
    const altitude = numericValue(payload.altitude, lastAltitude);
    lastAltitude = altitude;

    ensureRocketEntity();

    const now = Cesium.JulianDate.now();
    const position = Cesium.Cartesian3.fromDegrees(longitude, latitude, altitude);

    flightPath.addSample(now, position);
    pruneOldSamples(now);
    rocketEntity.label.text = buildLabel(payload);
    rocketEntity.description = buildDescription(payload);
    viewer.clock.currentTime = now;
    rocketAt = { lat: latitude, lon: longitude, alt: altitude };
    const framed = frameFlight();
    if (hasInitialFix && !framed) {
        followIfLost(position);
    }
    requestRender();

    if (!hasInitialFix) {
        hasInitialFix = true;
        if (framed) {
            return;
        }
        viewer.flyTo(rocketEntity, {
            duration: 0.0,
            offset: new Cesium.HeadingPitchRange(0.0, Cesium.Math.toRadians(-35.0), INITIAL_RANGE_M)
        });
    }
}

window.updateTelemetryFromPython = function updateTelemetryFromPython(payload) {
    applyTelemetry(payload);
};

// Modo vuelo: rampa, última posición conocida y zona de caída estimada, sobre el
// terreno. Se crean al recibir su primer dato y se ocultan cuando dejan de valer.
const flightEntities = {};

// `side`: hacia dónde se escribe el rótulo; los de la rampa y la caída no se pisan.
function markerAt(id, point, label, color, side = "CENTER") {
    if (!point) {
        if (flightEntities[id]) {
            flightEntities[id].show = false;
        }
        return null;
    }
    const position = Cesium.Cartesian3.fromDegrees(point.lon, point.lat, 0);
    if (!flightEntities[id]) {
        flightEntities[id] = viewer.entities.add({
            name: label,
            point: { pixelSize: 11, color, outlineColor: Cesium.Color.BLACK, outlineWidth: 1 },
            label: {
                text: label,
                font: "13px sans-serif",
                fillColor: Cesium.Color.WHITE,
                showBackground: true,
                backgroundColor: Cesium.Color.BLACK.withAlpha(0.55),
                verticalOrigin: Cesium.VerticalOrigin.TOP,
                horizontalOrigin: Cesium.HorizontalOrigin[side],
                pixelOffset: new Cesium.Cartesian2({ LEFT: 10, RIGHT: -10 }[side] || 0, 10)
            }
        });
    }
    flightEntities[id].show = true;
    flightEntities[id].position = position;
    return flightEntities[id];
}

function applyFlight(flight) {
    if (!viewer || !flight) {
        return;
    }
    markerAt("pad", flight.pad, tr("Rampa", "Pad"), Cesium.Color.WHITE, "RIGHT");
    markerAt("last", flight.phase === "landed" ? flight.last_position : null, tr("En tierra", "Landed"), Cesium.Color.LIME, "LEFT");
    const landing = markerAt("landing", flight.landing, tr("Caída estimada", "Estimated landing"), Cesium.Color.ORANGE, "LEFT");
    if (landing) {
        landing.ellipse = {
            semiMajorAxis: flight.landing.radius_m,
            semiMinorAxis: flight.landing.radius_m,
            material: Cesium.Color.ORANGE.withAlpha(0.25)
        };
        landing.label.text = `${tr("Caída estimada", "Estimated landing")} (± ${formatFixed(flight.landing.radius_m, 0, " m")})`;
    }
    // La estimación se retira si el GPS se corta: el encuadre no salta por eso.
    flightPoints = { pad: flight.pad, landing: flight.landing || (flight.phase === "landed" ? null : flightPoints.landing) };
    frameFlight();
    requestRender();
}

window.updateFlightFromPython = applyFlight;

window.updateRocketFromQt = window.updateTelemetryFromPython;

window.updatePosition = function updatePosition(lat, lon, alt) {
    applyTelemetry({
        latitude: lat,
        longitude: lon,
        altitude: alt
    });
};

window.resetTelemetryFromPython = function resetTelemetryFromPython() {
    resetTracking();
};

window.resetRocketFromQt = window.resetTelemetryFromPython;

try {
    viewer = new Cesium.Viewer("cesiumContainer", {
        imageryProvider: false,
        baseLayerPicker: false,
        geocoder: false,
        homeButton: false,
        infoBox: true,
        sceneModePicker: false,
        selectionIndicator: false,
        navigationHelpButton: false,
        timeline: false,
        animation: false,
        fullscreenButton: false,
        vrButton: false,
        // REN-07: dibujar solo cuando cambia algo (datos, cámara, teselas).
        requestRenderMode: true,
        maximumRenderTimeChange: Infinity
    });

    const imageryProvider = new Cesium.UrlTemplateImageryProvider({
        url: `${TILESERVER_BASE_URL}/{z}/{x}/{y}.png`,
        minimumLevel: 0,
        maximumLevel: rasterMaxZoom ?? 14,
        // Atribución obligatoria de los datos (ODbL de OpenStreetMap; términos
        // de OpenMapTiles/MapTiler del MBTiles por defecto). SEG-02: visible.
        credit: "© MapTiler © OpenMapTiles © OpenStreetMap contributors"
    });

    imageryProvider.errorEvent.addEventListener(onTileError);
    viewer.imageryLayers.addImageryProvider(imageryProvider);
    viewer.scene.globe.enableLighting = false;

    ensureRocketEntity();

    viewer.camera.setView({
        destination: Cesium.Cartesian3.fromDegrees(-74.0647, 4.6286, 1500000.0)
    });

    for (const event of ["pointerdown", "pointermove", "wheel", "touchstart", "keydown"]) {
        viewer.container.addEventListener(event, (e) => {
            if (event !== "pointermove" || e.buttons) {
                keepActive();
            }
        }, { passive: true });
    }
    activeTimer = setTimeout(() => { viewer.useDefaultRenderLoop = false; }, ACTIVE_MS);
    setInterval(idleStep, IDLE_STEP_MS);

    console.log("Cesium map ready.");
} catch (error) {
    console.error("BUHO_MAP_RENDER: Cesium startup failed:", error);
    showMapProblem(tr("Error del mapa: ", "Map error: ") + error.message);
}
