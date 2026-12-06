<#
.SYNOPSIS
  Prueba de interfaz del paquete con un usuario normal (TC-DIST-02): pensada para
  Windows Sandbox (tools/sandbox_verify.ps1 -Ui), dentro de la sesión del usuario.

.DESCRIPTION
  1. Instala el paquete por usuario con las opciones por defecto (sin /DIR).
  2. Comprueba el acceso del menú Inicio.
  3. Abre la aplicación en modo clásico y con ui.shell=true; en cada uno, como un
     usuario (UI Automation), marca «Gráficas principales 2D (Operación)» y pulsa
     «Iniciar adquisición»; anota las ventanas visibles y captura la pantalla.
  4. Abre el visor XAE_003_Telemetry_Visor 40 s y guarda su salida de errores.
  5. Desinstala y busca restos.
  Resultado en <Out>\ui.log («RESULTADO: correcto» o «RESULTADO: FALLO») y
  capturas .png. Smart App Control lo comprueba sandbox_verify.ps1 antes.

.PARAMETER Installer
  Ruta del XAE_003_Telemetry-<versión>-win64.exe.
.PARAMETER Out
  Carpeta de resultados.
#>
param(
    [Parameter(Mandatory = $true)][string]$Installer,
    [Parameter(Mandatory = $true)][string]$Out
)
$ErrorActionPreference = "Continue"
New-Item -ItemType Directory -Force $Out | Out-Null
$log = Join-Path $Out "ui.log"
function L($m) { $m | Out-File -Append -Encoding utf8 $log }
"Prueba de interfaz, $(Get-Date -Format s), cuenta $(whoami)" | Out-File -Encoding utf8 $log

Add-Type -AssemblyName System.Windows.Forms, System.Drawing, UIAutomationClient, UIAutomationTypes
Add-Type @"
using System; using System.Text; using System.Collections.Generic; using System.Runtime.InteropServices;
public static class BuhoWin {
  delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc f, IntPtr p);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  public static List<string> Titles(int[] pids) {
    var r = new List<string>(); var set = new HashSet<int>(pids);
    EnumWindows((h, p) => { uint pid; GetWindowThreadProcessId(h, out pid);
      if (set.Contains((int)pid) && IsWindowVisible(h)) { var s = new StringBuilder(256); GetWindowText(h, s, 256); r.Add(pid + ": " + s); }
      return true; }, IntPtr.Zero);
    return r; }
}
"@

function Shot($name) {
    for ($i = 0; $i -lt 3; $i++) {
        try {
            $b = [Windows.Forms.Screen]::PrimaryScreen.Bounds
            $bmp = New-Object Drawing.Bitmap $b.Width, $b.Height
            $g = [Drawing.Graphics]::FromImage($bmp)
            $g.CopyFromScreen($b.Location, [Drawing.Point]::Empty, $b.Size)
            $ms = New-Object IO.MemoryStream
            $bmp.Save($ms, [Drawing.Imaging.ImageFormat]::Png)
            [IO.File]::WriteAllBytes((Join-Path $Out "$name.png"), $ms.ToArray())
            $g.Dispose(); $bmp.Dispose()
            L "  captura $name.png"
            return
        } catch { Start-Sleep -Seconds 2 }
    }
    L "  captura $name.png: no se pudo"
}
function Pids($names) { @(Get-Process -Name $names -ErrorAction SilentlyContinue | ForEach-Object { $_.Id }) }
function Uia($procId, $name, [switch]$Toggle) {
    $A = [Windows.Automation.AutomationElement]
    $win = $A::RootElement.FindFirst([Windows.Automation.TreeScope]::Children,
        (New-Object Windows.Automation.PropertyCondition($A::ProcessIdProperty, [int]$procId)))
    if (-not $win) { L "  UIA: sin ventana del proceso"; return $false }
    $el = $win.FindFirst([Windows.Automation.TreeScope]::Descendants,
        (New-Object Windows.Automation.PropertyCondition($A::NameProperty, $name)))
    if (-not $el) { L "  UIA: no está «$name»"; return $false }
    if ($Toggle) { $el.GetCurrentPattern([Windows.Automation.TogglePattern]::Pattern).Toggle() }
    else { $el.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke() }
    L "  UIA: $(if ($Toggle) { 'marcada' } else { 'pulsado' }) «$name»"
    return $true
}
function State($label, $p, $names) {
    $alive = -not $p.HasExited
    L ("  proceso: " + $(if ($alive) { "en marcha" } else { "terminó con código $($p.ExitCode)" }))
    $titles = [BuhoWin]::Titles([int[]](Pids $names))
    L ("  ventanas visibles: " + $titles.Count)
    $titles | ForEach-Object { L "    $_" }
    Shot $label
    return @{ alive = $alive; windows = $titles.Count; titles = $titles }
}
function Run($label, $exe, $argList, $wait, $names, [switch]$Start, [switch]$Redirect) {
    L "== $label"
    $sp = @{ FilePath = $exe; PassThru = $true; ErrorAction = "Stop" }
    if ($argList.Count) { $sp.ArgumentList = $argList }
    if ($Redirect) { $sp.RedirectStandardOutput = (Join-Path $Out "$label.out"); $sp.RedirectStandardError = (Join-Path $Out "$label.err") }
    try { $p = Start-Process @sp } catch { L "  ERROR al arrancar: $_"; return @{ alive = $false; windows = 0; started = $false } }
    Start-Sleep -Seconds $wait
    $r = State "$label-inicio" $p $names
    $r.started = $true
    if ($Start -and $r.alive) {
        # Como un usuario: marcar «Gráficas 2D» y pulsar «Iniciar adquisición».
        $ok = (Uia $p.Id "Gráficas principales 2D (Operación)" -Toggle) -and (Uia $p.Id "Iniciar adquisición")
        Start-Sleep -Seconds 15
        $r = State "$label-operacion" $p $names
        $r.started = $ok
    }
    Get-Process -Name $names -ErrorAction SilentlyContinue | Stop-Process -Force
    Start-Sleep -Seconds 2
    return $r
}

# 1. Instalación por usuario con las opciones por defecto
L "instalador: $Installer"
$p = $null
try {
    $p = Start-Process $Installer -Wait -PassThru -ErrorAction Stop -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/CURRENTUSER", "/LOG=$(Join-Path $Out 'install.log')"
} catch { L "ERROR al instalar: $_" }
$key = Get-ItemProperty "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{9B1F2C64-6E1B-4B57-9B47-3D5E0C3F7A21}_is1" -ErrorAction SilentlyContinue
$dir = if ($key) { $key.InstallLocation.TrimEnd('\') } else { "" }
$installed = $p -and $p.ExitCode -eq 0 -and $dir -and (Test-Path "$dir\XAE_003_Telemetry.exe")
L "== instalación: código $(if ($p) { $p.ExitCode } else { '-' }); carpeta $dir"

# 2. Menú Inicio
$menu = Join-Path ([Environment]::GetFolderPath("Programs")) "XAE_003_Telemetry"
$lnks = @(Get-ChildItem $menu -Filter *.lnk -Recurse -ErrorAction SilentlyContinue)
$sh = New-Object -ComObject WScript.Shell
$lnkOk = $lnks.Count -gt 0
L "== menú Inicio ($menu): $($lnks.Count) accesos"
foreach ($l in $lnks) {
    $t = $sh.CreateShortcut($l.FullName).TargetPath
    if (-not (Test-Path $t)) { $lnkOk = $false }
    L "    $($l.Name) -> $t (existe: $(Test-Path $t))"
}

$a = $b = $v = @{ alive = $false; windows = 0; started = $false }
if ($installed) {
    $exe = "$dir\XAE_003_Telemetry.exe"
    $names = "XAE_003_Telemetry", "XAE_003_Telemetry_Visor"
    # 3. Modo clásico (por defecto) y ventana única por módulos
    $a = Run "clasico" $exe @() 15 $names -Start
    $b = Run "shell" $exe @("--set", "ui.shell=true") 15 $names -Start
    # 4. Visor
    $v = Run "visor" "$dir\viewers\XAE_003_Telemetry_Visor\XAE_003_Telemetry_Visor.exe" @("127.0.0.1", "59999") 40 $names -Redirect
    $err = Join-Path $Out "visor.err"
    $glFail = (Test-Path $err) -and (Select-String -Path $err -SimpleMatch "Failed to load opengl32sw" -Quiet)
    L "  OpenGL por software del visor: $(if ($glFail) { 'NO se cargó opengl32sw' } else { 'sin errores de carga' })"
    if ($glFail) { $v.alive = $false }

    # 5. Desinstalación
    $u = Start-Process "$dir\unins000.exe" -Wait -PassThru -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART"
    for ($i = 0; $i -lt 60 -and (Test-Path $exe); $i++) { Start-Sleep -Seconds 1 }
    Start-Sleep -Seconds 2
    L "== desinstalación: código $($u.ExitCode); carpeta: $(if (Test-Path $dir) { 'queda' } else { 'borrada' }); menú Inicio: $(if (Test-Path $menu) { 'queda' } else { 'borrado' })"
}

$ok = $installed -and $lnkOk `
    -and $a.alive -and $a.started -and ($a.titles -match "Gráficas 2D") `
    -and $b.alive -and $b.started -and ($b.titles -match "Operación") `
    -and $v.alive -and ($v.windows -gt 0) `
    -and $dir -and -not (Test-Path $dir) -and -not (Test-Path $menu)
L ("RESULTADO: " + $(if ($ok) { "correcto" } else { "FALLO" }))
exit $(if ($ok) { 0 } else { 1 })
