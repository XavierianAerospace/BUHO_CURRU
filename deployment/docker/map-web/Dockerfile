# Backend del mapa offline en contenedor (Etapa 6; Documento 14 §3).
# Contexto: la raíz del repositorio (ver compose.yaml).
ARG PYTHON_IMAGE=python:3.13-slim

FROM ${PYTHON_IMAGE} AS deps
WORKDIR /app
COPY deployment/docker/map-web/requirements.lock.txt .
# Versiones exactas y hashes (ruedas Linux x86_64, CPython 3.13).
RUN pip install --no-cache-dir --require-hashes -r requirements.lock.txt

FROM ${PYTHON_IMAGE}
RUN useradd --uid 10001 --no-create-home app
WORKDIR /app
COPY --from=deps /usr/local/lib/python3.13/site-packages /usr/local/lib/python3.13/site-packages
COPY Source_Files/PyWindow/backend/ backend/
COPY Source_Files/PyWindow/cesium_app/ cesium_app/
COPY deployment/docker/map-web/serve.py .
USER 10001
EXPOSE 5001
CMD ["python", "-m", "waitress", "--listen=0.0.0.0:5001", "serve:app"]
