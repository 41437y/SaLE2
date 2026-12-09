# Guide des testeurs

Merci de tester DiRT 2 Recomp ! Ce guide explique comment installer une version, quoi tester et comment
signaler un problème.

## Avant de commencer

Il te faut :
- Windows 10 ou 11, 64 bits, et une carte graphique compatible DirectX 12 ;
- **ton propre exemplaire Xbox 360 de DiRT 2**, sous forme d'ISO (n'importe quelle région) ;
- 6 Go d'espace libre et une connexion Internet pour la première construction.

Aucun fichier du jeu n'est fourni : le jeu est construit sur ton PC à partir de ton ISO. Ne partage jamais le
dossier du jeu construit, il contient le code du jeu recompilé.

### Obtenir l'ISO de ton disque

Le plus simple est de passer par une console Xbox 360 et un disque dur ou une clé USB (copie du jeu sur la
console, puis transfert vers le PC), ou par un lecteur DVD compatible. Si tu ne sais pas comment faire,
demande dans les tickets.

## Installer une version

1. Onglet **Releases** du dépôt : télécharge le `DiRT2Recomp-Builder-….zip` de la dernière version.
2. Décompresse-le dans un dossier simple, par exemple `C:\Jeux\DiRT2Recomp` (évite les accents).
3. Lance **DiRT2Recomp.exe** : choisis les dossiers du jeu et du cache, ton ISO, accepte la licence de
   Microsoft, puis attends la fin de la construction (quelques minutes).
4. **JOUER**.

Si Windows affiche « Windows a protégé votre ordinateur » : **Informations complémentaires** →
**Exécuter quand même**.

**Mettre à jour** : décompresse la nouvelle version dans un nouveau dossier, lance son `DiRT2Recomp.exe`
et choisis le **même dossier du jeu** que la fois précédente : tes sauvegardes (`user`) et les bibliothèques
Microsoft déjà téléchargées sont conservées, puis reconstruis le jeu.

## Quoi tester

Chaque version liste ses points à tester dans ses notes de version. En général :

- **Construction** : se termine-t-elle ? En combien de temps (affiché à la fin) ?
- **Démarrage** : le jeu arrive-t-il au menu principal ?
- **Course** : une course complète, de la ligne de départ au résultat.
- **Framerate** : 30 fps stables ? Ralentissements à certains endroits ?
- **Graphismes** : éclairage, eau, ombres, reflets, poussière, voitures.
- **Son** : moteurs, copilote, musique, interface.
- **Manette** : reconnue ? Tous les boutons et gâchettes répondent-ils ? Vibrations ?
- **Sauvegardes** : ta progression est-elle conservée après avoir quitté et relancé ?

## Signaler un problème

1. Onglet **Issues** → **New issue** → **Rapport de bug**.
2. Remplis le formulaire : ta configuration, ce que tu faisais, ce que tu as vu.
3. **Joins le journal**, dans ton dossier du jeu :
   - problème de construction : `construction\builder.log` (bouton « Ouvrir le journal ») ;
   - problème en jeu : le dernier fichier du dossier `logs`.
4. Une capture d'écran ou une courte vidéo aide beaucoup pour les problèmes graphiques.

Un seul problème par ticket. Avant d'en ouvrir un, regarde si quelqu'un ne l'a pas déjà signalé : dans ce cas,
ajoute plutôt un commentaire avec ta configuration.

Pour un retour général (« tout marche sur ma config »), utilise **Retour de test** : savoir ce qui fonctionne
est aussi utile que savoir ce qui casse.
