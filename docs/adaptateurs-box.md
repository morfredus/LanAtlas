# Adaptateurs box et repeteurs : fiche de recherche

Etat des connaissances du 2026-12-07 pour rendre la detection de LanAtlas independante
de l'operateur. Chaque point est rattache a un niveau de confiance :

- **Confirme** : lu dans la documentation officielle ou dans le code source d'une
  bibliotheque qui tourne en production.
- **Probable** : releve dans des forums ou des projets tiers, non recoupe.
- **A verifier** : necessite une vraie box pour trancher. Ne jamais coder en dur sans test.

Le reseau du poste de developpement ne joignait pas `dev.freebox.fr` lors de la recherche :
la partie Freebox repose sur les resumes de la documentation officielle et sur des clients tiers.

---

## 1. Identification de la passerelle (sans identifiant)

Principe : cumuler des indices, jamais un seul.

1. Vraie passerelle par defaut (Windows : `GetAdaptersAddresses`, Linux :
   `/proc/net/route`). L'hypothese actuelle `reseau + 1` est fausse sur une Bbox
   (`192.168.1.254`) ou en double NAT.
2. OUI de la MAC de la passerelle.
3. Description UPnP (XML pointe par la reponse SSDP) : `manufacturer`, `modelName`,
   `friendlyName`. Un echantillon Livebox publie donne le fabricant Sagemcom (et non
   Orange) et un modelName du type `Residential Livebox,(DSL,WAN Ethernet)` : le
   `manufacturer` identifie le constructeur, pas l'operateur. Les chaines exactes de
   Freebox, SFR et Bbox n'ont pas pu etre recuperees : **a verifier** sur chaque box.
4. Sondes HTTP connues : `mafreebox.freebox.fr`, `mabbox.bytel.fr`, chemin `/ws` du SAH
   d'Orange, `/api/1.0/` de SFR, `/api_version` de Freebox.

Constat reel (Livebox, 2026-12-07) : la page d'accueil a un `<title>` **vide** (rempli en
JavaScript) ; seules les balises meta la nomment (`description` = "Livebox Configurator",
`author` = "SoftAtHome"). L'empreinte lit donc le titre **et** les meta `description`,
`author`, `generator`. A reverifier sur les autres box.

Conception retenue : journaliser l'empreinte brute (OUI, XML UPnP, titre HTTP) quand
aucune famille ne correspond, pour pouvoir ajouter une famille a partir d'un retour reel.

Adresses par defaut connues : Livebox `192.168.1.1`, Bbox `192.168.1.254` (ou `10.x` selon
certains retours), SFR `192.168.0.1`, Freebox `192.168.0.254` ou `mafreebox.freebox.fr`,
Deco `192.168.68.1` (ou une adresse du reseau amont si la Deco est derriere une box).

---

## 2. Operateurs

### Livebox (Orange) : confirme, deja code

- API `sysbus` / SAH : `POST /ws` avec `createContext`. Meme intergiciel (SoftAtHome,
  moteur de donnees `pcb`) sur les Livebox 2 a 7 ; l'integration Home Assistant
  `hass-livebox-component` declare Livebox 3 a 7 supportees et reste maintenue (2026).
- Mot de passe : celui de l'interface web d'administration.
- Les repeteurs Orange en mesh (Wi-Fi 6, Wi-Fi 7) apparaissent dans la cartographie de la
  box, mais un retour communautaire signale un repeteur liste **sans** les appareils qui y
  sont reellement connectes. Les rattachements par repeteur restent donc approximatifs.

### Freebox (Free) : confirme pour l'authentification, probable pour le reste

- Pas de mot de passe a saisir. Flux : enregistrement de l'application, autorisation par
  **appui sur la box** (ecran ou bouton), sondage de l'etat jusqu'a la fin de l'attente,
  puis session : `GET .../login` donne un `challenge`, `POST .../login/session` avec
  `hmac-sha1(app_token, challenge)`. Le jeton de session va dans l'en-tete
  `X-Fbx-App-Auth`.
- Ecart signale : un rapport de bug indique que la formule de la doc ne donnait pas un
  mot de passe valide tant que le message et la cle etaient inverses. Tester sur la box
  reelle, inspecter l'ordre cle/message avant de conclure.
- Le numero de version de l'API (`v8` sur Pop, plus recent sur Ultra) se lit via
  `/api_version`. Ne jamais figer le numero.
- Certificat : autorite privee, domaine aleatoire par box (`api_domain`) et `https_port`
  fournis par `/api_version`. La documentation demande de valider avec les racines Free ;
  desactiver la verification est tentant mais a eviter. En local, `http://mafreebox.freebox.fr`
  suffit.
- Droits : le jeton recoit des permissions par defaut. Un `403 insufficient_rights` sur un
  appel precis signifie que la permission manque (a accorder dans les parametres de la
  Freebox), pas un probleme de session. Un reset du mot de passe admin reinitialise les
  permissions.
- Hotes : `GET /api/vX/lan/browser/pub/` (interface `pub`). Piege documentaire : `l2ident`
  est decrit comme un tableau alors que les exemples le montrent comme un objet `{id,type}`.
  Le parseur doit accepter les deux formes.
- Repeteurs Free : les appareils branches via un repeteur n'apparaissent pas toujours
  dans l'interface. Le point `/api/latest/repeater` existe mais n'est **pas documente** :
  l'utiliser en option, avec repli silencieux.
- L'enregistrement n'est possible que depuis le LAN de la Freebox.

**Etat dans LanAtlas (0.12.0)** : adaptateur ecrit d'apres la doc et les retours ci-dessus, valide
contre un **faux serveur local** (autorisation, session HMAC, hotes, repeteurs, jeton refuse) et
par des tests sur les formes de JSON, mais **pas encore sur une vraie Freebox**. Points a
confirmer au premier essai : forme exacte de `/repeater/` (non documente), champs
`access_point` des hotes, necessite de la permission "modification des reglages" pour la
liste des hotes, et la sonde `/api_version` sur l'adresse IP de la box (sans `mafreebox.freebox.fr`).

### Bbox (Bouygues) : probable, a verifier sur la box

**Etat dans LanAtlas (0.13.0)** : adaptateur ecrit d'apres `pybbox` et `hass_custom_bbox`, valide
contre un **faux serveur local** (login par formulaire et cookie `BBOX_ID`, hotes, modele, WAN,
mot de passe refuse) mais **pas sur une vraie Bbox**. A confirmer au premier essai : champs du
formulaire de login (`password`, `remember`), forme de `/wan/ip`, existence d'un point pour les
repeteurs Wi-Fi (non cherche) et verrouillage apres plusieurs echecs (message prevu pour le 429).
La sonde sans identifiant lit l'enveloppe d'erreur `exception` de `/api/v1/device`.


- API : `http://<box>/api/v1/<classe>/<methode>` ; classes `device`, `hosts`, `wan`.
  Cookie de session `BBOX_ID`. Adresse par defaut du code de reference : `192.168.1.254`.
- Le firmware 23.7.8 impose une authentification systematique : le mot de passe est
  obligatoire. Le champ exact de la requete de login n'a pas ete lu dans le code source :
  **a verifier** (les bibliotheques tierces utilisent `POST /api/v1/login` avec un champ
  `password`).
- Piege rapporte : OpenSSL recent (Home Assistant 2022.7) fait echouer le TLS avec la
  Bbox (`DH_KEY_TOO_SMALL`) ; rester en HTTP local, ou prevoir le repli.
- Le nom `mabbox.bytel.fr` ne resout pas toujours si le sous-reseau est `10.x` : preferer
  l'adresse IP de la passerelle.

### SFR Box : confirme (code source de `sfrbox-api` lu)

- API XML : `GET http://<box>/api/1.0/?method=<espace>.<methode>`. Defaut `192.168.0.1`.
- Authentification : `auth.getToken` renvoie un jeton et la methode autorisee (`all` ou
  `passwd` ; toute autre valeur signifie que le mot de passe n'est pas accepte). Le hash
  envoye a `auth.checkToken` est la concatenation de deux valeurs :
  `HMAC-SHA256(cle=jeton, message=SHA256_hex(identifiant))` suivi de la meme chose pour le
  mot de passe. Le jeton obtenu dure environ 10 minutes (la bibliotheque le renouvelle a
  5 minutes).
- Codes d'erreur d'authentification : `115`, `204`, `901` (reinitialiser le jeton).
- Piege : un firmware (`3DCM020200r015`) renvoie un XML invalide (`</firewall>` mal ferme) ;
  corriger le texte avant analyse.
- Piege : les modeles **NCC** n'exposent pas l'API locale.
- La liste des clients Wi-Fi existe (`wlan.getClientList`). Une liste de tous les hotes
  (Ethernet compris) n'est pas dans cette bibliotheque : `lan.getHostsList`, cite par
  d'autres projets, est **a verifier**. Prevoir de croiser avec la table ARP.

**Etat dans LanAtlas (0.14.0)** : adaptateur ecrit d'apres `sfrbox-api`, valide contre un **faux
serveur local** (getToken, checkToken avec le hash HMAC, jeton refuse, clients Wi-Fi) mais **pas
sur une vraie SFR Box**. `lan.getHostsList` est tente sans erreur bloquante ; sinon seuls les
clients Wi-Fi sont listes et le message le dit. A confirmer au premier essai : liste complete des
hotes et nom de leurs attributs, comportement sur les modeles NCC. Identifiant par defaut `admin`.
La sonde sans identifiant lit l'enveloppe `<rsp stat=...>` de `system.getInfo`.

---

## 3. Repeteurs et mesh independants

Regle : les repeteurs des operateurs n'ont pas d'API propre, leur topologie vient de la
box. Seuls les mesh independants demandent des identifiants dedies.

### TP-Link Deco : confirme, deja code (voir `DecoClient`)

- Aucune API officielle, TP-Link n'en prevoit pas. Protocole interne : RSA pour le mot de
  passe, AES pour la charge, jeton `stok`, liste via `admin/client?form=client_list`.
- Pieges rapportes : erreur 500 sur `client_list` apres une mise a jour (integration Home
  Assistant cassee en mars 2026), `bad gateway` dans l'interface web (le support TP-Link
  conseille `tplinkdeco.net` et le redemarrage de toutes les unites), liste vide sur les
  satellites M5 (interroger le noeud principal).
- Le mot de passe est celui du compte de l'appli Deco.

### AVM FRITZ! (box et repeteurs) : probable

- TR-064 est un standard documente par AVM (`Hosts`, mesh). `GetHostNumberOfEntries` ne
  demande aucun droit ; le reste, dont le JSON de topologie mesh, passe par
  l'authentification. Accessible uniquement depuis le LAN (multicast non route).
- Le JSON de topologie est decrit par un schema AVM (version 8.7, FRITZ!OS 8.25).
- **A verifier** : l'activation de l'acces TR-064 sur la box (option a cocher dans
  l'interface) et les droits de l'utilisateur.

**Etat dans LanAtlas (0.15.0)** : adaptateur ecrit d'apres la doc AVM (service `Hosts:1`, action
`X_AVM-DE_GetHostListPath`, port 49000 en HTTP, authentification HTTP Digest MD5 `qop=auth`),
valide contre un **faux serveur local** dont le Digest est calcule par une implementation
independante (vecteur de la RFC 2617 en test) mais **pas sur une vraie FRITZ!Box**. Repli
`GetGenericHostEntry` (400 entrees au plus) si la liste XML est indisponible. A confirmer au
premier essai : nom exact des champs de la liste, comportement d'un utilisateur sans mot de passe
(vieux firmware), lien parent des repeteurs en maillage (non lu pour l'instant : les appareils
Ethernet sont rattaches a la box, le reste reste libre). Sonde sans identifiant : `/tr64desc.xml`.

### Netgear Orbi : probable, pas de specification publique

- Interface SOAP, aucune specification officielle (reclamee sur le forum Netgear).
- Pieges : port `5000` ou `80` selon le modele, parfois HTTPS seulement sur les firmwares
  recents ; deux methodes de login (v1 et v2) ; une session de configuration
  (`ConfigurationStarted`) a ouvrir et refermer. `pynetgear` essaie toutes les combinaisons
  port/SSL : reprendre cette logique de sondage.
- **A verifier** : le format exact de `GetAttachDevice2` sur Orbi.

**Etat dans LanAtlas (0.16.0)** : adaptateur ecrit d'apres le code source de `pynetgear` (lu) :
connexion v2 (`DeviceConfig:1#SOAPLogin`, cookie de session) puis v1 (`ParentalControl:1#Authenticate`),
ports 5000 / 80 en HTTP puis 443 / 5555 en TLS, corps `multipart/form-data`, `GetInfo`,
`GetAllSatellites` (satellites Orbi), `GetAttachDevice2` (avec `ConnAPMAC` : rattachement de chaque
client au satellite reel) et repli `GetAttachDevice`. Valide contre un **faux serveur local**
(login v2, cookie, satellites, clients, mot de passe refuse) mais **pas sur un vrai Orbi**. A
confirmer : noms des champs de `GetAllSatellites` (supposes `IP`, `MAC`, `DeviceName`), un Orbi en
mode point d'acces derriere une box (renseigner son IP a la main). La sonde sans identifiant poste
une methode inconnue sur `/soap/server_sa/` et reconnait l'enveloppe SOAP.

### Asus AiMesh : probable, code source de `asusrouter` lu

- Pas de documentation officielle ; interface interne JSON, la meme sur le firmware d'origine et sur
  Asuswrt-Merlin (pistes fournies par le forum SNBForums, recoupees avec la bibliotheque `asusrouter`).
- Connexion : `POST /login.cgi`, corps `login_authorization=<base64("utilisateur:mot de passe")>`,
  `User-Agent: asusrouter--DUTUtil-` ; la reponse JSON porte `asus_token`, a renvoyer en cookie
  `asus_token=...` avec le meme User-Agent. HTTP sur le port 80, HTTPS sur 8443.
- Lecture : `GET /appGet.cgi?hook=get_cfg_clientlist()` (noeuds AiMesh : MAC, IP, `alias`, modele,
  `level` 0 = routeur, `pap2g` / `pap5g` / `pap6g` = MAC du noeud amont),
  `hook=get_allclientlist()` (par noeud, par type de liaison `wired_mac` / `2G` / `5G` / `6G`,
  les clients avec IP et RSSI) et `hook=get_clientlist()` (nom, fabricant par MAC).
- Erreurs de `login.cgi` (champ `error_status`) : 2 acces, 3 identifiants, 7 reessayer plus tard
  (avec `remaining_lock_time`), 9 un autre utilisateur est connecte, 10 captcha, 11 changement de
  mot de passe exige. **Piege** : des echecs repetes bloquent la connexion ; un seul essai par scan.
- Piege : le captcha apres des echecs ne se leve que depuis le navigateur.

**Etat dans LanAtlas (0.18.0)** : adaptateur ecrit d'apres ces sources, valide contre un **faux
serveur local** (login, jeton en cookie, noeuds, clients par noeud, blocage code 7) mais **pas sur
un vrai routeur ASUS**. A confirmer : forme exacte de la reponse des trois `hook` (tolerance
prevue : tableau de tableau ou objet englobant), nom des champs sur Merlin, detection sans
identifiant (`/Main_Login.asp` contenant "ASUS", non verifiee).

### Linksys Velop : probable, code source de `pyvelop` lu

- Protocole JNAP : `POST http://<noeud>/JNAP/`, corps JSON, en-tetes `X-JNAP-Action`
  (`http://linksys.com/jnap/<service>/<Action>`) et `X-JNAP-Authorization: Basic base64(admin:mdp)`.
  Reponse `{"result": "OK", "output": {...}}`.
- `core/GetDeviceInfo` est public (sonde sans identifiant). `devicelist/GetDevices3` donne les noeuds
  (`nodeType` present, `Master` = box) et les appareils : `connections[]` (MAC, IP, `parentDeviceID`)
  vide = hors ligne. `router/GetWANStatus` donne l'adresse WAN.
- **Piege** : un mot de passe refuse (`ErrorInvalidAdminPassword`) declenche un delai de blocage ;
  la reponse indique `attemptsRemaining` et `delayTimeRemaining`. Ne jamais reessayer en boucle.
- Pieges rapportes : le noeud qui fait routeur est celui a interroger ; un Velop en mode pont
  derriere une box d'operateur demande son IP.

**Etat dans LanAtlas (0.17.0)** : adaptateur ecrit d'apres `pyvelop`, valide contre un **faux serveur
local** (sonde, GetDevices3, rattachement parent, WAN, mot de passe refuse avec essais restants)
mais **pas sur un vrai Velop**. A confirmer : version d'action `GetDevices3` sur les firmwares
recents, HTTPS obligatoire sur certains modeles (non essaye), champs de `unit`.

### Google Nest Wi-Fi, Ubiquiti, Asus AiMesh

- Hors perimetre : Nest Wi-Fi n'a pas d'API locale ; Ubiquiti demande un controleur.
  A reconsiderer sur demande.

---

## 4. Consequences pour la conception

- Une interface `GatewayAdapter` : identification (score), champs d'identifiants requis,
  test de connexion, requete. Une famille = un fichier.
- Les champs d'identifiants different (aucun pour Freebox, identifiant et mot de passe pour
  SFR, mot de passe seul pour Livebox et Bbox) : l'assistant les construit a partir de la
  declaration de l'adaptateur.
- Identifiants stockes par identifiant d'adaptateur, pas par champs fixes.
- Aucun adaptateur n'est considere valide tant qu'il n'a pas ete essaye sur une vraie box :
  l'etat de l'adaptateur (`valide`, `experimental`) est affiche a l'utilisateur.
- Chaque adaptateur doit tolerer l'echec : une box sans API locale, un jeton refuse ou un
  firmware inconnu produisent un message clair, jamais un scan qui s'arrete.

## Sources

- Documentation Freebox OS : https://dev.freebox.fr/sdk/os/login, https://dev.freebox.fr/sdk/os/lan
- Tracker developpeur Freebox : https://dev.freebox.fr/bugs/task/40864, https://dev.freebox.fr/bugs/task/41043
- `sfrbox-api` (code source lu) : https://github.com/hacf-fr/sfrbox-api
- `pybbox` : https://github.com/HydrelioxGitHub/pybbox ; integration Bbox : https://github.com/earion68/hass_custom_bbox
- Livebox : https://github.com/cyr-ius/hass-livebox-component
- AVM : https://fritz.com/en/pages/interfaces
- Netgear : `pynetgear` (https://sources.debian.org/src/python-pynetgear/0.10.10-1.1/pynetgear/router.py), forum Netgear Orbi
- Deco : https://pypi.org/project/tplink-deco-api/, forum Home Assistant (integration Deco), forum TP-Link
- UPnP IGD : https://sources.debian.org/src/miniupnpc/2.3.3-2/testdesc/new_LiveBox_desc.xml
