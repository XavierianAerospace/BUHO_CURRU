<#
.SYNOPSIS
  Verifica el instalador en Windows Sandbox: un Windows limpio y desechable, sin
  Qt, Python, FFmpeg ni Node.js (TC-DIST-02; Documento 13 §7).

.DESCRIPTION
  Arranca un Windows Sandbox sin red y ejecuta dentro
  packaging/windows/verify_install.ps1 sobre el instalador: instala, comprueba
  contra el SBOM, ejecuta el autodiagnóstico y el visor, y desinstala. El
  resultado queda en out/sandbox/verify.log y el código de salida en
  out/sandbox/exit.txt. El Sandbox se cierra al terminar.

  Con la CLI `wsb` (Windows 11 24H2 y posteriores) el Sandbox arranca sin
  ventana y la verificación se ejecuta como SYSTEM con `wsb exec`. Así se probó
  (Test_Results R-167). Diferencias con un usuario normal: se instala en el
  perfil de SYSTEM y esa cuenta no tiene carpeta de menú Inicio, así que no se
  comprueban los accesos directos.

  Sin `wsb` se usa el mecanismo clásico: un .wsb con LogonCommand que se ejecuta
  al iniciar sesión en la ventana del Sandbox. **Sin probar**: en Windows 11
  26300 la sesión de usuario no llegó a iniciarse y el comando nunca corrió.

  Requisito (una vez, como administrador, y reiniciar):
    Enable-WindowsOptionalFeature -Online -FeatureName Containers-DisposableClientVM -All
  o en «Activar o desactivar las características de Windows»: «Espacio aislado
  de Windows».

  Carpetas que ve el Sandbox: packaging/windows y la del instalador (solo
  lectura) y out/sandbox (escritura). Nada más del equipo.

.PARAMETER Installer
  Ruta del BUHO_CURRU_XAE_003-<versión>-win64.exe.
.PARAMETER TimeoutMinutes
  Tiempo máximo de espera del resultado.
#>
param(
    [Parameter(Mandatory = $true)][string]$Installer,
    [int]$TimeoutMinutes = 20
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$sandboxExe = Join-Path $env:SystemRoot "System32\WindowsSandbox.exe"
if (-not (Test-Path $sandboxExe)) {
    throw "Windows Sandbox no está activado. Como administrador: Enable-WindowsOptionalFeature -Online -FeatureName Containers-DisposableClientVM -All (y reinicie)"
}
$installerPath = (Resolve-Path $Installer).Path
$pkgDir = Split-Path -Parent $installerPath
$pkgName = Split-Path -Leaf $installerPath
$out = Join-Path $root "out\sandbox"
New-Item -ItemType Directory -Force $out | Out-Null
$logFile = Join-Path $out "verify.log"
$exitFile = Join-Path $out "exit.txt"
foreach ($f in $logFile, $exitFile) { Remove-Item $f -ErrorAction SilentlyContinue }

# Lo que se ejecuta dentro. Si verify_install.ps1 lanza una excepción, o no
# deja código de salida, se anota 1: un fallo nunca puede leerse como éxito.
$runner = @"
`$c = 1
# Los procesos de ``wsb exec`` arrancan sin las variables del perfil.
if (-not `$env:TEMP) {
    `$sp = "`$env:SystemRoot\System32\config\systemprofile"
    `$env:USERPROFILE = `$sp
    `$env:APPDATA = "`$sp\AppData\Roaming"
    `$env:LOCALAPPDATA = "`$sp\AppData\Local"
    `$env:TEMP = "`$env:SystemRoot\Temp"
    `$env:TMP = `$env:TEMP
}
try {
    & C:\buho\scripts\verify_install.ps1 -Installer 'C:\buho\package\$pkgName' -WorkDir 'C:\buho-verify' *> C:\buho\result\verify.log
    if (`$null -ne `$LASTEXITCODE) { `$c = `$LASTEXITCODE }
} catch {
    `$_ | Out-File -Append C:\buho\result\verify.log
}
"Cuenta: `$(whoami)" | Out-File -Append C:\buho\result\verify.log
"python, qmake, ffmpeg o node en el Sandbox: " + @(Get-Command python, qmake, ffmpeg, node -ErrorAction SilentlyContinue).Count | Out-File -Append C:\buho\result\verify.log
`$c | Out-File -Encoding ascii C:\buho\result\exit.txt
"@
[IO.File]::WriteAllText((Join-Path $out "runner.ps1"), $runner, (New-Object Text.UTF8Encoding $true))
$runCmd = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File C:\buho\result\runner.ps1"

$folders = @"
  <MappedFolders>
    <MappedFolder><HostFolder>$(Join-Path $root 'packaging\windows')</HostFolder><SandboxFolder>C:\buho\scripts</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$pkgDir</HostFolder><SandboxFolder>C:\buho\package</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$out</HostFolder><SandboxFolder>C:\buho\result</SandboxFolder><ReadOnly>false</ReadOnly></MappedFolder>
  </MappedFolders>
"@

$wsb = Get-Command wsb -ErrorAction SilentlyContinue
if ($wsb) {
    $config = "<Configuration><Networking>Disable</Networking><ClipboardRedirection>Disable</ClipboardRedirection>$folders</Configuration>"
    $started = & $wsb.Source start --raw --config $config
    if ($LASTEXITCODE -ne 0) { throw "wsb start falló: $started" }
    $id = (($started -join "") | ConvertFrom-Json).Id
    Write-Host "Windows Sandbox $id en marcha (sin ventana)"
    try {
        # Hasta que el Sandbox termina de arrancar, wsb exec falla: se reintenta.
        $deadline = (Get-Date).AddMinutes($TimeoutMinutes)
        do {
            & $wsb.Source exec --id $id -r System -c $runCmd *> $null
            if (Test-Path $exitFile) { break }
            Start-Sleep -Seconds 10
        } while ((Get-Date) -lt $deadline)
    } finally {
        & $wsb.Source stop --id $id *> $null
    }
} else {
    # Sin probar (ver la descripción).
    $inner = "& C:\buho\result\runner.ps1; shutdown.exe /s /t 5"
    $wsbXml = @"
<Configuration>
  <Networking>Disable</Networking>
  <ClipboardRedirection>Disable</ClipboardRedirection>
$folders  <LogonCommand>
    <Command>powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "$([Security.SecurityElement]::Escape($inner))"</Command>
  </LogonCommand>
</Configuration>
"@
    $wsbPath = Join-Path $out "verify.wsb"
    [IO.File]::WriteAllText($wsbPath, $wsbXml)
    Write-Host "Abriendo Windows Sandbox con $wsbPath"
    Start-Process $wsbPath
    $deadline = (Get-Date).AddMinutes($TimeoutMinutes)
    while (-not (Test-Path $exitFile) -and (Get-Date) -lt $deadline) { Start-Sleep -Seconds 5 }
}

if (-not (Test-Path $exitFile)) { throw "Sin resultado tras $TimeoutMinutes min; mire $logFile" }
$log = Get-Content $logFile -ErrorAction SilentlyContinue
$log
$raw = (Get-Content $exitFile -Raw).Trim()
$code = if ($raw -match '^-?\d+$') { [int]$raw } else { 1 }
# Éxito solo con código 0 y la línea final de verify_install.ps1.
if ($code -eq 0 -and -not ($log -match '^RESULTADO: correcto')) { $code = 1 }
Write-Host "Código de salida dentro del Sandbox: $code"
exit $code
