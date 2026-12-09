# Lanceur de DiRT 2 Recomp.
# Au premier lancement, demande l'ISO Xbox 360 de DiRT 2 du joueur, mémorise son chemin
# dans lanceur.cfg, puis démarre dirt2.exe directement sur l'ISO (aucune extraction).

param(
  [switch]$ChangerIso
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here 'dirt2.exe'
$cfg = Join-Path $here 'lanceur.cfg'

function Show-Message([string]$text, [string]$icon = 'Information') {
  [void][System.Windows.Forms.MessageBox]::Show($text, 'DiRT 2 Recomp', 'OK', $icon)
}

function Select-Iso {
  $dialog = New-Object System.Windows.Forms.OpenFileDialog
  $dialog.Title = 'Choisis ton ISO de DiRT 2 (Xbox 360)'
  $dialog.Filter = 'Image disque Xbox 360 (*.iso)|*.iso|Tous les fichiers (*.*)|*.*'
  if ($dialog.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
    return $dialog.FileName
  }
  return $null
}

if (-not (Test-Path -LiteralPath $exe)) {
  Show-Message ("dirt2.exe est introuvable à côté du lanceur.`n`n" +
    "Décompresse d'abord tout le fichier .zip dans un dossier, puis lance " +
    "« Lancer DiRT 2.bat » depuis ce dossier.") 'Error'
  exit 1
}

$iso = $null
if (-not $ChangerIso -and (Test-Path -LiteralPath $cfg)) {
  $iso = (Get-Content -LiteralPath $cfg -Raw -Encoding UTF8).Trim()
}

if (-not $iso -or -not (Test-Path -LiteralPath $iso -PathType Leaf)) {
  if (-not $ChangerIso) {
    Show-Message ("Bienvenue !`n`nSélectionne l'ISO de ton exemplaire Xbox 360 de DiRT 2. " +
      "Le jeu se lance directement depuis l'ISO, rien n'est extrait ni modifié.`n`n" +
      "Ce choix est mémorisé. Pour en changer plus tard : « Changer ISO.bat ».")
  }
  $iso = Select-Iso
  if (-not $iso) {
    Show-Message 'Aucun ISO choisi : le jeu ne peut pas démarrer.' 'Warning'
    exit 1
  }
  Set-Content -LiteralPath $cfg -Value $iso -Encoding UTF8
}

$size = (Get-Item -LiteralPath $iso).Length
if ($size -lt 1GB) {
  Show-Message ("Ce fichier ne ressemble pas à un ISO de DiRT 2 (" +
    [math]::Round($size / 1MB) + " Mo).`n`nLance « Changer ISO.bat » pour en choisir un autre.") 'Warning'
  exit 1
}

if ($ChangerIso) {
  Show-Message ("ISO enregistré :`n$iso`n`nLance maintenant « Lancer DiRT 2.bat ».")
  exit 0
}

Start-Process -FilePath $exe -WorkingDirectory $here -ArgumentList ('--title.game_root="{0}"' -f $iso)
