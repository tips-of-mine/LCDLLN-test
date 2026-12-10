# Launcher et mises à jour du client

Référence du launcher Windows (`lcdlln_launcher.exe`), du stockage de mise à jour
et de la chaîne de publication. Décisions du propriétaire du 28/11/2026
(analyse « Atelier LCDLLN », lots LAUNCHER.1 à LAUNCHER.21).

Voir aussi : [VERSIONING.md](VERSIONING.md) (numéros de version, titres de PR,
journal) et [CI.md](CI.md) (CI par périmètre).

## 1. Vue d'ensemble

```
 Build Windows (job client)          Build Linux (push sur main)
   lcdlln.exe, DLL, config,            génération du monde (une fois)
   game/data versionné, SPIR-V          └─ publish.py layer → couche « monde »
   lcdlln_launcher.exe                       (objets nouveaux seulement)
        │ artefact windows-client-<sha>          │ layer-gen-<sha>.tsv
        └──────────────┬─────────────────────────┘
                       ▼
         release-client.yml (les deux builds au vert)
           publish.py release : couches binaires + données + monde + version,
           launcher, version AAAA.MM.U.C, journal, canal TEST signé
                       │
                       ▼  (manuel) release-live.yml : publish.py promote
                 canal LIVE signé (même manifeste, aucune recompilation)

 (manuel) release-prune.yml : publish.py prune → paquets inutilisés supprimés (§4.6)

 Joueur : lcdlln_launcher.exe
   1. canal signé (channel.txt + .sig) → vérification ECDSA P-256
   2. launcher différent du publié → il se met à jour et redémarre
   3. manifeste (empreinte contrôlée) → analyse de l'installation
   4. « Mettre à jour » → ne télécharge que les objets qui ont changé ; pour un
      gros fichier publié par blocs, seulement les blocs modifiés (§4.5)
   5. « Jouer » → lcdlln.exe --launcher-channel=<live|test>
```

Principes :

- **Autonomie** : rien de tiers dans ce qui est livré au joueur. Le launcher
  n'utilise que des API Windows (WinHTTP pour le HTTPS, CNG pour la signature,
  Direct3D 11 pour l'affichage) et Dear ImGui, déjà utilisée par le jeu. SHA-256
  et compression sont écrits dans le projet (`src/launcher/core`).
- **Hébergement** : GitHub Releases du dépôt `tips-of-mine/LCDLLN-test`
  (option CMake `LCDLLN_RELEASE_REPO` et variable `channel_base_url` de
  `launcher.ini` pour un futur dépôt de distribution). Aucun fichier client sur
  SLDOKP03. Les releases n'ont ni limite de volume total ni limite de bande
  passante ; chaque fichier fait moins de 2 Gio, 1 000 fichiers au plus par release.
- **Seul le fichier de canal est signé** : il contient l'empreinte du manifeste,
  qui contient l'empreinte de chaque fichier. Un fichier altéré n'est jamais écrit.

## 2. Composants du dépôt

| Chemin | Rôle |
|---|---|
| `src/launcher/core/` | Cœur portable, testé sous Linux : `Sha256`, `Codec`, `Chunking`, `Formats`, `UpdatePlan`, `Installer` |
| `src/launcher/core/tests/LauncherCoreTests.cpp` | Tests ctest `launcher_core_tests` (vecteurs SHA-256, codecs, données corrompues, formats, plan, installation complète puis mise à jour, réparation, échec réseau, découpage en blocs, mise à jour par blocs, recette altérée) |
| `src/launcher/win/` | Windows : `HttpClientWin` (WinHTTP, requêtes partielles, redirections), `CryptoWin` (CNG), `NewsImages` (images d'actualités : WIC + cache disque), `LauncherApp` (logique), `Main.cpp` (fenêtre sans cadre + interface) |
| `src/launcher/CMakeLists.txt` | Cibles `launcher_core`, `launcher_core_tests`, `lcdlln_launcher` (Windows) ; aucune dépendance à `engine_core` |
| `tools/release/ReleaseTool.cpp` | `lcdlln_release` : `pack`, `verify`, `extract`, `hash` (CI uniquement) |
| `tools/release/publish.py` | Orchestration CI : `layer`, `layer-alias`, `release`, `promote`, `prune`, `check-title`, `selftest` |
| `tools/release/standalone/` | Construction autonome de `lcdlln_release` (sans vcpkg) |
| `src/shared/network/ClientBuildInfo.h` | Identité du build envoyée au Master (`version.txt` + canal) |
| `web-portal/app/api/server-status/` | Statut serveur public (`online` / `offline` / `maintenance`) et plage de maintenance annoncée (`window`) |
| `web-portal/lib/releaseJournal.ts` | Lecture du journal des versions (accueil, roadmap) |

## 3. Releases GitHub utilisées

Toutes sont des « prereleases » créées automatiquement. **Ne rien y supprimer à la
main** : les manifestes référencent les paquets des versions précédentes (seuls les
objets nouveaux sont publiés). Le nettoyage passe par `release-prune.yml` (§4.6).

| Tag | Contenu |
|---|---|
| `store-001`, `store-002`… | Paquets d'objets `*.pack` (≤ 1,9 Gio) et manifestes `manifest-<build>.tsv`. Nouvelle release à 900 fichiers. |
| `lcdlln-layers` | `layer-gen-<sha>.tsv` : couche monde publiée par Build Linux (générée, ou reprise par `layer-alias` quand le monde vient du cache, docs/CI.md §3), et `layer-gen-<sha>.chunks.tsv` : ses nouveaux blocs |
| `lcdlln-state` | `state.json` (dernière version, marqueurs, launcher, 5 dernières notes), `channel-build-<n>.json` (modèles de canal), `lcdlln_launcher-L<n>.exe`, `chunks.tsv` (index cumulatif des blocs publiés, CI seulement) |
| `channel-test` | `channel.txt`, `channel.txt.sig` |
| `channel-live` | `channel.txt`, `channel.txt.sig`, `lcdlln_launcher.exe` (lien de téléchargement du portail) |
| `journal` | `journal-index.json`, `journal-AAAA-MM.json`, `journal-latest.json` |

## 4. Formats

### 4.1 Fichier de canal (`channel.txt`, signé)

Texte UTF-8, une clé `cle=valeur` par ligne, première ligne `#lcdlln-channel 1`.
**Format figé** (`format=1`) : un ancien launcher sait toujours se mettre à jour.
Les clés inconnues sont ignorées.

| Clé | Contenu |
|---|---|
| `format` | `1` |
| `channel` | `live` ou `test` |
| `version`, `build`, `commit`, `published` | Version publiée |
| `manifest_url`, `manifest_sha256`, `manifest_size` | Manifeste et son empreinte |
| `launcher_build`, `launcher_sha256`, `launcher_size` | Launcher publié |
| `launcher_pack_url`, `launcher_offset`, `launcher_csize`, `launcher_codec` | Emplacement de l'objet launcher |
| `status_url` | Statut serveur (portail) |
| `news_url` (facultative) | Actualités du portail, format `#lcdlln-news 1` (§6) ; absente = journal seul |
| `news` (≤ 5, répétable) | `version|date|domaine|texte` |

Signature `channel.txt.sig` : ECDSA P-256 sur SHA-256, encodage DER
(`openssl dgst -sha256 -sign`). Le launcher la convertit en r‖s
(`EcdsaDerToRaw`) pour `BCryptVerifySignature`.

### 4.2 Manifeste (`manifest-<build>.tsv`)

En-têtes `#lcdlln-manifest 1`, `#base_url <préfixe>`, `#version`, `#build`, puis
une ligne par fichier, colonnes séparées par des tabulations :

`chemin  taille  sha256  paquet  offset  taille_compressée  codec  drapeaux`

- `chemin` : relatif à la racine d'installation, séparateur `/`, jamais `..`,
  absolu ni `\` (refusé à l'analyse : `IsSafeRelativePath`).
- `paquet` : relatif à `base_url` (`store-001/data-1a2b3c4d5e6f-20261130081500-0.pack` : couche, commit, horodatage du passage — un paquet publié n'est jamais réécrit).
- drapeaux : `b` binaires, `d` données versionnées, `g` monde généré, `v`
  version.txt (couche d'origine), `c` configuration (modifications locales du
  joueur conservées : `config.json`, `config/server.ini`), `k` fichier publié par
  blocs (l'objet est sa recette, §4.5).
- 9e colonne, entrées `k` seulement : somme des tailles compressées des blocs
  (volume maximal affiché avant la mise à jour). Les lecteurs plus anciens
  ignorent les colonnes en trop ; un ancien launcher se met de toute façon à jour
  lui-même avant de lire le manifeste.

### 4.3 État local (`launcher_state.tsv`)

`#lcdlln-state 1` puis `chemin  taille  date  sha256  drapeaux`. Simple cache : un
fichier dont la taille et la date n'ont pas bougé depuis l'installation n'est pas
re-haché. « Vérifier et réparer » ignore ce cache.

### 4.4 Codecs (`src/launcher/core/Codec.h`)

| Id | Nom | Usage | Format |
|---|---|---|---|
| 0 | Stored | Incompressible | octets bruts |
| 1 | Lz | Binaires structurés | suite de jetons : `varint L`, `L` littéraux, puis (si la sortie n'est pas complète) `varint (longueur-4)`, `varint distance` ; fenêtre 256 Kio |
| 2 | Huffman | Masques, cartes | blocs de 256 Kio : mode `0` brut, `2` + octet (bloc uniforme), `1` + 128 octets de longueurs (4 bits/symbole, ≤ 15) + `u32` taille + flux de bits (codes canoniques, poids faible d'abord) |
| 3 | Delta16Huffman | Heightmaps `.r16h` | différence entre valeurs 16 bits voisines, puis Huffman |
| 4 | Raster | Rasters du terrain (splat, relief, herbe, sol, forêt) | `varint largeur`, `varint hauteur`, `u8 canaux` (1-8), `u8 octets/échantillon` (1-2), `u8 mode` (0-1), `varint taille d'en-tête`, en-tête brut, puis résidus codés par plages (schéma LZMA, probabilités 11 bits) |

`lcdlln_release pack` essaie les codecs adaptés et garde le plus petit.

**Codec Raster** : chaque échantillon est prédit par ses voisins du même canal
(gauche `a`, haut `b`, haut-gauche `c`, prédicteur MED de LOCO-I) ; le résidu
signé, ramené par zigzag, est codé bit à bit sur un arbre de 256 probabilités
adaptatives choisi selon le canal et l'activité locale `|a-c| + |b-c|` (6 classes).
En 16 bits, un résidu ≥ 255 est codé 255 puis ses deux octets. Mode 1 (plusieurs
canaux) : le résidu codé d'un canal s'ajoute à ceux des canaux précédents du
pixel, ce qui annule les canaux liés par une somme constante (poids du splat :
`c0 + c1 + c2 = 255`) ; l'encodeur garde le meilleur des deux modes. La géométrie
de chaque type de fichier est dans `RASTERS` (`tools/release/publish.py`) ; un
fichier dont la taille ne correspond pas garde les codecs génériques. Découpé en
blocs (§4.5), un raster l'est par lignes entières : chaque bloc reste une image.

Mesures sur des cellules réelles (taux de compression, avant → après) : splat
1,8 → 4,2 ; relief 1,8 → 3,3 ; forêt 1,2-7 → 2-11 ; herbe 1,3-1,6 → 1,4-1,7.
Monde complet estimé : ≈ 28 Go → ≈ 18 Go à télécharger pour une installation
neuve. Décodage : 25 à 80 Mo/s par fil.

**Recompression (une fois, après l'ajout d'un codec)** : les objets déjà publiés
ne sont jamais recompressés (réutilisation par empreinte). Pour que les nouvelles
installations profitent d'un nouveau codec : *Actions → Build Linux → Run
workflow* (main), case **repack_world** ; la couche monde est régénérée puis
entièrement recompressée et republiée (≈ 18 Go envoyés, environ 1 h de plus), puis
publiée sur le canal test comme d'habitude. Les joueurs déjà installés ne
retéléchargent rien (les fichiers sont identiques, seule leur compression change). Le
décodeur vérifie toutes les bornes (inégalité de Kraft, longueurs, distances) :
un objet corrompu échoue proprement, et le SHA-256 du fichier tranche toujours.


### 4.5 Correctifs par blocs (A2)

Un fichier d'au moins 2 Mio (`BLOCK_MIN_SIZE` de `publish.py`, couches binaires,
données et monde ; jamais le launcher ni `version.txt`) est découpé en blocs
(`src/launcher/core/Chunking.h`), chaque bloc étant un objet compressé à part :

- **par le contenu** (CDC, hachage « gear » à la FastCDC ; blocs de 256 Kio à
  4 Mio, 1 Mio en moyenne) : une insertion ou une suppression ne change que les
  blocs voisins ;
- **fixe** (1 Mio, aligné) pour les rasters 16 bits `.r16h`, modifiés en place,
  dont le codec Delta16 exige un alignement pair.

L'entrée `k` du manifeste pointe vers la **recette**, objet stocké tel quel
(codec 0) : `#lcdlln-recipe 1` puis une ligne par bloc, dans l'ordre du fichier :

`taille  sha256  paquet  offset  taille_compressée  codec`

La publication écrit les recettes d'une couche ensemble, en fin de paquet (une
seule requête pour toutes). Côté CI, `chunks.tsv` (`#lcdlln-chunks 1`,
`sha256  taille  paquet  offset  taille_compressée  codec`) recense les blocs déjà
publiés : un bloc inchangé n'est jamais republié. La couche monde écrit ses
nouveaux blocs dans `layer-gen-<sha>.chunks.tsv`, fusionné dans `chunks.tsv` par
la publication de la version.

Côté joueur, le launcher reconstruit le fichier dans son `.lcdlln-new` : chaque
bloc est cherché dans l'ancienne version installée (même position, ou même bloc
CDC), sinon téléchargé par plages contiguës, décompressé et contrôlé ; le fichier
entier est contrôlé à la fin par le SHA-256 du manifeste. Les garanties restent
celles des fichiers simples (bascule en fin de mise à jour, reprise, refus d'un
objet altéré). Avant la mise à jour, le volume affiché est un majorant
(« jusqu'à … à télécharger »).

Exemples mesurés par les tests (données aléatoires, pire cas pour la compression) :
7 octets insérés au milieu d'un fichier de 6 Mio et 1 000 octets modifiés dans un
raster de 5 Mio → 3,3 Mo téléchargés au lieu de 11,5 Mo.

### 4.6 Nettoyage du stockage (`release-prune.yml`)

Chaque publication ajoute des paquets ; ceux des anciennes versions restent
référencés tant qu'une version conservée les utilise. Le nettoyage est **manuel**
(Actions → « Release client (nettoyage) » → Run workflow, décision du 01/12/2026) :

- **conservés** : les builds des canaux test et live, plus `keep` builds précédents
  (3 par défaut : retour arrière possible avec « Release client (live) ») ; les
  couches monde dont tous les paquets restent, et celles d'un commit pas encore
  publié ;
- **calcul** : un paquet est gardé s'il porte un objet d'un manifeste conservé ou
  un bloc d'une de ses recettes (recettes lues par requêtes partielles), ou le
  launcher d'un build conservé ;
- **simulation par défaut** : le bilan (paquets et Go supprimés, couches, manifestes)
  s'affiche dans le résumé du run ; cocher « apply » pour supprimer ;
- **ordre sûr** : `chunks.tsv` (blocs des recettes conservées d'abord) et
  `state.json` (builds retirés, que `promote` refuse alors) sont réécrits avant
  toute suppression ; puis couches, modèles de canal, launchers, manifestes et
  paquets inutilisés sont supprimés. Le run refuse de démarrer, et de supprimer,
  pendant un Build Linux ou une publication sur main.

Un joueur n'est pas concerné : le launcher ne lit que le manifeste du canal en
ligne, toujours conservé. Après un nettoyage, une couche monde supprimée ne peut
plus être reprise du cache : Build Linux le signale (relancer avec « regen_world »).

## 5. Fichiers jamais livrés au joueur

Lus seulement par le serveur (vérifié dans `src/client` et `src/shared`) :
`secret_places.json`, `spawners.json`, `passages.json`, `sea_lines.json`,
`portals.json`, `gathering_nodes.json`, `instance_templates.json`, `instance_entries.json`,
`jump_challenges.json` (v1.0.148 : défis de saut, exploit secret), `mechanisms.json`
(objets à deux états) et `encounters.json` (rencontres de boss), tous deux du 07/12/2026, et
`quest_spots.json` (points et objets de quête, 08/12/2026), `quest_routes.json` (trajets
d'escorte et gardes d'infiltration, 09/12/2026) et `operations.json` (opérations
multifactions : missions et objet unique, 10/12/2026). Liste unique dans
`tools/release/publish.py` (`SERVER_ONLY`) et `.github/scripts/package-windows.ps1`
(`$ServerOnlyFiles`) — **à tenir alignées**. `publish.py` échoue si l'un d'eux
apparaît dans une couche.

## 6. Comportement du launcher

- Fenêtre sans cadre Windows ; la bande de titre déplace la fenêtre ; palette
  `or_royal` du jeu ; police Segoe UI du système ; DPI respecté.
- Panneau gauche, deux onglets :
  - « Actualités » : 5 dernières annonces publiées depuis `/admin/news` du portail,
    lues à chaque ouverture sur `news_url` (`GET /api/news?format=tsv`, cache 5 min) :
    `#lcdlln-news 1` puis `date  titre  lien  texte` (tabulations), et une ligne
    `#image  adresse` par image (4 au plus ; ligne `#` ignorée par un launcher plus
    ancien). Le lien, s'il commence par `https://`, s'ouvre dans le navigateur
    (« En savoir plus »). Les images (PNG / JPEG, https seulement) s'affichent en
    vignettes ; un clic les agrandit dans le launcher (clic ou Échap pour fermer).
    Décodage par WIC (composant Windows), réduction à 1 600 px, cache disque
    `launcher_cache/news/` du dossier d'installation (fichiers non utilisés supprimés) ;
  - « Mises à jour » : 5 dernières modifications visibles par les joueurs (journal,
    mêmes entrées que l'accueil du portail).

  Sans actualité, ou si le portail ne répond pas, seul le journal s'affiche.
  `news_url` vient de la variable GitHub `LCDLLN_NEWS_URL` (défaut : portail de
  production) ; elle apparaît dans le canal à la publication suivante.
- Panneau droit : version installée / publiée, statut serveur (pastille), build
  du launcher. Le statut est relu toutes les 30 s (`status_url`, analyse dans
  `core/ServerStatus`) ; si le portail ne répond plus (redémarrage du serveur),
  la pastille passe à « Injoignable ». Une maintenance planifiée sur le portail
  (`/admin/maintenance`) est annoncée sous la pastille (« Maintenance prévue le … »
  puis « en cours jusqu'à … », heure locale, avec son message) ; pendant la
  maintenance, « Jouer » reste actif avec un avertissement (comptes de l'équipe).
- Installation dans le dossier du launcher, affiché dans l'interface avec un rappel avant la première installation (`launcher.ini`, `launcher_state.tsv`,
  `version.txt` à côté de `lcdlln.exe`).
- Téléchargement : objets regroupés en plages (trou ≤ 1 Mio, plage ≤ 64 Mio),
  4 requêtes simultanées, limite de débit réglable ; chaque fichier est écrit en
  `.lcdlln-new`, vérifié, puis tous sont renommés à la fin (aucun fichier à moitié
  écrit) ; reprise après coupure ; contrôle de l'espace disque (+ 1 Go de marge).
- Mise à jour du launcher : si son SHA-256 diffère du publié, il télécharge le
  nouveau, se renomme en `.old`, installe le nouveau et redémarre avant de
  toucher au jeu. `--no-self-update` pour un launcher de développement. Le
  launcher n'est republié que si `src/launcher/` change (binaire non reproductible).
- Paramètres : canal (Live / Test), limite de débit, fermeture au lancement du
  jeu, « Vérifier et réparer ».
- Hors ligne : si le canal est injoignable, le jeu installé reste jouable.

## 7. Compatibilité client / serveur (LAUNCHER.19)

- `AUTH_REQUEST` porte un bloc optionnel de 7 octets : `u32 client_build`,
  `u16 protocol_version` (`kProtocolVersion`), `u8 channel` (0 inconnu, 1 live,
  2 test). Un ancien Master l'ignore ; un ancien client (sans bloc) est accepté.
- Le Master refuse, après vérification du mot de passe :
  - `CLIENT_OUTDATED` (105) si `protocol_version` ≠ son `kProtocolVersion` ;
  - `CHANNEL_RESTRICTED` (106) si le canal est `test` et le compte sous
    GameMaster (barrière d'usage : le canal est déclaré par le client).
- `version_gate` de `AUTH_RESPONSE` vaut désormais `kProtocolVersion` du serveur.
- Le client lit `version.txt` (écrit par la publication) et le canal passé par le
  launcher (`--launcher-channel=`), puis affiche un message dédié
  (`auth.error.client_outdated`, `auth.error.channel_restricted`).
- **Conséquence** : tout changement de `kProtocolVersion` impose le redéploiement
  du serveur en même temps que la publication du client (règle CLAUDE.md).

## 8. Mise en service (à faire une fois)

Sans clé, tout compile et la CI reste verte, mais rien n'est publié (avertissement
dans les journaux) et le launcher affiche « Launcher de développement ».

1. **Créer la clé de signature** (PowerShell, OpenSSL fourni avec Git for Windows ;
   n'affiche rien de secret) :

   ```powershell
   & "C:\Program Files\Git\usr\bin\openssl.exe" ecparam -name prime256v1 -genkey -noout -out "$env:USERPROFILE\lcdlln_release_signing.pem"
   ```

   Conserver une copie de ce fichier dans le coffre (Vault / OpenBao) : **perdre la
   clé impose de redistribuer le launcher** (la clé publique y est compilée).

2. **L'enregistrer comme secret du dépôt** : GitHub → *Settings → Secrets and
   variables → Actions → New repository secret*, nom
   `LCDLLN_RELEASE_SIGNING_KEY`, valeur = contenu complet du fichier `.pem`.
   (Avec GitHub CLI : `Get-Content "$env:USERPROFILE\lcdlln_release_signing.pem" -Raw | gh secret set LCDLLN_RELEASE_SIGNING_KEY -R tips-of-mine/LCDLLN-test`.)

3. *(Facultatif)* variable de dépôt `LCDLLN_STATUS_URL` si le portail n'est pas
   `https://lcdlln-portal.tips-of-mine.com` (défaut :
   `https://lcdlln-portal.tips-of-mine.com/api/server-status`).

4. Relancer *Actions → Build Windows → Run workflow* sur main (sans cocher
   « full_package ») : le launcher est recompilé avec la clé publique, puis
   *Release client (test)* publie automatiquement. Inutile de relancer Build Linux :
   la couche monde déjà publiée pour un commit ancêtre est reprise. La première
   publication envoie tout (≈ 18 à 21 Go compressés) ; les suivantes, seulement ce qui
   change. Un artefact dont le launcher n'embarque pas la clé n'est jamais publié.

5. Portail : redéployer (nouvelles routes) ; maintenances planifiées depuis
   `/admin/maintenance` (ou variable `LCDLLN_MAINTENANCE=1`, voir `web-portal/README.md`).

6. Live : *Actions → Release client (live) → Run workflow* (build vide = dernier
   build test). Le lien « Télécharger le jeu » du portail pointe alors sur
   `channel-live/lcdlln_launcher.exe`.

## 9. Dépannage

| Symptôme | Cause probable |
|---|---|
| « Launcher de développement : clé de signature absente » | Secret absent au moment du build Windows |
| « Fichier de mise à jour refusé (signature invalide) » | Clé de signature changée : redistribuer le launcher |
| « Serveur de mise à jour injoignable » | Pas de réseau, proxy, ou canal jamais publié |
| « remplacement impossible (jeu ouvert ?) » | Fermer le jeu puis « Réessayer » |
| Release client (test) : « aucune couche monde disponible » | Première publication sans génération : relancer Build Linux sur main |
| Release client (test) : « première publication sans artefact client » | Relancer Build Windows sur main |
| Release client (test) : « launcher … compilé sans la clé de signature » | Artefact antérieur au secret : relancer Build Windows sur main |
| « recette illisible » / « bloc illisible » | Objet altéré ou paquet tronqué : « Réessayer » ; si cela persiste, republier (relancer Build Windows sur main) |
| Message « client n'est plus à jour » en jeu | Protocole changé : relancer le launcher (et vérifier que le serveur est redéployé) |
