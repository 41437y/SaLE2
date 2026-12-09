# Assemble le kit du joueur : DiRT2Recomp.exe (builder + lanceur), le SDK ReXGlue précompilé,
# le projet (sans aucun fichier du jeu), une chaîne d'outils réduite, puis un .zip.
#
# Prérequis : tools\standalone\setup.ps1 déjà lancé (chaîne portable dans F:\dirt2-toolchain).
# Utilisation, depuis la racine du dépôt, dans un PowerShell normal :
#   powershell -ExecutionPolicy Bypass -File tools\kit\make-kit.ps1
#
# Résultat : dist\DiRT2Recomp-Builder-<date>-<commit>.zip
# Le kit ne contient AUCUN code du jeu : le joueur construit le jeu chez lui, depuis son ISO.

param(
  [string]$Root = 'F:\dirt2-toolchain',
  [switch]$Rebuild
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path))
Set-Location -LiteralPath $repo
. (Join-Path $repo 'tools\standalone\env.ps1') -Root $Root

$work = Join-Path $repo 'out\kit'
$sdkBuild = Join-Path $work 'sdk-build'
$builderBuild = Join-Path $work 'builder-build'
$sdkInstall = Join-Path $work 'sdk-install'
if ($Rebuild -and (Test-Path -LiteralPath $work)) { Remove-Item -LiteralPath $work -Recurse -Force }
New-Item -ItemType Directory -Force -Path $work | Out-Null

$llvm = Join-Path $Root 'llvm'
$cmake = Join-Path $Root 'cmake'
$ninja = Join-Path $Root 'ninja\ninja.exe'
$xwinDir = Join-Path $Root 'xwin'

function To-Slash([string]$p) { $p -replace '\\', '/' }
$sysroot = "-Xmicrosoft-windows-sys-root $env:DIRT2_WINSYSROOT"
$toolchain = @(
  '-G', 'Ninja',
  '-DCMAKE_BUILD_TYPE=Release',
  '-DCMAKE_TRY_COMPILE_CONFIGURATION=Release',
  "-DCMAKE_MAKE_PROGRAM=$(To-Slash $ninja)",
  "-DCMAKE_C_COMPILER=$(To-Slash "$llvm\bin\clang.exe")",
  "-DCMAKE_CXX_COMPILER=$(To-Slash "$llvm\bin\clang++.exe")",
  "-DCMAKE_RC_COMPILER=$(To-Slash "$llvm\bin\llvm-rc.exe")",
  "-DCMAKE_AR=$(To-Slash "$llvm\bin\llvm-ar.exe")",
  "-DCMAKE_LINKER=$(To-Slash "$llvm\bin\lld-link.exe")",
  "-DCMAKE_C_FLAGS=$sysroot",
  "-DCMAKE_CXX_FLAGS=$sysroot",
  "-DCMAKE_EXE_LINKER_FLAGS=$sysroot -fuse-ld=lld",
  "-DCMAKE_SHARED_LINKER_FLAGS=$sysroot -fuse-ld=lld",
  "-DCMAKE_MODULE_LINKER_FLAGS=$sysroot -fuse-ld=lld"
)

function Invoke-CMake([string[]]$arguments, [string]$what) {
  Write-Host "`n== $what" -ForegroundColor Cyan
  & cmake @arguments
  if ($LASTEXITCODE -ne 0) { throw "Échec : $what" }
}

$sw = [Diagnostics.Stopwatch]::StartNew()

# 1. SDK ReXGlue, compilé et installé comme paquet CMake (bibliothèques, rexglue.exe, en-têtes).
#    Avec NVIDIA DLSS si tools\dlss\get-dlss.ps1 a été lancé (licence acceptée) : la bibliothèque
#    statique de NVIDIA est alors liée dans rexgpu-xenos-d3d12.dll. nvngx_dlss.dll n'est PAS mise
#    dans le kit : le builder la télécharge chez le joueur, après acceptation de la licence.
$sdkSrc = Join-Path $repo 'thirdparty\rexglue-sdk'
$dlssSdk = Join-Path $repo 'thirdparty\dlss-sdk'
$withDlss = (Test-Path -LiteralPath (Join-Path $dlssSdk 'LICENSE.accepted')) -and
  (Test-Path -LiteralPath (Join-Path $dlssSdk 'lib\Windows_x86_64\x64\nvsdk_ngx_d.lib'))
$sdkOptions = @('-DREXGLUE_BUILD_TESTS=OFF', "-DCMAKE_INSTALL_PREFIX=$(To-Slash $sdkInstall)")
if ($withDlss) {
  $sdkOptions += "-DREXGLUE_DLSS_SDK_DIR=$(To-Slash $dlssSdk)"
  Write-Host 'SDK avec NVIDIA DLSS.' -ForegroundColor Green
} else {
  Write-Warning 'Kit SANS NVIDIA DLSS : lance tools\dlss\get-dlss.ps1 pour l''inclure.'
}
Invoke-CMake (@('-S', $sdkSrc, '-B', $sdkBuild) + $toolchain + $sdkOptions) 'Configuration du SDK'
Invoke-CMake @('--build', $sdkBuild) 'Compilation du SDK'
if (Test-Path -LiteralPath $sdkInstall) { Remove-Item -LiteralPath $sdkInstall -Recurse -Force }
Invoke-CMake @('--install', $sdkBuild) 'Installation du SDK'

# 2. DiRT2Recomp.exe
Invoke-CMake (@('-S', (Join-Path $repo 'builder'), '-B', $builderBuild) + $toolchain) 'Configuration du builder'
Invoke-CMake @('--build', $builderBuild) 'Compilation du builder'

# 3. Assemblage
$commit = (git -C $repo rev-parse --short HEAD).Trim()
# « -modif » : des fichiers suivis par git diffèrent du commit, le kit ne correspond donc à aucune
# version publiée. Les fichiers non suivis (captures, journaux) ne comptent pas.
$dirty = git -C $repo status --porcelain --untracked-files=no
if ($dirty) {
  Write-Warning 'Fichiers modifiés par rapport au commit (le kit sera marqué -modif) :'
  $dirty | ForEach-Object { Write-Warning "  $_" }
}
$suffix = if ($dirty) { '-modif' } else { '' }
$name = 'DiRT2Recomp-Builder-{0}-{1}{2}' -f (Get-Date -Format 'yyyyMMdd'), $commit, $suffix
$dist = Join-Path $repo 'dist'
$stage = Join-Path $dist $name
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
$kit = Join-Path $stage 'kit'
Write-Host "`n== Assemblage de $name" -ForegroundColor Cyan

New-Item -ItemType Directory -Force -Path $stage, $kit | Out-Null
Copy-Item -LiteralPath (Join-Path $builderBuild 'DiRT2Recomp.exe') -Destination $stage

# Projet : sources, manifeste et ressources. Ni assets/, ni generated/, ni sous-modules.
$project = Join-Path $kit 'project'
New-Item -ItemType Directory -Force -Path $project | Out-Null
foreach ($f in 'CMakeLists.txt', 'dirt2_manifest.toml') {
  Copy-Item -LiteralPath (Join-Path $repo $f) -Destination $project
}
foreach ($d in 'src', 'resources') {
  Copy-Item -LiteralPath (Join-Path $repo $d) -Destination $project -Recurse
}

# SDK installé
Copy-Item -LiteralPath $sdkInstall -Destination (Join-Path $kit 'sdk') -Recurse
if ($withDlss) {
  # Repère lu par le builder : proposer NVIDIA DLSS au joueur.
  @(
    'SDK compilé avec NVIDIA DLSS 310.9.16 (https://github.com/NVIDIA/DLSS).'
    'nvngx_dlss.dll est téléchargée par DiRT2Recomp.exe après acceptation de la licence de NVIDIA.'
  ) | Set-Content -LiteralPath (Join-Path $kit 'sdk\DLSS.txt') -Encoding UTF8
}

# Chaîne réduite : uniquement ce que la compilation du jeu utilise.
$tools = Join-Path $kit 'tools'
$llvmOut = Join-Path $tools 'llvm'
New-Item -ItemType Directory -Force -Path (Join-Path $llvmOut 'bin'), (Join-Path $llvmOut 'lib') | Out-Null
foreach ($exe in 'clang.exe', 'lld-link.exe', 'llvm-rc.exe', 'llvm-ar.exe', 'llvm-ranlib.exe') {
  $src = Join-Path $llvm "bin\$exe"
  if (Test-Path -LiteralPath $src) { Copy-Item -LiteralPath $src -Destination (Join-Path $llvmOut 'bin') }
}
# clang++ est le même programme que clang, sous un autre nom.
Copy-Item -LiteralPath (Join-Path $llvm 'bin\clang.exe') -Destination (Join-Path $llvmOut 'bin\clang++.exe')
Copy-Item -LiteralPath (Join-Path $llvm 'lib\clang') -Destination (Join-Path $llvmOut 'lib') -Recurse
Get-ChildItem -LiteralPath $llvm -File | Where-Object { $_.Name -like 'LICENSE*' } |
  Copy-Item -Destination $llvmOut
Copy-Item -LiteralPath $cmake -Destination (Join-Path $tools 'cmake') -Recurse
Remove-Item -LiteralPath (Join-Path $tools 'cmake\doc'), (Join-Path $tools 'cmake\man') -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path (Join-Path $tools 'ninja') | Out-Null
Copy-Item -LiteralPath $ninja -Destination (Join-Path $tools 'ninja')
Copy-Item -LiteralPath $xwinDir -Destination (Join-Path $tools 'xwin') -Recurse

# Runtime Visual C++ (déploiement local autorisé par Microsoft) : le jeu et les DLL du SDK en ont
# besoin ; xwin ne fournit que les bibliothèques de compilation.
$redistOut = Join-Path $kit 'redist'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$crt = $null
if (Test-Path -LiteralPath $vswhere) {
  $vs = & $vswhere -latest -prerelease -products * -property installationPath
  if ($vs) {
    $crt = Get-ChildItem -Path (Join-Path $vs 'VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT') -Directory -ErrorAction SilentlyContinue |
      Sort-Object FullName -Descending | Select-Object -First 1
  }
}
if ($crt) {
  New-Item -ItemType Directory -Force -Path $redistOut | Out-Null
  Copy-Item -Path (Join-Path $crt.FullName '*.dll') -Destination $redistOut
  Write-Host "Runtime Visual C++ : $($crt.FullName)"
} else {
  Write-Warning 'Runtime Visual C++ introuvable : les joueurs devront installer le Redistribuable Visual C++ x64.'
}

# Licences et notice
$lic = Join-Path $stage 'licences'
New-Item -ItemType Directory -Force -Path $lic | Out-Null
foreach ($f in 'LICENSE', 'COPYING.md', 'THIRD_PARTY.md') {
  Copy-Item -LiteralPath (Join-Path $repo $f) -Destination (Join-Path $lic "dirt2recomp-$f")
}
Copy-Item -LiteralPath (Join-Path $repo 'resources\gamecontrollerdb.LICENSE.txt') -Destination (Join-Path $lic 'SDL_GameControllerDB.txt')
Copy-Item -LiteralPath (Join-Path $repo 'thirdparty\rexglue-sdk\thirdparty\imgui\LICENSE.txt') -Destination (Join-Path $lic 'imgui.txt')
Copy-Item -LiteralPath (Join-Path $repo 'builder\LISEZMOI.txt') -Destination $stage
if ($withDlss) {
  # Le SDK du kit contient du code objet de NVIDIA (bibliothèque NGX) : sa licence l'accompagne.
  Copy-Item -LiteralPath (Join-Path $dlssSdk 'LICENSE.txt') -Destination (Join-Path $lic 'NVIDIA_RTX_SDKs_LICENSE.txt')
}

@(
  'DiRT 2 Recomp — kit du builder'
  "Commit  : $commit$suffix"
  "Date    : $(Get-Date -Format 'yyyy-MM-dd HH:mm')"
  "Chaîne  : $((Get-Content -LiteralPath (Join-Path $Root 'versions.txt')) -join ', ')"
) | Set-Content -LiteralPath (Join-Path $kit 'VERSION.txt') -Encoding UTF8

# Archive
$zip = "$stage.zip"
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
Write-Host 'Compression...'
# Contenu à la racine du zip : « Extraire tout » de Windows crée déjà un dossier au nom du zip.
# Noms explicites : « . » produirait des chemins « ./… » que l'extracteur de Windows refuse.
$items = @(Get-ChildItem -LiteralPath $stage | Select-Object -ExpandProperty Name)
& tar.exe -a -c -f $zip -C $stage @items
if ($LASTEXITCODE -ne 0) { throw 'Échec de la compression' }

$sw.Stop()
$stageMb = [math]::Round((Get-ChildItem -LiteralPath $stage -Recurse -File | Measure-Object Length -Sum).Sum / 1MB)
$zipMb = [math]::Round((Get-Item -LiteralPath $zip).Length / 1MB)
Write-Host ''
Write-Host "Kit prêt : $zip ($zipMb Mo compressé, $stageMb Mo décompressé)" -ForegroundColor Green
Write-Host ('Durée : {0:hh\:mm\:ss}' -f $sw.Elapsed)
Write-Host 'Il ne contient aucun code du jeu : il peut être diffusé à tout possesseur de DiRT 2.'
