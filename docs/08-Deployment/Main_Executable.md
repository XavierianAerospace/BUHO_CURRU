# Manual de instalación (Windows)

> Versión 2.0.0. Licencia GPL-3.0-or-later (`LICENSE.txt` en el paquete; el instalador la muestra antes de
> instalar). Cómo se generan: [Guía de desarrollo §5](../10-Maintenance/Development.md#5-paquetes-de-windows).
> Lo comprobado está en [Test_Results R-140](../09-Testing/Test_Results.md#9-etapa-6--distribución-2026-12-02).

## 1. Qué hay en cada paquete

| Archivo | Uso |
|---|---|
| `XAE_003_Telemetry-2.0.0-win64.exe` | Instalador (Inno Setup). Instala para el usuario actual, sin administrador, en `%LOCALAPPDATA%\Programs\XAE_003_Telemetry` (una instalación anterior se actualiza en su carpeta, `BUHO_CURRU`) |
| `XAE_003_Telemetry-2.0.0-win64.zip` | La misma aplicación sin instalar: se descomprime y se ejecuta `XAE_003_Telemetry.exe` |
| `SHA256SUMS.txt` | SHA-256 de los dos; compruébelo con `Get-FileHash <archivo> -Algorithm SHA256` |

Contenido: `XAE_003_Telemetry.exe` con las bibliotecas de Qt y del compilador, `buho_data.exe` (herramienta de datos),
`viewers\XAE_003_Visor\` (visor del mapa 3D y el ángulo de ataque, con su propio Python), `PyWindow\` (el servidor
del mapa 3D, desde el 2026-12-06) y `licenses\` (avisos de terceros y el SBOM con el SHA-256 de cada archivo).

**No incluye** ffmpeg (necesario para el video) ni lo que usa el servidor del mapa: Python con sus dependencias
(`PyWindow\requirements.txt`), TileServer-GL y el archivo `.mbtiles` (decenas de GB). La aplicación toma el
`.mbtiles` del **Escritorio** (o el de la clave `map.mbtiles`). Sin todo ello, el visor se abre con el ángulo de
ataque y explica qué falta en el lugar del mapa; el autodiagnóstico (`--self-test`) lo indica en «Mapa 3D». Ver §6.

## 2. Requisitos

| Requisito | Detalle |
|---|---|
| Sistema | Windows 10/11 de 64 bits. Probado en Windows 11 |
| OpenGL | 2.1 o superior para la vista 3D y las cámaras; sin controlador, el paquete usa `opengl32sw.dll` (por software) |
| Disco | 626 MB instalado (con el visor) |
| Radio | El dispositivo USB-serie de la telemetría (por defecto COM3, 115200 baudios) |

## 3. Instalar

Con la interfaz: doble clic en el instalador y siga los pasos. En silencio (por ejemplo, para varios equipos):

```powershell
.\XAE_003_Telemetry-2.0.0-win64.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER
```

Se crea un acceso en el menú Inicio (carpeta BUHO_CURRU) y una entrada en «Aplicaciones instaladas». Windows
puede mostrar el aviso de SmartScreen: el instalador **no está firmado** (sin certificado Authenticode). El aviso
no cambia nada de la aplicación: pulse «Más información» y «Ejecutar de todas formas». Para quitarlo hace falta
firmar con un certificado de firma de código emitido por una autoridad de certificación ([Guía de desarrollo §5](../10-Maintenance/Development.md#5-paquetes-de-windows)).

**Smart App Control.** En un Windows 11 que lo tenga activado (una instalación nueva lo pone en evaluación y lo
activa sola a los pocos minutos) el instalador sin firmar **no se puede ejecutar**: aparece «Una directiva de Control
de aplicaciones bloqueó este archivo» con un único botón, «Aceptar», y no hay «Ejecutar de todas formas»
([Test_Results R-171](../09-Testing/Test_Results.md#12-licencia-versión-200-firma-docker-y-trivy-2026-12-03)). El estado está en Seguridad de Windows → Control de aplicaciones y navegador. Apagarlo
es decisión del dueño del equipo y Microsoft no siempre permite volver a activarlo sin reinstalar Windows; la
solución para el proyecto es distribuir el instalador firmado (pendiente de certificado).

## 4. Comprobar la instalación

```powershell
& "$env:LOCALAPPDATA\Programs\XAE_003_Telemetry\XAE_003_Telemetry.exe" --self-test=$env:TEMP\buho-self-test.txt
Get-Content $env:TEMP\buho-self-test.txt
```

No abre ninguna ventana. Comprueba las bibliotecas, el plugin de plataforma, los recursos, la carpeta de datos,
OpenGL, los puertos serie, ffmpeg y el visor, y termina con código 0 si no falta nada imprescindible (ffmpeg y el
visor son avisos, no fallos).

## 5. Datos y configuración

| Qué | Dónde | ¿Se borra al desinstalar? |
|---|---|---|
| Sesiones, grabaciones y registros | `%LOCALAPPDATA%\BUHO_CURRU\` (`sessions`, `recordings`, `logs`) o `data.dir` | No |
| Configuración del usuario | `%APPDATA%\BUHO_CURRU\config.json` | No |

Referencia de todas las claves: [Configuración](Configuration.md).

## 6. Lo que se instala aparte

| Componente | Para qué | Cómo |
|---|---|---|
| ffmpeg | Video de las 4 cámaras | Indique la ruta en `video.ffmpegPath` o en la variable `FRECCIA_FFMPEG_PATH` (o póngalo en el `PATH`). Para distribuirlo con la aplicación, elija una compilación LGPL (ADR-0011) |
| Mapa offline | Módulo Visores → Mapa offline | Ver [README_MAPA](../../Source_Files/PyWindow/README_MAPA.md); para desarrollo, los servicios del mapa en [Docker](Develop_Docker_Plan.md) |

## 7. Actualizar

Ejecute el instalador de la versión nueva: usa el mismo identificador de aplicación, así que reemplaza los
binarios en la misma carpeta y conserva datos y configuración (están fuera de ella). **Sin probar**: todavía no
existe una segunda versión del paquete con la que comprobarlo (TC-DIST-06). Las sesiones de las versiones
anteriores a la Etapa 3 se convierten con `buho_data convert`.

## 8. Desinstalar

Desde «Aplicaciones instaladas» o en silencio:

```powershell
& "$env:LOCALAPPDATA\Programs\BUHO_CURRU\unins000.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
```

Comprobado: elimina la carpeta, la entrada de desinstalación y el acceso del menú Inicio, no deja procesos y
conserva los datos del usuario (R-140). Para borrarlos también, elimine a mano `%LOCALAPPDATA%\BUHO_CURRU` y
`%APPDATA%\BUHO_CURRU`.

## 9. Problemas

[Solución de problemas](../10-Maintenance/Troubleshooting.md).
