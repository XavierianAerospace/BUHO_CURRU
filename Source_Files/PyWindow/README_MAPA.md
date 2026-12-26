# Mapa 3D sin conexión

Abra **Mapa 3D y ángulo de ataque** en XAE_003_Telemetry. La aplicación inicia
el servidor local y lo cierra al detener el visor. El paquete con `-WithViewer`
incluye `XAE_003_Map.exe`, Python y las dependencias del servidor. Para usar un
mapa que ya está en marcha, configure `map.url`.

## Datos cartográficos

Indique la ruta en `map.mbtiles` o coloque el archivo `.mbtiles` en el Escritorio.
Si hay varios archivos, la aplicación prefiere
`maptiler-osm-2020-02-10-v3.11-planet.mbtiles`; configure la ruta para elegir otro.

- **Raster (PNG, JPEG o WebP)**. El servidor sirve las teselas directamente
  desde el archivo local. La cobertura y el máximo nivel de zoom dependen
  del archivo. En un mapa regional, alejarse de la zona puede dejar el globo sin imágenes.
- **Vectorial (PBF)**. Instale Node.js y TileServer-GL para convertir los vectores
  a imágenes al solicitar cada tesela. Puede indicar el ejecutable mediante
  `TILESERVER_GL_BIN`.

## Ejecutar desde el código fuente

Desde `Source_Files/PyWindow`, configure `FRECCIA_MBTILES_PATH` o coloque el
archivo en `maps/`. Si no se encuentra allí, el script busca en el Escritorio.
En Windows x86_64 con Python 3.13, instale las dependencias bloqueadas y arranque
el servidor.

```powershell
python -m pip install --require-hashes -r requirements-headless.lock.txt
python main.py --headless
```

Abra `http://127.0.0.1:5001/`. Para abrir el mapa en una ventana independiente
con pywebview y recibir telemetría por TCP, instale `requirements.lock.txt` y
ejecute `python main.py`.

La aplicación asigna puertos libres al arrancar. Si inicia el script por su
cuenta y un puerto está ocupado, indique otro con `FRECCIA_FLASK_PORT` o
`FRECCIA_TILESERVER_PORT`. El servidor de la página escucha en `127.0.0.1`.

## Diagnóstico

- Revise **Mapa 3D (servidor)** y **Mapa 3D (.mbtiles)** en el autodiagnóstico.
- Los avisos del visor y del mapa llegan al centro de notificaciones. El
  detalle queda en `logs/mapa.log` y `logs/visor.log`. Para un mapa vectorial,
  `mapa.log` indica el registro de TileServer-GL del puerto correspondiente.
- Si la compilación desde fuentes indica que falta Waitress, instale el
  bloqueo de dependencias con el mismo intérprete que usa `map.python`.
- Si configura `map.url`, compruebe que la dirección abre la página en el navegador.
