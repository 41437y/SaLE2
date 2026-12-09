# Problèmes connus

## Plantage à la fin des cinématiques avec une résolution de rendu au-dessus de 1x

**Symptôme** : avec la résolution de rendu à 2x (`gpu.resolution_scale_x/y = 2`), le jeu plante quand
une cinématique se termine (par exemple l'introduction, environ 2 minutes après le lancement, si on la
laisse défiler). Journal : `D3D12 device removed: HRESULT 0x887A0001, INVALID_CALL` dans le fil
`GPU Commands`, puis « Graphics device lost ».

**Contournement** : rester en 1x (réglage d'origine). Les cinématiques ne peuvent pas être passées, donc
pas d'autre contournement : le menu rend 2x à 4x indisponibles et propose « REVENIR EN 1x ».

Constats (2026-12-09, RTX 3060, écran 2560x1440) :
- 1x en plein écran sans bordure 1440p : la cinématique se termine sans problème ;
- 2x : plantage en plein écran exclusif comme sans bordure, avec ou sans FSR ;
- même pile d'appels à chaque plantage, dans `rexgpu-xenos-d3d12.dll`, côté rendu du jeu
  (mise à l'échelle de la résolution du SDK) et non dans l'affichage final.

**Prochaine étape** : journal avec `[gpu.d3d12] debug = true` (outils graphiques Windows installés) pour
obtenir le message de la couche de débogage et les fils d'Ariane DRED ; à traiter avec la phase 3
(ultrawide, 60 fps), qui touche à la résolution.

## Pas de ralenti de fin de course

**Symptôme** : après une course, l'écran de revisionnage complet ne s'affiche pas. Le flashback (retour en
arrière pendant la course) fonctionne, car il garde ses données en mémoire.

**Cause probable** : le ralenti complet est écrit sur disque, dans la **partition cache** de la Xbox 360
(`cache:`), que le runtime ne fournit pas.

Constats (2026-12-09) :
- journal du jeu : ouverture refusée de `replay.pbf…` (`NtCreateFile … 0xc0000022`, « no mount covers ») ;
- dans l'exécutable décodé : `replay.pbf` (0x82051904), `%sreplay_%08u.pbf` (0x8208B744) et le code de
  montage de la partition (`\??\cache:`, `\Device\Harddisk0\Cache%u` vers 0x82094E8C, fonctions
  `sub_829D01B0` / `sub_829D02A0`) ; le chemin du ralenti est construit par `sub_8248B108` (dossier de base
  + `replay.pbf`) ;
- SDK ReXGlue : `\Device\Harddisk0` est un montage vide (fichiers `Cache0` / `Cache1` vides, non
  inscriptibles) et aucun lien ne pointe vers `cache:`.

**Correction envisagée** : monter un dossier hôte inscriptible comme partition cache (dans le dossier de
cache choisi par le joueur) et le relier à `cache:`, au lancement du jeu (`OnTitleLaunch`). À confirmer
d'abord par un journal détaillé d'une course jusqu'aux résultats :
```
dirt2.exe --title.game_root=<ISO> --log.categories.kernel=debug --log.categories.filesystem=debug
```

**Statut** : reporté.
