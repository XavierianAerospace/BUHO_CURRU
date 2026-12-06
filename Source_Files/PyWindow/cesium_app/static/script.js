console.log("Starting Cesium offline viewer...");

Cesium.Ion.defaultAccessToken = "";
window.CESIUM_BASE_URL = "/static/Cesium/";

const TILESERVER_BASE_URL =
    window.FRECCIA_TILESERVER_BASE_URL || "http://127.0.0.1:8080/styles/basic-preview";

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
        showMapProblem("✖ Sin teselas del mapa: no responde " + TILESERVER_BASE_URL
            + ". Compruebe que TileServer-GL está en marcha y que el archivo .mbtiles existe (README_MAPA).");
        console.error("Teselas no disponibles:", error && error.message);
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

function numericValue(value, fallback = 0) {
    const parsed = Number(value);
    return Number.isFinite(parsed) ? parsed : fallback;
}

function formatFixed(value, digits) {
    return numericValue(value).toFixed(digits);
}

function buildLabel(payload) {
    return [
        "XAE_003",
        `Lat ${formatFixed(payload.latitude, 5)}`,
        `Lon ${formatFixed(payload.longitude, 5)}`,
        `Alt ${formatFixed(payload.altitude, 1)} m`
    ].join("\n");
}

function buildDescription(payload) {
    return `
        <b>Latitude:</b> ${formatFixed(payload.latitude, 6)}<br/>
        <b>Longitude:</b> ${formatFixed(payload.longitude, 6)}<br/>
        <b>Altitude:</b> ${formatFixed(payload.altitude, 2)} m<br/>
        <b>Roll:</b> ${formatFixed(payload.roll, 2)} deg<br/>
        <b>Pitch:</b> ${formatFixed(payload.pitch, 2)} deg<br/>
        <b>Yaw:</b> ${formatFixed(payload.yaw, 2)} deg<br/>
        <b>Satellites:</b> ${numericValue(payload.satellites, 0)}<br/>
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
            text: "Esperando telemetria...",
            font: "14px sans-serif",
            fillColor: Cesium.Color.WHITE,
            outlineColor: Cesium.Color.BLACK,
            outlineWidth: 3,
            showBackground: true,
            backgroundColor: Cesium.Color.BLACK.withAlpha(0.55),
            verticalOrigin: Cesium.VerticalOrigin.BOTTOM,
            pixelOffset: new Cesium.Cartesian2(0, -18)
        },
        description: "Esperando telemetria..."
    });
}

function resetTracking() {
    if (!viewer) {
        return;
    }

    if (rocketEntity) {
        viewer.entities.remove(rocketEntity);
    }

    rocketEntity = null;
    flightPath = null;
    hasInitialFix = false;
    samplesSincePrune = 0;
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
    const altitude = numericValue(payload.altitude, 0);

    if (!Number.isFinite(latitude) || !Number.isFinite(longitude)) {
        return;
    }

    ensureRocketEntity();

    const now = Cesium.JulianDate.now();
    const position = Cesium.Cartesian3.fromDegrees(longitude, latitude, altitude);

    flightPath.addSample(now, position);
    pruneOldSamples(now);
    rocketEntity.label.text = buildLabel(payload);
    rocketEntity.description = buildDescription(payload);
    viewer.clock.currentTime = now;
    requestRender();

    if (!hasInitialFix) {
        hasInitialFix = true;
        viewer.flyTo(rocketEntity, {
            duration: 0.0,
            offset: new Cesium.HeadingPitchRange(0.0, Cesium.Math.toRadians(-35.0), 1800000.0)
        });
    }
}

window.updateTelemetryFromPython = function updateTelemetryFromPython(payload) {
    applyTelemetry(payload);
};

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
        maximumLevel: 14,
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

    console.log("Cesium map ready.");
} catch (error) {
    console.error("Cesium startup failed:", error);
    document.body.innerHTML =
        '<h1 style="color:red;padding:40px;font-family:sans-serif;">Map error: ' +
        error.message +
        "</h1>";
}
