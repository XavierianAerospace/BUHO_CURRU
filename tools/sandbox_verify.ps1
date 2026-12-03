<#
.SYNOPSIS
  Verifica el instalador en Windows Sandbox: un Windows limpio y desechable, sin
  Qt, Python, FFmpeg ni Node.js (TC-DIST-02; Documento 13 §7).

.DESCRIPTION
  Escribe out/sandbox/verify.wsb y lo abre. Dentro del Sandbox, sin red, se
  ejecuta packaging/windows/verify_install.ps1 sobre el instalador: instala,
  comprueba contra el SBOM, ejecuta el autodiagnóstico y el visor, y desinstala.
  El resultado queda en out/sandbox/verify.log y el código de salida en
  out/sandbox/exit.txt. El Sandbox se cierra solo al terminar.

  Requisito (una vez, como administrador, y reiniciar):
    Enable-WindowsOptionalFeature -Online -FeatureName Containers-DisposableClientVM -All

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
foreach ($f in "verify.log", "exit.txt") { Remove-Item (Join-Path $out $f) -ErrorAction SilentlyContinue }

$inner = "& C:\buho\scripts\verify_install.ps1 -Installer 'C:\buho\package\$pkgName' *> C:\buho\result\verify.log; " +
         "`$LASTEXITCODE | Out-File -Encoding ascii C:\buho\result\exit.txt; shutdown.exe /s /t 5"
$wsb = @"
<Configuration>
  <Networking>Disable</Networking>
  <ClipboardRedirection>Disable</ClipboardRedirection>
  <MappedFolders>
    <MappedFolder><HostFolder>$(Join-Path $root 'packaging\windows')</HostFolder><SandboxFolder>C:\buho\scripts</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$pkgDir</HostFolder><SandboxFolder>C:\buho\package</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$out</HostFolder><SandboxFolder>C:\buho\result</SandboxFolder><ReadOnly>false</ReadOnly></MappedFolder>
  </MappedFolders>
  <LogonCommand>
    <Command>powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "$([Security.SecurityElement]::Escape($inner))"</Command>
  </LogonCommand>
</Configuration>
"@
$wsbPath = Join-Path $out "verify.wsb"
[IO.File]::WriteAllText($wsbPath, $wsb)
Write-Host "Abriendo Windows Sandbox con $wsbPath"
Start-Process $wsbPath

$exitFile = Join-Path $out "exit.txt"
$deadline = (Get-Date).AddMinutes($TimeoutMinutes)
while (-not (Test-Path $exitFile) -and (Get-Date) -lt $deadline) { Start-Sleep -Seconds 5 }
if (-not (Test-Path $exitFile)) { throw "Sin resultado tras $TimeoutMinutes min; mire $out\verify.log" }
Get-Content (Join-Path $out "verify.log")
$code = [int]((Get-Content $exitFile -Raw).Trim())
Write-Host "Código de salida dentro del Sandbox: $code"
exit $code
