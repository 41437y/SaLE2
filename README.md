# DiRT 2 Recomp

Recompilation statique **non officielle** de *Colin McRae: DiRT 2* (Xbox 360) pour PC Windows, basée sur le
[ReXGlue SDK](https://github.com/rexglue/rexglue-sdk). Le code du jeu est traduit en C++ natif : aucun émulateur.

> **Aucun fichier du jeu n'est fourni.** Le jeu est construit sur ton PC, à partir de ton propre disque Xbox 360
> (image ISO), pour ton usage personnel et sous ta responsabilité.
>
> Projet de fans, ni affilié ni approuvé par Codemasters ou Electronic Arts.

*English summary below.*

## Jouer

1. Télécharge le dernier `DiRT2Recomp-Builder-….zip` dans les [**Releases**](../../releases).
2. Décompresse-le dans un dossier simple, par exemple `C:\Jeux\DiRT2Recomp`.
3. Lance **`DiRT2Recomp.exe`** et laisse-toi guider : dossiers d'installation, ton ISO, licence Microsoft, construction
   (quelques minutes), puis **JOUER**.

Il faut Windows 10 ou 11 (64 bits), une carte graphique DirectX 12, l'ISO de ton disque DiRT 2 Xbox 360,
6 Go d'espace libre et une connexion Internet pour la première construction. Détails : [LISEZMOI](builder/LISEZMOI.txt).

## État — v0.2

| Fonctionne | |
|---|---|
| Course complète, carrière, sauvegardes | ✅ |
| 30 fps stables, rendu correct (éclairage, eau) | ✅ |
| Son | ✅ |
| Manettes Xbox (XInput), PlayStation, Switch et génériques (SDL) | ✅ |
| Lecture directe de l'ISO, sans extraction | ✅ |
| Menu en surimpression (F10 ou Back + Start) : affichage, upscaling, performances, langue | ✅ |
| Upscaling AMD FidelityFX FSR 1 et CAS (Direct3D 12) | ✅ |
| Langue du jeu au choix, ou celle de Windows | ✅ |

Configurations testées :

| Carte graphique | Manette | Résultat |
|---|---|---|
| NVIDIA GeForce RTX 3060 | Xbox 360 | OK |
| AMD Radeon RX 7800 XT | PlayStation 4 | OK |

Problèmes connus et limites de la v0.2 ([détails](docs/problemes-connus.md)) :
- pas de ralenti de fin de course (le flashback pendant la course fonctionne) — partition cache de la Xbox 360
  non fournie, correction reportée ;
- 30 fps et format 16:9 d'origine (bandes noires en ultrawide) ;
- pas encore de jeu en réseau.

Feuille de route ([cadrage complet](docs/cadrage.md)) : ultrawide, 60 fps, DLSS / FSR 3 / XeSS et
génération d'images, **jeu à deux en System Link**, mods.

Signaler un problème : onglet **Issues** → **New issue** (formulaire en français). Guide : [docs/testeurs.md](docs/testeurs.md).

## Développement

```
git clone --recursive https://github.com/41437y/dirt2recomp
```

```
builder/                  DiRT2Recomp.exe : builder + lanceur pour les joueurs (C++, Win32, D3D11, ImGui)
src/, CMakeLists.txt      le projet ReXGlue (réglages par défaut, hooks)
dirt2_manifest.toml       configuration de la recompilation
tools/standalone/         chaîne de compilation portable, sans Visual Studio (LLVM, CMake, Ninja, xwin)
tools/kit/make-kit.ps1    assemble le kit distribué (sans aucun code du jeu)
thirdparty/rexglue-sdk/   SDK ReXGlue (sous-module)
docs/                     cadrage, analyses, builder, procédure de publication
```

**Compiler le jeu** (les fichiers du jeu, dont `default.xex`, vont dans `assets/`, ignoré par git) :
- avec Visual Studio 2026 et Clang, depuis une Developer PowerShell : `cmake --preset win-amd64` puis
  `cmake --build --preset win-amd64-release` ;
- sans Visual Studio : `tools\standalone\setup.ps1` puis `tools\standalone\build.ps1` (voir [docs/builder.md](docs/builder.md)).

Lancer : `out\build\win-amd64\Release\dirt2.exe --title.game_root=assets`

**Créer le kit des joueurs** : `tools\kit\make-kit.ps1` → `dist\DiRT2Recomp-Builder-<date>-<commit>.zip`.
Procédure complète : [docs/publier-une-version.md](docs/publier-une-version.md).

Analyses : [phase 0](docs/phase0-analyse.md) (XEX, imports, System Link), [builder et licence Microsoft](docs/builder.md).

## English summary

Unofficial static recompilation of *Colin McRae: DiRT 2* (Xbox 360) for Windows PCs, built on the ReXGlue SDK.
**No game files are provided**: download the builder from the Releases page, point it to an ISO of **your own**
Xbox 360 disc, accept the Microsoft license for the build libraries it downloads, and the game is compiled on your
PC in a few minutes. Version 0.1 runs full races at a stable 30 fps with correct rendering, sound, saves and
Xbox / PlayStation controllers, an overlay menu (F10) and FSR 1 / CAS upscaling. Next: ultrawide, 60 fps, DLSS / FSR 3 / XeSS, two-player System Link.
Not affiliated with or endorsed by Codemasters or Electronic Arts.

## Licence

Code du projet : **GPLv3**, avec une permission supplémentaire pour la combinaison avec le code
recompilé du jeu — voir [COPYING.md](COPYING.md) et [LICENSE](LICENSE).
Composants tiers : [THIRD_PARTY.md](THIRD_PARTY.md).
