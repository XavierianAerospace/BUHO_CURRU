<#
.SYNOPSIS
  Verificación de instalación limpia del paquete de XAE_003_Telemetry (Etapa 6;
  Documento 13 §7; Test_Strategy §8).

.DESCRIPTION
  1. Instala el instalador Inno Setup en silencio, por usuario, en una carpeta de prueba.
  2. Comprueba que cada archivo instalado coincide con su SHA-256 del SBOM.
  3. Ejecuta XAE_003_Telemetry --self-test con un PATH mínimo (System32), con su
     propia carpeta de datos y sin el archivo de configuración del usuario. No
     abre ventanas.
  4. Si está el visor, lo arranca sin pantalla (offscreen) 10 s.
  5. Desinstala en silencio y busca restos: carpeta, entrada de desinstalación,
     accesos directos y procesos.
  Termina con 0 si todo es correcto. No sustituye a un equipo limpio de verdad
  (Windows Sandbox o una VM sin Qt, Python ni FFmpeg): aquí el resto del equipo
  sigue instalado; solo se aísla el PATH.

.PARAMETER Installer
  Ruta del XAE_003_Telemetry-<versión>-win64.exe.
#>
param(
    [Parameter(Mandatory = $true)][string]$Installer,
    [string]$WorkDir = (Join-Path $env:TEMP "buho-verify-install")
)
$ErrorActionPreference = "Stop"
$appId = "{9B1F2C64-6E1B-4B57-9B47-3D5E0C3F7A21}"
$results = New-Object System.Collections.Generic.List[string]
$failed = $false
function Check([string]$name, [bool]$ok, [string]$detail) {
    $script:results.Add(("[{0}] {1}: {2}" -f $(if ($ok) { "OK" } else { "FALLO" }), $name, $detail))
    if (-not $ok) { $script:failed = $true }
}

if (Test-Path $WorkDir) { Remove-Item -Recurse -Force $WorkDir }
New-Item -ItemType Directory -Force $WorkDir | Out-Null
$dir = Join-Path $WorkDir "app"
$data = Join-Path $WorkDir "datos"

# 1. Instalación silenciosa, por usuario
$t = Get-Date
$p = Start-Process -FilePath $Installer -Wait -PassThru -ArgumentList @(
    "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/CURRENTUSER", "/DIR=`"$dir`"",
    "/LOG=`"$(Join-Path $WorkDir 'install.log')`"")
Check "Instalación" ($p.ExitCode -eq 0 -and (Test-Path "$dir\XAE_003_Telemetry.exe")) ("código {0}, {1:N0} s" -f $p.ExitCode, ((Get-Date) - $t).TotalSeconds)
$key = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\$($appId)_is1"
Check "Entrada de desinstalación (por usuario)" (Test-Path $key) $key
$files = @(Get-ChildItem $dir -Recurse -File)
$size = ($files | Measure-Object Length -Sum).Sum / 1MB
$results.Add(("[INFO] Instalado: {0} archivos, {1:N0} MB" -f $files.Count, $size))

# 2. Integridad frente al SBOM
$sbomPath = Join-Path $dir "licenses\sbom.cdx.json"
if (Test-Path $sbomPath) {
    $sbom = Get-Content $sbomPath -Raw -Encoding UTF8 | ConvertFrom-Json
    $expected = @($sbom.components | Where-Object { $_.type -eq "file" })
    $bad = @()
    foreach ($f in $expected) {
        $path = Join-Path $dir ($f.name -replace "/", "\")
        if (-not (Test-Path $path)) { $bad += "falta $($f.name)"; continue }
        $h = (Get-FileHash $path -Algorithm SHA256).Hash.ToLower()
        if ($h -ne $f.hashes[0].content) { $bad += "distinto $($f.name)" }
    }
    $installedNow = @(Get-ChildItem $dir -Recurse -File).Count
    $extra = $installedNow - $expected.Count - 1   # sbom.cdx.json no se lista a sí mismo
    Check "Archivos frente al SBOM" ($bad.Count -eq 0) ("{0} archivos comprobados; {1} problemas{2}" -f $expected.Count, $bad.Count, $(if ($bad.Count) { ": " + (($bad | Select-Object -First 3) -join ", ") } else { "" }))
    $results.Add(("[INFO] Archivos instalados que no están en el SBOM (desinstalador de Inno Setup): {0}" -f $extra))
} else {
    Check "SBOM" $false "no está licenses\sbom.cdx.json"
}

# 3. Autodiagnóstico con PATH mínimo
$report = Join-Path $WorkDir "self-test.txt"
$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = "$dir\XAE_003_Telemetry.exe"
$psi.Arguments = "--self-test=`"$report`""
$psi.UseShellExecute = $false
$psi.EnvironmentVariables["PATH"] = "$env:SystemRoot\System32;$env:SystemRoot"
$psi.EnvironmentVariables["BUHO_DATA_DIR"] = $data
$psi.EnvironmentVariables["BUHO_CONFIG"] = (Join-Path $WorkDir "config.json")
foreach ($v in @("QT_PLUGIN_PATH", "QT_QPA_PLATFORM", "QT_QPA_PLATFORM_PLUGIN_PATH", "PYTHONPATH")) {
    if ($psi.EnvironmentVariables.ContainsKey($v)) { $psi.EnvironmentVariables.Remove($v) }
}
$proc = [System.Diagnostics.Process]::Start($psi)
$finished = $proc.WaitForExit(60000)
if (-not $finished) { $proc.Kill() }
Check "Autodiagnóstico (PATH mínimo)" ($finished -and $proc.ExitCode -eq 0 -and (Test-Path $report)) ("código {0}" -f $(if ($finished) { $proc.ExitCode } else { "sin terminar en 60 s" }))
if (Test-Path $report) { Get-Content $report -Encoding UTF8 | ForEach-Object { $results.Add("    $_") } }

# 4. Visor congelado, sin pantalla
$viewer = "$dir\viewers\XAE_003_Telemetry_Visor\XAE_003_Telemetry_Visor.exe"
if (Test-Path $viewer) {
    $vsi = New-Object System.Diagnostics.ProcessStartInfo
    $vsi.FileName = $viewer
    $vsi.Arguments = "127.0.0.1 59999"
    $vsi.UseShellExecute = $false
    $vsi.CreateNoWindow = $true
    $vsi.RedirectStandardOutput = $true
    $vsi.RedirectStandardError = $true
    $vsi.EnvironmentVariables["PATH"] = "$env:SystemRoot\System32;$env:SystemRoot"
    $vsi.EnvironmentVariables["QT_QPA_PLATFORM"] = "offscreen"
    $vp = [System.Diagnostics.Process]::Start($vsi)
    Start-Sleep -Seconds 10
    $alive = -not $vp.HasExited
    if ($alive) { $vp.Kill(); $vp.WaitForExit(5000) | Out-Null }
    Check "Visor XAE_003_Telemetry_Visor (offscreen, 10 s)" $alive $(if ($alive) { "en marcha" } else { "terminó con código $($vp.ExitCode)" })
} else {
    $results.Add("[INFO] Paquete sin visor")
}

# 5. Desinstalación y restos
$unins = Join-Path $dir "unins000.exe"
$p = Start-Process -FilePath $unins -Wait -PassThru -ArgumentList @("/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART")
# El desinstalador de Inno Setup se copia a %TEMP% y termina después: se espera a la carpeta.
for ($i = 0; $i -lt 60 -and (Test-Path "$dir\XAE_003_Telemetry.exe"); $i++) { Start-Sleep -Seconds 1 }
Start-Sleep -Seconds 2
$left = @(if (Test-Path $dir) { Get-ChildItem $dir -Recurse -Force })
Check "Desinstalación: carpeta" ($left.Count -eq 0) $(if ($left.Count) { "quedan $($left.Count) elementos" } else { "sin restos" })
Check "Desinstalación: entrada del registro" (-not (Test-Path $key)) $key
# La cuenta SYSTEM sin sesión (wsb exec en Windows Sandbox) no tiene carpeta de
# menú Inicio: se anota en lugar de abortar y perder los demás resultados.
$programs = [Environment]::GetFolderPath("Programs")
if ($programs) {
    $menu = Join-Path $programs "XAE_003_Telemetry"
    Check "Desinstalación: menú Inicio" (-not (Test-Path $menu)) $menu
} else {
    $results.Add("[INFO] Sin carpeta de menú Inicio para esta cuenta; no se comprueban los accesos directos")
}
$procs = @(Get-Process -Name XAE_003_Telemetry, XAE_003_Telemetry_Visor -ErrorAction SilentlyContinue)
Check "Procesos residuales" ($procs.Count -eq 0) ("{0}" -f $procs.Count)
Check "Datos del usuario conservados" (Test-Path $data) "la carpeta de datos no se borra al desinstalar (Documento 13 §4)"

$results | ForEach-Object { Write-Output $_ }
if ($failed) { Write-Output "RESULTADO: FALLO"; exit 1 }
Write-Output "RESULTADO: correcto"
exit 0
