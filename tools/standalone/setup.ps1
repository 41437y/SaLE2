# Installe une chaîne de compilation portable, sans Visual Studio :
#   LLVM (clang, lld, llvm-rc), CMake, Ninja, et le CRT + SDK Windows récupérés par xwin.
#
# Utilisation (PowerShell normal, PAS la Developer PowerShell) :
#   powershell -ExecutionPolicy Bypass -File tools\standalone\setup.ps1
#   powershell -ExecutionPolicy Bypass -File tools\standalone\setup.ps1 -Root D:\toolchain
#
# xwin télécharge les bibliothèques C++ et le SDK Windows depuis les serveurs de Microsoft :
# il affiche la licence de Microsoft et attend ta réponse (yes / no) avant tout téléchargement.

param(
  [string]$Root = 'F:\dirt2-toolchain'
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

# Versions figées : identiques chez tout le monde.
$LlvmVersion = '22.1.8'
$XwinVersion = '0.10.0'
$CmakeVersion = '4.5.1'
$NinjaVersion = '1.13.2'

$downloads = Join-Path $Root 'downloads'
New-Item -ItemType Directory -Force -Path $Root, $downloads | Out-Null

function Get-File([string]$url, [string]$name) {
  $dest = Join-Path $downloads $name
  if (Test-Path -LiteralPath $dest) {
    Write-Host "  déjà téléchargé : $name"
    return $dest
  }
  Write-Host "  téléchargement : $name"
  & curl.exe -L --fail --retry 3 --silent --show-error -o "$dest.part" $url
  if ($LASTEXITCODE -ne 0) { throw "Échec du téléchargement : $url" }
  Move-Item -LiteralPath "$dest.part" -Destination $dest
  return $dest
}

function Expand-Tar([string]$archive, [string]$dest) {
  New-Item -ItemType Directory -Force -Path $dest | Out-Null
  & tar.exe -xf $archive -C $dest
  return ($LASTEXITCODE -eq 0)
}

# Remplace $target par l'unique sous-dossier de $staging.
function Move-Single([string]$staging, [string]$target) {
  $inner = Get-ChildItem -LiteralPath $staging -Directory | Select-Object -First 1
  if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Recurse -Force }
  Move-Item -LiteralPath $inner.FullName -Destination $target
  Remove-Item -LiteralPath $staging -Recurse -Force
}

$sw = [Diagnostics.Stopwatch]::StartNew()

# --- LLVM -----------------------------------------------------------------------------------
$llvm = Join-Path $Root 'llvm'
if (-not (Test-Path -LiteralPath (Join-Path $llvm 'bin\clang++.exe'))) {
  Write-Host "LLVM $LlvmVersion"
  $base = "https://github.com/llvm/llvm-project/releases/download/llvmorg-$LlvmVersion"
  $tarName = "clang+llvm-$LlvmVersion-x86_64-pc-windows-msvc.tar.xz"
  $tar = Get-File "$base/$tarName" $tarName
  $staging = Join-Path $Root 'llvm.staging'
  if (Test-Path -LiteralPath $staging) { Remove-Item -LiteralPath $staging -Recurse -Force }
  Write-Host '  extraction (plusieurs minutes)...'
  if (Expand-Tar $tar $staging) {
    Move-Single $staging $llvm
  } else {
    # Le tar de Windows ne sait pas toujours ouvrir le .tar.xz : installeur officiel en mode silencieux.
    Write-Host '  tar.xz non pris en charge par cette version de Windows : installeur officiel.'
    if (Test-Path -LiteralPath $staging) { Remove-Item -LiteralPath $staging -Recurse -Force }
    $exeName = "LLVM-$LlvmVersion-win64.exe"
    $exe = Get-File "$base/$exeName" $exeName
    # /D doit être le dernier argument, sans guillemets.
    $p = Start-Process -FilePath $exe -ArgumentList '/S', "/D=$llvm" -Wait -PassThru
    if ($p.ExitCode -ne 0) { throw "L'installeur LLVM a échoué (code $($p.ExitCode))." }
  }
}
& (Join-Path $llvm 'bin\clang++.exe') --version | Select-Object -First 1

# --- CMake ----------------------------------------------------------------------------------
$cmake = Join-Path $Root 'cmake'
if (-not (Test-Path -LiteralPath (Join-Path $cmake 'bin\cmake.exe'))) {
  Write-Host "CMake $CmakeVersion"
  $zipName = "cmake-$CmakeVersion-windows-x86_64.zip"
  $zip = Get-File "https://github.com/Kitware/CMake/releases/download/v$CmakeVersion/$zipName" $zipName
  $staging = Join-Path $Root 'cmake.staging'
  Expand-Archive -LiteralPath $zip -DestinationPath $staging -Force
  Move-Single $staging $cmake
}

# --- Ninja ----------------------------------------------------------------------------------
$ninja = Join-Path $Root 'ninja'
if (-not (Test-Path -LiteralPath (Join-Path $ninja 'ninja.exe'))) {
  Write-Host "Ninja $NinjaVersion"
  $zip = Get-File "https://github.com/ninja-build/ninja/releases/download/v$NinjaVersion/ninja-win.zip" "ninja-$NinjaVersion-win.zip"
  Expand-Archive -LiteralPath $zip -DestinationPath $ninja -Force
}

# --- xwin -----------------------------------------------------------------------------------
$xwinDir = Join-Path $Root 'xwin'
$xwin = Join-Path $xwinDir 'xwin.exe'
if (-not (Test-Path -LiteralPath $xwin)) {
  Write-Host "xwin $XwinVersion"
  $tgzName = "xwin-$XwinVersion-x86_64-pc-windows-msvc.tar.gz"
  $tgz = Get-File "https://github.com/Jake-Shadle/xwin/releases/download/$XwinVersion/$tgzName" $tgzName
  $staging = Join-Path $Root 'xwin.staging'
  if (-not (Expand-Tar $tgz $staging)) { throw "Impossible d'extraire $tgzName." }
  Move-Single $staging $xwinDir
}

# --- CRT + SDK Windows (Microsoft) ----------------------------------------------------------
$sysroot = Join-Path $Root 'winsysroot'
if (-not (Test-Path -LiteralPath (Join-Path $sysroot 'VC\Tools\MSVC'))) {
  Write-Host ''
  Write-Host 'Bibliothèques C++ et SDK Windows (Microsoft)' -ForegroundColor Cyan
  Write-Host 'xwin va afficher la licence de Microsoft : lis-la, puis réponds « yes » pour accepter.'
  $cache = Join-Path $Root 'xwin-cache'
  # VS 2026 (manifeste 18), comme la compilation qui fonctionne ; repli sur VS 2022 (17).
  foreach ($manifest in '18', '17') {
    & $xwin --manifest-version $manifest --cache-dir $cache splat `
      --output $sysroot --use-winsysroot-style --preserve-ms-arch-notation --disable-symlinks
    if ($LASTEXITCODE -eq 0) { break }
    if ($manifest -eq '17') { throw 'xwin a échoué (licence refusée ou téléchargement impossible).' }
    Write-Warning "Manifeste $manifest indisponible, essai avec le manifeste 17."
  }
}

$vc = Get-ChildItem -LiteralPath (Join-Path $sysroot 'VC\Tools\MSVC') -Directory | Select-Object -First 1
$sdk = Get-ChildItem -LiteralPath (Join-Path $sysroot 'Windows Kits\10\Include') -Directory | Select-Object -First 1

@(
  "llvm=$LlvmVersion"
  "cmake=$CmakeVersion"
  "ninja=$NinjaVersion"
  "xwin=$XwinVersion"
  "msvc_crt=$($vc.Name)"
  "windows_sdk=$($sdk.Name)"
) | Set-Content -LiteralPath (Join-Path $Root 'versions.txt') -Encoding UTF8

$sw.Stop()
$size = (Get-ChildItem -LiteralPath $Root -Recurse -File | Where-Object { $_.FullName -notlike "$downloads*" } |
  Measure-Object -Property Length -Sum).Sum / 1GB
Write-Host ''
Write-Host ('Chaîne portable prête dans {0} ({1:N1} Go, {2:N0} min).' -f $Root, $size, $sw.Elapsed.TotalMinutes) -ForegroundColor Green
Write-Host "  CRT MSVC $($vc.Name), SDK Windows $($sdk.Name)"
Write-Host 'Étape suivante : powershell -ExecutionPolicy Bypass -File tools\standalone\build.ps1'
