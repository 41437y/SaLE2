# Télécharge les deux DLL signées d'AMD nécessaires à la génération d'images FSR, et leur licence,
# depuis le dépôt officiel d'AMD (https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK), dans
# thirdparty\fidelityfx-bin (jamais versionné).
#
# Utilisation, depuis la racine du dépôt :
#   powershell -ExecutionPolicy Bypass -File tools\fidelityfx\get-fidelityfx.ps1
#
# Ces DLL sont sous une licence d'AMD (redistribution permise sous forme binaire, avec son avis ;
# pas de désassemblage), pas sous GPL. Ensuite, la compilation habituelle
# (tools\standalone\build.ps1) les copie à côté de dirt2.exe.

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

# Version figée : AMD FSR SDK 2.4.0.
$Commit = '7539ae8b6568ad29ed78a753404351daf3b5cca7'
$Base = "https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/$Commit"

$repo = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path))
$dest = Join-Path $repo 'thirdparty\fidelityfx-bin'

# Chemin dans le dépôt d'AMD, nom local, SHA-256.
$files = @(
  @('docs/license.md', 'license.md', ''),
  @('Kits/FidelityFX/signedbin/amd_fidelityfx_loader_dx12.dll', 'amd_fidelityfx_loader_dx12.dll',
    'e2191d3c0828be45eb8affd4e3ec0378f2293adc345b772a7170edcf3b021ecb'),
  @('Kits/FidelityFX/signedbin/amd_fidelityfx_framegeneration_dx12.dll',
    'amd_fidelityfx_framegeneration_dx12.dll',
    'e6843252f58b0341a0d80f6a20bc0d840643ee95bc48c22cac08745344577bb6')
)

New-Item -ItemType Directory -Force -Path $dest | Out-Null
Write-Host "AMD FSR SDK ($($Commit.Substring(0, 7))) vers $dest" -ForegroundColor Cyan
foreach ($f in $files) {
  $target = Join-Path $dest $f[1]
  if (-not (Test-Path -LiteralPath $target)) {
    Write-Host "  $($f[1])"
    & curl.exe -L --fail --retry 3 --silent --show-error -o "$target.part" "$Base/$($f[0])"
    if ($LASTEXITCODE -ne 0) { throw "Échec du téléchargement : $Base/$($f[0])" }
    if ($f[2]) {
      $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath "$target.part").Hash.ToLowerInvariant()
      if ($hash -ne $f[2]) {
        Remove-Item -LiteralPath "$target.part"
        throw "$($f[1]) ne correspond pas au fichier officiel d'AMD (SHA-256 $hash)"
      }
    }
    Move-Item -LiteralPath "$target.part" -Destination $target -Force
  }
}

Write-Host ''
Write-Host 'DLL AMD prêtes. Recompile : powershell -ExecutionPolicy Bypass -File tools\standalone\build.ps1' -ForegroundColor Green
