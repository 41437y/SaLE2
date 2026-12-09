# Crée un paquet prêt à jouer de DiRT 2 Recomp pour un autre joueur qui possède le jeu.
#
# Utilisation, depuis la racine du dépôt, après une compilation :
#   powershell -ExecutionPolicy Bypass -File installer\package.ps1
#
# Résultat : dist\DiRT2Recomp-<date>-<commit>.zip
# Le paquet contient l'exécutable, ses DLL, le runtime Visual C++, le lanceur et les licences.
# Il ne contient AUCUN fichier du jeu, ni tes sauvegardes, ni tes journaux.
# Il contient le code du jeu recompilé : ne le partage qu'avec des personnes qui possèdent DiRT 2.

param(
  [string]$Preset = 'win-amd64',
  [string]$Config = 'Release'
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$bin = Join-Path $root "out\build\$Preset\$Config"
$sdk = Join-Path $root 'thirdparty\rexglue-sdk'

if (-not (Test-Path -LiteralPath (Join-Path $bin 'dirt2.exe'))) {
  throw "dirt2.exe introuvable dans $bin. Compile d'abord : cmake --build --preset $Preset-$($Config.ToLower())"
}

# Nom du paquet : date + commit, avec « -modif » si des changements ne sont pas commités.
$commit = (git -C $root rev-parse --short HEAD).Trim()
$dirty = git -C $root status --porcelain
$suffix = if ($dirty) { '-modif' } else { '' }
$name = 'DiRT2Recomp-{0}-{1}{2}' -f (Get-Date -Format 'yyyyMMdd'), $commit, $suffix

$dist = Join-Path $root 'dist'
$stage = Join-Path $dist $name
$zip = "$stage.zip"
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
New-Item -ItemType Directory -Path $stage | Out-Null

Write-Host "Paquet : $name"

# 1. Exécutable, DLL et correspondances de manettes (pas de logs\, user\ ni .lib).
Copy-Item -Path (Join-Path $bin '*.exe'), (Join-Path $bin '*.dll') -Destination $stage
Copy-Item -LiteralPath (Join-Path $bin 'gamecontrollerdb.txt') -Destination $stage

# 2. Runtime Visual C++ à côté de l'exe (déploiement local autorisé par Microsoft),
#    pour que le jeu démarre même sans le « Redistribuable Visual C++ » installé.
$crt = $null
$pf86 = ${env:ProgramFiles(x86)}
$vswhere = if ($pf86) { Join-Path $pf86 'Microsoft Visual Studio\Installer\vswhere.exe' } else { $null }
if ($vswhere -and (Test-Path -LiteralPath $vswhere)) {
  $vs = & $vswhere -latest -prerelease -products * -property installationPath
  if ($vs) {
    $crt = Get-ChildItem -Path (Join-Path $vs 'VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT') -Directory -ErrorAction SilentlyContinue |
      Sort-Object FullName -Descending | Select-Object -First 1
  }
}
if ($crt) {
  Copy-Item -Path (Join-Path $crt.FullName '*.dll') -Destination $stage
  Write-Host "Runtime Visual C++ : $($crt.FullName)"
} else {
  Write-Warning "Runtime Visual C++ introuvable : ton ami devra peut-être installer le Redistribuable Visual C++ x64."
}

# 3. Lanceur et notice.
Copy-Item -Path (Join-Path $root 'installer\package\*') -Destination $stage

# 4. Licences des composants.
$lic = Join-Path $stage 'licences'
New-Item -ItemType Directory -Path $lic | Out-Null
Copy-Item -LiteralPath (Join-Path $sdk 'LICENSE') -Destination (Join-Path $lic 'rexglue-sdk.txt')
Copy-Item -LiteralPath (Join-Path $root 'resources\gamecontrollerdb.LICENSE.txt') -Destination (Join-Path $lic 'SDL_GameControllerDB.txt')
foreach ($f in 'LICENSE', 'COPYING.md', 'THIRD_PARTY.md') {
  Copy-Item -LiteralPath (Join-Path $root $f) -Destination (Join-Path $lic ("dirt2recomp-" + $f + $(if ($f -eq 'LICENSE') { '.txt' } else { '' })))
}
# Bibliothèques LGPL liées statiquement : texte LGPL exact (et non le GPL qui est aussi présent).
$tp = Join-Path $sdk 'thirdparty'
Copy-Item -LiteralPath (Join-Path $tp 'FFmpeg\COPYING.LGPLv2.1') -Destination (Join-Path $lic 'FFmpeg-LGPLv2.1.txt')
Copy-Item -LiteralPath (Join-Path $tp 'FFmpeg\LICENSE.md') -Destination (Join-Path $lic 'FFmpeg-LICENSE.md')
Copy-Item -LiteralPath (Join-Path $tp 'libmspack\libmspack\COPYING.LIB') -Destination (Join-Path $lic 'libmspack-LGPLv2.1.txt')
Get-ChildItem -LiteralPath $tp -Directory | Where-Object { $_.Name -notin 'FFmpeg', 'libmspack' } | ForEach-Object {
  $files = Get-ChildItem -LiteralPath $_.FullName -File -ErrorAction SilentlyContinue
  $file = $files | Where-Object { $_.Name -match '^LICEN[CS]E' } | Select-Object -First 1
  if (-not $file) { $file = $files | Where-Object { $_.Name -match '^COPYING' } | Select-Object -First 1 }
  if ($file) { Copy-Item -LiteralPath $file.FullName -Destination (Join-Path $lic ($_.Name + '.txt')) }
}
$sdkLicenses = Join-Path $sdk 'docs\licenses'
if (Test-Path -LiteralPath $sdkLicenses) {
  Copy-Item -Path (Join-Path $sdkLicenses '*') -Destination $lic -Recurse -Force
}

# 5. Version.
@(
  'DiRT 2 Recomp'
  "Commit  : $commit$suffix"
  "Date    : $(Get-Date -Format 'yyyy-MM-dd HH:mm')"
  "Config  : $Preset / $Config"
) | Set-Content -LiteralPath (Join-Path $stage 'VERSION.txt') -Encoding UTF8

# 6. Archive.
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip -CompressionLevel Optimal
$mb = [math]::Round((Get-Item -LiteralPath $zip).Length / 1MB, 1)

Write-Host ''
Write-Host "Paquet prêt : $zip ($mb Mo)" -ForegroundColor Green
Write-Host 'Rappel : il contient le code du jeu recompilé, ne le partage qu''avec des possesseurs de DiRT 2.'
