# Documento 7 — Auditoría de seguridad, permisos y autorizaciones (Fase VI)

> Autenticación = verificar **quién** se conecta o usa la app. Autorización = decidir **qué** puede hacer. Hoy no existe ninguna de las dos (SEG-11): es aceptable para una estación monousuario **siempre que** los servicios no se expongan a la red, lo que hoy sí ocurre (SEG-01, SEG-03).

## 1. Activos

| Activo | Por qué importa |
|---|---|
| Telemetría en vivo (posición, actitud, servos) | Integridad para decisiones de seguridad de vuelo; confidencialidad moderada (posición del vehículo) |
| Video de cámaras | Integridad (no suplantable) |
| Sesiones grabadas (CSV) | Evidencia post-vuelo; integridad y disponibilidad |
| Configuración (puertos, umbrales) | Integridad (umbrales de alerta) |
| Equipo del operador | Disponibilidad durante la operación |
| Código y builds | Integridad de la cadena de suministro |

## 2. Superficie de ataque y límites de confianza

```mermaid
flowchart LR
    subgraph TB1["Límite: red local / Internet (no confiable)"]
        LAN["Hosts de la LAN"]
        WEB["Proveedores de teselas / CDN"]
        CAMS["Fuentes UDP"]
    end
    subgraph TB2["Límite: equipo del operador"]
        GUI["GUI_FRECCIA<br/>TCP 0.0.0.0:5000<br/>UDP *:5600-5603"]
        LEG["Visor heredado<br/>WebEngine permisivo"]
        MAP["Flask 127.0.0.1:5001"]
        TS["TileServer 127.0.0.1:8080"]
        PATH["Binarios por PATH<br/>ffmpeg, tileserver-gl, npx, .ps1"]
        FS[("Archivos CSV<br/>rutas relativas al CWD")]
    end
    LAN -- "sin auth" --> GUI
    CAMS -- "sin auth" --> GUI
    LEG -- "HTTPS + JS remoto" --> WEB
    GUI -- "ejecuta" --> PATH
    MAP -- "ejecuta" --> PATH
    GUI --> FS
```

## 3. Modelo de amenazas (STRIDE resumido, AS-IS)

| Amenaza | Vector | Probabilidad | Impacto | Hallazgo | Mitigación propuesta |
|---|---|---|---|---|---|
| **S**uplantación de video | Envío de MPEG-TS a UDP 5600–5603 desde la LAN | Media (red de campus/campo) | Alto (decisiones con video falso) | SEG-03 | Bind a interfaz del enlace de video; filtro por IP de origen; firewall |
| Suplantación de servicio local | Proceso que ocupa 127.0.0.1:8080/5000 antes que el legítimo | Baja | Medio | SEG-09 | Puertos dinámicos entregados al hijo + verificación de identidad |
| **T**ampering de sesiones | Edición de CSV sin integridad | Baja | Medio | DAT-07 | Hash SHA-256 por archivo en el manifiesto al cerrar la sesión |
| **R**epudio | Sin registro de acciones del operador | Media | Bajo | — | `events.jsonl` con acciones (grabar, reiniciar, cambiar puerto) |
| **I**nformación expuesta | Cualquier host lee la telemetría por TCP 5000 | Media | Medio | SEG-01 | Bind 127.0.0.1 por defecto; modo LAN con token |
| Fuga de rutas/identidades | Archivos IDE, logs y binarios versionados | Alta (ya ocurrió) | Bajo | SEG-07 | `.gitignore`, retirar del índice |
| **D**enegación de servicio | Conexiones TCP ilimitadas o clientes que no leen → memoria del proceso GUI | Media | Alto (durante vuelo) | SEG-01 + COM-04 | Límite de clientes, colas acotadas |
| DoS por datos | Línea serie sin `\n` → buffer sin límite | Baja | Medio | COM-13 | Longitud máxima |
| **E**levación / ejecución | Secuestro de `PATH` (ffmpeg, npx, tileserver-gl.ps1 con `-ExecutionPolicy Bypass`) | Baja | Alto | SEG-06 | Binarios empaquetados con ruta absoluta y hash |
| Ejecución vía contenido web | WebEngine con contenido local que accede a remoto, contenido inseguro y JS con portapapeles; Leaflet por CDN sin SRI | Baja | Medio | SEG-04 | Ajustes por defecto, recursos locales, CSP |
| Sandbox desactivado | `QTWEBENGINE_DISABLE_SANDBOX=1` | Baja | Medio | SEG-05 | Eliminar |
| Decodificador FFmpeg | Flujo malicioso hacia el demuxer/decoder | Baja | Alto | SEG-03 | FFmpeg actualizado y fijado; aislamiento del proceso decodificador |

## 4. Permisos del sistema operativo

| Recurso | Componente | Permiso necesario | Motivo | Riesgo actual | Recomendación |
|---|---|---|---|---|---|
| Puerto serie COMx | `SerialReader` | Lectura exclusiva del dispositivo (usuario estándar en Windows; grupo `dialout` en Linux) | Telemetría | Abre COM3 automáticamente: puede capturar otro dispositivo | Abrir solo el puerto elegido/recordado |
| TCP 5000 escucha | `DataTopic` | Regla de firewall (Windows la solicita) | Publicación | Exposición a la LAN | Bind 127.0.0.1; sin regla de firewall necesaria |
| UDP 5600–5603 escucha | `VideoManager`/`ffmpeg` | Regla de firewall | Video | Exposición | Interfaz configurable; regla limitada al perfil de red del enlace |
| Ejecutar `ffmpeg.exe` | `VideoManager` | Ejecución de proceso | Recepción de video (modo CLI) | Binario resuelto por `PATH` | Ruta absoluta del binario instalado |
| Ejecutar `FRECCIA_XAE.exe` | `InicioWindow` | Ejecución | Visor | Ruta relativa al CWD | Ruta relativa a `applicationDirPath()` |
| Ejecutar `node`/`npx`/`.ps1` | `PyWindow/main.py` | Ejecución + `-ExecutionPolicy Bypass` | TileServer-GL | Omite política de PowerShell | Eliminar dependencia en runtime (ADR-0005) |
| Escritura `../data`, `../Source_Py` | `FileHelper`, `DataCleaner` | Escritura en directorio relativo al CWD | Sesiones | Con instalación en `Program Files` falla en silencio | `%LOCALAPPDATA%\BUHO_CURRU` (sin elevación) |
| Escritura junto a `__file__` | Visor heredado | Escritura | CSV del visor | En el .exe es un directorio temporal borrado | Directorio de datos del usuario |
| Directorio temporal | Visor heredado | Escritura | HTML temporal del mapa | Correcto (se borra al cerrar) | Recursos embebidos en lugar de archivo temporal |
| Lectura `~/Desktop/*.mbtiles` | `PyWindow/main.py` | Lectura del Escritorio | Búsqueda del MBTiles | Acceso innecesario al Escritorio | Ruta configurada o carpeta de datos |
| Configuración | — | — | No existe archivo de configuración | — | `%APPDATA%\BUHO_CURRU\config.json` |
| Logs | — | — | Solo `qDebug` (invisible en apps GUI de Windows) | Diagnóstico imposible en campo | `%LOCALAPPDATA%\BUHO_CURRU\logs` con rotación |
| Privilegios de administrador | — | **Ninguno requerido** (no se encontró ninguna operación privilegiada) | — | — | Instalador por usuario (`PrivilegesRequired=lowest`) |

## 5. Seguridad de comunicaciones

| Servicio | Exposición | Autenticación | Autorización | Cifrado | Validación de origen | Validación de entrada |
|---|---|---|---|---|---|---|
| TCP 5000 | Todas las interfaces | No | No | No | No | N/A (no lee del cliente) |
| UDP 5600–5603 | Todas las interfaces | No | No | No | No | La realiza FFmpeg |
| Flask 5001 | 127.0.0.1 | No | No | No | No (sin CORS configurado; solo GET) | Rutas con conversores `int`/`path` seguros (verificado) |
| TileServer 8080 | 127.0.0.1 | No | No | No | Aviso de *Host header poisoning* (mitigado por bind local) | — |
| pywebview JS | Proceso | N/A | N/A | N/A | N/A | `json.dumps` (seguro frente a inyección) |
| Visor heredado `runJavaScript` | Proceso | N/A | N/A | N/A | N/A | Interpola `float` (seguro) |
| Serie | Física | N/A | N/A | N/A | N/A | Débil (DAT-08) |

Secretos y credenciales: **no hay** secretos en el código (el token de Cesium ion está vacío a propósito; no se encontraron claves de API). Sesiones de usuario: no aplican.

## 6. Seguridad de Docker

No existe ninguna configuración Docker (DKR-01): **no hay nada que auditar**. Los requisitos de seguridad para la implementación propuesta (usuario no root, `cap_drop: [ALL]`, `no-new-privileges`, sistema de archivos de solo lectura, imágenes fijadas por *digest*, puertos publicados en 127.0.0.1, *healthchecks*, *secrets* fuera del repo, rotación de logs) se especifican en el [Plan Docker](../08-Deployment/Develop_Docker_Plan.md#5-seguridad).

## 7. Licenciamiento y cadena de suministro (bloqueante para distribuir `main`)

> Análisis técnico, **no** asesoría legal. Debe validarse con la oficina jurídica / de transferencia de la universidad.

| Componente | Licencia (según el proyecto upstream) | Obligación al redistribuir | Situación actual |
|---|---|---|---|
| Código de BUHO_CURRU | **Ninguna declarada** | Sin licencia nadie tiene permiso explícito de uso/redistribución | Falta `LICENSE` |
| Qt 6 Core/Gui/Widgets/Network/SerialPort/OpenGLWidgets | LGPLv3 (o comercial) | Enlace dinámico, permitir reemplazo de DLL, incluir licencia y aviso | Enlace dinámico (cumplible) |
| **Qt Charts, Qt Data Visualization** | **GPLv3** (o comercial) | La aplicación distribuida debe ser compatible con GPLv3 (código fuente disponible) | Sin licencia de proyecto |
| **PyQt6** (+ WebEngine) | **GPLv3** (o comercial de Riverbank) | Ídem para el visor | — |
| PySide6 (alternativa) | LGPLv3 | — | — |
| FFmpeg | LGPL o GPL según el *build* (los *builds* "essentials" de gyan.dev incluyen x264 → GPL) | Si se redistribuye `ffmpeg.exe`: licencia + código fuente correspondiente | Se usa el del sistema |
| CesiumJS 1.141.0 | Apache-2.0 | Incluir LICENSE y NOTICE | No incluidos en el bundle vendorizado |
| Leaflet 1.9.4 | BSD-2-Clause | Mantener aviso | Aviso presente en el `.js` minificado |
| TileServer-GL | BSD-2-Clause | Aviso | No redistribuido |
| Flask, pywebview, numpy, numpy-stl | BSD | Aviso | — |
| pyqtgraph, trimesh | MIT | Aviso | — |
| Datos OSM | ODbL | **Atribución visible** | Atribución **oculta** en Cesium (`creditContainer.style.display="none"`, verificado) |
| MBTiles "maptiler-osm-2020-02-10-v3.11-planet" | Términos de MapTiler / OpenMapTiles (CC-BY) | Atribución; restricciones de uso según licencia de descarga | No verificable desde el repo |
| Teselas OSM en línea | Política de uso de teselas de OSMF | User-Agent identificativo; uso moderado | **User-Agent falsificado** (`client_viewer.py:225`) |
| Modelo `CoheteGUI.STL`, logos | Propiedad del equipo | — | Sin declaración |

**Recomendación:** adoptar **GPLv3** para el proyecto (compatible con Qt Charts/Data Visualization y PyQt6; natural para un proyecto académico), o presupuestar licencias comerciales; generar `THIRD_PARTY_NOTICES.md` y un SBOM CycloneDX en el pipeline de release; restaurar la atribución en los mapas.

## 8. Recomendaciones priorizadas

| Prioridad | Acción | Hallazgos |
|---|---|---|
| P0 | `DataTopic` en 127.0.0.1 + límite de clientes y colas | SEG-01, COM-04 |
| P0 | Decidir licencia del proyecto y restaurar atribuciones | SEG-02 |
| P1 | Retirar flags inseguros de WebEngine y el sandbox desactivado | SEG-04, SEG-05 |
| P1 | Retirar binarios/IDE/logs del índice; `.gitignore` | SEG-07 |
| P1 | Fijar dependencias + `pip-audit`/`npm audit` + SBOM en CI | SEG-08 |
| P2 | Binarios externos con ruta absoluta y verificación de hash | SEG-06 |
| P2 | Bind de video configurable + guía de firewall | SEG-03 |
| P3 | Puertos dinámicos para sidecars; servir estáticos sin Werkzeug | SEG-09, SEG-10 |

## 9. Riesgos residuales (tras aplicar el plan)

- Enlaces de radio y video sin autenticación en capa física/red: fuera del alcance de la app; mitigable solo con segmentación de red.
- Integridad de la trama serie: sin CRC/firma en el formato actual — **[PENDIENTE]** evaluar CRC en el firmware (cambio de protocolo v2).
- Dependencia de FFmpeg como decodificador de datos no confiables: mantener actualizado.
