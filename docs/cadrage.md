# Cadrage du projet

## Objectif principal

Jouer à deux à DiRT 2 dans les meilleures conditions possibles.

Version de référence : **PAL (Colin McRae: DiRT 2)**, à confirmer par l'en-tête du XEX. Les deux joueurs doivent avoir exactement la même version (édition + Title Update).

## Cibles

### Jeu à deux
- Jeu en ligne à deux : LAN virtuel (System Link tunnelé, ex. Tailscale) ou serveur (réimplémentation des sessions Xbox Live). Choix selon l'analyse du XEX.
- Vérification de version entre les joueurs.

### Contrôles
- Toutes les manettes PC courantes (Xbox, PS4, PS5, Switch Pro…) via SDL3, présentées au jeu comme une manette XInput.
- Réassignation des commandes clavier et manette.
- (Suggestion) Volants et retour de force.
- (Option) Icônes de boutons PlayStation.

### Image et performances
- 1080p à 60 fps sur une config standard (30 fps stables d'abord, puis déblocage du 60 fps).
- Ultrawide : caméra/FOV corrigés, HUD recalé sur les bords, menus en bandes noires.
- Rendu **D3D12** (requis par les upscalers, la génération d'images et MFG Unlocker).
- Upscalers DLSS, FSR, XeSS. Prérequis : vecteurs de mouvement, jitter de caméra, HUD rendu séparément.
- Génération d'images DLSS FG, FSR FG, XeSS FG (base de 50–60 fps recommandée).
- Compatibilité MFG Unlocker : DLSS + DLSS FG natifs en D3D12 (Streamline), l'outil n'est pas embarqué.

### Menu en surimpression
Réglable en jeu sans redémarrer : résolution, format, limite de framerate, VSync, upscaler et qualité, génération d'images et multiplicateur, commandes, mods, connexion réseau.

### Mods
- Mods de fichiers : dossier `mods/` qui remplace les fichiers du jeu sans toucher à l'ISO.
- Mods de code : patchs activables depuis le menu.

### Distribution
- Installeur : prend l'ISO du joueur, vérifie la version, extrait les fichiers, installe le jeu.

## Phases

| Phase | Objectif | Critère de fin |
|---|---|---|
| 0 | Analyse du XEX | Région/version, fonctions, imports et mode réseau identifiés |
| 1 | Démarrage, rendu D3D12 | Le jeu arrive au menu principal |
| 2 | Jouable en solo | Course complète en 1080p à 30 fps, son, manettes SDL3 |
| 3 | Confort | Menu en surimpression, réassignation, ultrawide, 60 fps |
| 4 | Upscaling et génération d'images | Vecteurs de mouvement, HUD séparé, DLSS/FSR/XeSS + FG |
| 5 | Multijoueur | Une course à deux en ligne |
| 6 | Mods | Mods de fichiers, puis de code |
| 7 | Distribution | Installeur pour un autre joueur |

## Règles du dépôt

- Ne jamais versionner : ISO, XEX, Title Update, fichiers extraits, code généré à partir du XEX.
- Dépôt privé tant que son contenu n'a pas été vérifié.
- Créditer la recomp Daytona USA et le SDK ReXGlue pour tout code repris (vérifier leurs licences).
