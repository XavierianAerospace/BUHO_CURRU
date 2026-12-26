# Modelo de amenazas

> Estado de la rama `feature/modernizacion` (2026-12-05). Estación de tierra monousuario en Windows. Cada afirmación
> cita el código o la prueba que la sostiene; lo que no se ha comprobado se marca **pendiente**. Hallazgos en el
> [registro](../01-Audit/Findings_Register.md); auditoría de partida en [Security_Audit](Security_Audit.md). Permisos de
> cada componente en la [matriz de permisos](Permissions_Matrix.md).

## 1. Qué se protege

| Activo | Por qué importa |
|---|---|
| La telemetría recibida y las sesiones en disco (`raw.log`, `samples.csv`, `manifest.json`, `events.jsonl`) | Son el registro del vuelo: su integridad sostiene el análisis posterior |
| La disponibilidad de la estación durante el vuelo | Un bloqueo o un cierre pierde la visualización en el momento que importa (la adquisición y el disco van en su propio hilo, ARQ-01) |
| La configuración del usuario (`%APPDATA%\BUHO_CURRU\config.json`) | Decide puertos, direcciones de escucha y rutas de ejecutables externos |
| El equipo del operador | El instalador y los procesos que lanza la aplicación corren con su usuario |

## 2. Puntos de entrada y límites de confianza

```
 Radio / computador de vuelo ──serie (COMx 8N1)──►  XAE_003_Telemetry  ──TCP 127.0.0.1:5000 (CSV)──► visor XAE_003_Visor
 Cámaras ──UDP video.bind:5600-5603──► ffmpeg ─►        │               ──TCP 127.0.0.1:5010 (JSON v1)──► consumidores
                                                       │ lanza y supervisa
                                                       ▼
                                  servidor del mapa (Flask/waitress) 127.0.0.1:dinámico ◄── HTTP ── visor (WebEngine)
                                  TileServer-GL 127.0.0.1:dinámico ◄── teselas ── servidor del mapa
```

| Entrada | Origen | Confianza | Dónde se valida |
|---|---|---|---|
| Puerto serie | Enlace de radio: cualquier emisor en la frecuencia | **No confiable** | `TelemetryParser` (un solo parser) y las reglas de calidad, que marcan sin corregir (COD-04, Etapa 3) |
| Telemetría TCP 5000 / 5010 | Sale de la aplicación; la leen procesos locales | Solo salida | Escucha en `topic.bind` (127.0.0.1 por defecto) con un máximo de 8 clientes (`DataTopic.h`, SEG-01) |
| Vista en el celular (HTTP) | Teléfonos de la red local | **No confiable** | Apagada hasta que el operador la abre; clave aleatoria de 128 bits por arranque; solo GET de dos rutas; 16 clientes, 8 KB y 10 s por petición (`MobileServer.cpp`) |
| Video UDP | Cámaras | **No confiable** (lo decodifica ffmpeg) | Escucha en `video.bind` (127.0.0.1 por defecto, SEG-03); ffmpeg configurado o junto a la aplicación antes que el del `PATH` (SEG-06) |
| Servidor del mapa | Lo arranca la aplicación | Proceso propio | Solo 127.0.0.1 y puertos elegidos por el sistema (ADR-0007); waitress en lugar del servidor de desarrollo (SEG-10) |
| Página del mapa en el visor | Servidor del mapa local | Contenido propio | WebEngine sin acceso de contenido local a remoto, sin contenido inseguro, ventanas ni portapapeles desde JS (SEG-04). Desde el 2026-12-05 el visor no carga nada de Internet (sin mapa 2D) |
| Configuración y perfiles | Usuario | Confiable (es su equipo) | Esquema `config/config.schema.json`: un valor no válido se ignora con aviso |
| Instalador y paquete | Equipo de desarrollo | Debe poder comprobarse | SHA-256 de cada archivo en el SBOM y `SHA256SUMS.txt`; **sin firma Authenticode** (§4) |
| Dependencias | PyPI, Qt, npm, imágenes Docker | De terceros | Bloqueos con hashes, `pip-audit` y trivy (SEG-08, R-161, R-165) |

## 3. Amenazas (STRIDE) y estado

| # | Amenaza | Categoría | Mitigación en el código | Riesgo residual |
|---|---|---|---|---|
| T1 | Un emisor en la frecuencia inyecta tramas falsas | Suplantación, manipulación | Parser único con validación de campos; reglas de calidad que marcan rangos, tasas y picos; `raw.log` conserva lo recibido byte a byte | **Alto si el enlace no tiene autenticación**: la trama no lleva firma ni MAC. Depende del firmware (fuera de este repositorio) |
| T2 | Tramas mal formadas bloquean o tiran la aplicación | Denegación de servicio | Pruebas de tramas partidas y corruptas (E8, COM-01); adquisición en su hilo | Bajo |
| T3 | Otro equipo de la red lee la telemetría | Divulgación | 127.0.0.1 por defecto; cambiar `topic.bind` avisa en la descripción de la clave | Medio si se abre a la red: no hay autenticación (SEG-11, aceptado para una estación monousuario) |
| T4 | Un proceso local se hace pasar por la aplicación o por el servidor del mapa en sus puertos | Suplantación | Puertos dinámicos para el mapa (ADR-0007) | **Abierto (SEG-09)**: cualquier proceso del mismo usuario puede escuchar o conectarse a 127.0.0.1. Quien ya ejecuta código con el usuario tiene acceso a sus datos de todas formas |
| T5 | Video UDP malicioso explota ffmpeg | Elevación (en el proceso ffmpeg) | Solo 127.0.0.1 por defecto; ffmpeg elegido por ruta, no por el `PATH` | Medio si `video.bind` se abre a la red: depende de la versión de ffmpeg, que no se distribuye con el paquete |
| T6 | Un ejecutable con el mismo nombre en el `PATH` sustituye a ffmpeg o a Python | Manipulación | Rutas configuradas y búsqueda junto a la aplicación antes que en el `PATH` (SEG-06) | Bajo; `map.python` vacío usa el `python` del `PATH` |
| T7 | Contenido web del visor accede a archivos locales o abre ventanas | Elevación | Ajustes de WebEngine restringidos (SEG-04); página servida en 127.0.0.1; sin contenido remoto | Bajo |
| T8 | Instalador alterado en tránsito | Manipulación | SHA-256 publicados con el paquete; SBOM por archivo | **Medio**: sin firma no hay forma de verificar el origen en el propio Windows. Smart App Control bloquea el instalador sin firmar (R-171) |
| T9 | Dependencia con vulnerabilidad conocida | Varias | Bloqueos con hashes, `pip-audit` en `release-windows`; trivy para las imágenes | La imagen de TileServer-GL trae vulnerabilidades de su base (R-165), solo para la modalidad Docker, en 127.0.0.1 |
| T10 | Pérdida de datos por cierre inesperado | Disponibilidad, integridad | Escritura incremental y vaciado cada segundo; sesiones «abiertas» detectadas y recuperables (TC-DIST-08) | Como mucho 1 s de datos |
| T11 | Alguien de la red ve la vista del celular | Divulgación | Clave en el código QR, distinta en cada arranque; la página no puede cambiar nada | Medio: va sin cifrar, quien escuche la Wi-Fi puede leer la clave y la posición. Usar una red propia |
| T12 | Una orden falsa o indebida llega a la aviónica | Manipulación | Desactivadas por defecto; lista cerrada sin ignición ni recuperación; CRC e identificador; confirmación; bloqueo en vuelo | El CRC detecta errores, no autentica: un emisor en la frecuencia puede imitar una orden. Depende del firmware |

## 4. Riesgos residuales que necesitan una decisión

- **T1 — autenticación del enlace de radio.** Es lo de mayor impacto y no se resuelve en la estación: requiere que el
  computador de vuelo firme o autentique las tramas. **Pendiente** del equipo del computador de vuelo.
- **T8 — firma del instalador.** Necesita un certificado de firma de código (R-166); el gancho ya está en
  `tools/package_windows.ps1`.
- **T4 / SEG-09 — confianza en procesos locales.** Aceptable mientras la estación sea monousuario; si se comparte el
  equipo, añadir un secreto por sesión entre la aplicación y el visor.

## 5. Revisión

Revisar este documento con cada versión (Documentation_Plan) y siempre que cambie una dirección de escucha, se añada
una entrada externa o se distribuya un componente nuevo.
