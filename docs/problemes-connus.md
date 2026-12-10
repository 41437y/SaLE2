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

## Textures manquantes pendant une course (testeur, Radeon RX 7800 XT) — à analyser

Signalé le 2026-12-10 par un testeur : des textures manquaient pendant sa course. Journal reçu
(`dirt2_002.log`, archivé ici en résumé).

- Configuration : AMD Radeon RX 7800 XT, jeu installé par le builder dans `C:\Program Files\DiRT2PC`,
  SDK `0.13.1.32-dev.gaf5fd627` (build de développement du 2026-12-10, avec Super Resolution et le
  biais de mip ; pas une version publiée).
- DLSS : `NGX is not available (0xBAD00001)`, normal sur AMD ; donc pas de jitter ni de biais de mip
  (ils ne s'appliquent qu'avec DLSS actif), et le chemin des cibles de rendu est le même que sur
  NVIDIA (cibles de rendu de l'hôte, ROV seulement sur Intel).
- Rien dans le journal ne pointe vers les textures : pas d'erreur GPU pendant les courses
  (07:33 et 07:38, chargements de replay habituels), sauvegardes et succès normaux. L'erreur
  `indirect buffer failed to execute a packet` arrive à la fermeture du jeu, comme chez nous.
- `Recovered stale physical page protection 82343 times` à la fermeture (session de 17 minutes),
  contre 4 000 à 10 000 dans nos journaux de sessions de 3 à 5 minutes : à surveiller (mémoire
  partagée et surveillance des pages des textures), sans être une preuve.

Pistes à vérifier :
1. Le correctif des copies de rendu « rapides » (SDK `6aef82d`, v0.2.2) saute une copie quand la
   précédente n'est pas finie : sur une autre carte, au rythme différent, une texture issue d'une
   copie de rendu pourrait rester vide. Test : `gpu.xenos.readback_resolve` = `full` (lent) ou
   l'ancien comportement, pour voir si le problème disparaît.
2. Lien avec la surveillance des pages (le compteur ci-dessus) : textures du jeu chargées au mauvais
   moment.
3. Spécifique à AMD : faire tester la même course sur NVIDIA, avec le même build.

À demander au testeur : une capture d'écran ou une vidéo, la piste et le véhicule, si c'est
reproductible, et s'il l'avait déjà avec la v0.2.1 (avant le correctif des copies).

## Résolus

### Décor lointain qui « clignote » (bâtiments au mauvais éclairage) — corrigé en v0.2.2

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

