# Télécharge les fichiers du SDK NVIDIA DLSS nécessaires à la compilation avec DLSS, depuis le dépôt
# officiel de NVIDIA (https://github.com/NVIDIA/DLSS), dans thirdparty\dlss-sdk (jamais versionné).
#
# Utilisation, depuis la racine du dépôt :
#   powershell -ExecutionPolicy Bypass -File tools\dlss\get-dlss.ps1
#
# Le SDK DLSS est sous la licence de NVIDIA, pas sous GPL : le script l'affiche et attend ton
# accord avant tout téléchargement. Ensuite, la compilation habituelle (tools\standalone\build.ps1)
# active DLSS d'elle-même et copie nvngx_dlss.dll à côté de dirt2.exe.

param(
  [switch]$AcceptLicense
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

# Version figée : identique chez tout le monde (DLSS 310.9.16).
$Commit = '9981c6350dc58c0ce21f024fd65e31e851c31689'
$Base = "https://raw.githubusercontent.com/NVIDIA/DLSS/$Commit"

$repo = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path))
$dest = Join-Path $repo 'thirdparty\dlss-sdk'

$headers = @(
  'nvsdk_ngx.h', 'nvsdk_ngx_defs.h', 'nvsdk_ngx_defs_dlssd.h', 'nvsdk_ngx_defs_dlssg.h',
  'nvsdk_ngx_defs_vk.h', 'nvsdk_ngx_helpers.h', 'nvsdk_ngx_helpers_cuda.h',
  'nvsdk_ngx_helpers_d3d.h', 'nvsdk_ngx_helpers_dlssd.h', 'nvsdk_ngx_helpers_dlssd_cuda.h',
  'nvsdk_ngx_helpers_dlssd_d3d.h', 'nvsdk_ngx_helpers_dlssd_vk.h', 'nvsdk_ngx_helpers_dlssg.h',
  'nvsdk_ngx_helpers_dlssg_d3d.h', 'nvsdk_ngx_helpers_dlssg_vk.h', 'nvsdk_ngx_helpers_vk.h',
  'nvsdk_ngx_loader.h', 'nvsdk_ngx_params.h', 'nvsdk_ngx_params_dlssd.h',
  'nvsdk_ngx_params_dlssg.h', 'nvsdk_ngx_standalone_common.h', 'nvsdk_ngx_standalone_cuda.h',
  'nvsdk_ngx_vk.h'
)
$files = @('LICENSE.txt') + ($headers | ForEach-Object { "include/$_" }) + @(
  'lib/Windows_x86_64/x64/nvsdk_ngx_d.lib',
  'lib/Windows_x86_64/x64/nvsdk_ngx_d_dbg.lib',
  'lib/Windows_x86_64/rel/nvngx_dlss.dll'
)

function Get-SdkFile([string]$relative) {
  $target = Join-Path $dest ($relative -replace '/', '\')
  if (Test-Path -LiteralPath $target) { return }
  New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
  Write-Host "  $relative"
  & curl.exe -L --fail --retry 3 --silent --show-error -o "$target.part" "$Base/$relative"
  if ($LASTEXITCODE -ne 0) { throw "Échec du téléchargement : $Base/$relative" }
  Move-Item -LiteralPath "$target.part" -Destination $target -Force
}

New-Item -ItemType Directory -Force -Path $dest | Out-Null

# 1. La licence d'abord, à lire avant d'accepter.
Get-SdkFile 'LICENSE.txt'
$license = Join-Path $dest 'LICENSE.txt'
$accepted = Join-Path $dest 'LICENSE.accepted'
if (-not (Test-Path -LiteralPath $accepted)) {
  Write-Host ''
  Write-Host 'Licence du SDK NVIDIA DLSS (NVIDIA RTX SDKs LICENSE)' -ForegroundColor Cyan
  Write-Host "Texte complet : $license"
  Write-Host 'Elle s''ouvre dans le Bloc-notes : lis-la, puis reviens ici.'
  Start-Process -FilePath notepad.exe -ArgumentList "`"$license`""
  if (-not $AcceptLicense) {
    $answer = Read-Host 'Acceptes-tu la licence de NVIDIA pour le SDK DLSS ? (oui / non)'
    if ($answer -notmatch '^(o|oui|y|yes)$') {
      Write-Warning 'Licence refusée : rien de plus n''est téléchargé, la compilation se fera sans DLSS.'
      exit 1
    }
  }
  Set-Content -LiteralPath $accepted -Value "Licence acceptée le $(Get-Date -Format s)" -Encoding UTF8
}

# 2. Les en-têtes, les bibliothèques et la DLL (environ 70 Mo).
Write-Host ''
Write-Host "SDK DLSS ($($Commit.Substring(0, 7))) vers $dest" -ForegroundColor Cyan
foreach ($f in $files) { Get-SdkFile $f }

Write-Host ''
Write-Host 'SDK DLSS prêt. Recompile : powershell -ExecutionPolicy Bypass -File tools\standalone\build.ps1' -ForegroundColor Green
