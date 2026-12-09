# Builder — compilation chez le joueur

Objectif : comme Longshot, ne distribuer aucun code dérivé du jeu. Le joueur compile le jeu sur son
PC à partir de son propre ISO, avec une chaîne d'outils portable, sans Visual Studio.

## Étape 1 — preuve de compilation sans Visual Studio

Chaîne portable, versions figées :

| Outil | Version | Rôle | Origine |
|---|---|---|---|
| LLVM (clang, lld-link, llvm-rc, llvm-ar) | 22.1.8 | Compilateur, éditeur de liens, ressources | GitHub llvm/llvm-project (Apache 2.0) |
| CMake | 4.5.1 | Configuration | GitHub Kitware/CMake |
| Ninja | 1.13.2 | Exécution de la compilation | GitHub ninja-build/ninja |
| xwin | 0.10.0 | Récupère le CRT MSVC et le SDK Windows | GitHub Jake-Shadle/xwin |
| CRT MSVC + SDK Windows | VS 2026 (manifeste 18), repli VS 2022 | En-têtes et bibliothèques | Serveurs Microsoft, **licence acceptée par l'utilisateur** |

Dans un **PowerShell normal** (pas la Developer PowerShell), depuis `F:\dirt2recomp` :
```
powershell -ExecutionPolicy Bypass -File tools\standalone\setup.ps1
powershell -ExecutionPolicy Bypass -File tools\standalone\build.ps1
```

- `setup.ps1` installe tout dans `F:\dirt2-toolchain`. xwin affiche la licence de Microsoft et
  attend « yes ».
- `env.ps1` (chargé par `build.ps1`) retire toutes les variables de Visual Studio et réduit le PATH
  aux outils portables, plus Git et Python.
- Le preset `win-amd64-standalone` passe `-Xmicrosoft-windows-sys-root` à clang : les en-têtes et
  bibliothèques viennent du dossier xwin, même si Visual Studio est installé sur la machine.
- `build.ps1` compile dans `out\build\win-amd64-standalone`, chronomètre, puis vérifie qu'aucun
  chemin Visual Studio ni SDK Windows installé n'apparaît dans `CMakeCache.txt` et les fichiers Ninja.

Critère de réussite : `dirt2.exe` compilé ainsi lance une course comme la version Visual Studio.

**Résultat (2026-12-09) : réussi.**
- Installation de la chaîne : 20 min, 5,6 Go (dont LLVM complet, à réduire pour les joueurs) ;
  CRT MSVC 14.52 (manifeste VS 2026), SDK Windows 10.0.28000.
- Compilation complète (SDK + jeu) : 6 min 13 s, configuration comprise.
- Outils utilisés : `clang`, `clang++`, `lld-link`, `llvm-ar`, `llvm-rc` de `F:\dirt2-toolchain` ;
  aucun chemin Visual Studio ni SDK Windows installé dans la configuration.
- `dirt2.exe` : 63,5 Mo (66,5 Mo avec Visual Studio). Course complète identique : rendu, eau,
  éclairage, 30 fps, manette.

## Étape 2 — le builder joueur (`DiRT2Recomp.exe`)

Application Windows en C++ (Win32 + Direct3D 11 + Dear ImGui), CRT statique : un seul exécutable,
qui sert aussi de lanceur une fois le jeu construit. Sources : `builder/`.

### Contenu du kit (`tools/kit/make-kit.ps1`)

```
DiRT2Recomp.exe            builder + lanceur
LISEZMOI.txt, licences/
kit/VERSION.txt            commit du projet
kit/project/               CMakeLists, manifeste, src/, resources/  (aucun fichier du jeu)
kit/sdk/                   SDK ReXGlue installé (DLL, rexglue.exe, en-têtes, paquet CMake)
kit/redist/                runtime Visual C++ (déploiement local)
kit/tools/llvm/            clang, clang++, lld-link, llvm-rc, llvm-ar + lib/clang (en-têtes)
kit/tools/cmake/, ninja/, xwin/
```
Le kit n'est jamais modifié. Chez le joueur, deux dossiers qu'il choisit au premier lancement, proposés
par défaut à `C:\Program Files\DiRT2PC` (jeu) et `%LOCALAPPDATA%\DiRT2PC` (cache). Si un dossier n'est pas
accessible en écriture (Program Files), DiRT2Recomp.exe se relance une fois en administrateur
(`--prepare-dir`, demande UAC) pour le créer et accorder au groupe Utilisateurs le droit de modification
(`icacls *S-1-5-32-545:(OI)(CI)M`) ; ensuite, construction, sauvegardes et configuration du jeu fonctionnent
sans droits administrateur.

```
<dossier du jeu>\                       dirt2.exe, DLL, logs\ (user\ : sauvegardes jusqu'à la 0.2.2)
<dossier du jeu>\construction\msvc       CRT + SDK Windows (xwin)
<dossier du jeu>\construction\project    copie du projet, assets\default.xex (extrait de l'ISO), generated\
<dossier du jeu>\construction\objets     objets de compilation (effaçables après coup, option)
<dossier du jeu>\construction\builder.log
<dossier du cache>\                     fichiers temporaires du jeu en marche (--app.cache_root : shaders ;
                                         plus tard la partition cache: des ralentis)
%USERPROFILE%\Saved Games\DiRT2 Recomp  sauvegardes (--app.user_root), indépendantes du kit et du dossier
                                         du jeu ; celles de <dossier du jeu>\user y sont recopiées une fois
%APPDATA%\DiRT2 Recomp\DiRT2Recomp.cfg  ISO, dossiers, option de nettoyage, version construite ; repris de
                                         l'ancien DiRT2Recomp.cfg à côté de l'exe s'il existe
```

### Déroulement

0. **Dossiers** (premier lancement, puis bouton « Dossiers… ») : dossier du jeu et du cache, espace
   libre affiché, avertissement si le chemin contient des accents.
1. **ISO** : lecture GDFX (ISO complète XGD1/2/3 ou réduite), extraction de `default.xex` en mémoire,
   contrôle du Title ID `434D0819` et de l'empreinte SHA-1 (versions connues dans
   `builder/src/core/game_check.h`). Version inconnue : avertissement, le joueur peut continuer.
2. **Licence Microsoft** : lien vers la licence, case à cocher ; xwin n'est lancé qu'ensuite.
3. **Bibliothèques Microsoft** : `xwin --accept-license --temp splat` (manifeste 18, repli 17),
   une seule fois.
4. **Configuration** : CMake + Ninja avec la chaîne du kit, `-Xmicrosoft-windows-sys-root` vers
   `data/msvc`, `CMAKE_PREFIX_PATH` vers `kit/sdk`. Environnement purgé de Visual Studio.
5. **Compilation** : recompilation du XEX par `rexglue` puis compilation ; progression lue dans la
   sortie de Ninja (`[n/total]`). Annulation : tous les processus sont dans un job Windows.
6. **Installation** : exe, DLL, `gamecontrollerdb.txt` et runtime Visual C++ copiés à la racine du
   dossier du jeu ; option : effacement des objets de compilation (les bibliothèques Microsoft restent).
7. **Jouer** : `<jeu>\dirt2.exe --title.game_root=<ISO> --app.cache_root=<cache>`.

### Créer le kit (mainteneur)

```
powershell -ExecutionPolicy Bypass -File tools\kit\make-kit.ps1
```
Compile le SDK et l'installe, compile `DiRT2Recomp.exe`, assemble et compresse
`dist\DiRT2Recomp-Builder-<date>-<commit>.zip`. Le kit ne contient aucun code du jeu.

### Tests

- `builder/tests/core_test.cpp` + `make_test_iso.py` : lecture GDFX (disposition XGD2 et ISO réduite),
  SHA-1, identification du jeu, refus d'un fichier quelconque.
- L'exécutable Windows se compile avec MinGW (vérification) ; l'interface n'a pas pu être lancée
  hors de Windows.

### Résultat (2026-12-09)

Kit de développement, sur le PC de développement : parcours complet réussi (dossiers, ISO
reconnu, licence, téléchargement Microsoft, construction en **3 min 01 s**, JOUER). `dirt2.exe` se lance aussi
directement depuis le dossier du jeu grâce à `dirt2.toml`.

## Licence Microsoft (tâche 4, 2026-12-09)

Les bibliothèques récupérées par xwin relèvent de la licence des Visual Studio Build Tools :
- usage avec une licence Visual Studio ; Visual Studio Community est gratuit pour un particulier et
  pour développer des applications sous licence open source approuvée par l'OSI ;
- depuis août 2022, usage sans licence Visual Studio pour compiler des composants C++ publiés sous
  licence open source approuvée par l'OSI.

Points examinés et décisions :
1. **Le joueur compile aussi le code recompilé du jeu**, qui n'est pas open source. Décision : c'est le
   joueur qui construit sa propre copie, à partir de son disque, pour son usage personnel, sous sa
   responsabilité. L'application le lui dit explicitement sur la page de la licence (case à cocher)
   et le LISEZMOI le rappelle.
2. **xwin récupère les fichiers sans l'installeur officiel de Microsoft**, ce que Microsoft n'a pas validé
   explicitement. Alternatives étudiées : piloter l'installeur officiel des Build Tools (3 à 5 Go, droits
   administrateur) ou une chaîne 100 % libre (llvm-mingw, non prise en charge par le SDK). Décision : on
   garde xwin (outil très répandu, construction en 3 min) ; risque assumé par le projet. Option de repli
   si nécessaire : installeur officiel des Build Tools.

Le joueur voit le lien vers la licence de Microsoft et doit l'accepter avant tout téléchargement ; xwin
n'est lancé qu'ensuite.

Test chez un autre joueur (AMD Radeon RX 7800 XT, manette PS4) : réussi.

## Version publique

`v0.1.0` publiée le 2026-12-09 (pré-version) : kit `DiRT2Recomp-Builder-20261209-933f89f.zip`,
SHA-256 `fda79fb9cf44c66f2780124069ac7578372df546ba7aa0a27d1303cea58c466e`.
