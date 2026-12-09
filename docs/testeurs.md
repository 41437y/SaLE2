# Guide des testeurs

Merci de tester DiRT 2 Recomp ! Ce guide explique comment installer une version de test,
quoi tester et comment signaler un problème.

## Avant de commencer

Il te faut :
- Windows 10 ou 11, 64 bits, et une carte graphique compatible DirectX 12 ;
- **ton propre exemplaire Xbox 360 de DiRT 2**, sous forme d'ISO (n'importe quelle région).

Aucun fichier du jeu n'est fourni. Les paquets de test contiennent le code du jeu recompilé :
ne les partage avec personne, même avec quelqu'un qui possède le jeu — renvoie-le plutôt vers le
mainteneur du projet.

### Obtenir l'ISO de ton disque

Le plus simple est de passer par une console Xbox 360 et un disque dur ou une clé USB (copie du
jeu sur la console, puis transfert vers le PC), ou par un lecteur DVD compatible. Si tu ne sais pas
comment faire, demande dans les tickets : on t'expliquera.

## Installer une version de test

1. Va dans l'onglet **Releases** du dépôt et télécharge le `.zip` de la dernière version.
2. Décompresse-le dans un dossier dédié, par exemple `C:\Jeux\DiRT2Recomp`
   (pas dans `C:\Program Files`, le jeu doit pouvoir écrire ses sauvegardes à côté de lui).
3. Double-clique sur **Lancer DiRT 2.bat** et choisis ton ISO.

Si Windows affiche « Windows a protégé votre ordinateur » : **Informations complémentaires**
→ **Exécuter quand même**.

Pour mettre à jour : décompresse la nouvelle version dans un **nouveau** dossier, puis copie-y
le dossier `user` de l'ancienne version (tes sauvegardes) et le fichier `lanceur.cfg`.

## Quoi tester

Chaque version liste ses points à tester dans ses notes de version. En général :

- **Démarrage** : le jeu arrive-t-il au menu principal ?
- **Course** : une course complète, de la ligne de départ au résultat.
- **Framerate** : 30 fps stables ? Ralentissements à certains endroits ?
- **Graphismes** : éclairage, eau, ombres, reflets, poussière, voitures.
- **Son** : moteurs, copilote, musique, interface.
- **Manette** : ta manette est-elle reconnue ? Tous les boutons et gâchettes répondent-ils ?
  Vibrations ?
- **Sauvegardes** : ta progression est-elle conservée après avoir quitté et relancé ?
- **Ralenti** de fin de course.

## Signaler un problème

1. Onglet **Issues** → **New issue** → **Rapport de bug**.
2. Remplis le formulaire : ta configuration, ce que tu faisais, ce que tu as vu.
3. **Joins le journal** : le dernier fichier du dossier `logs`, à côté de `dirt2.exe`
   (glisse-le dans le formulaire).
4. Une capture d'écran ou une courte vidéo aide beaucoup pour les problèmes graphiques.

Un seul problème par ticket. Avant d'en ouvrir un, regarde si quelqu'un ne l'a pas déjà signalé :
dans ce cas, ajoute plutôt un commentaire avec ta configuration.

Pour un retour général (« tout marche sur ma config »), utilise **Retour de test** : savoir
ce qui fonctionne est aussi utile que savoir ce qui casse.
