# Résolutions et formats d'image à prendre en charge

Le jeu d'origine rend en **1280×720 (16:9)**. Toutes les résolutions ci-dessous doivent s'afficher sans
déformation, avec un champ de vision et une interface adaptés.

## Liste de référence

| Format | Rapport | Résolutions | Exemples d'écrans |
|---|---|---|---|
| **16:9** | 1,78 | 1280×720, 1366×768, 1600×900, **1920×1080**, **2560×1440**, 3200×1800, **3840×2160**, 5120×2880, 7680×4320 | Écrans et TV standards |
| **16:10** | 1,60 | 1280×800, 1440×900, 1680×1050, **1920×1200**, **2560×1600**, 2880×1800, 3840×2400 | Portables, Steam Deck (1280×800), écrans bureautiques |
| **3:2** | 1,50 | 2256×1504, 2880×1920, 3000×2000 | Portables Surface, Framework |
| **4:3 / 5:4** | 1,33 / 1,25 | 1024×768, 1280×1024, 1600×1200 | Anciens écrans |
| **21:9** (≈ 64:27 et 43:18) | 2,37 – 2,39 | **2560×1080**, **3440×1440**, 5120×2160 | Ultrawide courants |
| **24:10** | 2,40 | 3840×1600 | Ultrawide 38" |
| **32:9** | 3,56 | **3840×1080**, **5120×1440**, 7680×2160 | Super-ultrawide (Odyssey G9, etc.) |
| **48:9** (triple écran) | 5,33 | **5760×1080**, 7680×1440 | Simulation de course à trois écrans 16:9 |

En gras : les résolutions prioritaires pour les tests.

La liste sert aux **préréglages et aux tests** : le menu proposera toutes les résolutions annoncées par
l'écran du joueur, plus une résolution personnalisée.

## Règles d'adaptation

| Cas | Champ de vision | Interface (HUD) | Menus, cinématiques |
|---|---|---|---|
| Plus large que 16:9 (21:9, 32:9, 48:9) | **Hor+** : hauteur de vue conservée, on voit plus sur les côtés | Éléments ancrés aux bords réels de l'écran (chrono à gauche, carte à droite…), option « HUD centré 16:9 » pour 32:9 et 48:9 | Bandes noires sur les côtés (pillarbox) |
| 16:9 | D'origine | D'origine | D'origine |
| Plus étroit que 16:9 (16:10, 3:2, 4:3, 5:4) | **Vert+** : largeur de vue conservée, on voit plus en haut et en bas | Ancré aux bords réels | Bandes noires en haut et en bas (letterbox) |

Option à prévoir : réglage du champ de vision par le joueur, surtout utile en triple écran (correction de
l'angle des écrans latéraux à plus long terme).

## Conséquences techniques

- **Définition de rendu** : le SDK multiplie la définition interne par un facteur **entier** (1 à 8 par
  axe : 2× = 2560×1440, 3× = 3840×2160). Une cible non multiple de 1280×720 (1920×1080 = 1,5×) se
  traite en rendant plus haut puis en réduisant, ou par l'upscaling (phase 4).
- **Formats autres que 16:9** : changer le format impose de modifier dans le code du jeu la taille des
  cibles de rendu et la projection de la caméra, pas seulement le facteur d'échelle.
- **Interface** : le HUD du jeu est placé pour 1280×720 ; il faudra repérer ses fonctions de placement pour
  l'ancrer aux bords.
- **Upscalers (phase 4)** : DLSS, FSR et XeSS acceptent des sorties de taille quelconque, ce qui résout
  aussi les résolutions non multiples.
