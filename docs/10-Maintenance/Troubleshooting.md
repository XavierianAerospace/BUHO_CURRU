# Solución de problemas

> Estado de la rama `feature/modernizacion` (2026-12-02). Cubre **todos los avisos** que la aplicación publica en
> su centro de notificaciones (los comprueba `tests/python/test_docs.py`: cada origen que aparece en el código
> tiene su apartado aquí). Los avisos se ven en la franja bajo la barra superior, en la cabecera de la ventana
> principal («▲ N avisos») y en el módulo Diagnóstico, y van también al registro.

## 1. Dónde mirar

| Qué | Dónde |
|---|---|
| Sesiones (`raw.log`, `samples.csv`, `manifest.json`, `events.jsonl`) | `%LOCALAPPDATA%\BUHO_CURRU\sessions\<inicio UTC>\` (o `data.dir`) |
| Grabaciones del botón Grabar | `%LOCALAPPDATA%\BUHO_CURRU\recordings\` |
| Registro de la aplicación | `%LOCALAPPDATA%\BUHO_CURRU\logs\buho.log`: arranque, cierre, avisos y errores con hora UTC (`[I]`, `[W]`, `[E]`) |
| Registro de los visores externos | `%LOCALAPPDATA%\BUHO_CURRU\logs\visor.log` y `mapa.log` |
| Rotación de los registros | Al superar 10 MB, cada uno pasa a `.1` y se guardan 5 (`.1` a `.5`) |
| Configuración del usuario | `%APPDATA%\BUHO_CURRU\config.json` ([referencia](../08-Deployment/Configuration.md)) |
| Estado de la instalación | `XAE_003_Telemetry.exe --self-test=informe.txt` (no abre ventanas; código 0 si no falta nada imprescindible) |

## 2. Avisos de la aplicación

| Origen | Nivel | Mensaje | Qué significa | Qué hacer |
|---|---|---|---|---|
| Puerto serie | ▲ Aviso | «COMx no responde; se reintenta solo» | El puerto no abre o el dispositivo se desconectó | La aplicación reintenta cada 1, 2, 4 y luego 8 s. Revise el cable USB y la radio; si el puerto cambió de nombre, elija otro en «Configurar puerto serie…» (o en Configuración) |
| Puerto serie | ✔ Normal | «COMx abierto de nuevo» | Se recuperó el enlace | Nada |
| Puerto serie | ▲ Aviso | «No se pudo abrir COMx; se seguirá intentando» | Se aplicó un puerto que no abre | Pruebe otro puerto o reconecte el dispositivo |
| Telemetría | ▲ Aviso | «Sin datos desde hace N s» | No llega ninguna trama válida desde hace `session.signalTimeoutS` (30 s por defecto); el cronómetro se detiene | Compruebe la radio, el puerto y que la recepción no esté en pausa (F5 / «Recibir datos») |
| Telemetría TCP | ▲ Aviso | «El puerto 5000 está ocupado; esta copia publica en el N» (al iniciar) | Hay otra copia de la aplicación abierta, u otro programa usa ese puerto | Cierre la otra copia: solo una puede usar el puerto serie, los de video y los de telemetría |
| Grabación | ✔ Normal | «Sesión reiniciada: la grabación sigue en un archivo nuevo» | Se pulsó Reiniciar mientras se grababa | Nada: las dos partes están en `recordings` |
| Vuelo | ✔ / ▲ / ✖ | «Despegue», «Apogeo: …», «Aterrizaje a … de la rampa»; «Señal perdida en vuelo», «Descenso muy rápido», «Inclinación…», «Batería baja», fallo de recuperación | Fases y alarmas del modo vuelo, deducidas de la telemetría recibida | Las fases son informativas. En una alarma, haga lo que indica el aviso; los umbrales están en `flight.*` de la [configuración](../08-Deployment/Configuration.md) |
| Aviónica | ✔ / ▲ | «PING: la aviónica confirmó la orden», «… sin respuesta en 3 s», «… no se envió…» | Resultado de una orden (solo con `commands.enabled`) | Sin respuesta: el firmware no entiende las órdenes (ICD §2.4) o el enlace es de un solo sentido |
| Calidad de datos | ▲ Aviso | «Altura (u otro campo) fuera del rango admitido (…): no se dibuja ni se publica» | 10 muestras seguidas con ese campo fuera del rango de las reglas; se guarda en la sesión con su marca | Si el valor es correcto, amplíe su rango en `quality.fields`. Para la misión orbital simulada, abra la aplicación con `--profile mision_orbital` |
| Almacenamiento | ✖ Crítico | «No se pueden guardar los datos de la sesión: …» | Falló la escritura de la sesión; la adquisición sigue | Libere espacio o cambie `data.dir` a una carpeta escribible |
| Reproducción | ▲ Aviso | «No se pudo reproducir <archivo>: …» | El archivo no tiene un formato reconocido o no se puede leer; la recepción en vivo no cambia | Elija un `samples.csv`, una grabación `rec_*.csv` o un CSV de los formatos anteriores |
| Exportación | ✔ / ▲ | «N muestras exportadas a …» o el motivo del fallo | Resultado de «Exportar CSV de 17 columnas…» en Sesiones | Si falla: la sesión no tiene `samples.csv` o el destino ya existe o no es escribible |
| Sesiones | ▲ Aviso | «N sesión(es) no se cerraron (cierre inesperado): …» (al arrancar) | La aplicación se cerró de golpe (cierre forzado, corte de luz) y esas sesiones tienen `"state": "open"` en `manifest.json` | Sus datos están en disco. En Sesiones, seleccione la sesión «▲ interrumpida» y pulse **Recuperar** |
| Sesiones | ✔ / ▲ | «Sesión … recuperada: N muestras en …» o «No se pudo recuperar …» | Resultado de **Recuperar**: se crea `<sesión>_recuperada`, cerrada, reprocesando `raw.log`; la original no se toca | Si falla: la copia ya existe o la sesión no tiene `raw.log` |
| Configuración | ▲ Aviso | El aviso del archivo de configuración (clave desconocida, tipo o límites) | Esa clave se ignora y se usa el valor de la capa anterior | Corrija `config.json` según la [referencia](../08-Deployment/Configuration.md) |
| Configuración | ▲ Aviso | «No se pudo guardar el puerto: …» | El puerto se aplicó pero no quedó guardado | Revise los permisos de `%APPDATA%\BUHO_CURRU` |
| Proceso externo | ✖ Crítico | «El proceso «visor» (o «mapa») terminó con error: …» y la ruta de su registro | El visor o el mapa se cerró con error; el supervisor lo reinicia (hasta 3 veces el visor y 2 el mapa) | Lea `logs\visor.log` o `logs\mapa.log`. Si solo se abrió el mapa o el visor, además aparece un diálogo |
| Visor | ▲ Aviso | Error de carga del mapa, el modelo STL o la vista 3D | El proceso del visor detectó un problema | Lea `logs\visor.log`; para un fallo de teselas, revise también `logs\mapa.log` |
| Mapa | ▲ Aviso | El servidor informa la causa del error | Archivo, dependencia o puerto del servidor | Lea `logs\mapa.log`. Si usa un mapa vectorial, el registro indica la ubicación del log de TileServer-GL |

## 3. Otros problemas

| Síntoma | Causa probable | Qué hacer |
|---|---|---|
| Visores: «No se encontró el visor XAE_003_Visor (clave viewer.path o variable BUHO_VIEWER_PATH)» | El visor no está junto al ejecutable, en `viewers\XAE_003_Visor` (o `viewers\FRECCIA_XAE`) ni en `Source_Py\dist` | Indique la ruta con `viewer.path` o genere el paquete con el visor (`tools/package_windows.ps1 -WithViewer`) |
| Visor, en el lugar del mapa: «Mapa 3D no disponible. No se encontró Python…» o «…el mapa offline…» | Se eligió ejecutar el mapa desde fuentes o el paquete se generó sin el servidor autónomo | Revise «Mapa 3D (servidor)» y «Mapa 3D (.mbtiles)» en `XAE_003_Telemetry.exe --self-test=informe.txt`. Consulte el [manual del mapa](../../Source_Files/PyWindow/README_MAPA.md) |
| Mapa offline: «✖ Sin teselas del mapa: no responde …» sobre el globo | TileServer-GL no está en marcha o no encuentra el `.mbtiles` (antes el globo quedaba azul sin explicación, COM-11) | Revise `logs\mapa.log`, que TileServer-GL esté instalado y la clave `map.mbtiles` |
| Cámaras con «✖ SIN VIDEO» | No llegan frames: ffmpeg no está (el paquete no lo incluye) o no hay flujo en el puerto UDP | `--self-test` dice si encuentra ffmpeg; indique `video.ffmpegPath` o `FRECCIA_FFMPEG_PATH`. Puertos: `video.ports` (5600–5603). Si las cámaras emiten desde otro equipo, `video.bind` con la IP de la interfaz que las recibe (por defecto solo se acepta video de este equipo) |
| Al abrir el instalador: «Una directiva de Control de aplicaciones bloqueó este archivo» (solo «Aceptar») | Smart App Control está activado y el instalador no está firmado ([R-171](../09-Testing/Test_Results.md#12-licencia-versión-200-firma-docker-y-trivy-2026-12-03)) | No hay forma de continuar desde ese mensaje. Instale en un equipo con Smart App Control apagado o espere al instalador firmado; apagarlo es decisión del dueño del equipo (Seguridad de Windows → Control de aplicaciones y navegador) |
| Visor, en el lugar del mapa: «Esperando el servidor del mapa 3D en http://127.0.0.1:…» | TileServer-GL y Flask tardan unos segundos en arrancar (más con el MBTiles del planeta); el visor reintenta cada 2 s | Si no pasa, revise `logs\mapa.log`. Con `map.url`, que ese servidor esté en marcha |
| Visor: el ángulo de ataque (modelo 3D) en negro | Sin OpenGL ≥ 2.1 en la GPU: con OpenGL por software Qt y PyOpenGL usan bibliotecas distintas (R-172) | Actualice el controlador de la tarjeta gráfica. En máquinas virtuales o escritorio remoto sin GPU no se puede |
| Vista 3D o cámaras en negro | Sin contexto OpenGL | `--self-test` informa de la versión de OpenGL. El paquete lleva `opengl32sw.dll` (OpenGL por software) para equipos sin controlador, también en el visor congelado (R-171). En el visor, la vista 3D de actitud sigue en negro con OpenGL por software |
| Una sesión tiene `"state": "open"` en `manifest.json` | La aplicación no se cerró de forma ordenada (cierre forzado, corte de luz) | Los datos escritos hasta el último vaciado (como mucho 1 s) están en `samples.csv` y `raw.log`. Al arrancar, un aviso lo indica; **Recuperar** (módulo Sesiones) o `buho_data reprocess` crean una copia cerrada desde `raw.log` |
| Muchas muestras marcadas `rate_exceeded` o `spike` | Las reglas de calidad por defecto no están validadas con datos reales; con el simulador, que genera valores aleatorios, es normal | Ajuste la sección `quality` (o un perfil). Marcar no cambia ni borra ningún valor |
| El empaquetado falla con «La ruta más larga del paquete tendría … caracteres» | Inno Setup no abre rutas de 260 caracteres o más | Clone el repositorio en una carpeta más corta (raíz de 55 caracteres como mucho) |
| «Calibrar acelerómetro» o «Calibrar giroscopio» no hacen nada | No existe todavía el protocolo de comandos hacia el firmware | Están ocultas salvo con `ui.showCalibration` |
