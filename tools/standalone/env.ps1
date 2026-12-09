# Prépare un environnement de compilation SANS Visual Studio, dans la fenêtre PowerShell courante.
# À charger avec un point : . tools\standalone\env.ps1 [-Root F:\dirt2-toolchain]
#
# - retire toutes les variables posées par une Developer PowerShell / Visual Studio ;
# - réduit le PATH aux outils portables (LLVM, CMake, Ninja) + Windows, Git et Python ;
# - DIRT2_WINSYSROOT pointe vers le CRT + SDK Windows récupérés par xwin.

param(
  [string]$Root = 'F:\dirt2-toolchain'
)

$sysroot = Join-Path $Root 'winsysroot'
foreach ($p in (Join-Path $Root 'llvm\bin\clang++.exe'), (Join-Path $Root 'cmake\bin\cmake.exe'),
               (Join-Path $Root 'ninja\ninja.exe'), (Join-Path $sysroot 'VC\Tools\MSVC')) {
  if (-not (Test-Path -LiteralPath $p)) {
    throw "Introuvable : $p. Lance d'abord tools\standalone\setup.ps1."
  }
}

# Git et Python restent nécessaires (version du projet, génération de fichiers de glslang).
$keep = @()
foreach ($tool in 'git', 'python3', 'python') {
  $cmd = Get-Command $tool -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
  if ($cmd -and $cmd.Source -notlike '*Microsoft Visual Studio*' -and $cmd.Source -notlike '*WindowsApps*') {
    $keep += (Split-Path -Parent $cmd.Source)
  }
}

# Variables d'une Developer PowerShell.
$vsVars = 'INCLUDE', 'LIB', 'LIBPATH', 'EXTERNAL_INCLUDE', 'VCINSTALLDIR', 'VCToolsInstallDir',
  'VCToolsRedistDir', 'VCToolsVersion', 'VCIDEInstallDir', 'VSINSTALLDIR', 'VisualStudioVersion',
  'VSCMD_ARG_app_plat', 'VSCMD_ARG_HOST_ARCH', 'VSCMD_ARG_TGT_ARCH', 'VSCMD_VER', 'DevEnvDir',
  'WindowsSdkDir', 'WindowsSdkBinPath', 'WindowsSdkVerBinPath', 'WindowsSDKLibVersion',
  'WindowsSDKVersion', 'WindowsLibPath', 'UniversalCRTSdkDir', 'UCRTVersion', 'ExtensionSdkDir',
  'Framework40Version', 'FrameworkDir', 'FrameworkDir64', 'FrameworkVersion', 'FrameworkVersion64',
  'FSHARPINSTALLDIR', 'Platform', 'CMAKE_PREFIX_PATH', 'CC', 'CXX'
foreach ($v in $vsVars) { Remove-Item -Path "Env:$v" -ErrorAction SilentlyContinue }

$windows = $env:SystemRoot
$path = @(
  (Join-Path $Root 'llvm\bin'),
  (Join-Path $Root 'cmake\bin'),
  (Join-Path $Root 'ninja'),
  (Join-Path $windows 'System32'),
  $windows,
  (Join-Path $windows 'System32\WindowsPowerShell\v1.0')
) + $keep
$env:PATH = ($path | Select-Object -Unique) -join ';'

$env:DIRT2_TOOLCHAIN = $Root
# Barres obliques : la valeur passe dans des options de compilation lues par CMake.
$env:DIRT2_WINSYSROOT = $sysroot -replace '\\', '/'

# llvm-rc (ressources .rc) cherche les en-têtes dans INCLUDE.
$vc = Get-ChildItem -LiteralPath (Join-Path $sysroot 'VC\Tools\MSVC') -Directory | Select-Object -First 1
$sdkInc = Get-ChildItem -LiteralPath (Join-Path $sysroot 'Windows Kits\10\Include') -Directory | Select-Object -First 1
$env:INCLUDE = @(
  (Join-Path $vc.FullName 'include'),
  (Join-Path $sdkInc.FullName 'ucrt'),
  (Join-Path $sdkInc.FullName 'um'),
  (Join-Path $sdkInc.FullName 'shared'),
  (Join-Path $sdkInc.FullName 'winrt')
) -join ';'

# Bibliothèques de xwin seulement : sans LIB, lld-link prend celles d'un Visual Studio installé
# (dont le CRT de débogage), et une construction peut réussir ici puis échouer chez un joueur.
$sdkLib = Get-ChildItem -LiteralPath (Join-Path $sysroot 'Windows Kits\10\Lib') -Directory | Select-Object -First 1
$env:LIB = @(
  (Join-Path $vc.FullName 'lib\x64'),
  (Join-Path $sdkLib.FullName 'ucrt\x64'),
  (Join-Path $sdkLib.FullName 'um\x64')
) -join ';'

Write-Host "Environnement sans Visual Studio prêt (CRT $($vc.Name), SDK $($sdkInc.Name))." -ForegroundColor Green
