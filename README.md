# dirt2recomp

Recompilation statique de **Colin McRae: DiRT 2** (Xbox 360) pour PC, basée sur le [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) et inspirée de la recomp Daytona USA (XBLA).

> **Aucun fichier du jeu n'est fourni ni versionné ici.** Chaque joueur doit utiliser son propre exemplaire Xbox 360 du jeu.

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

Phase 0 terminée (voir [docs/phase0-analyse.md](docs/phase0-analyse.md)). Phase 1 : démarrage jusqu'au menu.

## Compiler (Windows)

1. Visual Studio 2026 avec « Développement Desktop en C++ » et « Compilateur C++ Clang pour Windows ».
2. Copier les fichiers extraits du jeu (dont `default.xex`) dans `assets/` (ignoré par git).
3. Depuis une Developer PowerShell x64 :
   ```
   cmake --preset win-amd64
   cmake --build --preset win-amd64-release
   ```
4. Lancer : `out\build\win-amd64\Release\dirt2.exe --title.game_root=assets`
