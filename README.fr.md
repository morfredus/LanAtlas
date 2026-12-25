# LanAtlas

*Lire dans une autre langue : [English](README.md) · **Français** (ce document).*

[![Version](https://img.shields.io/badge/version-0.22.1-blue)](CHANGELOG.md)
![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20Linux-lightgrey)
![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus)
![Qt](https://img.shields.io/badge/Qt-6-41CD52?logo=qt)
![License](https://img.shields.io/badge/License-GPL--3.0--only-blue)

J'ai voulu voir, depuis le PC, **qui est accroche a la Livebox et a quel Deco X50**. GatewayLab sur ESP32 m'avait deja appris les protocoles. Il reste utile. Il n'est pas assez a l'aise pour une cartographie complete : memoire courte, pas d'API Orange, pas d'API mesh TP-Link.

LanAtlas est l'application de bureau Windows et Linux qui porte cette responsabilite.

## Responsabilite

LanAtlas **cartographie** le reseau local et **rattache** chaque equipement a la Livebox ou au nœud Deco qui le porte.

## Aide a l'essai

Seuls les adaptateurs Livebox et Deco ont tourne sur du vrai materiel. Les sept autres (Freebox, Bbox, SFR Box,
FRITZ!Box, Netgear / Orbi, Linksys Velop, ASUS / AiMesh) ont ete ecrits d'apres la documentation et le code de
bibliotheques publiques, puis verifies contre de faux serveurs qui imitent ces box. Cela prouve la logique, pas la
box : les ecarts de firmware sont justement ce qu'un faux serveur ne montre pas.

Quiconque possede l'une de ces box ou l'un de ces mesh et accepte d'essayer LanAtlas rend **le service le plus
utile qui soit**. Un essai prend cinq minutes : saisir les identifiants dans les Parametres, cliquer sur **Tester**,
lancer un scan, puis copier les lignes de l'adaptateur dans l'onglet **Journal**. `docs/tests-adaptateurs.md`
detaille ce qu'il faut transmettre (modele, firmware, lignes du journal, ce que montre la carte) et comment. Un essai
rate vaut autant qu'un essai reussi. Aucun secret n'est a joindre : les mots de passe n'apparaissent jamais dans le
journal. Ouvrir un ticket GitHub avec le modele *Retour d'essai sur une box / Box test report*.

## Usage

1. Compiler (presets `mingw` ou `linux`).
2. Au premier lancement, un **assistant de configuration** detecte la passerelle et propose
   les familles reconnues (Outils > Assistant de configuration pour le rouvrir). Chaque
   famille a un bouton **Tester** qui verifie les identifiants sans lancer de scan. A la
   main : Parametres : une section par famille de box ou de repeteur (Livebox,
   Deco aujourd'hui). Livebox : mot de passe admin. Deco : **mot de passe du compte
   TP-Link / appli Deco** (pas un second admin), plus l'IP du nœud principal s'il est
   derriere la box (souvent 192.168.1.x). La passerelle est detectee par la table de
   routage ; seules les familles reconnues sur le reseau sont interrogees. Freebox : bouton
   **Autoriser sur la box**, puis appui sur la fleche de la box (pas de mot de passe). Bbox : mot de passe
   admin de la box. Les autres
   operateurs et les repeteurs (SFR, FRITZ!Box, Netgear / Orbi, Linksys Velop, ASUS / AiMesh) ont leur
   section : voir l'**aide integree** (menu Aide, F1) et `docs/adaptateurs-box.md`.
3. Scanner.

Les secrets restent dans le magasin de l'utilisateur, pas dans le depot.

L'ecran d'accueil est une **carte pleine largeur** (cartouches courts).
L'inventaire et l'historique ont leurs onglets. Les absents peuvent apparaitre
sous la carte, en pointille. Le pourcentage de scan est a cote de la barre,
pas sur le fond vert.

L'onglet **Parc morfSystem** ecoute UDP 45454 et groupe les services par hote. Pas de scan : ils s'annoncent.

De la meme facon, LanAtlas ecoute en continu les **appareils Tuya** (ampoules, bandes LED, prises) qui diffusent leur presence sur le LAN (UDP 6666/6667). Ils sont etiquetes sur la carte (fabricant Tuya, objet connecte, version de protocole) sans passer par le cloud.

LanAtlas ne parle a aucun objet connecte : il passe par **morfIoT**. Quand un morfIoT s'annonce, les appareils qu'il connait prennent leur nom et leur piece sur la carte, l'onglet **Objets connectes** (grise tant qu'aucun morfIoT n'est detecte) les liste avec leur etat (vignette et dernier mouvement pour les cameras), et une fenetre de commande apparait a cote du dossier quand l'appareil selectionne est commandable (adresse connue de morfIoT, ou pont Hue). Sans morfIoT, la decouverte et la carte restent les memes. Les local keys Tuya deja saisies restent dans `settings.ini` : morfIoT sait les importer. Ce fichier (mots de passe Livebox / Deco en clair) est reserve a son proprietaire (droits 0600 sous Unix) : aucun trousseau systeme n'est utilise, pour ne pas ajouter de dependance par systeme d'exploitation.

Sur la carte : filtre, ports nommes, capacites, recoupement avec les apps morfSystem du meme hote. Apres un scan, LanAtlas interroge des bases OUI (maclookup.app, macvendors.com) et ip-api pour le WAN : ce que le LAN ne dit pas.

Port HTTP reserve : **8883**. Capacite beacon : `network_map`.

## Intégration continue

Des workflows GitHub Actions vivent dans `.github/workflows/` (générés par le script morfTools
`gen-ci-workflows.py`) :

- **`ci.yml`** : à chaque push sur une branche (donc au merge vers `main`), sur un tag `v*` dont
  le commit n'a pas encore de run réussi, et sur les pull requests de forks, compile et lance les tests sous
  Ubuntu 24.04 (Qt 6.4), Linux arm64 et Windows (MSYS2 UCRT64). Les changements de documentation seule l'ignorent et un run périmé est annulé
  par un commit plus récent.
- **`packages.yml`** : sur les mêmes déclencheurs ou en lancement manuel (*Actions > Packages >
  Run workflow*), construit le `.deb` amd64, le `.deb` arm64 et les paquets Windows. Les paquets sont des artefacts du workflow conservés
  14 jours ; les releases sont publiées par l'outillage morfSystem, qui télécharge les paquets du run
  du commit publié et ne les compile jamais en local.

## Licence

GPL-3.0-only. Auteur : morfredus.
