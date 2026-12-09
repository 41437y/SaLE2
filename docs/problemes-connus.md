# Problèmes connus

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

## Résolus

### Décor lointain qui « clignote » (bâtiments au mauvais éclairage) — corrigé après v0.2.1

Signalé par des testeurs depuis la v0.2.0 : des bâtiments du fond semblaient apparaître et
disparaître. Une vidéo image par image a montré qu'ils changeaient d'aspect (façades claires et
plates) pendant une ou deux images, environ 15 fois en 6 secondes.

Cause : la relecture rapide (`gpu.xenos.readback_resolve = fast`, activée en v0.2.0 pour les
lumières et l'eau) donnait au jeu la copie précédente d'un rendu sans vérifier que la carte
graphique avait fini de la remplir. DiRT 2 relit certaines zones plusieurs fois par image : il
recevait alors des données à moitié copiées ou trop anciennes.

Correction (SDK `6aef82d`) : une copie d'un envoi précédent est attendue, une copie de l'envoi en
cours n'est pas lue (le jeu garde la dernière copie complète). Coût mesuré : 90 → 86 images par
seconde en course, contre un jeu très lent avec `readback_resolve = full`.

Pour vérifier : ni `occlusion_query_enable = false` ni `frame_limit = 30` ne changeaient rien,
`readback_resolve = full` faisait disparaître le défaut.

### Plantage à la fin des cinématiques en résolution de rendu 2x et plus — corrigé en v0.2.1

En 2x, le jeu perdait le périphérique Direct3D 12 (`INVALID_CALL`) à la fin des cinématiques. La couche de
débogage a montré une copie 64x64 vers une texture 32x32 (erreur #858) : le SDK convertit certaines
textures 3D en 2D et créait cette copie sans l'échelle de rendu. Correction : SDK `981d255`
(`GetOrCreate3DAs2DResource`). Les messages de la couche de débogage sont désormais écrits dans le journal
avec `[gpu.d3d12] debug = true` (outils graphiques Windows requis).

