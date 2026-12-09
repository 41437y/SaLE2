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
