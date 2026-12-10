# Menu en surimpression

Ouverture et fermeture : **F10** au clavier, ou **Back + Start** ensemble sur n'importe quelle
manette. **B** ou **Échap** ferment aussi le menu. Pendant qu'il est ouvert, le jeu ne reçoit
plus les manettes.

Navigation à la manette : croix ou stick gauche pour se déplacer, **A** pour valider,
**LB / RB** pour changer d'onglet.

| Onglet | Réglages | Prise d'effet |
|---|---|---|
| Affichage | Plein écran / exclusif / fenêtré, taille de fenêtre, résolution de rendu (1x d'origine à 4x), bandes noires | Immédiate, sauf la résolution de rendu (relance) |
| Upscaling | Une seule liste : Bilinéaire / AMD FidelityFX CAS / AMD FidelityFX FSR 1 / NVIDIA DLSS Super Resolution (DLSS seulement si `gpu.d3d12.dlss_status` vaut `available` ; le choisir met `present_effect` à bilinéaire et `dlss` à `upscale`, les autres mettent `dlss` à `off`). Réglages de la méthode choisie : netteté CAS, netteté et passes FSR, ou pour DLSS la finesse des textures, le rapport et le mode affichés, le bouton de trace de 2 images. Mention des marques NVIDIA | Immédiate |
| Performances | Compteur d'images, synchro verticale, limite d'images, VRR | Immédiate |
| Langue | Automatique (Windows), français, anglais, allemand, espagnol, italien | Au prochain lancement |

**Enregistrer** écrit les réglages dans `dirt2.toml` (dossier du jeu), sans toucher aux chemins
écrits par le lanceur. Quand un réglage demande une relance, le bouton **Enregistrer et
relancer** apparaît.

## Notes

- Appuyer sur Start peut aussi mettre le jeu en pause avant que la combinaison soit reconnue.
- La langue est celle de la « console » (`kernel.user_language`). Une langue absente du disque
  est remplacée par l'anglais par le jeu.
- Le style est propre au projet (aucun élément graphique du jeu n'est repris).
