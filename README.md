# dirt2recomp

Recompilation statique de **Colin McRae: DiRT 2** (Xbox 360) pour PC, basée sur le [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) et inspirée de la recomp Daytona USA (XBLA).

> **Aucun fichier du jeu n'est fourni ni versionné ici.** Chaque joueur doit utiliser son propre exemplaire Xbox 360 du jeu.
>
> Projet de fans non officiel, ni affilié ni approuvé par Codemasters ou Electronic Arts.

## Objectif

Jouer à deux à DiRT 2 dans les meilleures conditions possibles : image moderne, fluidité, contrôles complets et jeu en réseau.

Voir le cadrage complet : [docs/cadrage.md](docs/cadrage.md)

## Structure

```
thirdparty/rexglue-sdk/   SDK de recompilation (sous-module)
config/                   configuration de recomp, patchs, adresses de fonctions
src/                      runtime : rendu, entrées, réseau, menu en surimpression
installer/                installeur (ISO -> jeu installé)
docs/                     cadrage, notes d'analyse
```

## Cloner

```
git clone --recursive https://github.com/41437y/dirt2recomp
```

## État

Phase 1 terminée : le jeu démarre, une course complète tourne à 30 fps stables (RTX 3060, D3D12), manette Xbox reconnue, sauvegardes fonctionnelles.

Phase 2 en cours. Problèmes connus : ralentis de fin de course (`replay.pbf`) non écrits.

## Compiler (Windows)

1. Visual Studio 2026 avec « Développement Desktop en C++ » et « Compilateur C++ Clang pour Windows ».
2. Copier les fichiers extraits du jeu (dont `default.xex`) dans `assets/` (ignoré par git).
3. Depuis une Developer PowerShell x64 :
   ```
   cmake --preset win-amd64
   cmake --build --preset win-amd64-release
   ```
4. Lancer : `out\build\win-amd64\Release\dirt2.exe --title.game_root=assets`

## Créer un paquet pour un ami

Après une compilation, depuis la racine du dépôt :
```
powershell -ExecutionPolicy Bypass -File installer\package.ps1
```
Le paquet `dist\DiRT2Recomp-<date>-<commit>.zip` contient l'exécutable, ses DLL, le runtime Visual C++,
un lanceur et une notice (`LISEZMOI.txt`). Ton ami décompresse, lance « Lancer DiRT 2.bat » et choisit
**son propre ISO** : le jeu tourne directement depuis l'ISO, sans extraction.

Le paquet ne contient aucun fichier du jeu, ni sauvegarde, ni journal. Il contient en revanche le code
du jeu recompilé : ne le partage qu'avec des personnes qui possèdent DiRT 2.

## Testeurs

Guide d'installation et de test : [docs/testeurs.md](docs/testeurs.md).
Signaler un problème : onglet **Issues** → **New issue**.

## Licence

Code du projet : **GPLv3**, avec une permission supplémentaire pour la combinaison avec le code
recompilé du jeu — voir [COPYING.md](COPYING.md) et [LICENSE](LICENSE).
Composants tiers : [THIRD_PARTY.md](THIRD_PARTY.md).
