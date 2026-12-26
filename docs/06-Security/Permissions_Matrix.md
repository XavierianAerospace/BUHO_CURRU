# Matriz de permisos

> Estado de la rama `feature/modernizacion` (2026-12-05). Qué necesita cada componente para funcionar. Nada pide
> privilegios de administrador (SEG-12, R-140). Amenazas en el [modelo de amenazas](Threat_Model.md).

## 1. Componentes

| Componente | Cuenta | Archivos (lectura) | Archivos (escritura) | Red | Otros |
|---|---|---|---|---|---|
| Instalador (Inno Setup) | Usuario, sin elevación | El propio paquete | `%LOCALAPPDATA%\Programs\BUHO_CURRU\` (por defecto); acceso en el menú Inicio del usuario | Ninguna | Clave de desinstalación en `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\{9B1F2C64-…}_is1` |
| `XAE_003_Telemetry.exe` | Usuario | Carpeta de instalación; `config.json`; perfiles `config/profiles/` | `%LOCALAPPDATA%\BUHO_CURRU\` (`sessions\`, `recordings\`, `logs\`; o `data.dir`); `%APPDATA%\BUHO_CURRU\config.json` (al guardar ajustes) | **Escucha** TCP `topic.bind`:5000 y :5010 (127.0.0.1 por defecto, 8 clientes como mucho); **recibe** UDP `video.bind`:5600-5603; **escucha** HTTP `mobile.bind`:8088 (0.0.0.0) solo mientras la vista del celular está encendida | Abre el puerto serie configurado (de solo lectura, salvo con `commands.enabled`); usa la voz de Windows; lanza y supervisa ffmpeg, el visor y el servidor del mapa (Job Object: mueren con la aplicación) |
| ffmpeg (no incluido) | Usuario | Videos grabados, al reproducir | — | Ninguna: la aplicación le pasa el video | Lo lanza la aplicación por su ruta (`video.ffmpegPath`) |
| Visor `XAE_003_Visor.exe` | Usuario | Su carpeta (`viewers\XAE_003_Visor\`); el `.stl` que elija el usuario | `%LOCALAPPDATA%\BUHO_CURRU\visor\` (CSV de lo recibido) | **Conecta** a la telemetría TCP; **carga** la página del mapa en 127.0.0.1 (`BUHO_MAP_URL`). Nada de Internet | WebEngine con sandbox de Chromium y ajustes restringidos (SEG-04) |
| Servidor del mapa (`PyWindow/main.py --headless`, no incluido) | Usuario | Su carpeta; el `.mbtiles` | `tileserver-gl.log` junto a `main.py`; registro en `logs\mapa.log` (lo escribe la aplicación) | **Escucha** HTTP en 127.0.0.1, puerto elegido por el sistema | Lanza TileServer-GL |
| TileServer-GL (Node.js, no incluido) | Usuario | El `.mbtiles` | — | **Escucha** en 127.0.0.1, puerto elegido por el sistema | Con el Python de Microsoft Store queda fuera del Job Object (aviso en el registro) |
| `buho_data.exe` | Usuario | Sesiones y CSV que se le indiquen | Archivos de salida que se le indiquen | Ninguna | — |
| Contenedores (`deployment/docker`, solo desarrollo) | Docker Desktop | El `.mbtiles` montado de solo lectura | Ninguno: raíz de solo lectura | Puertos publicados solo en 127.0.0.1 | Sin capacidades, usuario no root (R-164) |

## 2. Lo que no hace ninguno

- Pedir elevación, instalar servicios o controladores, ni escribir en `HKLM` o en `Program Files`.
- Escuchar en todas las interfaces por defecto: abrir la telemetría o el video a la red requiere cambiar
  `topic.bind` o `video.bind` a propósito. La vista del celular sí escucha en la red, pero solo cuando el operador la
  enciende.
- Descargar nada en ejecución: el mapa es local y el visor ya no carga mapas en línea (2026-12-05).

## 3. Cómo comprobarlo

- Instalación sin elevación y desinstalación sin restos: `packaging/windows/verify_install.ps1` (R-140) y Windows
  Sandbox con un usuario normal (`tools/sandbox_verify.ps1 -Ui`, R-171).
- Direcciones de escucha: `Get-NetTCPConnection -State Listen -OwningProcess (Get-Process XAE_003_Telemetry).Id`
  con la aplicación en marcha. Medido el 2026-12-05 con la aplicación, el visor y el servidor del mapa: todo en
  127.0.0.1 (Test_Results R-173).
