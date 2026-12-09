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
recollage. Reste à lire l'échelle des vecteurs (constantes des shaders, réglage
`gpu.d3d12.trace_shader_constants`).
