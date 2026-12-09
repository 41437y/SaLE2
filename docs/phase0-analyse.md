# Phase 0 — Analyse du `default.xex`

Date : 2026-12-09 · SDK : ReXGlue 0.13.1 · Outils : `rexglue codegen`, `tools/xexinfo.py`

## Identité du jeu

| Champ | Valeur |
|---|---|
| Title ID | `434D0819` |
| Media ID | `2B669ED7` |
| Version | 0.0.0.1 (aucune Title Update appliquée) |
| Date de compilation | 2009-08-01 (build « gold ») |
| Nom PE d'origine | `game_unity_x360_m.exe` |
| Région | `0xFFFFFFFF` : **sans zone** (un seul disque pour toutes les régions, vidéos EU et `_us`) |
| Image | 19,4 Mo chargés à `0x82000000`, point d'entrée `0x829D35C8` |
| Format | chiffré, compressé LZX |
| SDK Xbox 360 | 2.0.8276 (toutes les bibliothèques) |
| SHA-1 du XEX | `cdcbe29702fbf18e3e63002096d94d081cbf488f` |

> Le dossier `$SystemUpdate` du disque est une mise à jour du tableau de bord de la console, **pas** une Title Update du jeu.

Bibliothèques liées : LIBCPMT, XAPILIB, D3D9, D3DX9, XGRAPHC, XBOXKRNL, **XNET**, XHV (voix), XAUD, **XONLINE**, XAVATAR, XPARTY, X3DAUD, **XFFB** (retour de force / volants), XMP (musique perso).

## Recompilation

- `rexglue codegen` : **aucune erreur de validation au premier passage**, aucune fonction à déclarer à la main dans le manifeste.
- **70 871 fonctions** découvertes, 510 fichiers générés (~266 Mo de C++), 31 s d'analyse.
- La compilation du C++ généré n'a pas encore été faite (phase 1).

## Fonctions système importées

278 imports (xboxkrnl + xam) :

| Statut dans le SDK | Nombre |
|---|---|
| Implémentées | 247 |
| Stubs (renvoient un succès sans rien faire) | 31 |
| Absentes | 0 |

Stubs sans conséquence attendue : interfaces Xbox (amis, succès, marketplace, gamercard, avis), avatars, gestion de périphériques `Io*`, `XamVoiceSubmitPacket`, `XAudioQueryDriverPerformance`, `XCustomGetLastActionPressEx`, `RtlUpcaseUnicodeChar`, `ObIsTitleObject`, `NtCancelIoFile`.

Audio : `XMACreateContext` / `XAudio*` implémentés (décodage XMA disponible).

## Réseau — verdict : System Link

Indices :
- en-tête **`LAN_KEY`** présent (clé utilisée pour le System Link) ;
- import **`XNetSetSystemLinkPort`** ;
- sockets UDP (`socket`, `bind`, `sendto`, `recvfrom`, `WSASendTo`, `WSARecvFrom`, `select`) et TCP (`connect`, `accept`, `listen`) ;
- échange de clés XNet (`XNetCreateKey`, `XNetRegisterKey`, `XNetXnAddrToInAddr`), QoS (`XNetQosListen`, `XNetQosLookup`).

État actuel dans le SDK :
- les sockets sont de vrais sockets hôtes ;
- `XNetGetTitleXnAddr` renvoie l'adresse de bouclage (127.0.0.1) ;
- `XNetGetEthernetLinkStatus` renvoie 0 → le jeu croira qu'aucun câble n'est branché ;
- `XNetSetSystemLinkPort`, `XNetCreateKey`, `XNetRegisterKey`, `XNetConnect`, `XNetGetConnectStatus`, `XNetQosLookup`, `XNetServerToInAddr`, `XNetUnregister*` sont des stubs.

Travail de la phase 5 :
1. renvoyer la vraie adresse de l'interface réseau choisie (ex. Tailscale) dans `XNADDR` et un lien Ethernet actif ;
2. implémenter la gestion des clés XNet et la traduction `XNADDR` ↔ IP ;
3. **gérer la découverte des parties** : le System Link utilise des diffusions (broadcast) UDP, que **Tailscale ne transmet pas**. Il faudra soit convertir les broadcasts en envois directs vers les adresses des amis (liste dans les réglages), soit utiliser un réseau virtuel qui transmet les broadcasts (ZeroTier, etc.) ;
4. implémenter `XNetQosListen` / `XNetQosLookup` pour l'affichage des parties et du ping.

## Conclusion

Faisabilité **bonne** : code recompilé sans intervention manuelle, imports couverts à 89 % (les 11 % restants sont surtout des interfaces sans importance), et le jeu gère le System Link, le cas le plus simple pour jouer à deux.

## Suite : phase 1

Compiler le projet sur Windows (Visual Studio 2026 + Clang, preset `win-amd64`, rendu D3D12) et le lancer avec `--title.game_root=<dossier du jeu>` jusqu'au menu principal.
