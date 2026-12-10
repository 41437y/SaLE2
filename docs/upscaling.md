# Upscaling (phase 4)

## 4a — Upscaling spatial : FSR 1 et CAS (fait, à tester)

Le SDK ReXGlue n'avait gardé de Xenia qu'un affichage bilinéaire. Notre fork
(`41437y/rexglue-sdk`, branche `upscaling-spatial`) rétablit la chaîne d'effets
de Xenia avec les shaders AMD FidelityFX :

| Valeur | Effet |
|---|---|
| `bilinear` | Comportement d'origine, simple étirement. |
| `cas` | Contrast Adaptive Sharpening : netteté, agrandit jusqu'à 2x puis étirement bilinéaire. |
| `fsr` | FidelityFX Super Resolution 1 : passes EASU de 2x chacune (4 max), puis netteté RCAS. |

Ces réglages s'appliquent tout de suite, aussi depuis le menu (F10, voir `docs/menu.md`).
Ces effets n'existent qu'avec le rendu **D3D12** (défaut sous Windows). En Vulkan
le jeu repasse en bilinéaire et l'écrit dans le journal.

### Réglages (`dirt2.toml`, dans le dossier du jeu)

```toml
[gpu.xenos]
present_effect = "fsr"                 # bilinear | cas | fsr
present_cas_sharpness = 0.0            # CAS : netteté supplémentaire, 0 à 1
present_fsr_max_passes = 4             # FSR : nombre maximal de passes EASU, 1 à 4
present_fsr_sharpness_reduction = 0.2  # FSR : 0 = le plus net, jusqu'à 2
```

FSR et CAS n'agissent que si la fenêtre est plus grande que l'image produite par
le jeu (par exemple rendu 720p affiché en 1440p ou en 3440x1440). À résolution
égale, `cas` ne fait qu'accentuer la netteté.

### À tester

- [ ] `fsr` et `cas` en 1080p, 1440p et ultrawide (RTX 3060 et RX 7800 XT)
- [ ] coût en images par seconde par rapport à `bilinear`
- [ ] pas d'artefacts sur le HUD et les menus (l'effet s'applique à toute l'image)

## 4b — Upscaling temporel : DLSS, FSR 3.1, XeSS, génération d'images (en cours)

Demande des vecteurs de mouvement, la profondeur, le jitter de caméra et un HUD
séparé.

### Structure d'une image de DiRT 2 (capture RenderDoc, course, 1x, 2026-12-09)

Capture `a-frame3654.rdc` (une image complète, jeu limité à 30 images/s), analysée avec
`tools/renderdoc/analyse_frame.py` :

1. Ombres (1024x1024, profondeur seule) et reflets (256x256, 128x128).
2. **Scène 3D 1280x720, MSAA 4x, en deux bandes** (1280x464 puis 1280x208, cible
   `RT @ 0t, <32t>, 4xMSAA, k_8_8_8_8`, profondeur `kD24FS8` à 1024t) : tuilage prédictif
   de la Xbox 360 ; chaque bande est résolue en texture par des dispatch + copies.
3. Chaîne HDR / bloom / luminance en 16F (320x180 … 1x1).
4. **Composition finale 1280x720** (cible `RT @ 0t, <16t>, 1xMSAA, k_8_8_8_8`) :
   - **EID 7044 `DrawIndexedInstanced(28800, 1)`** : grille plein écran qui applique les
     effets de fin d'image (dont le flou de mouvement). **Image complète, sans HUD.**
   - **EID 7055 et suivants** : éléments du HUD (`DrawInstanced(6, 1)` précédés de
     `CopyBufferRegion`), jusqu'à EID 7360, avec une copie de l'image en 7155-7169.
5. Copie finale et Present (2560x1440).

**Point d'insertion de DLSS : juste après la grille plein écran (EID 7044), avant le
premier élément du HUD.** Limite : le flou de mouvement est déjà appliqué à ce stade.

### Entrées du DLSS (trace mémoire du SDK, course, 2026-12-09)

La trace `gpu.d3d12.trace_memory_in_frames` (journal, lignes `Trace:`) donne l'ordre réel d'une
image, pré-passe comprise, que la capture RenderDoc n'avait pas :

1. **Pré-passe 1280x720 sans MSAA** (environ 250 dessins, profondeur EDRAM 736t) : la couleur est
   recopiée à `0x1ACEE000`, c'est la texture des **vecteurs de mouvement** (8 bits par axe, zéro
   à 0,5, objets mobiles compris) ; la **profondeur** est recopiée à `0x1A5BE000` (format 24_8).
2. Ombres projetées à l'écran (lit la profondeur et l'ombre 1024x1024) → `0x1A215000`.
3. Scène 4xMSAA en bandes → `0x1A956000` (image complète, contiguë).
4. Bloom, luminance.
5. **Composition** (grille de 28800 indices) : lit la scène, les vecteurs, la profondeur, le flou
   320x180, le bloom et la luminance. Le DLSS se branche juste après.

La profondeur et les vecteurs existent donc en pleine image, sans bandes ni MSAA : pas de
recollage.

#### Codage des vecteurs de mouvement (shaders 902A2C3CB2AE4E22 et 909B2916CB51AB03)

Le vertex shader de la pré-passe projette chaque sommet avec la vue-projection de l'image en
cours (c133-c136) et celle de l'image précédente (c137-c140), sans le jitter du SDK. Le pixel
shader écrit :

- **R = 0,5 + 0,5 × dy**, **G = 0,5 + 0,5 × dx** (axes inversés : R porte le vertical) ;
- avec **d = (position actuelle − position précédente) en pixels / 20**, y vers le bas
  (constantes : 1280 × 0,025 = 32 et 720 × −0,025 = −18 appliqués au delta en NDC) ;
- la longueur de d est plafonnée à 1, donc **20 pixels au plus** par image, et le pas de 8 bits
  vaut 40 / 255 ≈ 0,16 pixel.

Pour le DLSS (vecteur de l'actuel vers le précédent, en pixels) :
`mv.x = −(G − 0,5) × 40 × échelle`, `mv.y = −(R − 0,5) × 40 × échelle`, où échelle est la
résolution de rendu du SDK (1 en 1x). Une petite passe de conversion vers R16G16_FLOAT s'impose
(inversion des axes). Limites : la précision de 0,16 pixel et le plafond de 20 pixels. Si le DLSS
traîne en mouvement rapide, calculer le mouvement de caméra en flottant à partir de la profondeur
et des deux matrices, et ne garder les vecteurs du jeu que pour les objets mobiles.

### Activer DLSS (DLAA, cartes NVIDIA RTX) — fonctionne (2026-12-09)

1. Une fois : `powershell -ExecutionPolicy Bypass -File tools\dlss\get-dlss.ps1`. Le script
   affiche la licence de NVIDIA, demande ton accord, puis télécharge le SDK dans
   `thirdparty\dlss-sdk` (jamais versionné).
2. Recompiler (`tools\standalone\build.ps1`) : le journal de configuration affiche
   « ReXGlue: NVIDIA DLSS support », et `nvngx_dlss.dll` est copiée à côté de `dirt2.exe`.
3. Dans `dirt2.toml`, section `[gpu.d3d12]` : `dlss = 'dlaa'`. Le jitter s'active tout seul.

Le journal dit `DLSS: available`, `DLSS: DLAA at 1280x720`, puis toutes les 300 images
`DLSS: 300 evaluations over 300 guest swaps, 0 with the history reset`.

#### Réglages propres à DiRT 2 (posés par `src/main.cpp`) et pourquoi

| Réglage | Valeur | Raison |
| --- | --- | --- |
| `dlss_after_pixel_shader` | `A8658349E7515F4A` | composition finale, avant le HUD |
| `dlss_motion_fetch`, `dlss_depth_fetch` | 1, 2 | textures de la pré-passe lues par la composition |
| `dlss_motion_swap_xy`, `dlss_motion_scale_x/y` | vrai, −40 | R = vertical, 1/255 = 40/255 pixel, actuel moins précédent |
| `dlss_motion_bias` | 0,50196 | « immobile » est 0,5, stocké 128/255 par la texture 8 bits ; avec 0,5 tout l'écran glissait de 0,08 pixel par image (flou) |
| `dlss_jitter_scale_x/y` | −1 | mesuré sur captures avec `temporal_jitter_fixed_x/y` : le SDK décale l'image de +x à droite et +y vers le bas, DLSS attend l'opposé |
| `temporal_jitter_msaa_only` | vrai | la pré-passe (1x) reste en place : les ombres, calculées depuis sa profondeur, clignotaient |
| `temporal_jitter_exclude_shaders` | `18753C34E1722B93` | masque d'ombre plein écran (redondant avec la ligne précédente, gardé par sécurité) |

Le SDK ne décale jamais les dessins en coordonnées écran (`clip_disable`) : les points des tests
d'occultation des lueurs et reflets de lumière, qui clignotaient sinon.

### DLSS Super Resolution (`dlss = 'upscale'`) — fonctionne en course (2026-12-10)

Le jeu rend à la résolution de rendu (onglet Affichage du menu F10), DLSS agrandit la scène jusqu'à
la taille de l'image du jeu à l'écran (au plus 3x par axe), et l'interface du jeu reste à la
résolution de rendu.

Fonctionnement (SDK `227e249`) :
1. Après la composition (`A8658349E7515F4A`), le SDK copie la scène, la donne à DLSS, et laisse la
   cible de rendu au jeu, qui dessine son HUD dessus comme d'habitude.
   L'image DLSS, ramenée à la résolution de rendu, est recopiée dans la cible de rendu : le HUD
   et les effets se dessinent sur une image stable (sinon, tout ce qui venait du tampon d'affichage
   tremblait du jitter, jusqu'à un pixel de rendu).
2. À la présentation, une passe compare le tampon d'affichage avec la copie de la scène. Pixel
   identique (à `dlss_hud_threshold` près) : scène, pris dans l'image DLSS. Pixel différent : HUD
   ou effet ajouté après la composition, pris dans le tampon d'affichage agrandi en bilinéaire.
3. Un écran sans composition (menus, chargements) ou un effet plein écran (fondu, pause) donne donc
   simplement l'image habituelle, agrandie par le présentateur.

Mesuré en course (1x → 1440p) : 0,1 à 3 % de l'image gardés du jeu (le HUD), rouge et bleu dans
le même ordre. L'écran de chargement (magazine) passe aussi par la composition mais n'a pas de
dessin décalé par le jitter (sans MSAA, semble-t-il) : DLSS reçoit alors un jitter nul, sinon il
faisait trembler l'image.

Magazine qui tremblait encore : il tremblait du jitter, et ne tremblait plus avec les vecteurs de
mouvement coupés (`dlss_motion_scale_x/y = 0`, vidéo mesurée image par image). Hypothèse : des
pixels où le jeu n'écrit pas de mouvement gardent la valeur d'effacement (0), lue comme le
mouvement maximal (20 pixels) ; DLSS y jetait son historique. Depuis le SDK `14ebb97`, une
composante à 0 ou 1 compte comme immobile (`dlss_motion_reject_extremes`).

Vidage (bouton de trace du menu F10, `dlss_dump_motion.bin`) : sur le magazine, 85 % des pixels
avaient un pas de 8 bits d'écart avec « immobile » sur les deux axes (0,157 pixel). Immobile vaut
0,5, à mi-chemin entre les codes 127 et 128, et l'arrondi tombe sur l'un ou l'autre d'une image et
d'un pixel à l'autre : DLSS voyait la scène sauter d'un sixième de pixel au hasard. Les deux codes
valent maintenant « immobile » (`dlss_motion_dead_zone`).

Le jitter s'arrête quand DLSS n'a pas reçu la scène depuis 8 présentations (menus,
chargements), où rien ne le corrigeait.

Le mode de qualité DLSS suit le rapport : < 1,6 Qualité, < 1,85 Équilibré, < 2,6 Performance,
sinon Ultra Performance ; le jitter passe de 16 à jusqu'à 72 phases (8 par pixel de sortie).
Sous 1,05 (écran pas plus grand que le rendu), c'est du DLAA.

Exemples : écran 1440p et rendu 1x (720p) → x2 Performance ; écran 4K et rendu 2x (1440p) → x1,5
Qualité ; écran 1080p et rendu 1x → x1,5 Qualité.

Journal attendu : `DLSS: upscaling 1280x720 to 2560x1440 (Performance mode)`, puis toutes les
600 présentations `DLSS: N% of the image kept from the title (HUD or effects), red and blue as is,
scene matching ...`. En course, N doit être petit (le HUD) ; s'il est proche de 100 %, le tampon
d'affichage ne ressemble pas à la scène et rien n'est agrandi par DLSS : envoyer le journal.

Réglages : `dlss_output_scale` (0 = taille à l'écran, sinon facteur fixe 1 à 3, pratique en
fenêtre), `dlss_hud_threshold` (0,012).

Biais de mip (SDK `af5fd62`) : les dessins de la scène (ceux qui reçoivent le jitter) échantillonnent leurs
textures avec un biais de log2(rendu / sortie), −1 à 2x, comme le demande NVIDIA ; réglable en
plus avec `dlss_texture_lod_bias` (menu F10 : « Finesse des textures », 0 conseillé).

Non prévu : HUD à la résolution de l'écran (pas un besoin pour ce jeu).

#### Outils de mise au point

- `gpu.d3d12.temporal_jitter_fixed_x` / `_y` (pixels, non enregistrés) : décalage fixe, pour
  mesurer sur deux captures d'écran où l'image bouge vraiment.
- `gpu.d3d12.trace_memory_in_frames` : la trace journalise aussi le jitter de chaque dessin.
- Vidéo image par image : `frame_limit = 60.0` et OBS à 60 images par seconde (NVENC, CQP 16).

## Génération d'images AMD FSR — première version, à tester (2026-12-10)

SDK `516212e`. Réglage `gpu.d3d12.frame_generation = 'fsr'` (menu F10, onglet *Performances*),
appliqué au lancement suivant ; il faut les DLL signées d'AMD à côté de `dirt2.exe`
(`tools\fidelityfx\get-fidelityfx.ps1`, puis recompiler).

- La chaîne de présentation est créée par AMD (`ffxCreateContextDescFrameGenerationSwapChainForHwndDX12`)
  quand l'option est active ; sinon rien ne change.
- Chaque image du jeu, après la composition (`A8658349E7515F4A`), le SDK donne à AMD la profondeur
  (fetch 2), les vecteurs de mouvement convertis comme pour DLSS (aussi sans DLSS) et la caméra.
- Caméra : la vue-projection c133-c136 du vertex shader `902A2C3CB2AE4E22` (pré-passe des vecteurs).
  Mesuré sur la trace du magazine : plan proche 0,02, plan lointain ≈ 9 600, champ vertical 41,9°,
  rapport 16:9 retrouvé (les longueurs des colonnes x et y donnent 1,469 et 2,611).
- Avant chaque présentation, la génération est activée si l'image a été préparée, sur le rectangle
  de l'image du jeu (sans les bandes noires).

Journal : `FSR frame generation: available`, `swap chain created`, `context for …`, puis toutes les
600 présentations `N of the last 600 presents with a generated frame, M of them with the image
without the HUD`.

Premier essai (RTX 3060, 2026-12-10) : la course est bonne, mais des traînées sur les menus en 3D,
le magazine et le compteur d'images : l'interface (menus du jeu, HUD, compteur, menu F10) était
interpolée avec le mouvement de la scène.

### Image sans HUD (2026-12-10, à tester)

AMD sépare l'interface de la scène si on lui donne, à chaque présentation, la même image **sans
l'interface** (`HUDLessColor`) : ce qui diffère entre les deux est l'interface, posée telle quelle
sur l'image générée.

- Au déclencheur (`A8658349E7515F4A`), sans DLSS, la cible de rendu (scène composée, avant le HUD)
  est copiée ; avec DLSS SR, l'image DLSS sert.
- À la présentation du jeu, la passe de composition du DLSS écrit aussi cette image sans HUD, avec le
  même ordre rouge/bleu que l'image affichée ; le gamma est appliqué une seconde fois dessus.
- Le présentateur la peint comme l'image affichée (mêmes effets, bilinéaire / CAS / FSR 1, mêmes
  bandes noires) dans une texture de la taille de l'écran, une par tampon de la chaîne. Le compteur
  et le menu F10, dessinés seulement sur l'image affichée, comptent donc comme interface.

Compteur d'images : avec la génération, il affiche les images vraiment affichées (images du jeu +
images générées, d'après `gpu.d3d12.frame_generation_generated_percent`) et, en dessous, les images
du jeu.

Pas encore : la file de calcul asynchrone, l'activation sans relancer, le menu F10 ouvert (il peut
perturber le rythme), et les écrans où le déclencheur n'est pas dessiné (pas d'image sans HUD).

### Course : composition sans profondeur, vecteurs plafonnés (2026-12-10)

- En course, la composition est une variante (`0A8C8EB54656A139`) qui ne lit pas la profondeur : ni
  DLSS ni la génération d'images ne tournaient en course. Les deux variantes déclenchent maintenant,
  la profondeur étant copiée au masque d'ombre plein écran (`18753C34E1722B93`, fetch 0).
- Caméra en course : vue-projection en c8 (`C819EAF35E58EC27`) ou c4 (`C82DDC1DEB79EF29`), celle de
  l'image précédente en c64. La profondeur vaut 1 − profondeur de découpe (1 près, 0 loin) :
  reprojetée avec ces matrices, elle retrouve les vecteurs du jeu à 0,2 pixel près (médiane).
- Capture en roulant : 43 % de l'image a des vecteurs au plafond de 20 pixels, alors que le vrai
  mouvement va jusqu'à 130 pixels (médiane 46). D'où les traînées autour des voitures. Au plafond,
  le mouvement de la caméra calculé depuis la profondeur remplace le vecteur du jeu
  (`dlss_motion_saturated = 0.48`) ; les voitures, rarement au plafond, gardent le leur.
