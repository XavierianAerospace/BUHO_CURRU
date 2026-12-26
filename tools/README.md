# Herramientas de prueba (PRU-02)

Versiones parametrizadas de las herramientas manuales que ya había en el repositorio. Los originales se retiraron en la Etapa 2 (ARQ-05: un componente por función) y quedan en la etiqueta local `archive/legacy-2026-11`; estas copias añaden opciones de línea de comandos, valores por defecto seguros (`127.0.0.1`) y pruebas (`tests/python/test_tools.py`).

| Herramienta | Original | Qué hace |
|---|---|---|
| `serial_simulator.py` | `Others/simulador_serial.py` | Genera la misma trama de 17 campos (trayectoria circular sobre Bogotá) y la envía por un puerto serie o a la salida estándar |
| `mock_telemetry_server.py` | `Source_Files/PyWindow/mock_telemetry.py` | Sustituye a la app C++ como publicador TCP para probar los visores Python |
| `telemetry_subscriber.py` | `verify_topic.py` | Se suscribe al puerto TCP de la app y reensambla las líneas partidas entre lecturas |
| `update_translations.py` | — (2026-12-26) | Actualiza `translations/xae003_en.ts` con los textos nuevos y comprueba que no falte ninguno |
| `webcam_cameras.py` | — (2026-12-06) | Envía la cámara del computador a los puertos de video de la app (por defecto los 4 de `video.ports`) para probar las tarjetas de cámara sin las del cohete. Una captura y una codificación H.264 por ffmpeg, en MPEG-TS por UDP |
| `validate_session.py` | — (Etapa 3) | Valida una carpeta de sesión contra los esquemas de `docs/04-Data/schemas`: `manifest.json`, `samples.csv`, `raw.log`, `events.jsonl`, SHA-256 de las reglas y recuento. Solo biblioteca estándar |

## Uso

Simulador con un par de puertos virtuales (p. ej. com0com `COM5`↔`COM3`). Requiere `pyserial` (`tools/requirements.txt`):

```powershell
python tools/serial_simulator.py --port COM5
```

Tramas reproducibles a la salida estándar, sin puerto serie:

```powershell
python tools/serial_simulator.py --stdout --count 5 --seed 1
```

Firmware sin presión ni temperatura (15 campos):

```powershell
python tools/serial_simulator.py --port COM5 --fields 15
```

Publicador simulado en `127.0.0.1:5000`, en lugar de la app C++:

```powershell
python tools/mock_telemetry_server.py --interval 0.2
```

Comprobar qué publica la app (termina con código 0 si recibió al menos una línea):

```powershell
python tools/telemetry_subscriber.py --count 10 --timeout 15
```

Ascenso realista para ver la trayectoria 3D (círculo de unos 550 m y 40 m/s de subida; sin opciones, el
simulador genera lo mismo que el original):

```powershell
python tools/serial_simulator.py --port COM5 --radius 0.005 --climb 40
```

Misión orbital completa «a lo SpaceX» (despegue desde la Javeriana, órbita de 400 km, dos vueltas y aterrizaje en
el mismo sitio; unos 8 minutos). Para verla entera, abra la aplicación con `--profile mision_orbital`, que admite
esa altura (con las reglas normales, por encima de 50 km la altura se marca inválida y no se dibuja):

```powershell
python tools/serial_simulator.py --port COM4 --mission orbital
```

Cámara del computador en las 4 tarjetas de cámara (necesita ffmpeg con libx264; `--list` muestra las cámaras):

```powershell
python tools/webcam_cameras.py
```

Ayuda de cada herramienta: `python tools/<herramienta>.py --help`.

## Empaquetado y documentación (Etapas 6 y 7)

| Herramienta | Qué hace |
|---|---|
| `package_windows.ps1` | Instalador Inno Setup y ZIP portable con `SHA256SUMS.txt` ([guía de desarrollo §5](../docs/10-Maintenance/Development.md#5-paquetes-de-windows)) |
| `lock_requirements.py` | Bloqueo de dependencias Python con el SHA-256 de cada archivo descargado |
| `sandbox_verify.ps1` | Verificación del instalador en Windows Sandbox, un Windows limpio sin red; con la CLI `wsb`, sin ventana (Test_Results R-167). Con `-Ui`, también la interfaz con un usuario normal y Smart App Control (R-171; [guía de desarrollo §5](../docs/10-Maintenance/Development.md#5-paquetes-de-windows)) |
| `make_sbom.py` | SBOM CycloneDX de una carpeta instalada (lo llama CPack) |
| `check_docs.py` | Revisión cruzada: lo que citan los Markdown existe en el código |
| `gen_config_doc.py`, `gen_design_system.py`, `gen_class_index.py`, `gen_pending.py` | Generan la referencia de configuración, el sistema de diseño, el inventario de clases del SDD y la deuda técnica; con `--check`, comprueban que están al día |

Todas usan solo la biblioteca estándar de Python y las prueban `tests/python/test_packaging_tools.py` y `test_docs.py`.
