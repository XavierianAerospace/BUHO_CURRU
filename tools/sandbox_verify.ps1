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
  ventana y la verificación se ejecuta como SYSTEM con `wsb exec` (Test_Results
  R-167): se instala en el perfil de SYSTEM, sin menú Inicio ni interfaz.

  Con -Ui, además, la prueba con un usuario normal (R-171): abre la ventana del
  Sandbox (sin vGPU: con ella el compositor de Windows falla y la sesión no
  llega a iniciarse) y ejecuta packaging/windows/verify_ui.ps1 en la sesión del usuario: instalación
  por defecto, menú Inicio, modo clásico y ventana única por módulos (marcando
  «Gráficas 2D» y pulsando «Iniciar adquisición»), visor y desinstalación, con
  capturas en out/sandbox/ui.

  En los dos modos se comprueba antes si Smart App Control deja ejecutar el
  instalador (out/sandbox/sac.txt). Sin firmar, lo bloquea en cuanto pasa de
  evaluación a activado; entonces se apaga **solo dentro del Sandbox** para poder
  seguir y el bloqueo se informa como aviso.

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
.PARAMETER Ui
  Añade la prueba de interfaz con un usuario normal (abre la ventana del Sandbox).
.PARAMETER TimeoutMinutes
  Tiempo máximo de espera de cada resultado.
#>
param(
    [Parameter(Mandatory = $true)][string]$Installer,
    [switch]$Ui,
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
$uiDir = Join-Path $out "ui"
$uiExit = Join-Path $out "ui-exit.txt"
$sacFile = Join-Path $out "sac.txt"
foreach ($f in $logFile, $exitFile, $uiExit, $sacFile) { Remove-Item $f -ErrorAction SilentlyContinue }
if (Test-Path $uiDir) { Get-ChildItem $uiDir -File | Remove-Item }

function Write-Bom([string]$path, [string]$text) {
    [IO.File]::WriteAllText($path, $text, (New-Object Text.UTF8Encoding $true))
}

# Lo que se ejecuta dentro. Si verify_install.ps1 lanza una excepción, o no
# deja código de salida, se anota 1: un fallo nunca puede leerse como éxito.
Write-Bom (Join-Path $out "runner.ps1") @"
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

# Smart App Control: ¿deja al usuario ejecutar el instalador? Si no, se apaga
# solo en este Sandbox (sac_off) para poder seguir con la prueba de interfaz.
Write-Bom (Join-Path $out "sac_check.ps1") @"
`$state = (Get-ItemProperty HKLM:\SYSTEM\CurrentControlSet\Control\CI\Policy -ErrorAction SilentlyContinue).VerifiedAndReputablePolicyState
try {
    `$p = Start-Process 'C:\buho\package\$pkgName' -Wait -PassThru -ErrorAction Stop -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/CURRENTUSER', '/NOICONS', '/DIR=C:\buho-sac'
    if (Test-Path 'C:\buho-sac\unins000.exe') { Start-Process 'C:\buho-sac\unins000.exe' -Wait -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' }
    "estado=`$state; instalador permitido (código `$(`$p.ExitCode))" | Out-File -Encoding utf8 C:\buho\result\sac.txt
} catch {
    "estado=`$state; BLOQUEADO: `$(`$_.Exception.Message)" | Out-File -Encoding utf8 C:\buho\result\sac.txt
}
"@
Write-Bom (Join-Path $out "sac_off.ps1") @"
Set-ItemProperty HKLM:\SYSTEM\CurrentControlSet\Control\CI\Policy -Name VerifiedAndReputablePolicyState -Value 0 -Type DWord
& CiTool.exe --refresh --json | Out-Null
"@
Write-Bom (Join-Path $out "ui_runner.ps1") @"
`$c = 1
try {
    & C:\buho\scripts\verify_ui.ps1 -Installer 'C:\buho\package\$pkgName' -Out C:\buho\result\ui
    if (`$null -ne `$LASTEXITCODE) { `$c = `$LASTEXITCODE }
} catch {
    `$_ | Out-File -Append -Encoding utf8 C:\buho\result\ui\ui.log
}
`$c | Out-File -Encoding ascii C:\buho\result\ui-exit.txt
"@
function PsCmd($file) { "powershell.exe -NoProfile -ExecutionPolicy Bypass -File C:\buho\result\$file" }

$folders = @"
  <MappedFolders>
    <MappedFolder><HostFolder>$(Join-Path $root 'packaging\windows')</HostFolder><SandboxFolder>C:\buho\scripts</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$pkgDir</HostFolder><SandboxFolder>C:\buho\package</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$out</HostFolder><SandboxFolder>C:\buho\result</SandboxFolder><ReadOnly>false</ReadOnly></MappedFolder>
  </MappedFolders>
"@

$wsb = Get-Command wsb -ErrorAction SilentlyContinue
if ($Ui -and -not $wsb) { throw "-Ui necesita la CLI wsb (Windows 11 24H2 o posterior)" }
if ($wsb) {
    $vgpu = if ($Ui) { "<vGPU>Disable</vGPU>" } else { "" }
    $config = "<Configuration>$vgpu<Networking>Disable</Networking><ClipboardRedirection>Disable</ClipboardRedirection>$folders</Configuration>"
    $started = & $wsb.Source start --raw --config $config
    if ($LASTEXITCODE -ne 0) { throw "wsb start falló: $started" }
    $id = (($started -join "") | ConvertFrom-Json).Id
    Write-Host "Windows Sandbox $id en marcha"
    try {
        # Hasta que el Sandbox termina de arrancar, wsb exec falla: se reintenta.
        # Primero, Smart App Control: pasa de evaluación a activado unos minutos
        # después del arranque y entonces bloquea también a SYSTEM; se comprueba,
        # se anota y, si bloquea, se apaga en este Sandbox antes de seguir.
        $deadline = (Get-Date).AddMinutes($TimeoutMinutes)
        do {
            & $wsb.Source exec --id $id -r System -c (PsCmd "sac_check.ps1") *> $null
            if (Test-Path $sacFile) { break }
            Start-Sleep -Seconds 10
        } while ((Get-Date) -lt $deadline)
        # Activado (1) o en evaluación (2, se activa solo): se apaga para que el
        # resultado no dependa del momento.
        if ((Get-Content $sacFile -Raw -ErrorAction SilentlyContinue) -notmatch "estado=0;") {
            & $wsb.Source exec --id $id -r System -c (PsCmd "sac_off.ps1") *> $null
        }
        & $wsb.Source exec --id $id -r System -c (PsCmd "runner.ps1") *> $null

        if ($Ui) {
            Write-Host "Abriendo la ventana del Sandbox para la sesión de usuario (no la cierre: se cierra sola)"
            Start-Process $wsb.Source -ArgumentList "connect", "--id", $id
            $deadline = (Get-Date).AddMinutes(5)
            $session = $false
            do {
                Start-Sleep -Seconds 5
                & $wsb.Source exec --id $id -r ExistingLogin -c "cmd /c exit 0" *> $null
                $session = ($LASTEXITCODE -eq 0)
            } until ($session -or (Get-Date) -gt $deadline)
            if (-not $session) {
                New-Item -ItemType Directory -Force $uiDir | Out-Null
                "Sin sesión de usuario en el Sandbox tras 5 min" | Out-File -Encoding utf8 (Join-Path $uiDir "ui.log")
            } else {
                & $wsb.Source exec --id $id -r ExistingLogin -c (PsCmd "ui_runner.ps1") *> $null
            }
        }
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

function Read-Code($file, $log, $okLine) {
    if (-not (Test-Path $file)) { return 1 }
    $raw = (Get-Content $file -Raw).Trim()
    $c = if ($raw -match '^-?\d+$') { [int]$raw } else { 1 }
    # Éxito solo con código 0 y la línea final del script.
    if ($c -eq 0 -and -not ($log -match $okLine)) { $c = 1 }
    return $c
}

if (-not (Test-Path $exitFile)) { throw "Sin resultado tras $TimeoutMinutes min; mire $logFile" }
$log = Get-Content $logFile -ErrorAction SilentlyContinue
$log
$code = Read-Code $exitFile $log '^RESULTADO: correcto'
Write-Host "Instalación como SYSTEM: código $code"
$sac = Get-Content $sacFile -Raw -Encoding UTF8 -ErrorAction SilentlyContinue
if ($sac -match "BLOQUEADO") {
    Write-Warning "Smart App Control bloquea el instalador sin firmar (se apagó solo en el Sandbox): $sac"
} else {
    Write-Host "Smart App Control: $sac"
}
if ($Ui) {
    Write-Host ""
    $uiLog = Get-Content (Join-Path $uiDir "ui.log") -Encoding UTF8 -ErrorAction SilentlyContinue
    $uiLog
    $uiCode = Read-Code $uiExit $uiLog '^RESULTADO: correcto'
    Write-Host "Interfaz con usuario normal: código $uiCode (capturas en $uiDir)"
    if ($uiCode -ne 0) { $code = 1 }
}
Write-Host "Código de salida: $code"
exit $code
