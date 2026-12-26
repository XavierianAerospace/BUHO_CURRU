# Registro de cambios

Formato inspirado en [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/). La rama prepara la
versión 2.0.0, la segunda de la aplicación, bajo licencia GPL-3.0-or-later (ADR-0010); la rama está publicada en GitHub, sin fusionar ni versión publicada. El
detalle de cada etapa, con sus mediciones, está en [Test_Results](docs/09-Testing/Test_Results.md) y el estado
por hallazgo en el [registro](docs/01-Audit/Findings_Register.md#seguimiento-de-la-modernización).

## [2.0.0] — sin publicar, rama `feature/modernizacion` (sin fusionar)

### Licencia, versión y nombre (2026-12-03)
- Licencia GPL-3.0-or-later (Copyright (C) 2026 Semillero XavierianAerospace): `LICENSE` en la raíz y en el
  paquete, página de licencia en el instalador y licencia en el SBOM.
- Versión 2.0.0 (antes 0.6.0 preliminar).
- El ejecutable pasa a llamarse `BUHO_CURRU_XAE_003.exe` (antes `GUI_FRECCIA.exe`); la carpeta de datos y la configuración
  siguen en `BUHO_CURRU`, así que no se pierde nada al actualizar.
- La atribución del mapa Cesium (OpenStreetMap, OpenMapTiles, MapTiler) vuelve a verse.
- `tools/sandbox_verify.ps1`: verificación del instalador en Windows Sandbox, un Windows limpio sin red; el
  instalador 2.0.0 pasa (Test_Results R-167). Con `-Ui`, la interfaz con un usuario normal (R-171).
- Corregido (visto en Windows Sandbox, R-171): la ventana de inicio se abría más pequeña que su contenido y
  recortaba opciones y botones; las gráficas de la ventana 2D clásica tenían fondo blanco con texto claro; el visor
  congelado quedaba en blanco en equipos sin GPU.
- CI con las acciones de GitHub en Node.js 24.
- Sin firmar, Smart App Control bloquea el instalador en los equipos que lo tienen activado (documentado).

### Visor: mapa 3D y ángulo de ataque (2026-12-05)
- El visor FRECCIA_XAE muestra el mapa 3D Cesium en 2/3 de su ventana y el ángulo de ataque (modelo 3D de actitud)
  en el tercio restante. **Sin mapa 2D** (decisión del equipo) y sin cámaras, que siguen en «Trayectoria 3D y cámaras».
- Al abrir el visor, la aplicación arranca el servidor del mapa sin ventana y lo detiene al cerrarlo; `map.url` usa
  un servidor ya en marcha. La ventana de inicio tiene una opción por ventana.
- Corregido: el ángulo de ataque del visor congelado no dibujaba ni con GPU; el visor se reabría solo al cerrarlo.
- El servidor del mapa usa waitress (SEG-10). Modelo de amenazas, matriz de permisos y política de versiones.

### Modo vuelo y recuperación (2026-12-26)
- **Modo vuelo**: fases automáticas, T+, máximos, velocidades, lista previa al lanzamiento, alarmas habladas y eventos.
  Las alertas de las gráficas siguen la fase (un cohete vertical en la rampa ya no es «Crítico»).
- **Recuperación**: última posición con código QR, estimación de caída y ambas en el mapa 3D.
- El mapa 3D encuadra solo la rampa, el cohete y la caída estimada; al mover el mapa manda la persona hasta «Reiniciar».
- **Después del vuelo**: informe PDF, exportación a Google Earth (KML) y comparación con otro vuelo o con OpenRocket.
- **Cámaras grabadas** con REC, sin recodificar y sin cortar la imagen, y reproducidas a la vez que los datos.
- **Pantalla para el público** en el segundo monitor y **vista de solo lectura en el celular**.
- **Interfaz en inglés** (`ui.language`).
- Trama ampliada opcional (batería, señal, recuperación, contador) con CRC-16, y órdenes PING y de calibración,
  desactivadas hasta que aviónica las confirme.
- Mapa raster sin TileServer-GL, servidor del mapa autónomo en el paquete y dibujo de actitud sin GPU.
- Corregido: la interfaz se paraba varios segundos al aparecer la franja de avisos con las gráficas 2D abiertas.
- Corregido: las gráficas 2D salían enormes y con desplazamiento en ventanas normales.
- Simulador: `--mission sounding` (vuelo de cohete sonda con paracaídas), `--fields 21`, `--crc` y `--answer-commands`.

### Revisión completa (2026-12-12)
- Aviso «Calidad de datos» cuando un campo llega fuera de su rango de forma sostenida: se guardaba pero no se
  dibujaba, sin decir por qué (pasaba con la misión orbital abierta sin su perfil).
- Corregido: con dos copias abiertas, el visor de la segunda mostraba los datos de la primera.
- Corregido: sin cámaras se lanzaba ffmpeg una y otra vez; ahora se espera a que llegue video.
- Mapa 3D: en reposo gasta menos del 2 % de un núcleo (antes un 13 %); se recentra si el cohete sale de la vista; ficha
  en español; «—» en lo que no se ha recibido.
- La sesión del contrato v1 (puerto 5010) usa el identificador de la sesión en disco.
- Licencia y manifiesto de CesiumJS en el paquete y en el SBOM; un solo bundle.
- Corregido: el `.exe`, sus accesos directos, el visor y el instalador salían con el icono genérico de Windows;
  ahora llevan el logo de XAE.
- CI de Linux con avisos como errores.

### Nombre: XAE_003_Telemetry (2026-12-06)
- La aplicación se llama **XAE_003_Telemetry**, la aplicación 003 del Semillero XavierianAerospace (XAE): ejecutable
  `XAE_003_Telemetry.exe` (antes `BUHO_CURRU_XAE_003.exe`), instalador `XAE_003_Telemetry-2.0.0-win64.exe`, acceso
  en el menú Inicio y títulos de ventana «XAE_003_Telemetry - …». El visor pasa a `XAE_003_Visor` (antes
  `FRECCIA_XAE`); la aplicación sigue encontrando uno con el nombre anterior.
- La ventana de inicio, «Acerca de» y las propiedades del `.exe` dicen que es de XAE, con identificador 003.
- Sin cambios: la carpeta de datos y configuración (`%LOCALAPPDATA%\BUHO_CURRU`) y las variables `FRECCIA_*`. Al
  actualizar se borran el ejecutable, el acceso y el visor con los nombres anteriores.

### Ventana «Trayectoria 3D y cámaras» (2026-12-06)
- Misma división y mismas herramientas; la trayectoria pasa a Este y Norte en metros con la misma escala (antes,
  grados de longitud y latitud) y se ve desde arriba con los rótulos legibles.
- Corregido: el doble clic en la trayectoria no hacía nada; arrastrar una miniatura cambiaba de cámara; el
  recuadro de miniaturas tapaba los botones de la barra; tras «Reiniciar» la trayectoria cambiaba de color.
- Las tarjetas de cámara muestran fps y resolución medidos (antes, «Calidad: --%» fijo).
- Después, a pedido del equipo: ejes longitud, latitud y altura; el cohete (modelo CAD) en lugar de las esferas
  rojas, con la punta en la última posición; la trayectoria en miniatura con una cámara ampliada; la resolución
  real de cada cámara; `tools/webcam_cameras.py` para probar con la cámara del computador; `--radius` y `--climb`
  en el simulador.

### Actualización, cierre forzado, idioma y Linux (2026-12-06)
- Corregido: actualizar desde 0.6.0 dejaba el ejecutable antiguo y un acceso que lo abría.
- Corregido: TileServer-GL quedaba vivo tras un cierre forzado de la aplicación.
- Botones y diálogos de Qt en español; la ventana 2D clásica cabe en una pantalla de portátil.
- CI en Linux (Ubuntu); corregida la búsqueda de ffmpeg junto a la aplicación fuera de Windows.

### Etapa 7 — Documentación (2026-12-02)
- SAD, SDD (con inventario de clases generado), manual de usuario, manual de instalación, guía de desarrollo,
  solución de problemas, referencia de configuración y sistema de diseño generados desde el código, deuda técnica
  generada desde el registro, y este registro de cambios.
- `tools/check_docs.py` y `tests/python/test_docs.py`: revisión cruzada documentos ↔ código en cada ejecución de pruebas.

### Etapa 6 — Distribución (2026-12-02; `0477e32`, `625d594`, `9190b7b`)
- Instalador Inno Setup por usuario y ZIP portable con SHA-256, SBOM CycloneDX y avisos de terceros; el ZIP es
  reproducible bit a bit desde dos clones del mismo commit.
- Visor FRECCIA_XAE congelado (onedir) desde bloqueos de dependencias con hashes.
- `GUI_FRECCIA --self-test=<archivo>`: autodiagnóstico de la instalación sin abrir ventanas.
- `deployment/docker`: TileServer-GL y backend del mapa (validado, sin arrancar).
- Corregido: la ruta del logo del visor congelado.

### Etapa 5 — Optimización (2026-12-02; `d41ac2d`)
- Gráficas con memoria acotada y reducción al ancho de pantalla; refresco agrupado (40 Hz como máximo). El coste
  ya no crece con la duración de la sesión.
- Trayectoria 3D incremental y acotada; buzón de video «el último frame gana»; Cesium dibuja solo cuando cambia algo.

### Etapa 4 — Interfaz (2026-12-01; `bb1a199`, `cb11682`)
- Sistema de diseño con tema claro y oscuro, estados con icono y texto, centro de notificaciones.
- Ventana principal por módulos (opcional, `ui.shell`) con atajos, cabecera y barra de estado; módulos Actitud,
  Sesiones, Configuración, Diagnóstico y Visores.

### Etapa 3 — Datos (2026-11-22; `afd8e4b` … `f2ccea6`)
- Reglas de calidad configurables que marcan sin corregir; sesión v1 con manifiesto y eventos; reproceso
  determinista, conversor y exportación (`buho_data`); reproducción con reloj, velocidad y control de flujo; eje de
  tiempo real; esquemas publicados y validador.

### Etapa 2 — Arquitectura (2026-11-22; `8cc66ae` … `d46f085`)
- Núcleo `buho_core` con regla de dependencias, bus tipado, raíz de composición sin singletons, adquisición en su
  propio hilo con reconexión, configuración por capas con esquema, procesos externos supervisados, contrato v1.

### Etapa 1 — Problemas críticos (2026-11-21; `eecf83f`, `669cb50`, `e0ce08c`, `3e4b93a`)
- Sin datos fabricados (0,0, servo 0° → 90°), precisión completa, bitácora cruda, cierre íntegro de sesión,
  telemetría TCP solo en 127.0.0.1, visores que reensamblan y reconectan, indicadores que solo muestran lo medido.

### Etapa 0 — Red de seguridad (2026-11-21)
- `.gitignore` y retiro de artefactos del índice, pruebas de caracterización C++ y Python, presets de CMake, CI de
  Windows, herramientas de prueba e inventario de dependencias.

## Antes de la modernización

Historial de `develop` hasta `5b9843f` (2026-07-20): ventanas 2D y 3D, cuatro cámaras por FFmpeg, publicación TCP,
visor Python con mapa y modelo STL, mapa offline Cesium. Su estado está descrito en la
[auditoría](docs/01-Audit/Current_Architecture.md).
