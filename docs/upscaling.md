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

## 4b — Upscaling temporel : DLSS, FSR 3.1, XeSS, génération d'images (à faire)

Demande des vecteurs de mouvement, la profondeur, le jitter de caméra et un HUD
séparé : capture RenderDoc puis étude du rendu de DiRT 2 avant de commencer.
