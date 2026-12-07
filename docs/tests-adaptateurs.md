# Tester LanAtlas sur une vraie box

Seuls les adaptateurs **Livebox** et **TP-Link Deco** ont tourne sur du vrai materiel. Les autres ont ete verifies
contre de faux serveurs : un essai reel apporte ce que le code ne peut pas deviner (firmware, variantes de reponse).
Merci a quiconque veut bien essayer.

## Ce qu'il faut

- Une des box ou un des mesh suivants : Freebox, Bbox, SFR Box, AVM FRITZ!Box, Netgear / Orbi, Linksys Velop,
  ASUS / AiMesh (firmware d'origine ou Asuswrt-Merlin).
- LanAtlas (releases GitHub de `morfredus/LanAtlas`), sur un poste du meme reseau local que la box.
- Les identifiants d'administration de la box, saisis **uniquement dans LanAtlas** (jamais dans un message).

## Deroulement (cinq minutes)

1. Ouvrir **Outils > Assistant de configuration** (ou **Parametres > Box et repeteurs**).
2. Remplir la section de la famille concernee (voir l'aide integree, F1, pour les champs de chaque famille).
3. Cliquer sur **Tester** et noter le message affiche.
4. Lancer un **Scan complet**.
5. Ouvrir l'onglet **Journal** et copier les lignes de l'adaptateur (elles commencent par le nom de la famille :
   `Freebox :`, `Bbox :`, `SFR :`, `FRITZ! :`, `Netgear :`, `Linksys :`, `ASUS :`).
6. Regarder la **Carte** et l'**Inventaire** : les appareils sont-ils tous la, sous le bon repeteur, avec le bon nom ?

## Ce qui aide dans un retour

- La marque, le **modele exact** et la **version du firmware** de la box (et des repeteurs).
- Le message du bouton **Tester** et les lignes du Journal.
- Ce qui est juste et ce qui est faux sur la carte (un appareil manquant, mal rattache, mal nomme ; un repeteur absent).
- Si la box est la passerelle du reseau, ou placee derriere une autre box.
- Pour une famille ou un point reste incertain, le point precis est liste dans `docs/adaptateurs-box.md`
  (section de la famille, paragraphe « Etat dans LanAtlas »).

Les mots de passe, jetons et cles ne figurent pas dans le Journal. Les adresses MAC et IP y figurent : les masquer
si besoin avant d'envoyer.

## Ou envoyer

Ouvrir un ticket sur le depot GitHub de LanAtlas avec le modele **Retour d'essai sur une box / Box test report** (le
formulaire demande marque, modele, firmware et lignes du Journal), ou ecrire via
[morfredus.fr](https://morfredus.fr). Pour une marque ou un repeteur absent de la liste, le modele
**Proposer une box ou un repeteur / Suggest a box or repeater** existe aussi. Un retour negatif est aussi utile qu'un retour positif.

## Precautions propres a certaines familles

- **Linksys Velop** et **ASUS** : des mots de passe errones repetes bloquent la connexion un moment. LanAtlas ne
  fait qu'un essai par scan ; en cas de blocage affiche, attendre la fin du delai.
- **FRITZ!Box** : l'acces TR-064 doit etre active (Reseau domestique > Reseau > Parametres du reseau > Autoriser
  l'acces pour les applications).
- **Freebox** : l'autorisation se valide en appuyant sur la fleche de la box dans la minute.
