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

### Activer DLSS (DLAA, cartes NVIDIA RTX)

1. Une fois : `powershell -ExecutionPolicy Bypass -File tools\dlss\get-dlss.ps1`. Le script
   affiche la licence de NVIDIA, demande ton accord, puis télécharge le SDK dans
   `thirdparty\dlss-sdk` (jamais versionné).
2. Recompiler (`tools\standalone\build.ps1`) : le journal de configuration affiche
   « ReXGlue: NVIDIA DLSS support », et `nvngx_dlss.dll` est copiée à côté de `dirt2.exe`.
3. Dans `dirt2.toml`, section `[gpu.d3d12]` : `dlss = 'dlaa'`. Le jitter s'active tout seul.

Le journal dit `DLSS: available` puis `DLSS: DLAA at 1280x720` en course. Réglages de mise au
point, dans `[gpu.d3d12]` :

| Réglage | Effet |
| --- | --- |
| `dlss_jitter_negate = true` | Passe le jitter dans l'autre sens : à essayer si l'image tremble ou floute à l'arrêt |
| `dlss_depth_inverted = true` | Profondeur inversée (1 près, 0 loin) : à essayer si les voitures laissent des traînées |
| `dlss_motion_scale_x` / `_y` | Échelle et sens des vecteurs (−40 par défaut, voir plus haut) |

Les valeurs propres à DiRT 2 (shader de la composition, fetchs, codage des vecteurs) sont posées
par `src/main.cpp`.
