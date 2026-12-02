# Documento 14 — Plan Docker para `develop` (Fase XIII)

> **Hallazgo de partida (DKR-01):** no existe ningún `Dockerfile`, `compose.yaml` ni `.dockerignore` en `develop`, `main` ni en todo el historial. Este documento es un **diseño** (PROPUESTA); los archivos se crearán en `deployment/docker/` en las Etapas 2 (PoC) y 6.
> Entorno de la máquina auditada: Docker 29.4.3 disponible.

> **Estado (Etapa 6, 2026-12-02):** creados `deployment/docker/compose.yaml`, `.env.example` y `map-web/` (Dockerfile, `serve.py` y bloqueo Linux con hashes) para TileServer-GL y el backend del mapa con waitress; validados con `docker compose config` y `serve.py` probado fuera del contenedor. **No se han arrancado contenedores ni descargado imágenes** (decisión del usuario): los *digests* se exigen en `.env`. Los servicios `telemetry-sim`, `bridge`, `tiles-job` y `builder` del borrador quedan sin crear porque dependen de componentes que aún no existen. Ver [Test_Results R-144](../09-Testing/Test_Results.md#9-etapa-6--distribución-2026-12-02).

## 1. Qué se dockeriza y qué no (ADR-0009)

| Componente | ¿Contenedor? | Motivo |
|---|---|---|
| GUI de operador (Qt Widgets) | **No** | App de escritorio Windows; en contenedor requeriría X11/WSLg y passthrough USB; no aporta al operador |
| TileServer-GL (renderizado de teselas) | **Sí** | Elimina Node.js del equipo del desarrollador/operador; imagen oficial reproducible |
| Generación de teselas raster regionales | **Sí** (job) | Paso de build de datos para `main` (ADR-0005) |
| Servidor del mapa (Flask/estáticos Cesium) | **Sí** | Mismo código que el sidecar, reproducible |
| Simulador de telemetría | **Sí** | Pruebas de integración sin hardware |
| *Bridge* headless (núcleo sin GUI que lee serie y publica contrato v1) | **Sí, en Linux** (Etapa 2+) | `--device /dev/ttyUSB0`; en Windows requiere `usbipd-win` + WSL2 |
| Build y pruebas (Qt 6.7.3 Linux, offscreen) | **Sí** | CI reproducible |

## 2. Arquitectura de servicios

```mermaid
flowchart LR
    subgraph host["Host (127.0.0.1)"]
        GUI["BUHO_CURRU nativo<br/>perfil docker"]
    end
    subgraph net["red interna buho_net"]
        TS["tileserver<br/>maptiler/tileserver-gl (fijado por digest)"]
        WEB["map-web<br/>python:3.13-slim + waitress"]
        SIM["telemetry-sim<br/>(perfil sim)"]
        BR["bridge (perfil bridge, Linux)"]
        TJ["tiles-job (perfil tiles)<br/>GDAL → MBTiles raster"]
        CI["builder (perfil ci)<br/>Qt 6.7.3 gcc_64 + ctest"]
    end
    GUI -- "HTTP 127.0.0.1:5001" --> WEB
    GUI -- "teselas 127.0.0.1:8080" --> TS
    SIM -- "TCP 127.0.0.1:7000 (tramas)" --> GUI
    BR -- "contrato v1 127.0.0.1:5000" --> GUI
    TJ -- "lee" --> TS
    TS --> V1[("maps (ro)")]
    TJ --> V2[("tiles-out")]
```

## 3. `compose.yaml` propuesto (borrador de diseño)

```yaml
# deployment/docker/compose.yaml — BORRADOR (no creado aún)
name: buho
x-hardening: &hardening
  read_only: true
  security_opt: ["no-new-privileges:true"]
  cap_drop: ["ALL"]
  tmpfs: ["/tmp"]
  restart: unless-stopped
  logging: { driver: json-file, options: { max-size: "10m", max-file: "3" } }

services:
  tileserver:
    image: maptiler/tileserver-gl@sha256:<digest-fijado-en-etapa-6>
    <<: *hardening
    command: ["--file", "/data/${MBTILES_FILE:?definir en .env}", "--port", "8080"]
    volumes: ["${MAPS_DIR:?}:/data:ro"]
    ports: ["127.0.0.1:${TILESERVER_PORT:-8080}:8080"]
    healthcheck: { test: ["CMD", "wget", "-qO-", "http://localhost:8080/health"], interval: 10s, timeout: 3s, retries: 12 }
    deploy: { resources: { limits: { cpus: "2", memory: 1g } } }
    networks: [buho_net]

  map-web:
    build: { context: ../../services/map, dockerfile: Dockerfile }
    <<: *hardening
    environment:
      FRECCIA_TILESERVER_HOST: 127.0.0.1     # URL que verá el navegador del host
      FRECCIA_TILESERVER_PORT: ${TILESERVER_PORT:-8080}
    ports: ["127.0.0.1:${FLASK_PORT:-5001}:5001"]
    depends_on: { tileserver: { condition: service_healthy } }
    healthcheck: { test: ["CMD", "python", "-c", "import urllib.request;urllib.request.urlopen('http://localhost:5001/')"], interval: 10s, retries: 6 }
    networks: [buho_net]

  telemetry-sim:
    profiles: [sim]
    build: { context: ../../tools, dockerfile: Dockerfile.sim }
    <<: *hardening
    ports: ["127.0.0.1:7000:7000"]
    networks: [buho_net]

  bridge:                       # Linux: requiere el núcleo headless (Etapa 2)
    profiles: [bridge]
    build: { context: ../.., dockerfile: deployment/docker/Dockerfile.bridge }
    <<: *hardening
    devices: ["${SERIAL_DEVICE:-/dev/ttyUSB0}:/dev/ttyUSB0"]
    group_add: ["dialout"]
    volumes: ["${SESSIONS_DIR:-./sessions}:/sessions"]
    ports: ["127.0.0.1:5000:5000"]
    networks: [buho_net]

  tiles-job:
    profiles: [tiles]
    image: ghcr.io/osgeo/gdal@sha256:<digest>
    <<: *hardening
    restart: "no"
    command: ["/scripts/render_region.sh"]     # gdal_translate -of MBTILES (bbox, z0–14) + gdaladdo — PoC
    volumes: ["./scripts:/scripts:ro", "${TILES_OUT:-./tiles-out}:/out"]
    depends_on: { tileserver: { condition: service_healthy } }
    networks: [buho_net]

  builder:
    profiles: [ci]
    build: { context: ../.., dockerfile: deployment/docker/Dockerfile.ci, target: test }
    restart: "no"

networks:
  buho_net: { driver: bridge }
```

### `Dockerfile` de `map-web` (multi-stage, borrador)

```dockerfile
FROM python:3.13-slim@sha256:<digest> AS deps
WORKDIR /app
COPY requirements.lock .
RUN pip install --no-cache-dir --require-hashes -r requirements.lock

FROM python:3.13-slim@sha256:<digest>
RUN useradd --uid 10001 --no-create-home app
WORKDIR /app
COPY --from=deps /usr/local/lib/python3.13/site-packages /usr/local/lib/python3.13/site-packages
COPY backend/ backend/
COPY cesium_app/ cesium_app/
COPY serve.py .
USER 10001
EXPOSE 5001
CMD ["python", "-m", "waitress", "--listen=0.0.0.0:5001", "serve:app"]
```

### `Dockerfile.ci` (borrador)

```dockerfile
FROM ubuntu:24.04@sha256:<digest> AS base
RUN apt-get update && apt-get install -y --no-install-recommends build-essential cmake ninja-build python3-pip \
    libgl1-mesa-dev libxkbcommon0 libfontconfig1 libdbus-1-3 && rm -rf /var/lib/apt/lists/*
RUN pip install --break-system-packages aqtinstall==<versión-fijada> \
 && aqt install-qt linux desktop 6.7.3 linux_gcc_64 -m qtcharts qtdatavis3d qtserialport -O /opt/qt
ENV CMAKE_PREFIX_PATH=/opt/qt/6.7.3/gcc_64 QT_QPA_PLATFORM=offscreen

FROM base AS test
WORKDIR /src
COPY . .
RUN cmake --preset linux-ci && cmake --build --preset linux-ci && ctest --preset linux-ci --output-on-failure
```

(Los nombres exactos de los módulos de `aqtinstall` y los *digests* se fijan y verifican en la Etapa 6.)

## 4. Configuración, volúmenes y secretos

| Elemento | Diseño |
|---|---|
| Variables | `deployment/docker/.env.example` versionado; `.env` real ignorado por Git |
| Mismo esquema que la app | Variables `BUHO_*`/`FRECCIA_*` documentadas en `config/defaults.json` (ADR-0008) |
| Volúmenes | `maps` solo lectura; `tiles-out` y `sessions` como *bind mounts* explícitos; sin montar `docker.sock` |
| Secretos | Hoy no hay. Para el modo LAN (token) usar `secrets:` de compose, nunca variables en el repo |
| Persistencia | Sesiones fuera del contenedor (volumen) |
| Inicialización ordenada | `depends_on: condition: service_healthy` |
| Recuperación | `restart: unless-stopped` + *healthchecks* reales |

## 5. Seguridad

| Control | Aplicación |
|---|---|
| Usuario no root | `USER 10001` en imágenes propias; verificar el usuario de la imagen oficial de TileServer-GL |
| Privilegios | `cap_drop: [ALL]`, `no-new-privileges`, sin `privileged` (el *bridge* usa `devices` concreto, no `privileged`) |
| Sistema de archivos | `read_only: true` + `tmpfs` |
| Red | Puertos publicados **solo en 127.0.0.1**; red interna dedicada |
| Imágenes | Fijadas por *digest*; escaneo `trivy`/`grype` en CI; base `slim` |
| Logs | Rotación `json-file` (10 MB × 3) |
| Recursos | Límites de CPU/memoria por servicio |
| Secretos | `secrets:` de compose; `.env` fuera de Git |

## 6. Rendimiento: objetivos medibles

| Métrica | Objetivo (a verificar en CI) |
|---|---|
| Tamaño de `map-web` | Medir y fijar presupuesto tras el primer build (base `python:3.13-slim`) |
| Reutilización de capas | Dependencias antes del código; `requirements.lock` como capa propia |
| Tiempo hasta *healthy* (`tileserver` + `map-web`) | Medir con el MBTiles regional; alarma si supera el presupuesto acordado |
| Consumo en reposo | Medir con `docker stats` |
| Build CI | Caché de capas (`cache-from`) |

## 7. Comandos de operación (desde `deployment/docker/`)

```powershell
docker compose --env-file .env config
```

```powershell
docker compose --env-file .env build
```

```powershell
docker compose --env-file .env up -d
```

```powershell
docker compose --env-file .env --profile sim up -d
```

```powershell
docker compose ps
```

```powershell
docker compose logs -f tileserver
```

```powershell
docker inspect --format "{{json .State.Health}}" buho-tileserver-1
```

```powershell
docker compose --env-file .env --profile tiles run --rm tiles-job
```

```powershell
docker compose --env-file .env --profile ci run --rm builder
```

```powershell
docker compose down
```

```powershell
docker compose down --volumes --rmi local
```

## 8. Verificación desde instalación limpia (criterios)

1. Clon limpio + `.env` a partir de `.env.example` + MBTiles en `MAPS_DIR`.
2. `docker compose up -d` → `tileserver` y `map-web` en `healthy` dentro del presupuesto de tiempo.
3. `http://127.0.0.1:5001` muestra el globo con teselas y **atribución visible**.
4. Perfil `sim`: la app nativa con perfil `docker` recibe tramas y grafica.
5. `docker compose down` deja 0 contenedores y puertos libres.
6. Ningún puerto publicado fuera de 127.0.0.1 (`docker compose ps` / `Get-NetTCPConnection`).
