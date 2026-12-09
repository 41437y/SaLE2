# Compile le projet avec la chaîne portable, SANS Visual Studio, et vérifie qu'aucun outil ni
# fichier de Visual Studio n'a servi.
#
# Utilisation, depuis la racine du dépôt, dans un PowerShell normal (pas la Developer PowerShell) :
#   powershell -ExecutionPolicy Bypass -File tools\standalone\build.ps1
#
# Journaux : F:\dirt2_standalone_configure.log et F:\dirt2_standalone_build.log (dossier -LogDir).

param(
  [string]$Root = 'F:\dirt2-toolchain',
  [string]$LogDir = 'F:\',
  [ValidateSet('Release', 'Debug')]
  [string]$Config = 'Release'
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path))
Set-Location -LiteralPath $repo

. (Join-Path $PSScriptRoot 'env.ps1') -Root $Root

$cfgLog = Join-Path $LogDir 'dirt2_standalone_configure.log'
$buildLog = Join-Path $LogDir 'dirt2_standalone_build.log'
$preset = 'win-amd64-standalone'
$buildDir = Join-Path $repo "out\build\$preset"

function Invoke-Logged([string]$log, [string[]]$arguments) {
  # cmd /c : les avertissements écrits sur stderr ne sont pas pris pour des erreurs par PowerShell.
  $line = 'cmake ' + ($arguments -join ' ')
  & cmd.exe /c "$line 2>&1" | Tee-Object -FilePath $log | Out-Host
  return $LASTEXITCODE
}

$sw = [Diagnostics.Stopwatch]::StartNew()

Write-Host "`n== Configuration ($preset)" -ForegroundColor Cyan
if ((Invoke-Logged $cfgLog @('--preset', $preset)) -ne 0) {
  throw "La configuration a échoué : voir $cfgLog"
}
$tConfigure = $sw.Elapsed

Write-Host "`n== Compilation ($Config)" -ForegroundColor Cyan
if ((Invoke-Logged $buildLog @('--build', '--preset', "$preset-$($Config.ToLower())")) -ne 0) {
  throw "La compilation a échoué : voir $buildLog"
}
$sw.Stop()

# --- Preuve d'isolation -------------------------------------------------------------------
Write-Host "`n== Vérification : aucune trace de Visual Studio" -ForegroundColor Cyan
$suspects = 'Microsoft Visual Studio', 'Windows Kits\10\bin', 'Windows Kits/10/bin', 'Program Files (x86)/Windows Kits', 'Program Files (x86)\Windows Kits'
$files = @(
  (Join-Path $buildDir 'CMakeCache.txt'),
  (Join-Path $buildDir 'build.ninja')
) + (Get-ChildItem -LiteralPath $buildDir -Filter '*.ninja' -Recurse -File | Select-Object -ExpandProperty FullName)
$hits = @()
foreach ($f in ($files | Select-Object -Unique)) {
  foreach ($s in $suspects) {
    $m = Select-String -LiteralPath $f -SimpleMatch -Pattern $s -List
    if ($m) { $hits += "$($f): $s" }
  }
}

$exe = Join-Path $buildDir "$Config\dirt2.exe"
$cache = Get-Content -LiteralPath (Join-Path $buildDir 'CMakeCache.txt')
$tools = $cache | Where-Object { $_ -match '^CMAKE_(C_COMPILER|CXX_COMPILER|LINKER|RC_COMPILER|AR):' }

Write-Host ''
$tools | ForEach-Object { Write-Host "  $_" }
if ($hits.Count -eq 0) {
  Write-Host '  Aucun chemin Visual Studio ni SDK Windows installé dans la configuration : OK' -ForegroundColor Green
} else {
  Write-Warning 'Des chemins Visual Studio / SDK installé apparaissent :'
  $hits | ForEach-Object { Write-Warning "  $_" }
}

Write-Host ''
if (Test-Path -LiteralPath $exe) {
  $mb = [math]::Round((Get-Item -LiteralPath $exe).Length / 1MB, 1)
  Write-Host "dirt2.exe : $exe ($mb Mo)" -ForegroundColor Green
} else {
  Write-Warning "dirt2.exe introuvable dans $buildDir\$Config"
}
Write-Host ('Durée : configuration {0:mm\:ss}, total {1:hh\:mm\:ss}' -f $tConfigure, $sw.Elapsed)
Write-Host "Lancer : .\out\build\$preset\$Config\dirt2.exe --title.game_root=assets"
