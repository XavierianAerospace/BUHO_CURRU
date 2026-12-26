<#
.SYNOPSIS
  Genera el instalador (Inno Setup) y el ZIP portable de BUHO_CURRU para Windows
  con sus SHA-256 (Etapa 6; Documento 13; BLD-01).

.DESCRIPTION
  1. (con -WithViewer) Instala las dependencias del visor desde
     Source_Py/requirements.lock.txt con --require-hashes en una carpeta aislada,
     congela el visor con PyInstaller (onedir, sin los paquetes del usuario) y
     copia los archivos de licencia de los paquetes.
  2. Configura desde cero el preset win-package (sin pruebas, reproducible),
     compila y genera los paquetes con CPack.
  3. Escribe SHA256SUMS.txt junto a los paquetes.

  SOURCE_DATE_EPOCH es la fecha del commit: con el mismo commit y las mismas
  herramientas, los binarios salen iguales (ver Test_Results, Etapa 6).

  Licencia del proyecto: GPL-3.0-or-later (LICENSE; ADR-0010). Quien reciba el
  paquete tiene derecho al código fuente correspondiente: publíquelo junto al
  paquete (el commit va en el SBOM).

.PARAMETER WithViewer
  Incluye el visor XAE_003_Visor y el servidor autónomo del mapa en PyWindow.
.PARAMETER FindLinks
  Carpeta con las ruedas ya descargadas (instala sin acceder a PyPI).
.PARAMETER OutDir
  Carpeta de salida (por defecto out/package).
.PARAMETER Iscc
  Ruta de ISCC.exe si no está en las ubicaciones habituales de Inno Setup 6.
.PARAMETER Preset
  Preset de CMake: win-package (Qt en C:\Qt) o ci-package (la CI).
.PARAMETER SignThumbprint
  Firma Authenticode (opcional) con el certificado de firma de código de ese
  huella (SHA-1) del almacén del usuario. Por defecto, $env:BUHO_SIGN_THUMBPRINT.
.PARAMETER SignPfx
  Firma (opcional) con un archivo .pfx; la contraseña, si la tiene, solo por
  $env:BUHO_SIGN_PFX_PASSWORD. Por defecto, $env:BUHO_SIGN_PFX.
.PARAMETER SignTool
  Ruta de signtool.exe (Windows SDK) si no está en Windows Kits\10\bin.

  Sin certificado no se firma nada y la aplicación funciona igual, pero el
  instalador no se puede ejecutar en un Windows con Smart App Control activado
  (lo bloquea, Test_Results R-171) y SmartScreen avisa en el resto. El certificado tiene que emitirlo
  una autoridad de certificación (o la institución); uno autofirmado no quita el
  aviso en otros equipos. Firmar cambia los binarios: un paquete firmado ya no
  es idéntico bit a bit al de otro clon.

.EXAMPLE
  powershell -File tools/package_windows.ps1 -WithViewer
#>
param(
    [switch]$WithViewer,
    [string]$FindLinks = "",
    [string]$OutDir = "",
    [string]$Iscc = "",
    [string]$Python = "python",
    [string]$Preset = "win-package",
    [string]$SignThumbprint = $env:BUHO_SIGN_THUMBPRINT,
    [string]$SignPfx = $env:BUHO_SIGN_PFX,
    [string]$SignTool = "",
    [string]$SignTimestampUrl = "http://timestamp.digicert.com"
)
# Nombre de los paquetes: CPACK_PACKAGE_FILE_NAME de cmake/BuhoPackaging.cmake.
$packageBase = "XAE_003_Telemetry"
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
if (-not $OutDir) { $OutDir = Join-Path $root "out\package" }
$cmakeDir = "C:\Qt\Tools\CMake_64\bin"
if (Test-Path $cmakeDir) { $env:PATH = "$cmakeDir;$env:PATH" }

function Invoke-Step([string]$title, [scriptblock]$body) {
    Write-Host "==> $title"
    & $body
    if ($LASTEXITCODE -ne 0) { throw "Falló: $title (código $LASTEXITCODE)" }
}

function Copy-DependencyLicenses([string]$site, [string]$destination) {
    Get-ChildItem $site -Directory -Filter "*.dist-info" | ForEach-Object {
        $pkg = ($_.Name -replace "-[^-]+\.dist-info$", "")
        $lic = @(Get-ChildItem $_.FullName -Recurse -File | Where-Object { $_.Name -match "^(LICEN[CS]E|COPYING|NOTICE)" })
        if ($lic.Count -gt 0) {
            $dst = Join-Path $destination "licenses\$pkg"
            New-Item -ItemType Directory -Force $dst | Out-Null
            $lic | ForEach-Object { Copy-Item $_.FullName $dst }
        }
    }
}

# Árbol limpio: si no, el paquete no corresponde a ningún commit.
$dirty = git status --porcelain
if ($dirty) { Write-Warning "Hay cambios sin commit: el paquete no corresponderá exactamente a HEAD" }
$commit = (git rev-parse --short=12 HEAD).Trim()
$env:SOURCE_DATE_EPOCH = (git log -1 --format=%ct).Trim()

# --- Inno Setup ------------------------------------------------------------------
if (-not $Iscc) {
    foreach ($c in @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe",
                     "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
                     "$env:ProgramFiles\Inno Setup 6\ISCC.exe")) {
        if (Test-Path $c) { $Iscc = $c; break }
    }
}
if (-not $Iscc -or -not (Test-Path $Iscc)) { throw "No se encontró ISCC.exe (Inno Setup 6); use -Iscc" }

# --- Firma Authenticode (opcional) ----------------------------------------------
$sign = [bool]($SignThumbprint -or $SignPfx)
if ($sign) {
    if (-not $SignTool) {
        $SignTool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue |
            Sort-Object FullName | Select-Object -Last 1 -ExpandProperty FullName
    }
    if (-not $SignTool -or -not (Test-Path $SignTool)) { throw "Se pidió firmar, pero no se encontró signtool.exe (Windows SDK); use -SignTool" }
    if ($SignPfx -and -not (Test-Path $SignPfx)) { throw "No existe el certificado $SignPfx" }
}
function Invoke-Sign([string[]]$files) {
    $signArgs = @("sign", "/fd", "SHA256", "/tr", $SignTimestampUrl, "/td", "SHA256")
    if ($SignThumbprint) { $signArgs += @("/sha1", $SignThumbprint) }
    else {
        $signArgs += @("/f", $SignPfx)
        if ($env:BUHO_SIGN_PFX_PASSWORD) { $signArgs += @("/p", $env:BUHO_SIGN_PFX_PASSWORD) }
    }
    & $SignTool @signArgs @files
    if ($LASTEXITCODE -ne 0) { throw "Falló la firma de: $($files -join ', ')" }
    & $SignTool verify /pa /q @files
    if ($LASTEXITCODE -ne 0) { throw "La firma no se verifica: $($files -join ', ')" }
}

$work = Join-Path $root "out\package-work"
if (Test-Path $work) { Remove-Item -Recurse -Force $work }
New-Item -ItemType Directory -Force $work | Out-Null

# --- 1. Visor congelado ----------------------------------------------------------
$env:BUHO_VIEWER_DIST_DIR = ""
$env:BUHO_MAP_DIST_DIR = ""
if ($WithViewer) {
    $site = Join-Path $work "site-visor"
    $pipArgs = @("-m", "pip", "install", "--require-hashes", "-r", "Source_Py/requirements.lock.txt",
                 "--target", $site, "--disable-pip-version-check")
    if ($FindLinks) { $pipArgs += @("--no-index", "--find-links", $FindLinks) }
    Invoke-Step "Dependencias del visor (bloqueo con hashes)" { & $Python @pipArgs }
    # Solo lo bloqueado: sin los paquetes instalados por el usuario (PYTHONNOUSERSITE, -s).
    $env:PYTHONNOUSERSITE = "1"
    $env:PYTHONPATH = $site
    # Semilla fija: sin ella, PyInstaller escribe base_library.zip en un orden
    # distinto en cada ejecución (medido en la Etapa 6) y el paquete cambia.
    $env:PYTHONHASHSEED = "0"
    Invoke-Step "Visor congelado (PyInstaller onedir)" {
        & $Python -s -m PyInstaller packaging/windows/XAE_003_Visor_onedir.spec --noconfirm `
            --distpath (Join-Path $work "viewer-dist") --workpath (Join-Path $work "viewer-build")
    }
    $viewer = Join-Path $work "viewer-dist\XAE_003_Visor"
    Copy-DependencyLicenses $site $viewer

    $mapSite = Join-Path $work "site-mapa"
    $mapLock = "Source_Files/PyWindow/requirements-headless.lock.txt"
    $mapPipArgs = @("-m", "pip", "install", "--require-hashes", "-r", $mapLock,
                    "--target", $mapSite, "--disable-pip-version-check")
    if ($FindLinks) { $mapPipArgs += @("--no-index", "--find-links", $FindLinks) }
    Remove-Item Env:PYTHONPATH
    Invoke-Step "Dependencias del servidor del mapa (bloqueo con hashes)" { & $Python @mapPipArgs }
    $env:PYTHONPATH = "$mapSite;$site"
    Invoke-Step "Servidor del mapa congelado (PyInstaller onedir)" {
        & $Python -s -m PyInstaller Source_Files/PyWindow/main.py --name XAE_003_Map --onedir --noconfirm `
            --icon (Join-Path $root "assets/logo_xae.ico") --exclude-module webview --specpath $work `
            --distpath (Join-Path $work "map-dist") `
            --workpath (Join-Path $work "map-build")
    }
    $map = Join-Path $work "map-dist\XAE_003_Map"
    Copy-DependencyLicenses $mapSite $map
    Remove-Item Env:PYTHONPATH, Env:PYTHONNOUSERSITE, Env:PYTHONHASHSEED
    $env:BUHO_VIEWER_DIST_DIR = $viewer
    $env:BUHO_MAP_DIST_DIR = $map

    # ISCC no abre rutas de 260 caracteres o más (MAX_PATH) y el visor tiene
    # rutas relativas de más de 100: se comprueba antes de compilar.
    $version = ([regex]::Match((Get-Content (Join-Path $root "CMakeLists.txt") -Raw), "project\([^)]*VERSION\s+([0-9.]+)")).Groups[1].Value
    $stage = Join-Path $root "out\build\$Preset\_CPack_Packages\win64\INNOSETUP\$packageBase-$version-win64\viewers\XAE_003_Visor"
    $longest = (Get-ChildItem $viewer -Recurse -File | ForEach-Object { $_.FullName.Length - $viewer.Length } | Measure-Object -Maximum).Maximum
    if ($stage.Length + $longest -ge 260) {
        throw ("La ruta más larga del paquete tendría {0} caracteres (límite 259 de Inno Setup). Clone el repositorio en una carpeta más corta (raíz de {1} caracteres)." -f ($stage.Length + $longest), $root.Length)
    }
}

# --- 2. Compilación y paquetes ---------------------------------------------------
$build = Join-Path $root "out\build\$Preset"
if (Test-Path $build) { Remove-Item -Recurse -Force $build }
Invoke-Step "Configurar ($Preset)" { cmake --preset $Preset }
Invoke-Step "Compilar" { cmake --build --preset $Preset }
if ($sign) {
    # Antes de CPack: el instalador y el ZIP copian los ejecutables ya firmados.
    $exes = @((Join-Path $build "$packageBase.exe"), (Join-Path $build "buho_data.exe"))
    if ($WithViewer) {
        $exes += (Join-Path $env:BUHO_VIEWER_DIST_DIR "XAE_003_Visor.exe")
        $exes += (Join-Path $env:BUHO_MAP_DIST_DIR "XAE_003_Map.exe")
    }
    Write-Host "==> Firmar ejecutables"
    Invoke-Sign $exes
}
Invoke-Step "Paquetes (Inno Setup y ZIP)" { cpack --preset $Preset -D "CPACK_INNOSETUP_EXECUTABLE=$Iscc" }

# --- 3. Salida y hashes ----------------------------------------------------------
New-Item -ItemType Directory -Force $OutDir | Out-Null
$artifacts = @(Get-ChildItem $build -File | Where-Object { $_.Name -match "^$packageBase-.*\.(exe|zip)$" })
if ($artifacts.Count -eq 0) { throw "CPack no generó paquetes en $build" }
if ($sign) {
    Write-Host "==> Firmar el instalador"
    Invoke-Sign @($artifacts | Where-Object { $_.Extension -eq ".exe" } | ForEach-Object { $_.FullName })
}
$lines = @()
foreach ($a in $artifacts) {
    Copy-Item $a.FullName $OutDir -Force
    $hash = (Get-FileHash $a.FullName -Algorithm SHA256).Hash.ToLower()
    $lines += "$hash  $($a.Name)"
}
$sums = Join-Path $OutDir "SHA256SUMS.txt"
[IO.File]::WriteAllText($sums, (($lines | Sort-Object) -join "`n") + "`n")
Write-Host "Commit $commit · paquetes en $OutDir"
Get-Content $sums
