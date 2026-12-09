# Publier une version

Procédure pour le mainteneur. La version publiée est le **kit du builder** : il ne contient aucun code du jeu.

## 1. Créer le kit

Dans un PowerShell normal, depuis `F:\dirt2recomp`, avec la chaîne portable installée
(`tools\standalone\setup.ps1`, une seule fois) :
```
git pull
powershell -ExecutionPolicy Bypass -File tools\kit\make-kit.ps1
```
Le nom du kit ne doit **pas** finir par `-modif` : sinon des changements locaux ne sont pas commités et la
version ne correspondrait à aucun état du dépôt.

## 2. Tester le kit

Décompresse le zip dans un dossier neuf, lance `DiRT2Recomp.exe`, fais tout le parcours (dossiers, ISO,
licence, construction) puis une course. Vérifie aussi que `dirt2.exe` se lance directement depuis le
dossier du jeu.

## 3. Publier sur GitHub

1. **Releases** → **Draft a new release**.
2. **Choose a tag** : le numéro de version, par exemple `v0.1.0`, puis **Create new tag** (sur `main`).
3. **Release title** : `v0.1.0 — <résumé>`.
4. Description : copie le fichier de notes de `docs/releases/` correspondant.
5. Glisse le zip du kit dans la zone des fichiers joints.
6. Tant que le projet est jeune, coche **Set as a pre-release**.
7. **Publish release**.

Numérotation : `v0.<fonctionnalité>.<correctif>` — par exemple `v0.1.1` pour un correctif, `v0.2.0` quand une
phase du cadrage est terminée.

## 4. Ajouter une version du jeu reconnue

Si un joueur a une autre version du disque (empreinte SHA-1 différente) et que la construction et le jeu
fonctionnent, ajoute-la à `kKnownVersions` dans `builder/src/core/game_check.h`.

## 5. Suivre les retours

- Onglet **Issues** : rapports de bug et retours de test (formulaires en français).
- Demander `construction\builder.log` (problème de construction) ou le dernier journal de `logs\`
  (problème en jeu), tous deux dans le dossier du jeu du joueur.
- Fermer un ticket en citant le commit qui le corrige, et indiquer la version qui contient la correction.
