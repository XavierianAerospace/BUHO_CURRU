# Glosario

| Término | Definición en este proyecto |
|---|---|
| **AltDiff** | Campo 14 de la trama: altitud relativa en metros (referencia pendiente de especificar). |
| **AS-IS / TO-BE** | Estado actual verificado / arquitectura propuesta (sujeta a aprobación). |
| **Bitácora cruda (raw log)** | Registro inmutable de cada línea recibida con tiempos de recepción y número de secuencia. Hoy **no existe**: el archivo llamado "raw" guarda valores ya convertidos. |
| **Bus de telemetría** | Mecanismo interno de publicación de muestras. Hoy `DataTopic` (texto); propuesto `TelemetryBus` (tipado). |
| **Contrato v1** | Formato de mensaje versionado propuesto para clientes externos (ICD §5). |
| **CWD** | Directorio de trabajo del proceso. Las rutas actuales dependen de él (ARQ-04). |
| **DataTopic** | *Singleton* C++ que reenvía cada muestra limpia a las vistas (señal) y a clientes TCP (puerto 5000). |
| **ENU** | Sistema local Este-Norte-Arriba en metros respecto a un origen. La vista de trayectoria usa Este y Norte respecto a la primera posición válida de la sesión (`LocalTangentPlane`), rotulados en grados de longitud y latitud; la vertical es la altura. |
| **Euler ZYX** | Convención aeroespacial yaw→pitch→roll (R = Rz·Ry·Rx). El visor Python aplica la inversa (COD-02). |
| **FRECCIA_XAE** | Nombre anterior del visor Python empaquetado y prefijo de los títulos de ventana; desde el 2026-12-06, XAE_003_Telemetry_Visor y «XAE_003_Telemetry - …». La aplicación todavía encuentra un visor con el nombre anterior. |
| **XAE_003_Telemetry** | Nombre del ejecutable C++ (target de CMake) desde la versión 2.0.0: BUHO_CURRU (la estación de tierra), XAE (el decodificador y visor) y 003 (tercera aplicación del Semillero XavierianAerospace). |
| **GUI_FRECCIA** | Nombre anterior del ejecutable (hasta la versión 2.0.0); aparece en los documentos de auditoría. |
| **Hampel (filtro)** | Detector de atípicos basado en mediana y MAD; propuesto para **marcar** picos sin imputar. |
| **HDOP** | Dilución horizontal de la precisión GNSS; adimensional (la UI lo rotula en "°"). |
| **Imputación** | Sustituir un valor por otro estimado (la media, una constante). La limpieza actual imputa y persiste el resultado (DAT-01/04). |
| **Job Object** | Mecanismo de Windows para agrupar procesos; con `KILL_ON_JOB_CLOSE` los hijos terminan cuando termina la app. |
| **MBTiles** | Base SQLite de teselas de mapa (vectoriales o raster). |
| **Modo CLI / modo lib (video)** | Recepción con `ffmpeg.exe` como proceso hijo / con bibliotecas libav enlazadas (`HAS_FFMPEG`). Los builds auditados usan CLI. |
| **Monolito modular** | Un solo proceso con módulos (bibliotecas) de límites explícitos. |
| **Null Island** | Coordenada (0°, 0°); aparece cuando la limpieza sustituye posiciones inválidas por 0. |
| **Perfil** | Conjunto de valores de configuración por modalidad (`desktop`, `docker`) o por sitio (p. ej. "Bogotá 2600 m"). |
| **PiP** | *Picture-in-Picture*: miniaturas de cámaras sobre la cámara ampliada (en un recuadro que se arrastra) o encima de la trayectoria a pantalla completa (en una franja). |
| **Puertos y adaptadores (hexagonal)** | Interfaces del núcleo (puertos) implementadas por tecnologías concretas (adaptadores). |
| **REC** | Grabación manual iniciada con "● Grabar" (archivo `rec_*.csv`). |
| **Sesión (CSV de sesión)** | Archivo `clean_session_*.csv` creado automáticamente al recibir la primera muestra; único formato que "Ver antiguos" puede reproducir. |
| **Sidecar** | Proceso auxiliar supervisado por la aplicación principal (p. ej. servidor del mapa). |
| **TileServer-GL** | Servidor Node.js que renderiza teselas vectoriales MBTiles a PNG. |
| **Trama** | Línea CSV enviada por el computador de vuelo (15 o 17 campos). |
| **Visor heredado** | `Source_Py/client_viewer.py` empaquetado como `XAE_003_Telemetry_Visor.exe` (antes `FRECCIA_XAE.exe`). Hasta el 2026-12-05: mapa Leaflet en línea, cámaras y modelo STL; desde entonces, mapa 3D Cesium (2/3) y ángulo de ataque con el modelo STL (1/3). |
| **3σ (filtro)** | Regla que considera atípico un valor a más de 3 desviaciones estándar de la media reciente. |
