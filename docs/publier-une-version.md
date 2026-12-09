# Publier une version de test

Procédure pour le mainteneur.

## 1. Compiler et créer le paquet

Dans la Developer PowerShell, depuis `F:\dirt2recomp` :
```
git pull
cmake --build --preset win-amd64-release
powershell -ExecutionPolicy Bypass -File installer\package.ps1
```
Le nom du paquet doit **ne pas** finir par `-modif` : sinon, des changements locaux n'ont pas été
commités, et la version publiée ne correspondrait à aucun état du dépôt.

## 2. Tester le paquet

Décompresse le `.zip` dans un dossier neuf, lance « Lancer DiRT 2.bat », fais une course.

## 3. Publier sur GitHub

1. Sur la page du dépôt : **Releases** → **Draft a new release**.
2. **Choose a tag** : tape un nouveau numéro, par exemple `v0.1.0`, puis **Create new tag**.
3. **Release title** : `v0.1.0 — <résumé>`.
4. Dans la description : ce qui a changé, ce qu'il faut tester, les problèmes connus.
5. Glisse le `.zip` dans la zone des fichiers joints.
6. Coche **Set as a pre-release** tant que le projet est en test.
7. **Publish release**.

Numérotation : `v0.<fonctionnalité>.<correctif>` — par exemple `v0.1.1` pour un correctif,
`v0.2.0` quand une phase du cadrage est terminée.

## 4. Inviter des testeurs

### Dépôt personnel (situation actuelle)

**Settings** → **Collaborators** → **Add people**.

Attention : sur un dépôt privé appartenant à un compte personnel, GitHub ne propose pas d'accès en
lecture seule. Un testeur invité a les droits d'écriture : il peut pousser du code, modifier ou
supprimer des versions publiées. À réserver aux personnes de confiance.

### Organisation (recommandé quand il y aura plusieurs testeurs)

Une organisation GitHub gratuite permet de donner un rôle **Read** (lecture seule) : le testeur voit
le code et les versions, ouvre des tickets, mais ne peut rien modifier.

1. Ton avatar → **Your organizations** → **New organization** → offre gratuite.
2. Dans le dépôt : **Settings** → **General** → tout en bas, **Transfer** vers l'organisation.
   GitHub redirige automatiquement les anciennes adresses du dépôt.
3. Dans l'organisation : **Teams** → créer l'équipe « testeurs » avec le rôle **Read** sur le
   dépôt, puis y inviter les testeurs.

## 5. Suivre les retours

- Onglet **Issues** : rapports de bug et retours de test (formulaires en français).
- Pour chaque bug, demander le journal si le testeur ne l'a pas joint.
- Fermer un ticket en citant le commit qui le corrige, et indiquer la version qui contient la correction.
