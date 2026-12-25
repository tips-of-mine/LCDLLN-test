# Lore et bande dessinée — confrontation tome par tome

Ce document trace les corrections apportées au fichier de lore
`legacy/world-builder-html/lune-noire-data-v20.json` (et à sa copie identique
`lune-noire-data.json`) après lecture des albums *Les Chroniques de la Lune Noire*,
ainsi que les décisions de placement reportées dans le monde jouable
(`game/data/world/royaumes/world_master.json`). Il complète
[`ROYAUMES.md`](ROYAUMES.md), qui décrit le générateur du monde.

## 0. Ce qui fait foi

Tout ce qui fait foi est inscrit dans le JSON (`regles_transverses`, catégorie `canon`, ids dans
`meta.canon`, v1.0.57) : `regle_canon_corpus`, `regle_canon_priorite_sources`, `regle_canon_epoque_jeu`,
`regle_canon_calendrier`, `regle_canon_etiquettes`, `regle_canon_registre_decisions` (index de toutes les décisions du propriétaire).
- **Corpus** : Tome 0, Tomes 1 à 14, « L'Empire de la Négation », Methraton 1-3, Arcanes 1-5 ; les tomes 15 et suivants sont exclus (exceptions : Enfers et dragons de Xygga en v1.0.81, peuples lointains et Ophidiens en v1.0.82 ; 16.10, 16.11).
- **Priorité** : [DÉCISION] > Tomes 0-14 > L'Empire de la Négation > Arcanes et Methraton ; [GD] comble les vides sans contredire ; [INFÉRÉ], [À VÉRIFIER] ne font pas foi.
- **Moment du jeu** : après la destruction de Kendrhir (T1, en reconstruction) et avant les destructions du T11 (donc aussi du T14) ; année unique, monde figé ; préquelles = passé ; THS limité à la section 10.3 (Q1).
- **Calendrier** : ère de l'Oblivion (an 0 = effacement de Methraton) ; année lunaire de 13 lunes de 28 jours + la Nuit de la Lune Noire ; noms [GD] à valider, année de jeu à fixer.
- **Nouvelle décision** : note `[DÉCISION] (v1.0.xx)` sur la fiche, puis entrée au registre. Script reproductible : `lore_canon.py` (appliqué au fichier v1.0.56).

## 1. Conventions

| Étiquette | Sens |
|---|---|
| `[BD-Tn]` | Fait lu dans l'album n (texte ou image). |
| `[DÉDUCTION]` | Conclusion tirée de plusieurs indices concordants de la BD, indices cités. |
| `[HYPOTHÈSE]` | Lecture plausible, non confirmée : à vérifier dans les tomes suivants. |
| `[INFÉRÉ]` | Choix de conception (cellule, nom repris de `carte_export.json`, emplacement) faute d'indication dans la BD. |
| `[GD]` / `[GAMEPLAY]` | Ajout de game design, sans source BD. |
| `[À VÉRIFIER BD-Tn]` | Donnée antérieure conservée mais contredite par un autre tome. |

- **Références de page** : numéro de page **imprimée** de l'album ; le numéro de planche
  vaut la page imprimée moins 4 (T2). Au T1 : « Page X (p.Y BD) », X = page du PDF.
- **Aucune suppression sans justification** : une note fausse est retirée seulement si la
  BD la contredit, et une note de remplacement explique la correction.
- **Fusions** : quand deux fiches désignent le même personnage, la fiche conservée reçoit
  les notes de l'autre et une note `[v1.0.xx] Fusion de …` ; les références sont repointées.
- **Validation** : après toute modification, `tools/lore/generate_city_services.py`
  (régénère les PNJ de service : une écurie par route de type `road`) puis
  `validate_city_services.py` et `generate_city_services.py --check` (CI
  `lore-city-services.yml`). Les deux fichiers JSON doivent rester identiques.

## 2. Tome 1 — « Le Signe des Ténèbres » (v1.0.44 à v1.0.49)

| Version | Corrections |
|---|---|
| 1.0.44 | Graphie **Kendrhir** partout ; `char_seigneur_kendrhi` → `char_grand_mage_kendrhir` ; locuteurs des dialogues ; fusions de doublons ; références orphelines (`char_oracle*`, `char_feydriva`). |
| 1.0.45 | Kendrhir déplacée au sud de la Faille de Kashogs (N015_E012, sur une falaise, pas face à la mer) ; Tbarak, Klindor, Hazol dans les Marches ; **Ekvhitorn** (S005_W004) reprend la ligne maritime et la quête de la baie. |
| 1.0.46 | Intérieur de Kendrhir : 19 PNJ de service placés, PNJ d'ambiance. |
| 1.0.47 | Kendrhir **en reconstruction** (après le T1) — état `reconstruction` du générateur. |
| 1.0.48 | Marches étendues au nord de la Faille ; itinéraire complet de la horde (carte p.25) : Tbarak → Klindor → Hazol → **Mhorgad** → **Dhunfal** → Faille → Kendrhir. |
| 1.0.49 | Lieux mineurs : Forêt de la Rencontre (N012_E008), **Hayvekh** (N018_E013, ruine), Camp de l'Étang (N018_E012), Champ de la Première Bataille (N018_E011), **Askhrof** (N017_E012, ruine). |
| 1.0.50 | Restes du T1 : 10 butins orphelins des créatures du T1 créés ; extrémités des routes 000003, 000020, 000058 resynchronisées sur la nouvelle cellule de Kendrhir ; `companion_pilou_ou_face` → `companion_pilou`. |
| 1.0.142 | Kendrhir d'après les p.23 à 42 du PDF : enceinte, donjon, bâti et restes du siège (§16.68) ; références [T1-Pxxx] des décors réalignées sur le PDF. |

## 3. Tome 2 — « Le Vent des Dragons » (v1.0.50)

### 3.1 Identités tranchées par la BD

| Question | Réponse | Preuve |
|---|---|---|
| Fey et Feidreiva | **Même personne** : « Fey » est le surnom. `char_fey` et `companion_fey_t2` fusionnés. | « Vas-y, Fey ! » (p.8) ; Wismerhill à sa compagne : « Non, Feidreiva ! » (p.31). |
| Pilou | **Surnom de Pile-ou-Face**. `companion_pilou` renommé « Pile-ou-Face (Pilou) ». | « Ça suffit, Pilou ! » (p.8), « 500 piécettes pour Pilou ! » (p.10). |
| Gunther / Gunthar | **Gunthar**, commandeur de l'Ordre. `char_gunther_t5` fusionné dans `char_maitre_gunthar_t8`. | « Quand est-il parti, commandeur Gunthar ? » (p.34). |
| Fratus / Frater Sinister | Même personnage ; « Frater » est employé comme titre. | p.28 (comte Fratus) et pp.32-34 (Grand Maître Frater). |
| Frère de Nasha | **Goum**, son jumeau de 7 ans transformé par un mage. Murata est le vainqueur de l'arène. | pp.9, 15. Quête renommée `quest_t2_liberation_goum`. |
| Maître des Dragons | **Lord Drakkhurst** (`char_lord_drakkhurst`, nouveau), monté sur Dracchennauknh, tué avec son dragon. | pp.29, 39-42. |
| « Drakkahen » | Premier mot du message draconique (terme d'adresse) ; `char_drakkahen` reste le dragon impérial du T4. | p.29. |
| Greldinard | Lord Greldinard = Baron de Moork [DÉDUCTION]. | « Excellent, Baron ! » (p.38). |
| Desdémone | Démone (`race_demon`) ; sa direction « à l'ouest » est un piège. | p.26. |

### 3.2 Lieux et carte

| Lieu | Cellule | Décision |
|---|---|---|
| Mont des Neuf Pics | **N007_E005** | [INFÉRÉ] seule cellule lacustre libre entre Feyhin et Magistrya ; POI `poi_mont_neuf_pics` ; « hôtel au sommet » lu « autel ». |
| L'Atmosphère | S001_W003 | [DÉDUCTION] = entrée de la Passe des Dragons (paroi en visage, p.27) ; POI `poi_atmosphere`. |
| Palais du Maître des Dragons | S003_W004 | = « Palais abandonné de la Passe » (`zone_palais_abandonne_passe`, POI existant). |
| Feyhin Lokcthat ↔ Magistrya | — | Route 000117 ajoutée (panneau p.19) ; une écurie de plus dans chaque ville. |
| Magistrya | N003_W003 | Ville **tout en hauteur** : prévoir de très nombreux escaliers [GD] ; l'arène est à Feyhin, pas à Magistrya. v1.0.143 : ville-tour au milieu du lac, aiguille de 600 m, bâtiments empilés et cages d'escalier (§16.69). v1.0.148 : lac de 320 m, commerces dans les étages, plongeoir (§16.74). |
| Passe → Oracle | — | Positions conservées ; l'indication « à l'ouest » de Desdémone est notée non fiable. |

### 3.3 Autres corrections

- Dialogues : locuteurs du défi de la Passe et de la scène de Desdémone ; « prêtre des
  vents » (et non « prince ») dans l'initiation.
- Chronologie : 6 évènements T2 corrigés ; ajouts `event_t2_rapport_urmarcht`,
  `event_t2_conjuration_altenberg`, `event_t2_ambassade_massacree`.
- Nouveau personnage `char_orkhan_t2` (envoyé de Frater Sinister) ; nouvel arc
  `arc_t02_vent_des_dragons`.
- Région Drach : « Grands **Vers** », « sept régions », terme « drachen ».
- Feyhin : pont de **pierre** à arches ; « Dzorak » est un juron, pas un personnage.

## 4. Tome 3 — « La Marque des Démons » (v1.0.51)

Références : `pl.N` = numéro de planche imprimé au T3, qui vaut la page du PDF moins 2.
Les références T3 plus anciennes du lore (v1.0.3, « p.N ») suivent la page du PDF.

### 4.1 Identités tranchées par la BD

| Question | Réponse | Preuve |
|---|---|---|
| Goum | **Colosse humain**, jumeau de Nasha (T2). Notes « petite créature noire », « gobelin », « Discrétion (petite taille) » retirées ; son armure naine porte une **nacelle blindée pour Nasha** (butin `item_goum_armor_naine` créé). | « L'armure faite pour Goum et sa sœur était un bijou » (pl.18). |
| Œuf et dragonnet | L'œuf vert est celui de **Pile-ou-Face** ; le dragonnet **Kruikna** s'attache à **Nasha**. `companion_dragon_pilou` fusionné dans `companion_kruikna`. | « Mon bébé, enfin ! » (Pile-ou-Face), « Moi trop gentille, dragounet joli » (Nasha), pl.27. |
| Dialogue de l'éclosion | Locuteurs rétablis (Feidreiva, Wismerhill, Pile-ou-Face, Kruikna, Nasha) ; la succube n'est pas dans la scène. | pl.27. |
| Haazheel Thorn | **Vieillard au turban vert et rouge**, gemme verte au front, yeux lumineux, griffes ; ancien visuel (cheveux blonds) marqué `[À VÉRIFIER BD-T3]`. | pl.19, 38-39. |
| Succube | **Desdémone** (T2) et la succube du T3 ne font qu'une [DÉDUCTION] ; fiche unique `char_succubus` « **Hellavnnea (la Succube)** », `char_desdemone` fusionnée ; elle appartenait à Haazheel. | Rousse aux yeux verts, boucle verte, « Mon amant est vengé ! » (pl.31-32) ; « Je perds une succube » (pl.39). |
| Empereur | L'Empereur du T1 est **Haghendorf** [DÉDUCTION] : `char_emperor_lhynn_t1` fusionné dans `char_haghendorf`. | Cheveux gris, couronne à gemme, nommé par les conjurés (pl.19-23). |
| Hizin | Alias « **Hizim** » (graphie T3), un Menthat. | pl.4. |
| Baron de Mhoorkh | Graphie T3 du Baron de Moork = **Greldinard**. | pl.21. |
| Prince Draakh | Conjuré du T3 ; lien avec le Prince Brakkh du T4 laissé en [HYPOTHÈSE]. | pl.23. |
| Garundel | Tué avec ses fils dans la charge du groupe ; **la BD ne dit pas qui l'a tué** (« Tué par Ghorghor » retiré). | pl.41-42. |
| Ghorghor Bey | Revient au camp de l'Oracle « n'étant pas parmi les morts » ; la mention d'un anneau est retirée de la quête. | pl.7-10. |

### 4.2 Trajet du T3 et carte

Trajet continu, du nord-ouest au sud-est puis retour vers l'ouest : Camp de l'Oracle
(N000_E000) → **Ghrunke Dash** (S007_E016, inchangée : ville de départ des nains) →
forêt des lutins → **village fantôme** (S003_E006) → **fief de Garundel** (S001_E004).

| Lieu | Cellule | Décision |
|---|---|---|
| Ghrunke Dash | S007_E016 | Cellule reportée dans le lore ; animosité nains/elfes marquée `[À VÉRIFIER BD-T3]`. |
| Village fantôme | **S003_E006** (au lieu de N010_W004) | [INFÉRÉ] Cellule de forêt passée en **marais** (grille `%`, terrain `swamp`) ; les villageois renouvellent leur sang, le piège est celui d'Urmarcht [DÉDUCTION]. |
| Fief de Garundel | S001_E004 | `lieu_garundel_estate` (S002_E007) fusionné : les routes 000012, 000013, 000018 partent du fief. |
| Routes | — | 000118 Camp de l'Oracle → Ghrunke Dash, 000119 Ghrunke Dash → fief de Garundel ; une écurie de plus à chaque bout (921 PNJ de service). |
| Lhynn | N001_W010 | Inchangée ; voir les questions ouvertes. **v1.0.127 : déplacée en N001_W011, au bord de la mer (§16.53).** |

### 4.3 Autres corrections

- Chronologie : 8 évènements du T3 (`event_t3_coeur_oracle` à `event_t3_fief_garundel`).
- Nouvel arc `arc_t03_marque_des_demons` reliant les 10 quêtes du T3.
- Quêtes : Iaun Reith est égaré par les lutins (et non immunisé) ; rôle des villageois du
  village fantôme ; retour de Ghorghor sans anneau.
- Notes T3 ajoutées : Fratus Sinister (Lhynn, conjuration), six conjurés (répliques
  pl.23), Feidreiva (disparition), Kruikna, Nasha, Pile-ou-Face, Iaun Reith.

## 5. Carte du monde agrandie et densifiée (v1.0.52)

Choix de conception [INFÉRÉ], sans source BD sauf mention : le continent était coupé
net par les bords nord (N018), sud (S014) et est (E020) de la carte. Il est refermé par
une côte, et l'intérieur reçoit les villes du lore qui n'existaient pas encore dans le
monde jouable.

### 5.1 Grille

| Élément | Avant | Après |
|---|---|---|
| Carte du lore (`WorldCells.h`, `cells` du lore) | N018→S014 × W019→E020 (33 × 40) | **N023→S018 × W019→E026** (42 × 46) |
| Grille du master (`grid.rows`) | 33 × 44 (W021→E022) | **42 × 50** (W021→E028, 2 colonnes de marge de chaque côté) |
| Grille d'intérêt du shard (`kCellWorldHalfExtentMeters`) | ±210 km | **±270 km** |

| Terres ajoutées | Cellules | Contenu |
|---|---|---|
| Extrême nord des **Terres des Gigantomorphes** | N019–N023, E009–E023 | Collines, forêt boréale, monts et sommets enneigés, côte. Le lore situe les Géants de froid à l'extrême nord ([HS], région `terres_des_gigantomorphes`). |
| **Rivage des Géants** | E021–E025, N018→S014 | Côte orientale : plaines, forêts, terres arides, montagnes naines jusqu'à la mer. Le lore repousse les géants vers le nord et l'est ([HS]). |
| **Confins du Midi** | S015–S018 | Plaines, chaîne du désert prolongée, terres arides, côte sud. |

Nouveau code de grille `p` = `plain_with_lake` (déjà dans `terrain_types` du lore),
traité par le générateur comme une plaine qui porte un lac.

### 5.2 Cohérence monde jouable ↔ lore

- **23 cellules** du lore, plus récentes que le master, sont reportées sur la grille :
  16 lisières (v1.0.29), île de Dyprokh en N012_E002-E003 (v1.0.36), côtes
  S006_W004 et S006_W007, rivière de Feyhin en N008_E007.
- **Millway, Stonemark, Ridgeholt** sont retirées du master : elles avaient été
  supprimées du lore (v1.0.29-1.0.30).
- **Ghulvathan** reste en N009_E011 dans le master (ville de départ des orcs), alors que le
  lore la place en N012_E012 (v1.0.40) : voir les questions ouvertes.

### 5.3 Villes

- **44 villes du lore** entrent dans le monde jouable : race déduite de la région, sauf
  factions humaines, ports du royaume Drach et Horkher (comté humain, BD-T6) ; faction
  reprise du lore.
- Le **palais du Maître des Dragons** reste un POI (`poi_palais_passe`). La Cité du Jade,
  la Nécropole du Jade et le Krak de Jhenner n'ont pas de cellule et restent hors carte.
- Noms : Unnamed-64 → **Runhkar**, Unnamed-143 → **Klaerhin** (noms libres de
  `carte_export.json`).
- **Dhemorr** passe de N014_E016 (cellule de Hoengardt) à N014_E017.
- **10 villes** sont créées sur les nouvelles terres : Khaldhol, Vernhild, Dhraegtun,
  Shtenbrak, Ryvaldh (port à l'embouchure de la rivière de Rhivkhar), Grhavelt,
  Dhuzvelt, Ghrondak (nains), Faervosk, Thysskar.
- Le master compte **90 agglomérations** et le lore 93 villes (1 008 PNJ de service).
- Nouveaux POI : Haawling Spines (N002_E006), cratère du volcan (S008_E014), entrée des
  Abysses (S008_W005) ; genres `volcan` et `gouffre` ajoutés au client.

### 5.4 Eau, forêts, champs

- **Rivières** : de Rhivkhar (N010_E019 → Rhivkhar → Ryvaldh, mer orientale) et de
  Suthvarn (S013_E006 → Suthvarn → mer du sud).
- **Lacs de plaine** : Klehrwath (S014_E014), Hilvakh (N010_E017), Mhillenz
  (S002_E002), Nakhtvar (N001_E012), Mhordaal (S011_E021).
- **Forêts** (avec lisières) : Vlakmorh (N007–N005, E016–E018), Harndrecht
  (S005–S006, W010–W008), Melvhord (S011–S012, E001–E003), Landes (N016–N015,
  E019–E020) ; **marais des landes** en N013_E017.
- **Champs cultivés** autour de toutes les agglomérations habitées : 2 à 4 petits champs
  par hameau ou village (comme avant), 4 à 6 grandes parcelles par ville, grande ville,
  forteresse ou capitale.

## 6. Tomes 4 à 6 — « Quand sifflent les serpents », « La Danse écarlate », « La Couronne des ombres » (v1.0.53)

Références : T4 `pl.N` = planche imprimée (page du PDF moins 2) ; T5 et T6 `p.N` = page
imprimée (page du PDF plus 2).

### 6.1 Identités et graphies tranchées par la BD

| Question | Réponse | Preuve |
|---|---|---|
| Succube | Graphie **Hellaynnea** (confirmée sur l'album) ; « Hellavnnea » remplacée dans tous les textes, identifiants inchangés (`char_succubus`, `hellavnnea_la_succube`…). | « Hellaynnea ça suffit ! » (T5 p.9). |
| Esmeralda | **Apparence** prise par Hellaynnea pour vider l'âme d'un homme blond anonyme de Moork ; `char_esmeralda_succubus` fusionnée dans `char_succubus`. La victime n'est **pas** Fratus. | T6 p.22-25 ; Fratus repart vers Altenberg (p.13) et reparaît p.48. |
| « Grand Maître Lion » | C'est **Fratus Sinister** : `char_grand_maitre_lion` fusionné dans `char_fratus_sinister`, dialogue et règle repointés. Les deux « discrets observateurs » sont **Haazheel et Greldinard**. | T6 p.48. |
| Titan de Tsaroth | **Haazheel** se transforme en titan à quatre bras ; Wismerhill n'engage pas la Garde Noire. `creature_titan_wismerhill` renommée (identifiant inchangé), note fausse de Wismerhill retirée. | T5 p.39, 43-46. |
| Conseil de Moork | **Selinporf**, **Pharix**, **Hokhost** (au lieu de Selindorf, Dharix, Hokhosi). | T6 p.30. |
| Dragonnet | Wismerhill l'appelle **« Krukh »** (et non « Kruki »). | T6 p.21. |
| Urmarcht | Graphie « Urmacht » aux T4-T5, notée sans renommage. | T4 pl.15, 17 ; T5 p.11. |
| Pilou au T5 | C'est **Pile-ou-Face** (crinière noire, oreilles pointues), pas un goblinoïde. | T5 p.27. |
| Garundel | Vassal d'Haazheel, « un Dvorak » (sans doute Dzorak). | T4 pl.13. |
| Autres | Sysigie (et non « Sysgié »), Serpent « Hérault », alias « Dis » de Dys, garde Gaspard, Nasha « Pépette », « sire Cédric ». | T4 pl.9, 20, 36 ; T6 p.32, 51. |

### 6.2 Lieux

| Lieu | Décision |
|---|---|
| Tsaroth (`ville_tsaroth`) | **Sans service** (« lieu désolé et loin de tout », T5 p.23) : 6 PNJ de service retirés, cellule S009_E011 reportée. Le camp de départ des Démons reste dans `world_master.json` en attendant son déplacement (voir 9). |
| Faille de Tsaroth | Tenue par la **Lune Noire** (et non la Lumière), cellule S009_E011. |
| Krak de Jhenner | Ne « donne » plus « accès à la Faille » : il tombe avant la citadelle impériale, dernier obstacle (T5 p.22-23). |
| Nouveaux lieux | `lieu_passe_heniak`, `lieu_citadelle_imperiale_tsaroth`, `lieu_palais_lune_noire_reflet` (tour et arche verte au bout de la baronnie de Moork), `lieu_palais_lune_noire_lunaire` (hors carte). |
| Moork | Baronnie de Greldinard puis de Wismerhill ; le palais d'Haazheel est sur la Lune (T6 p.33-34). |
| Sysigie | Biome montagnard, au-dessus d'une mer de nuages (remplacé en v1.0.54 : île fluviale, voir 7.2). |
| Horkher | Notes des cartes du T6 (Horkher au-dessus de Moork, cohérent avec N006_E014) et du titre « duc des Marches ». |

### 6.3 Frise et règles

- 9 évènements corrigés : dénonciation de Fratus par son agent double, massacre orkh (sans
  Fratus), serment de Wismerhill (pas encore baron ; Garde Noire 500 + 3 000), bataille de
  Tsaroth (titan = Haazheel, défaite mise en scène), retour à Moork, succube et âme
  solitaire, palais lunaire, observateurs Haazheel et Greldinard (2 évènements).
- 2 évènements ajoutés : chute du Krak de Jhenner, villes qui se rendent (Arthus, Shamballeau).
- Plan de bataille de Tsaroth réaligné sur la carte de T5 p.34 (le « commandeur roux »
  n'existe pas).
- Quête `quest_esmeralda_succube_t6` : les joueurs découvrent qu'Esmeralda est la succube du baron.
- Tomes des personnages normalisés en `tNN` ; T4-T6 ajoutés aux fiches concernées.

## 7. Tomes 7 à 14 — de « De Vents, de Jade et de Jais » à « La Fin des Temps » (v1.0.54)

Albums : T7 « De Vents, de Jade et de Jais », T8 « Le Glaive de justice », T9 « Les Chants
de la négation », T10 « L'Aigle foudroyé », T11 « Ave Tenebrae », T12 « La Porte des
Enfers », T13 « La Prophétie », T14 « La Fin des Temps ». Références : T7 à T12 `p.N` =
page (planche) imprimée ; T13 et T14 `p.N` = page du PDF (aucun folio fiable). Script
reproductible : `lore_t7_14.py` (appliqué au fichier v1.0.53).

### 7.1 Identités et graphies tranchées par la BD

| Question | Réponse | Preuve |
|---|---|---|
| « Prince des Ténèbres (fils de Haazheel) » | C'est **Lucifer**, le **père** d'Haazheel : `char_prince_tenebres_t11` fusionné dans `char_lucifer_prince_tenebres` ; règle `regle_seuil_infernal_t11` corrigée (le sceptre de commande est remis à Haazheel). | « Voilà, mon père, c'est fait » (T11 p.35) ; « père d'Haazheel Thorn » (T12 p.7). |
| « Le Baron (aspirant Empereur) » | C'est **Fratus** (cache-œil) ; le « Baron » de Moork à qui il promet l'Empire est **Greldinard**. `char_baron_aspirant_t13` fusionné dans `char_fratus_sinister`, mort (`alive` faux). | T13 p.12-14 ; « Je suis un guerrier, pas un politicien ! » (Greldinard, p.12). |
| Pilou | **Surnom de Pile-ou-Face** : `char_pilou` (« sœur gobeline de Goum », morte) fusionné dans `char_pile_ou_face`. | T2 p.8, 10 ; T9 p.17 ; T14 p.36. |
| Serpent | Le « Serpent Hérault de Methrhton » (T4-T5) et le Serpent de Methraton (T9-T14) ne font qu'un [DÉDUCTION] : `char_methrhton_herald` fusionné dans `char_serpent_methraton`. | Même titre, même rôle d'observateur (T5 p.25, T10 p.16, T11 p.42). |
| « Fils de Lucifer » | C'est **Haazheel** qui le dit ; Haazheel ignore « de quel démon » descend Wismerhill, « enfant des Vents ». L'appel « Ton sang ! » vient des **esprits des vents**, pas de l'Oracle. Notes fausses de Wismerhill et de l'Oracle retirées. | T13 p.38-40. |
| Hellaynnea et sa fille | Les notes T13 de la fiche de la fille (`char_hellaynnea_t12`) concernaient la mère : déplacées vers `char_succubus`. | T13 p.7, 13-14, 40. |
| Bataille finale du T13 | Dans la **salle du trône du palais de Lhynn** [DÉDUCTION], pas à Moork (Haazheel y rassemble seulement son armée) : textes, zone `zone_moork_salle_trone_t13` et raid renommés (identifiants inchangés). | T13 p.6, 20-22 ; T14 p.5. |
| Fratus au T11 | Il **accompagne** Haazheel dans l'extermination d'une ville du Sud ; ni « royaume de Fratus » attaqué, ni âmes de Fratus dévorées. | T11 p.44. |
| Statuts | Morts : Haazheel (T13, âme dévorée T14), Fratus (T13), Urmacht (T12), Gunthar (T8). Vivants : le père de Wismerhill (mort simulée par Urmacht), Iaun Reith (« seul survivant », T10 p.30). | — |
| Répliques | « Finalement vous vivrez, Xhan » est de **Fratus** (T10 p.47) ; « Ce combat inepte n'est pas le mien ! » (Greldinard, T13 p.26) ; les démons lacérateurs sont ceux d'**Haazheel** (p.28). | — |
| Graphies | **Grhumpdeth** (lore « Grhulnpdeth » corrigé ; « Grumpedth » au T7), **Hellwelkin** (lore « Hellvekkin »), Lame du **Feu** Solaire (lore « Feli »), Methraton (sans accent). Notées sans renommage : Hellaynea (T7), Dharix (T7, Pharix au T6), Syzigie (T8), Haazeel (T9), HAAGHENDORFF (T10), Urmacht, Heusgly (forteresse naine, T11), Oghan (T12), Feyhin Lockthat et Magistra (T14), Der Hem Shelbem (ville du lore « Der hem Shelsem », alias ajouté). | — |
| Auberge de Dis | « l'Auroch Assoiffé » (lecture retenue) en alias de « l'Auroch Assomé » (ancienne lecture). | T4 pl.17. |

### 7.2 Lieux

| Lieu | Décision |
|---|---|
| Lhynn | **Décision du propriétaire** : au bord de l'océan / la mer de l'ouest, pas d'un lac. Le « lac » des vues T3, T11 p.38 et T14 p.25-33 est la baie en fjord ; « dernier coucher de soleil sur la mer » (T14 p.40). |
| Sysigie (alias Syzygie) | **Décision du propriétaire** : cité sur une **île au milieu d'un grand fleuve** ; le brouillard fréquent sur le fleuve produit la « cité dans les nuages » (T4, T10) ; île à tour-cathédrale (T9 p.39) ; la principauté est bordée de montagnes, accès par une gorge (T11). Biome, topographie et hydrographie corrigés ; projetée dans un autre plan au T11. |
| Horkher | Notes BD (T6) de la fiche `horker` (Harrodh, N004_E009) déplacées vers `city_horkher` (N006_E014). Harrodh reste une ville du jeu (`RENOMMAGES` du générateur). |
| Der Hem Shelbem | Province du Grand Sud, au sud de Moork ; on y affronte le prince mort-vivant archimage (la note « Dragon Rouge » est retirée). |
| Altenberg, Northind, Moork, Feyhin, Magistrya | Notes : Altenberg côtière au nord de Lhynn, démantelée (T11) ; Northind dans les marches nord-ouest ; Moork, Feyhin et Magistrya détruites au T14. |
| Nouveaux lieux | `lieu_temple_methraton_lhynn`, `lieu_port_franc`, `lieu_tharsulatis` (hors carte), `lieu_seuil_lhynn`, `lieu_defile_mordrek`, `lieu_grand_hall_nains`, `lieu_sanctuaire_chevaliers_dragons`, `lieu_ville_moros` — placés en v1.0.55 (section 8), sauf Tharsulatis. |
| « Empire du Jade » | **Aucun appui dans l'album T7** : ni Empire, ni cité, ni temple, ni seigneur « du Jade ». Conservé comme extension de jeu `[GD]` (voir 7.4). Les zones de « voyage mystique » sont les épreuves de l'initiation (p.22-27) ; la « Nécropole du Désert » est celle de Der Hem Shelbem. |

### 7.3 Frise et personnages

- T7 : 5 évènements « Jade » réécrits sur la BD (séjour à Lhynn, temple de Methraton,
  initiation, conseil des Vents, nécropole de Der Hem Shelbem) ; `event_t7_alliance_jade`
  marqué `[À VÉRIFIER]` ; 3 ajoutés (chute de Northind, palais lunaire, Fratus averti).
- T8 : 5 évènements ajoutés ; T9 : 6 évènements nommés et datés, 1 ajouté.
- T10 à T14 : les **85 fiches vides** de la frise (`tl_t10_*`, `timeline_t11_*`,
  `timeline_t12_*`, `tl_t13_*`, `tl_t14_*`) remplies, identifiants inchangés.
- Personnages ajoutés : Snippy (T7), Shenniterrann (dragon d'or de l'Empereur, T8-T10),
  le Haut Elfe et Turuk (T14). Tomes ajoutés aux fiches (115 entrées, format `tNN`) ;
  notes `[BD-Tn]` paginées ajoutées ou corrigées sur 46 fiches.

### 7.4 Décisions du propriétaire (05/11/2026)

| Sujet | Décision |
|---|---|
| Empire du Jade | Extension de jeu `[GD]` (territoire à ouvrir plus tard, ouverture au monde) : contenu conservé, notes passées en `[GD]`. Le T7 n'en montre rien. |
| Ascendances | Haazheel Thorn est le **fils de Lucifer** [BD-T12 p.7 ; T13 p.40 ; T14 p.7]. Wismerhill est le **fils de Pazuzu** (`char_pazuzu`) : règle `regle_wismerhill_fils_lucifer_t13` réécrite et compétence renommée « Forme Démoniaque — Fils de Pazuzu » (identifiants inchangés). |
| Époque du jeu | **Avant** les destructions des T11 et T14 : Altenberg, Sysigie, Moork, Feyhin Lokcthat et Magistrya restent intactes dans le monde jouable. |
| Pile-ou-Face, Goum | Pile-ou-Face est un **elfe** (sous-race à préciser), Goum un humain : tous deux retirés de `rule_gobelins_size_advantage`. |
| Orthographe | « L'hynn » → **Lhynn** et « Der hem Shelsem » → **Der Hem Shelbem** dans le lore, `world_master.json` et `factions.json` (identifiants inchangés). |
| Carte | Placement des nouveaux lieux, du fleuve de Sysigie et d'autres rivières et lacs : PR de carte à part. |

### 7.5 Points ouverts restants

Traités en v1.0.55 (section 8) : placements, fleuve de Sysigie, Haut Tharque = Meldrim, retour de
Parsifal, Kruikna / Cruik / dragon de Pilou, titre de Greldinard. Reste ouvert (section 17) : le nom
de la fille de Wismerhill.

## 8. Placements T7-T14 et fleuve de Sysigie (v1.0.55)

Placements des lieux des tomes 7 à 14 dans le lore (`cell`) et dans le monde jouable
(`world_master.json`). Script reproductible : `lore_v1055.py` (appliqué au fichier v1.0.54).

### 8.1 Lieux placés

| Lieu | Cellule | Monde jouable | Justification |
|---|---|---|---|
| Temple de Methraton (`lieu_temple_methraton_lhynn`) | N001_W010 → **N001_W011** (v1.0.127, §16.53) | POI `poi_temple_methraton` (`temple`) | **Décision du propriétaire** : dans Lhynn. |
| Seuil de Lhynn (`lieu_seuil_lhynn`) | N001_W010 → **N001_W011** (v1.0.127, §16.53) | POI `poi_seuil_lhynn` (`portail`, sans liaison) | **Décision du propriétaire** : près du palais de Lhynn (T14 p.26). |
| Forteresse naine d'Heusgly (ex-« d'Heusgly », v1.0.94) (`ville_forteresse_naine_heureux_t11`) | S006_E004 | forteresse naine déplacée de S004_W004 | **Décision du propriétaire** : refuge des neuf mères (T9 p.26) et forteresse « d'Heusgly » (T11 p.36). |
| Sanctuaire des Chevaliers Dragons (`lieu_sanctuaire_chevaliers_dragons`) | S003_W004 | POI `poi_sanctuaire_chevaliers_dragons` (`sanctuaire`) | **Décision du propriétaire** : case du palais du Maître des Dragons. |
| Hoengardt (`ville_hoengardt_t11`) | N014_E016 | cellule inchangée, type `ville` → `forteresse` (comme le lore) | [INFÉRÉ] Plaine au pied de la chaîne, dans la région des Marches du Nord ; l'armée non humaine doit y « remonter » (T11 p.25). |
| Port Franc (`lieu_port_franc`) | S003_W013 | POI `poi_port_franc` (`port`) | [INFÉRÉ] Plage de la côte ouest, ~40 km au sud de Lhynn : la flotte tharque vient de la mer de l'ouest (T10-T11) et le raz-de-marée tharque doit atteindre Lhynn (T14 p.40) ; Altenberg tient la côte au nord. |
| Défilé de Mordrek (`lieu_defile_mordrek`) | N016_E013 | POI `poi_defile_mordrek` (`defile`) | [INFÉRÉ] Chaîne (code `M`) des Marches du Nord, entre les Terres des Gigantomorphes (N019+) et le sud : les géants « descendaient vers Lhynn » (T14 p.28). |
| Moros (`lieu_ville_moros`) | N000_W007 | POI `poi_moros` (`cite`, ville non bâtie) | [INFÉRÉ] Aucune indication : plaine des Terres de l'Empereur (seigneur « félon » de l'Empire, T12 p.22). Intacte à l'époque du jeu. |
| Grand Hall des nains (`lieu_grand_hall_nains`) | S008_E014 | POI `poi_grand_hall_nains` (`salle`) | [INFÉRÉ] Sous le volcan (`poi_volcan_cratere`), à une case de Ghrunke Dash : salle sous un volcan, cité naine au pied du cratère (T14 p.39). |

- Plusieurs POI d'une même case (Lhynn, S003_W004, S008_E014) : le générateur les écarte
  d'un quart de tour autour de la ville de la case (ou de 400 m), sans changer les POI existants.
  Les POI restent hors du plateau urbain : temple et Seuil sont des marqueurs aux abords de Lhynn.
- Nouveaux genres de POI côté client (`PlaceKindLabel`) : `temple`, `sanctuaire`, `port`, `cite`,
  `defile`, `salle`.
- Aucune de ces cellules n'est générée par défaut (`generated_cells` inchangé).

### 8.2 Fleuve de Sysigie

**Décision du propriétaire** : Sysigie (N009_W011) est une île au milieu d'un grand fleuve.
**Mise à jour v1.0.56** (section 10, Q5 ; **annulée en v1.0.75**, voir §16.4) : la cité s'affichait « **Aurore** » (alias Sysigie, Syzygie ;
identifiant `ville_sysigie` inchangé), capitale de la principauté de Syzygie ; le grand fleuve traverse
le **lac de Syzygie**, au milieu duquel se trouve l'île. Tracé et grille ci-dessous inchangés.
Tracé [INFÉRÉ], nom provisoire « [à nommer] » (le propriétaire nommera fleuves, rivières et lacs) :

- source dans la lisière de la forêt occidentale (N006_W010), vers le nord par N007_W010
  (la rivière de N007_W011 s'y joint), N008_W011, **l'île de Sysigie** (N009_W011), N010_W011,
  N011_W011 ; embouchure dans la mer du nord en N012_W011 ;
- grille : N006_W010 et N007_W010 `t` → `R`, N008_W011 à N011_W011 `.` → `r` (lore : cellules
  `forest_with_river` / `plain_with_river`, `has_river`) ; lore : `hydrography.rivers` →
  `riv_fleuve_sysigie` ;
- monde jouable : nouvelle section `river_courses` du master (`fleuve_sysigie`, `width_m` 80,
  `island_city` `ville_sysigie`). Le générateur suit les centres des cases (le centre de la ville
  remplace celui de sa case), contourne les autres villes, ajoute de grands méandres, puis descend
  vers la mer depuis la case d'embouchure. Autour de l'île, le lit se divise en **deux bras**
  (~40 m) écartés d'environ 340 m du centre, hors du plateau urbain ; les routes les franchissent.
  Largeur ~50 m à la source, 80 m à l'embouchure.
- Limite : les lieux procéduraux de la rive opposée aux routes n'ont pas toujours de chemin local
  (avertissement « chemin impossible » du générateur dans N008_W011 à N011_W011).

### 8.3 Notes du propriétaire

| Sujet | Décision |
|---|---|
| Haut Tharque | **Est Meldrim**, Empereur de Tharque : `char_haut_tharque` (T9 p.44) fusionné dans `char_meldrim_t11` (T11 p.16-17) ; alias « le Haut Tharque » dans la description, tomes T9 et T11. |
| Enfants de Wismerhill | Plusieurs enfants (T12) ; « Elle s'appelle Hellaynnea, n'est-ce pas ? » (T12 p.7) reste à préciser. |
| Dragons | Kruikna (T3-T6), « Cruik » (T9 p.36) et le dragon bleu de Pilou (T11) sont **trois dragons différents** ; fiches non fusionnées, note ajoutée sur chacune. |
| Parsifal | Caché dans une cité au T12 (simplement plus montré) : son retour n'est pas une incohérence. |
| Greldinard | « Baron » (T10-T13) est l'appellation de la BD : aucun fief supplémentaire. |

## 9. Plans de référence

Plans vus du dessus (repères pleins = BD, en pointillés = lore placé) publiés comme
documents de conception : Kendrhir (en reconstruction), Feyhin Lokcthat, Magistrya,
puis Mont des Neuf Pics, l'Atmosphère, le palais du Maître des Dragons, Altenberg et
l'Oracle (extérieur) ; pour le T3 : Ghrunke Dash, Lhynn, le village fantôme (village et
marais) et le fief de Garundel (circulaire, douves, tour ronde, logis accolé).

## 10. Albums hors série (Tome 0, L'Empire de la Négation, Methraton 1-3, Arcanes 1-5) (v1.0.56)

Intégration des dix albums hors série. Les **25 propositions par défaut** soumises au propriétaire
sont toutes acceptées, plus un ajout du propriétaire (Ruines de Wismerhill sur la carte jouable).
Script reproductible : `lore_hs.py` (appliqué au fichier v1.0.55).

### 10.1 Albums et références

| Code | Album | Identifiant (`tomes_config`) | Référence | Époque |
|---|---|---|---|---|
| T00 | Tome 0 « En un jeu cruel » | `t00` | `[BD-T00 p.N]`, planche imprimée | avant T1 → seuil du T1 |
| THS | « L'Empire de la Négation » (encyclopédie illustrée) | `t_hs_empire` | `[BD-THS p.N]`, page imprimée | après T11, avant T13 |
| M1 | Methraton 1 « Le Serpent » | `t_hs_methraton1` | `[BD-M1 p.N]`, page du PDF | avant T1 |
| M2 | Methraton 2 « Le Crâne » | `t_hs_methraton2` | `[BD-M2 p.N]`, page du PDF | avant T1 (3000 ans après la chute de Methraton) |
| M3 | Methraton 3 « Pharaon » | `t_hs_methraton3` | `[BD-M3 p.N]`, page du PDF | avant T1 (au plus tard avant T4) |
| A1 | Arcanes 1 « Ghorghor Bey » | `t_hs_arcanes1` | `[BD-A1 p.N]`, folio imprimé | avant T1 → seuil du T1 |
| A2 | Arcanes 2 « Pile-ou-Face » | `t_hs_arcanes2` | `[BD-A2 pl.N]`, planche | avant T1 → seuil du T1 |
| A3 | Arcanes 3 « Parsifal » | `t_hs_arcanes3` | `[BD-A3 pl.N]`, planche | avant T1 |
| A4 | Arcanes 4 « Greldinard, première époque » | `t_hs_arcanes4` | `[BD-A4 p.N]`, page imprimée | avant T1 (longtemps) |
| A5 | Arcanes 5 « Greldinard, deuxième époque » | `t_hs_arcanes5` | `[BD-A5 p.N]`, page imprimée | avant T1 (proche du T1) |

Chaque fiche nouvelle ou complétée porte une note `[ÉPOQUE]` (avant T1, seuil du T1, après T11…).
Frise relative (Q3) : A4 → A5 → M2/M3 → A3, puis T00, A1 et A2, qui convergent au seuil du T1.

### 10.2 Contenu ajouté

- **Personnages (45)** : A1 (Éléonore, Will, Wilf, le Magnifique, Hélène, Minidou, Thenhart, le Capitan
  Thurgen, Helmen d'Horst, le Grand Trésorier du Nord), A2 (Ghrukkkkh, la sœur de Pile-ou-Face, la dragonne
  et le dragonnet, le marchand borgne, le Maître de la guilde de Khurden, le Surin, la Tendresse, Chérubin),
  A3 (Willhem de Syzygie, la dame de Syzygie, Couette, le chef des géants, le démon-sanglier), A4 (Ogunta,
  Grundur, Shaadrak, le commandant et le prêtre du Château de la Mort), A5 (Phocrathus, Hermann, Glurkha, la
  démonesse à la couronne d'épines), Methraton (Hokkham, Bastet, Râ, Ptah, Pharaon, l'archimage d'Erypt,
  Smenethep, Tanith, Hopt, Merweenn, le Grand Vizir, Narankhorhh).
- **Lieux (19, `lieux`)** : Ruines de Wismerhill (placées en N011_E008, fusion de `ville_chateau_ruine_t00`, voir 10.4) ; Erypt, Memphis, Thèbes, Île des Mages,
  tête de mort volante, village de Sekh, plan de Methraton, plan des aiguilles, Montagne de Feu, pays Krell
  (hors carte) ; Khurden, Rériah, Almuria, Château de la Mort, village natal de Ghorghor, ruines de Thenhart,
  sanctuaire des deux fois nés, Passe de Syzygie (sans cellule, placement : PR de carte à part).
- **Régions (2)** : `region_marche_est` (Marche de l'Est), `region_hishtarland` (royaume d'Hishtarland,
  = région `hishtarland` du monde jouable). **Races (3, PNJ)** : `race_half_orc` (demi-orque),
  `race_half_ogre` (demi-ogre, déjà référencée sans fiche), `race_elfe_des_bois`.
- **Objets (5)** : ankh de Methraton, épée de Lumière de Parsifal, Fiat Mortis, heaume de Greldinard,
  anneau d'Ogunta ; notes A1/A2 sur l'anneau de régénération, Bepher et Nepher.
- **Frise (16)** : `tl_hs_*`, de la chute de Methraton au règne de Wismerhill Ier ; règle
  `regle_epoque_hors_serie` (Q1-Q3) ; 8 albums ajoutés à `tomes_config`.
- **Fiches existantes complétées** : Wismerhill, Pazuzu, Ghorghor, Pile-ou-Face, Greldinard, Haazheel,
  Methraton, le Serpent, Parsifal, Haghendorf, Feidreiva, Urmarcht, Okhost, Moork, Lhynn, Syzygie, etc.

### 10.3 Décisions du propriétaire (05/11/2026)

| N° | Sujet | Décision appliquée |
|---|---|---|
| 1 | Époque de THS | « Après T11 ». Entrent dans le monde jouable : Via Magna, Hishtarland, plan de Lhynn (chenal, deux enceintes, port ; ancien palais conservé). Institutions du nouvel empire, porte des Enfers ouverte, bâtons de prière : lore `[HS]` hors époque. |
| 2 | Préquelles | État de fin d'album puis évolution des T1-T10 : lieux détruits en ruines, lieux debout intacts, PNJ morts absents (souvenir, tombe), PNJ vivants sans suite seulement si une quête les utilise (`regle_epoque_hors_serie`). |
| 3 | Frise | A4 → A5 → M2/M3 → A3, puis T00, A1, A2 au seuil du T1 ; positions M2, M3, A3 `[HYPOTHÈSE]` ; seule durée chiffrée : 3000 ans. |
| 4 | Methraton, archimages, Erypt | Methraton caché dans son plan, accessible par son temple de Lhynn ; archimages libérés avant le T9 (`tl_hs_liberation_archimages`) ; panthéon d'Erypt = culte lointain, sans dieu incarné. |
| 5 | Sysigie | Syzygie = principauté (région `syzygie`) ; `ville_sysigie` affichée **« Aurore »** (alias Sysigie, Syzygie) dans le lore et `world_master.json` ; le fleuve traverse le lac de Syzygie, île dans le lac, brouillard conservé ; Passe et muraille = gorge du T11 et Portes d'Aurore ; carte THS = schéma. |
| 6 | Père de Wismerhill | Pazuzu : `char_wismerhill_father` **fusionné** dans `char_pazuzu` (forme elfique ; vivant ; 12 références repointées : quête, dialogues, règles) ; le vieux seigneur du T00 est le père légal. |
| 7 | Nom de Wismerhill | Vient de la colline (T00) ; Pile-ou-Face le redonne au T1 sans le savoir (clin d'œil des Vents) ; événement T1 conservé. |
| 8 | Anneau de Ghorghor | Décision T3 conservée : l'anneau d'A1 (`loot_anneau_regeneration`) est historique, perdu ou brisé avant le T3 ; distinct de l'anneau du T11. |
| 9 | Dvorak / Dzorak | Espèce ancienne des Marais maudits, graphie « Dvorak », alias « Dzorak » ; `creature_dzorak_marais_t11` affichée avec l'alias « Dvorak des Marais » ; faction `dzorak_orcs` à revoir à part ; Ghorghor passe en `race_half_ogre`. |
| 10 | Moork | Greldinard baron jusqu'au T5, Wismerhill du T5 au T11, puis Greldinard (THS, hors époque) ; à l'époque du jeu : baronnie de Wismerhill, Greldinard seigneur de guerre. |
| 11 | Qui Methraton a servi | Le « roi des rois » (pharaon ancien, mort) ; les « maîtres » de M1 sont ses archimages emprisonnés. |
| 12 | Graphies | Formes du lore conservées ; nouvelles : Erypt (érypte), Ptah, Tanith, Menthat(s) ; variantes en alias (Horker, Magestrya, Ishtarland, Feydriva, Haazhell…) ; noms affichés « Hellwelkin » (`loot_hellvelkin_hs`) et « Menthat » (4 compétences et règles), identifiants inchangés. |
| 13 | Okhost / Hokhost | Même personnage `[HYPOTHÈSE]` : `char_okhost` reçoit l'alias Hokhost ; renvoi croisé avec `char_hokhosi_moork` (fiches non fusionnées). |
| 14 | Ogur, Ogun, jumelles | « Ogur » nom de scène canonique, « Ogun » alias ; `char_ogun_jumelles_t11` renommée « Carole et Caroline (les jumelles de Ghorghor) » (humaines, compagnes et non filles) ; aucun lien avec Ogunta. |
| 15 | Marche de l'Est | Région `region_marche_est` (Moork, Horkher, `raid_marches_est_t14`), distincte des Marches du Nord ; Moork ancienne cité impériale conquise. |
| 16 | Erypt | Hors carte (`lieu_erypt`, « Grand Sud lointain ») avec Memphis, Thèbes, Île des Mages et tête de mort volante en sous-lieux ; récit ou quête de mémoire seulement. |
| 17 | Orkland | Nom orque de `territoires_orcques` (alias) ; ses marches = frange frontalière ; Montagne de Feu et pays Krell hors carte. |
| 18 | Carte THS | Hishtarland = royaume (`region_hishtarland`), capitale à la même case ; Via Magna = route principale Lhynn → Moork (tracé : PR de carte) ; Magistrya garde sa case ; « Royaume Drach » retenu. |
| 19 | Lieux des Arcanes | Une seule forêt elfique, enclavée dans l'Empire ; Khurden près de sa lisière orientale, Rériah et Almuria dans les Marches du Nord, Château de la Mort en bordure de l'Orkland — fiches sans cellule, placement dans la PR de carte. |
| 20 | Zones hors carte | Palais lunaire, Enfers, plan de Methraton, plan des aiguilles : hors carte et non accessibles ; le « reflet » du palais reste visible et non franchissable. |
| 21 | Pile-ou-Face | Elfe des bois (sylvain) (`race_elfe_des_bois`), petit enfant, taille normale adulte ; barbe atypique ; alias « Nelfe ». |
| 22 | Greldinard | Race de jeu demi-orque (`race_half_orc`) ; secret conservé ; esprit d'Ogunta lié à son anneau (`loot_anneau_ogunta`). |
| 23 | Visuel d'Haazheel | Turban et gemme verte ; heaume cornu = tenue de guerre ; gemme jaune d'A4 non retenue. |
| 24 | Sekh = le Serpent | `char_serpent_methraton` : passé « Sekh, enfant d'Erypt, élu de Bastet », alias Sekh / Sekhmet ; transformation inexpliquée. |
| 25 | Empereur des préquelles | Haghendorf dans A1, A3, A5 ; prédécesseur non nommé dans A4. |

### 10.4 Ruines de Wismerhill (ajout du propriétaire)

Le château de la colline des murmures (enfance de Wismerhill, incendié au T00) est **en ruine** à
l'époque du jeu et figure sur la carte jouable : lieu `lieu_ruines_wismerhill` (alias colline des
murmures, château de Wismerhill, Wisperhill, Château en Ruine du Vieux Seigneur), région
`region_terres_nord_t00`.

**Décision du propriétaire** : le village vivant `ville_whispers_hill` (N011_E008, ville de départ des
elfes) **reste tel quel** ; le château en ruine est un POI de la **même case N011_E008**, à côté du village.

- Monde jouable : POI `poi_ruines_wismerhill` (genre `ruine`) en N011_E008. Le générateur le pousse hors
  du plateau du village et de son raccord (rayon du village + marge), sans chevauchement. Plus rien en
  N009_E017 (première proposition abandonnée).
- Doublon fusionné : `ville_chateau_ruine_t00` (« Château en Ruine du Vieux Seigneur », ville sans cellule
  dans le lore, hameau en ruine en N016_E015 dans le monde jouable) est fusionné dans
  `lieu_ruines_wismerhill` : nom gardé en alias, 4 dialogues du T00 repointés (`location_ville_id`), ville
  retirée de `world_master.json` (88 villes) et entrée retirée de `TAILLE_VILLES`
  (`tools/lore/generate_city_services.py`).
- `region_terres_nord_t00` et `zone_whispers_hill` renvoient à la case N011_E008 et au lieu fusionné.

### 10.5 Points ouverts restants

- Tracé de la Via Magna : PR de carte à part (Q18), tracé en v1.0.60 (section 13). Khurden, Rériah, Almuria, Château de la Mort,
  Passe de Syzygie et Marche de l'Est : placés en v1.0.59 (section 12).
- Faction `dzorak_orcs` à revoir (Ghorghor demi-ogre, Dvorak créature distincte) (Q9).
- Lecture « Ogun » du T11 à revérifier (Q14).
- Okhost / Hokhost : identité `[HYPOTHÈSE]`, fusion éventuelle des deux fiches.
- L'impératrice du THS (`char_imperatrice_hs`) = Hellaynnea : `[HYPOTHÈSE]` forte, fiches non fusionnées.
- Page imprimée 037 d'A5 manquante (copie de la page 025) : événements entre la mort de Glurkha et Moork inconnus.

## 11. Monde complété en [GD] : bestiaire, religions, magie, économie (v1.0.58)

La BD étant muette sur ces domaines, le lore les complète en `[GD]`, ancré sur ce que les 24 albums
montrent (références `[BD-…]`), sans contredire une `[DÉCISION]` ni une source de rang supérieur
(`regle_canon_priorite_sources`). Tout est dans le JSON :

| Domaine | Où dans le JSON | Contenu |
|---|---|---|
| Bestiaire | `creatures` (champs `habitat`, `zones_chasse`, `groupe`, `raid_id`), `loots`, `cells`, `regle_bestiaire_echelles` | 28 espèces ajoutées, 58 complétées (niveaux, habitat, butin) |
| Religions | `lore.religions`, `regle_calendrier_fetes_religieuses` | 10 cultes, 17 fêtes dans le calendrier lunaire, temples des villes rattachés |
| Magie | `competences`, `lore.magic_system`, `cross_rules.magic_interactions`, `regle_systeme_magie` | 4 sources, 13 écoles, 16 compétences ajoutées, 26 complétées |
| Économie | `regles_transverses` (catégorie `economie`), `game_design.economie.grille_prix` | monnaies, impôts, primes, productions, routes, métiers, prix |

Les choix `[GD]` les plus structurants restent à valider par le propriétaire (liste dans la PR v1.0.58).

## 12. Placements hors série (v1.0.59)

Placement sur la carte des lieux des albums hors série renvoyés à « une PR de carte » (10.3, Q15, Q19 ;
section 11). **Le placement est demandé par le propriétaire** (note `[DÉCISION] (v1.0.59)` sur chaque
fiche, 9 entrées au registre `regle_canon_registre_decisions`) ; **toutes les cellules sont `[INFÉRÉ]`**.
Lore : champ `cell` des lieux, `region_id` et notes des cellules. Monde jouable (`world_master.json`) :
7 POI et 2 régions ; aucune ville ajoutée (les cités non bâties sont des POI `cite`, comme Moros),
`TAILLE_VILLES` inchangé ; aucun lieu existant déplacé, aucune case de ville occupée. Époque du jeu
(après la destruction de Kendrhir, avant le T11) : les lieux détruits dans leur album sont en ruine.
Script reproductible : `lore_v1059.py` (appliqué au fichier v1.0.58).

| Lieu | Cellule | Monde jouable | Justification |
|---|---|---|---|
| Khurden (`lieu_khurden`) | N011_E017 | POI `poi_khurden` (`cite`) | Plaine contre la lisière orientale de la forêt elfique (N011_E016, Q19), adossée à la chaîne de N011_E018 / N012_E017 (« rues en pente », A2 pl.26) ; carte d'A2 pl.14 : la cité est au bout d'une grande forêt de conifères allongée nord-sud, à l'est (nord en haut `[HYPOTHÈSE]`). Intacte. |
| Rériah (`lieu_reriah`) | N018_E015 | POI `poi_reriah` (`cite`) | Marches du Nord (Q19), au pied des forêts et des neiges du nord (N019_E015, N021_E015) ; carte d'A1 p.30 : Rériah à l'ouest d'Almuria (flèche de l'itinéraire), dans les montagnes. |
| Almuria (`lieu_almuria`) | N018_E017 | POI `poi_almuria` (`cite`) | Marches du Nord, sous les montagnes de N019_E017 et les neiges de N020_E018 (grande ville aux tours coniques enneigées, A1 p.30 `[HYPOTHÈSE]`), à l'est de Rériah ; Runhkar (N018_E016) entre les deux. |
| Château de la Mort (`lieu_chateau_de_la_mort`) | N013_E016 | POI `poi_chateau_de_la_mort` (`ruine`) | Chaîne (code `M`) au bord des Territoires orcques (N013_E015, Q19), même chaîne que le défilé de Mordrek aux falaises rouges : forteresse-mine dans une falaise de canyon sous un plateau (A4 p.16-22). **Ruine** (prise par les orques, A4 p.29). |
| Passe de Syzygie et sa muraille (`lieu_passe_syzygie`) | N008_W013 | POI `poi_passe_syzygie` (`defile`) | Au sud-ouest de Syzygie (N009_W011), entre la côte (N008_W014) et la vallée : Passe à l'ouest de la Syzygie, route venue du sud par la côte puis vers l'est (A3 pl.16, pl.41) ; Parsifal part vers Altenberg (N005_W012) par les Portes d'Aurore (T8 p.24-25). Hors du fleuve (N008_W011) et d'Iustarn (N007_W011). |
| Marche de l'Est (`region_marche_est`) | 56 cellules sans région de E013 à E020, S003 à N007 | région `marche_de_lest` (E013-E020, N004-N007) | Extrême est autour de Moork (A5 p.38-44) : comté d'Horkher au nord (N006_E014), confins à l'est de la baronnie. Les cellules de `baronnie_de_moorks` gardent leur région (elle fait partie de la Marche) ; dans le monde jouable, la baronnie garde son rectangle et la Marche couvre la bande au nord (la plus petite région l'emporte, Horkher s'y affiche). |
| Marais maudits de Thenhart (`marais_maudits_t11`) | N010_W005, N010_W004, N010_W003, N011_W005, N011_W004 | région `marais_maudits` (W005-W003, N010-N011) | Cellules de marais du bestiaire v1.0.58 (Dvorak) ; `region_id` `terres_des_gigantomorphes` remplacé. Haevrin (N011_W004) au bord du marais. |
| Ruines de Thenhart (`lieu_ruines_thenhart`) | N009_W004 | POI `poi_ruines_thenhart` (`ruine`) | Forêt traversée par la rivière de la cascade (`riv_cascade_northind`), juste en amont du marais (N010_W004) : château sur un rocher au-dessus d'une rivière qui file vers les marais (A1 p.41-42) ; Wismerhill survole les ruines puis trouve les marais (T11). **Ruine**. |
| Élevages impériaux de béhémoths et léviathans | N002_W008 (pâturages N002_W008 à W010) | POI `poi_elevages_imperiaux` (`elevage`) | Plaines des Terres de l'Empereur du bestiaire v1.0.58 (`[GD]`) ; case commune aux béhémoths et léviathans, hors de Lhynn et du hameau de Marn. |

- Nouveau genre de POI côté client (`PlaceKindLabel`) : `elevage` (« Élevage ») ; `cite`, `ruine` et
  `defile` existaient.
- Cellules générées : seule N002_W008 (voisine du hameau de Marn) l'est ; les autres POI sont hors de
  `generated_cells`.
- Points incertains : orientation des cartes d'A1, A2 et A3 (nord supposé en haut) ; la grille n'a pas
  de chaîne autour de la Syzygie (relief de la gorge à modeler) ; Almuria « plus loin des Marches »
  (A1) alors que Q19 la met dans les Marches du Nord ; Khurden pourrait devenir une vraie ville (fiche
  `villes`, `TAILLE_VILLES`) si une quête l'exige.

## 13. Via Magna (v1.0.60)

Tracé de la Via Magna renvoyé à une PR de carte (10.3, Q18). **Le tracé est demandé par le
propriétaire** (note `[DÉCISION] (v1.0.60)` sur la route et la région `via_magna`, 2 entrées au
registre `regle_canon_registre_decisions`).

- **Route** `000120`, nouveau type `imperial_road` (« Voie impériale », `route_types` ; trait plein
  rouge `#b8322a` ajouté à `ROUTE_TYPES` de l'éditeur) : 34 cellules contiguës (`waypoints`) de Lhynn
  (N001_W010) à Moork (S002_E015).
- **Étapes** : Lhynn, Magistrya (« Magestrya » de la carte), Camp de l'Oracle, fief de Garundel,
  Harrodh, Shezhold, Horkher (« Horker » de la carte, Q12), Nykhfeld, Moork. Sources : carte
  de l'Empire `[BD-THS p.5]` (Lhynn, Magestrya, Horker, Moork ; creux au sud puis remontée à Horker,
  descente au sud-est vers Moork) et texte `[BD-THS p.7]` ; les autres étapes et toutes les cellules
  intermédiaires sont `[INFÉRÉ]` (plus court chemin hors mer, lacs, chaînes, montagnes et volcans).
  Distance de 8 000 km non reproduite (Q1). Aucun fleuve franchi : pas de pont.
- **Routes provisoires** (règle économie v1.0.58) : 000011 (Lhynn → Oracle) et 000012 (Garundel →
  Oracle) supprimées ; 000013 (Garundel → Moork) gardée en raccourci, branche de `axe_via_magna`
  (routes `000120`, branches 000096, 000050, 000013).
- **Écuries** : `grille.ecurie.route_types` = `road` + `imperial_road`. Seules les extrémités d'une
  route comptent : Moork +1 palefrenier, Camp de l'Oracle −2, fief de Garundel −1 (998 PNJ).
- **Monde jouable** : `world_master.json` n'a pas de routes et `tools/world_gen` trace les siennes
  (Kruskal + A* entre les villes du master) sans lire les routes du lore : rien à reporter.
- Points incertains : étapes intermédiaires ; la région `via_magna` ne suit pas le tracé
  sur toute sa longueur (inchangée).

## 14. Départs par faction (v1.0.61)

**Décision du propriétaire (06/11/2026)** : « Les départs ne sont pas en fonction de la race, mais de
la faction. » Notes `[DÉCISION] (v1.0.61)` sur les fiches (factions, hameaux, lieux, anciens départs,
`rule_niveaux_par_faction`) et 26 entrées au registre `regle_canon_registre_decisions`. Les anciens
départs par race (Hameau de Marn, Whispers Hill, Ghulvathan, Ghrunke Dash) redeviennent des villes
normales ; leurs cellules restent générées. « Pas loin de X » : un **nouveau hameau** dédié à la faction,
dans une case voisine de X (libre, habitable, hors de l'eau), relié à X par une route (`routes` 000121
à 000127, type `road`) et doté des services d'un hameau. Noms des hameaux `[GD]`, **à valider** ;
cellules `[INFÉRÉ]`. Script reproductible : `lore_v1061.py` (appliqué au fichier v1.0.60).

| Faction (lore) | Faction de jeu | Départ | Cellule | Justification |
|---|---|---|---|---|
| Chevaliers de la Lumière (`chevaliers_de_la_lumiere`) | `lumiere` | hameau Orhendal (`hameau_dawnmere`), près d'Altenberg | N005_W011 | Plaine de la Première Province à l'est d'Altenberg (N005_W012) ; ouest et sud sont côte et plage. |
| Chevaliers de la Justice (`chevaliers_de_la_justice`) | `justice` | hameau Ordhrann (`hameau_oathford`), près de Syzygie | N009_W010 | Plaine de la Syzygie à l'est de l'île (N009_W011), hors du fleuve ; la route franchit un bras. |
| Dzorak (`dzorak_orcs`) | `dzorak` | hameau Grakhul (`hameau_grakhul`), près de Ghulvathan | N008_E012 | Lisière de forêt au sud-est de Ghulvathan du monde jouable (N009_E011) ; cellule déjà générée. |
| Chevaliers-Dragons (`faction_dragon_knights`) | `dragons` | hameau Drakhenhal (`hameau_wyrmhallow`), près du Palais des Maîtres des Dragons | S004_W004 | Montagne au sud du palais (S003_W004) ; nord, est et ouest sont des neiges éternelles. |
| Nains (`faction_dwarves`) | `naine` | hameau Durnhalde (`hameau_durnhalde`), près de Ghrunke Dash | S007_E017 | Montagne du royaume des nains de l'Est (S007_E016 à l'ouest), hors des cases volcaniques ; cellule déjà générée. |
| Hauts Elfes (`faction_hauts_elfes`) | `elfe` | hameau Syllaërin (`hameau_silverglade`), près de Northind | N007_W006 | Forêt de la région de Northind à l'ouest (N007_W005), hors des cases à rivière et de la case d'Orkh. |
| Légions Impériales (`faction_legions_imperiales`) | `legions_imperiales` (réservé) | hameau Haeldorf (`hameau_eaglewatch`), près de Lhynn | N002_W010 | Pâturages des Terres de l'Empereur au nord de Lhynn (N001_W010) ; cellule déjà générée, voisine de Marn. |
| La Lune Noire (`faction_black_moon`) | `lune_noire` | DANS le palais de la Lune Noire, sur la Lune (`lieu_palais_lune_noire_lunaire`) | Lune N000_E000 (v1.0.149) | Lieu existant ; pas de hameau. Carte « lune » depuis la v1.0.149 (16.75). |
| Les Archimages (`les_archimages`) | aucune | DANS la pyramide de Methraton (`lieu_plan_methraton`, `zone_flying_pyramid`) | hors carte | Lieu existant ; pas de hameau. |
| La Légion infernale (`faction_legion_infernale`, **nouvelle**) | `legion` | Citadelle de la Légion (`citadelle_legion`), carte des Enfers | Enfers N000_E000 | Lieu central de la croix des 5 cellules des Enfers (9 cellules depuis la v1.0.71, §15.8) ; un démon sort et rentre par n'importe laquelle des 5 portes ([`ENFERS.md`](ENFERS.md) §2-3). |
| Maison du Serpent (`maison_du_serpent`) | `serpent` | **à définir** `[À VÉRIFIER]` | — | Aucun départ créé. |
| Hors-La-Loi (`Hors-La-Loi`) | aucune | **aucun** | — | Faction qui se débloque pendant le jeu (statut acquis). |

- **Correspondance lore ↔ jeu** : nouveau champ `game_design.faction_jeu` des factions (identifiant de
  `game/data/races/factions.json`, aussi `characters.faction_str`) et `game_design.depart` (`type`
  `hameau` / `lieu` / `ville` / `a_definir` / `aucun`, `id`, `cell`, `pres_de`). Les identifiants du lore
  sont inchangés.
- **Faction démon** : le lore n'avait aucune faction démon jouable ; `faction_legion_infernale`
  (`playable` true, `selectable` true) est créée et alignée sur `legion`. Elle reste distincte des
  Légions Impériales.
- **Monde jouable** : `world_master.json`, champ `start_for` (nom inchangé) = identifiants de faction de
  jeu (avant : races) ; 7 hameaux ajoutés après le Hameau de Marn ; `citadelle_legion` des Enfers :
  `["legion"]`. Cellules générées : + 47 (chaque hameau et ses voisines hors mer), soit 104 listées et
  180 avec les corridors (`connect_start_cities`, 117 avant la v1.0.61). `world_master.json` n'a pas de routes : `tools/world_gen` relie les
  villes lui-même (Kruskal + A*) ; les routes 000121 à 000127 ne sont que dans le lore.
- **Départs hors carte** (Lune Noire jusqu'à la v1.0.149, qui lui donne la carte « lune » (16.75) ; Archimages) : `start_for` ne vit que sur les villes du master et
  ces lieux n'ont pas de cellule ; le départ est porté par `game_design.depart` (type `lieu`) dans le
  lore, sans entrée dans le master. En jeu, tant que leur carte n'existe pas, ces personnages suivent le
  repli par race. Ces décisions remplacent, pour ces factions, le « non accessible au joueur » de v1.0.56.
- **Code** : `start_locations.json` gagne `start_factions` et `factions` (prioritaires) ; `races` devient
  le repli (première ville de départ du master de cette race : humains → Haeldorf, orcs → Grakhul,
  nains → Durnhalde, elfes → Syllaërin, démons → Citadelle). Le master (création) et le shard
  (relocalisation) résolvent faction puis race (`StartLocationTable::ResolveFor`). La faune des quêtes
  d'accueil suit la race de la ville de départ.
- **Points incertains** : noms des hameaux ; `faction_legions_imperiales` est `playable` mais
  `selectable` false, absente de `factions.json` (seule `empire_hynn`, l'Empire de Lhynn, non
  sélectionnable) et rattachée à `region_enfers_t00` ; Archimages et Hors-La-Loi absents de
  `factions.json` ; les PNJ d'accueil (Iaelith, Rendal…) et les quêtes `<race>_accueil` restent dans les
  anciennes villes.

## 15. Régions de départ

**Décision du propriétaire (06/11/2026)** : chaque départ de faction a une **région de départ de 3×3
cases** (la case du hameau de départ et ses 8 voisines), de niveau **débutant** (1 à 10) : 2 à 3 fermes
ou hameaux, 4 à 6 POI, routes locales, créatures de bas niveau ; **une PR de carte par départ**. Note
`[DÉCISION] (v1.0.62)` sur `rule_niveaux_par_faction` et une entrée au registre
`regle_canon_registre_decisions`. Règles de remplissage : rien sur une case qui porte déjà une ville ou un
lieu (sauf POI à distance raisonnable, comme les Ruines de Wismerhill), terrain respecté, époque du jeu
(après la destruction de Kendrhir, avant le T11) ; tout ajout est `[GD]` (noms à valider), cellules
`[INFÉRÉ]` ; chaque ferme ou hameau est relié par une route (`road`) au hameau de départ ou à la route la
plus proche ; faune prise parmi les espèces existantes de niveau 1 à 10 (`creatures.zones_chasse` et
`cells.creature_ids`), sans nouvelle espèce. Le monde jouable reçoit les villes (`cities`, `kind`
`hameau`) et les POI (`pois`) dans `world_master.json` ; routes, sentiers et faune ne sont que dans le
lore (`tools/world_gen` trace ses routes et peuple les cases lui-même). La région est notée dans
`game_design.depart.region` de la faction (`cells`, `niveaux`).

### 15.1 Haeldorf — Légions Impériales (v1.0.62)

Centre N002_W010 (`hameau_eaglewatch`, v1.0.61). Les 9 cases étaient déjà générées. Lhynn (N001_W010,
capitale, mer à l'ouest) et le hameau de Marn (N003_W009) sont dans la région mais **rien n'y est posé**.
Script reproductible : `lore_v1062.py` (appliqué au fichier v1.0.61).

| Case | Terrain | Contenu | Faune (niveaux) |
|---|---|---|---|
| N003_W011 | plaine (Première Province) | POI **Camp de manœuvres des Légions** (`lieu_camp_manoeuvres_legions`, `poi_camp_manoeuvres_legions`, `camp`) : lices et cibles des recrues `[GD]` ; ancrage : légions et camps impériaux `[BD-THS p.8]` | lapin (1-3), renard (2-5), cheval (3-8) |
| N003_W010 | plaine (Première Province) | Ferme **Ombhral** (`hamlet_ambermead`, `farm_hamlet` / `hameau`) : blé et fourrage de la garnison `[GD]` ; route 000128 vers Haeldorf | poule, coq (1), bœuf (3-6), chien (2-6), lapin |
| N003_W009 | plaine | Hameau de Marn (existant, inchangé) | poule, lapin |
| N002_W011 | plaine | POI **Autel des Aigles** (`lieu_autel_des_aigles`, `poi_autel_des_aigles`, `sanctuaire`) : serment des recrues `[GD]` (description de Haeldorf, v1.0.61) | lapin, corbeau (1-4) |
| N002_W010 | plaine | **Haeldorf** (hameau de départ) ; routes 000121 (Lhynn), 000128, 000129 ; sentiers 000131 à 000134 vers les 4 POI | chien, poule ; molosse impérial (10-20, existant) |
| N002_W009 | plaine (pâturages) | POI **Ruines de la villa tharque** (`lieu_ruines_villa_tharque`, `poi_ruines_villa_tharque`, `ruine`) : domaine de l'ancien Empire tharque `[GD]`, ancré sur la Via Magna « héritée du grand Empire tharque » `[BD-THS p.8]` | araignée (3-8), corbeau, renard |
| N001_W011 | côte | POI **Grotte des contrebandiers** (`lieu_grotte_contrebandiers`, `poi_grotte_contrebandiers`, `salle`) : contrebande du port de guerre de Lhynn `[GD]` (`[BD-T7 p.5-6]`) | crabe, mouette (1), araignée |
| N001_W010 | plaine | Lhynn (capitale, inchangée) ; **v1.0.127 : Lhynn passe en N001_W011, au bord de la mer (§16.53)** | inchangée |
| N001_W009 | plaine | Ferme **Gredhaim** (`hamlet_greyhedge`, `farm_hamlet` / `hameau`) : volailles, chèvres et ânes de bât `[GD]` ; route 000129 vers Haeldorf, route 000130 vers la Via Magna | chèvre (1-3), âne (2-4), chien, renard ; molosse impérial (existant) |

- **Routes** (`routes`) : 000128 Ombhral → Haeldorf, 000129 Haeldorf → Gredhaim et 000130
  Gredhaim → Via Magna (`road`, embranchement sur la route 000120 en N000_W010, première case après
  Lhynn, sans ville à l'arrivée) : de Haeldorf on rejoint la Via Magna sans traverser la capitale.
  Sentiers 000131 à 000134 (`path`, sans écurie) de Haeldorf vers les 4 POI.
- **Services** : 2 fermes (taille `hameau`) ; écuries d'après les routes `road` : Haeldorf 3 (au lieu
  de 1), Ombhral 1, Gredhaim 2 ; 1036 → 1050 PNJ de service.
- **Faune** : les bêtes de guerre des élevages impériaux (rhinocéros cuirassé, golem de roche,
  béhémoth, léviathan impérial, niveaux 18 à 55, v1.0.58) sont retirées de N002_W009 et N002_W010 et
  restent dans les enclos de N002_W008 (`poi_elevages_imperiaux`, hors région).
- **Points incertains** : noms ; le molosse impérial (10-20) reste sur les routes de Lhynn (N001_W009,
  N002_W010), au plafond de la tranche ; crabe et mouette ont un niveau par défaut (1-1) ; le camp de
  manœuvres et l'autel pourraient porter des PNJ ou des quêtes d'accueil des Légions (aucun créé).

> **v1.0.72** (section 16.1) : Ombhral est déplacée en N003_W008 et Gredhaim en N001_W008, hors de la
> région 3×3 ; routes 000128, 000129 et 000130 retracées.
>
> **v1.0.73** (section 16.2) : l'entrée nord de la Mine de la Traverse (raid à une équipe, niveaux 10 à
> 15) s'ouvre au sud de Gredhaim, au pied de la chaîne N000_W008.

> **v1.0.76** (section 16.5) : sentiers 000131 (Camp de manœuvres) et 000133 (Ruines de la villa tharque)
> supprimés, leurs lieux étant sur les routes 000199 et 000128 ; Gredhaim → Ombhral (000201) devient un sentier.

### 15.2 Orhendal — Chevaliers de la Lumière (v1.0.64)

Centre N005_W011 (`hameau_dawnmere`, v1.0.61). Les 9 cases étaient déjà générées. Altenberg (N005_W012,
citadelle de l'Ordre, intacte à l'époque du jeu) est dans la région mais **rien n'y est posé** ; Dys
(N005_W009) et Iustarn (N007_W011) sont hors région. Thème : l'Ordre de la Lumière et l'Église du Dieu
de Lumière (`lore.religions`, v1.0.58) — commanderie, chapelle, pèlerinage ; trois des POI sont ajoutés
aux `lieux_de_culte` de `religion_eglise_lumiere`. Script reproductible : `lore_v1064.py` (appliqué au
fichier v1.0.62).

| Case | Terrain | Contenu | Faune (niveaux) |
|---|---|---|---|
| N006_W012 | plaine (Première Province) | POI **Calvaire des pèlerins** (`lieu_calvaire_des_pelerins`, `poi_calvaire_des_pelerins`, `sanctuaire`) : première station du pèlerinage d'Altenberg à Syzygie pour la Grande Messe de la Lumière `[GD]` (`fete_eglise_grande_messe_lumiere`) ; croix cerclée, bannières rouges à croix blanche `[BD-T8 p.28-33]` `[BD-T2 p.34]` | lapin (1-3), corbeau (1-4), renard (2-5) |
| N006_W011 | plaine | Ferme **Ysselhaim** (`hamlet_whitesheaf`, `farm_hamlet` / `hameau`) : grain des novices et pain d'autel d'Altenberg `[GD]` ; route 000136 vers Orhendal | poule, coq (1), chien (2-6), lapin |
| N006_W010 | forêt avec rivière | POI **Chapelle de l'ermite** (`lieu_chapelle_de_l_ermite`, `poi_chapelle_de_l_ermite`, `sanctuaire`) : chapelle et source d'eau bénite `[GD]` ; prêtres de chapelle `[BD-A3 pl.19-20]`, croix de pierre en forêt `[BD-A3 pl.33]` | biche (2-6), araignée (3-8), renard, lapin |
| N005_W012 | plaine | Altenberg (grande ville, inchangée) ; **v1.0.127 : Altenberg passe en N005_W013, sur les falaises au bord de la mer (§16.53)** | inchangée |
| N005_W011 | plaine | **Orhendal** (hameau de départ) ; routes 000122 (Altenberg), 000135 à 000137 ; sentiers 000138 à 000141 vers les 4 POI | chien, poule |
| N005_W010 | plaine | Commanderie rurale **Lhumbrecht** (`hamlet_brightholm`, `farm_hamlet` / `hameau`) : domaine agricole et haras de l'Ordre tenu par des frères convers (`[BD-T8 p.33-35]`) `[GD]` — distincte de la Grande et de la Haute Commanderie, salles de la citadelle `[BD-T8]` ; route 000135 vers Orhendal | cheval (3-8), bœuf (3-6), chien, poule |
| N004_W012 | plage | POI **Camp des naufrageurs** (`lieu_camp_des_naufrageurs`, `poi_camp_des_naufrageurs`, `camp`) : faux feux sur la longue plage au sud d'Altenberg `[GD]`, citadelle « sur un rocher battu par les vagues » `[BD-T2 p.32-33]` | crabe, mouette (1), corbeau |
| N004_W011 | plaine | Ferme **Lammerhin** (`hamlet_lambsfold`, `farm_hamlet` / `hameau`) : bergerie, laine blanche des habits et capuches de l'Ordre (`[BD-T8 p.31-35]`) `[GD]` ; route 000137 vers Orhendal | mouton (1), bœuf, âne (2-4), chien, renard |
| N004_W010 | plaine | POI **Ruines du prieuré** (`lieu_ruines_du_prieure`, `poi_ruines_du_prieure`, `ruine`) : prieuré abandonné depuis des générations, crypte à vermine `[GD]` (aucune destruction de l'époque du jeu) | araignée, corbeau, renard |

- **Routes** (`routes`) : 000135 Orhendal → Lhumbrecht, 000136 Orhendal → Ysselhaim, 000137 Orhendal →
  Lammerhin (`road`, cases voisines) ; sentiers 000138 à 000141 (`path`, sans écurie) d'Orhendal vers les
  4 POI.
- **Services** : 3 hameaux (taille `hameau`) ; écuries d'après les routes `road` : Orhendal 4 (au lieu
  de 1), Lhumbrecht, Ysselhaim et Lammerhin 1 ; 1050 → 1067 PNJ de service.
- **Faune** : les 8 cases hors Altenberg n'avaient aucune créature ; espèces existantes de niveau 1 à 10
  seulement.
- **Points incertains** : noms ; Fratus Sinister et ses « Fils de la Lumière » (`[BD-T4]`, `[BD-T5]`)
  ne sont pas évoqués : la région reste neutre sur la direction de l'Ordre ; crabe, mouette et mouton ont
  un niveau par défaut (1-1) ; Orhendal porte 4 écuries pour un hameau (règle des routes) ; le calvaire et
  la chapelle pourraient porter des PNJ ou quêtes d'accueil (aucun créé).

> **v1.0.76** (section 16.5) : sentier 000139 (Chapelle de l'ermite, sur la route Dys → Iustarn) supprimé ;
> 000140 remplacé par Lhumbrecht → Ruines du prieuré (000225) ; 000138 (Calvaire des pèlerins) part d'Altenberg et
> 000141 (Camp des naufrageurs) de Lammerhin : ils croisaient une route avant Orhendal.

### 15.3 Ordhrann — Chevaliers de la Justice (v1.0.66)

Centre N009_W010 (`hameau_oathford`, v1.0.61). Les 9 cases étaient déjà générées. Syzygie (N009_W011,
`ville_sysigie`, cité de l'île du lac, intacte à l'époque du jeu) est dans la région mais **rien n'y est
posé** ; le fleuve de Sysigie passe par le centre de N010_W011 et de N008_W011 (section 8.2, le
générateur pose les POI au centre de leur case) : **aucun lieu** dans ces deux cases, seulement de la
faune. La Passe de Syzygie (N008_W013) et Iustarn (N007_W011) sont hors région. Thème : l'Ordre de la
Justice — serments des novices, garnisons, parjures ; la stèle est ajoutée aux `lieux_de_culte` de
`religion_eglise_lumiere`. Routes selon la règle du propriétaire v1.0.65 : chaque nouvelle ferme ou
hameau est relié au voisin le plus proche (ici Ordhrann, case voisine, sans étape) ; routes existantes
inchangées. Script reproductible : `lore_v1066.py` (appliqué au fichier v1.0.65).

| Case | Terrain | Contenu | Faune (niveaux) |
|---|---|---|---|
| N010_W011 | plaine avec fleuve (Syzygie) | aucun lieu (lit du fleuve) | lapin (1-3), corbeau (1-4), loutre (1), renard (2-5) |
| N010_W010 | plaine (Syzygie) | Ferme **Thydmar** (`hamlet_tithemead`, `farm_hamlet` / `hameau`) : ferme de la dîme, blé, foin et chevaux de remonte des garnisons de Syzygie `[GD]` ; route 000166 vers Ordhrann. POI **Lices des novices** (`lieu_lices_des_novices`, `poi_lices_des_novices`, `camp`) à distance de la ferme : exercices des novices `[GD]` | poule, coq (1), chien (2-6), bœuf (3-6), cheval (3-8), lapin |
| N010_W009 | lisière (Syzygie) | POI **Camp des parjures** (`lieu_camp_des_parjures`, `poi_camp_des_parjures`, `camp`) : écuyers chassés de l'Ordre pour parjure et brigands `[GD]` | renard, araignée (3-8), corbeau, biche (2-6) |
| N009_W011 | plaine avec fleuve | Syzygie (grande ville, inchangée) | inchangée |
| N009_W010 | plaine | **Ordhrann** (hameau de départ) ; routes 000123 (Syzygie), 000166, 000167 ; sentiers 000168 à 000171 vers les 4 POI | chien, poule |
| N009_W009 | lisière (Première Province) | Hameau de garnison **Vharholdt** (`hamlet_wardholt`, `farm_hamlet` / `hameau`) : palissade, poste de garde de l'Ordre face à la forêt elfique, bûcherons et charbonniers `[GD]` ; route 000167 vers Ordhrann | chien, âne (2-4), biche, lapin, renard |
| N008_W011 | plaine avec fleuve (Syzygie) | aucun lieu (lit du fleuve ; route 000021 Syzygie → Iustarn inchangée) | lapin, corbeau, loutre, renard |
| N008_W010 | plaine (Première Province) | POI **Stèle des Serments** (`lieu_stele_des_serments`, `poi_stele_des_serments`, `sanctuaire`) : stèle de granit gravée de la devise de l'Ordre, serment des novices devant un frère aîné `[GD]` ; devise et frères aînés `[BD-T4]` | mouton (1), lapin, corbeau, renard |
| N008_W009 | lisière (Première Province) | POI **Ruines de la tour du guet** (`lieu_ruines_tour_du_guet`, `poi_ruines_tour_du_guet`, `ruine`) : tour abandonnée depuis des générations face à la forêt elfique, cave à vermine `[GD]` (aucune destruction de l'époque du jeu) | araignée, corbeau, renard |

- **Routes** (`routes`) : 000166 Ordhrann → Thydmar, 000167 Ordhrann → Vharholdt (`road`, cases
  voisines, sans `waypoints`) ; sentiers 000168 à 000171 (`path`, sans écurie) d'Ordhrann vers les 4 POI.
- **Services** : 2 hameaux (taille `hameau`) ; écuries d'après les routes `road` : Ordhrann 3 (au lieu
  de 1), Thydmar et Vharholdt 1 ; 1067 → 1077 PNJ de service.
- **Corridor des départs** (`connect_start_cities`) : avec Vharholdt, le corridor qui relie les départs
  passe par N008_W008 (forêt elfique, désormais générée) au lieu de N006_W009 et N006_W008, ce qui aurait
  retiré Dys (N005_W009) du monde jouable ; ces trois cellules sont ajoutées explicitement à
  `generated_cells` (dernière ligne) : 180 → 181 cellules générées, aucune perdue.
- **Faune** : les 8 cases hors Syzygie n'avaient aucune créature ; espèces existantes de niveau 1 à 10
  seulement.
- **Points incertains** : noms ; « Stèle » plutôt que « Pierre » des Serments (le mot « Pierre » est un
  nom du monde et ferait refuser des PNJ nains par `validate_city_services.py`) ; les Lices partagent la
  case de Thydmar (5 cases libres pour 6 lieux) ; Parsifal et l'évacuation de l'Ordre vers Syzygie
  (`[BD-T10]`) ne sont pas évoqués ; loutre et mouton ont un niveau par défaut (1-1) ; la stèle et les
  lices pourraient porter des PNJ ou quêtes d'accueil (aucun créé).

> **v1.0.72** (section 16.1) : Vharholdt est au fond d'une crevasse en cul-de-sac, avec une mine ; la
> route Thydmar → Ostrevan (000198) remplace la route 000066 Syzygie → Ostrevan.

> **v1.0.76** (section 16.5) : sentiers 000169 (Lices des novices) et 000170 (Camp des parjures) supprimés,
> leurs lieux étant sur les routes 000166 et 000198.

### 15.4 Grakhul — Dzorak (v1.0.67)

Centre N008_E012 (`hameau_grakhul`, v1.0.61). Les 9 cases étaient déjà générées. Ghulvathan est en
N009_E011 dans le monde jouable (`world_master.json`) mais en N012_E012 dans le lore (section 17) :
**rien n'est posé** dans N009_E011, pas même de la faune. Mhozrak (N006_E011) et Horkher (N006_E014)
sont hors région. Thème : les clans Dzorak et les croyances des esprits des orques (`lore.religions`,
`religion_esprits_orques`, v1.0.58) — kraals, totem chamanique, arène, camp de guerre, chasse ; le totem
est ajouté aux `lieux_de_culte` de `religion_esprits_orques`. Routes selon la règle du propriétaire
v1.0.65 : chaque nouveau kraal est relié au voisin le plus proche (ici Grakhul, case voisine, sans étape) ;
routes existantes inchangées (000125 vers Ghulvathan, 000142 Mhozrak → Grakhul). Les PNJ de
service des kraals sont Dzorak (`RACE_FACTIONS` de `generate_city_services.py` : `dzorak_orcs`). Script
reproductible : `lore_v1067.py` (appliqué au fichier v1.0.66).

| Case | Terrain | Contenu | Faune (niveaux) |
|---|---|---|---|
| N009_E011 | forêt | Ghulvathan du monde jouable (inchangée, rien n'est posé) | inchangée |
| N009_E012 | forêt | POI **Arène des Jeunes-Sangs** (`lieu_arene_des_jeunes_sangs`, `poi_arene_des_jeunes_sangs`, `camp`) : fosse de combat entre Grakhul et Ghulvathan, épreuve de l'arène des jeunes guerriers `[GD]` ; épreuve et festin `[BD-A4 p.30-32]`, trône de défenses `[BD-A5 p.12]` | araignée (3-8), corbeau (1-4), renard (2-5), biche (2-6) |
| N009_E013 | forêt | POI **Camp de guerre du clan Ghazrak** (`lieu_camp_de_guerre_ghazrak`, `poi_camp_de_guerre_ghazrak`, `camp`) : le clan rassemble ses guerriers avant de rejoindre les armées de la Lune Noire `[GD]` ; trophées de têtes `[BD-A4 p.29-30]` | chien (2-6), araignée, corbeau, renard |
| N008_E011 | forêt | POI **Totem d'Ogunta** (`lieu_totem_d_ogunta`, `poi_totem_d_ogunta`, `sanctuaire`) : cercle de pierres et totem de crânes, osselets, runes de puissance, mémoire de la chamane Ogunta `[GD]` ; `[BD-A4 p.8-15]` | corbeau, araignée, biche, lapin (1-3) |
| N008_E012 | lisière | **Grakhul** (hameau de départ) ; routes 000125 (Ghulvathan), 000142 (Mhozrak), 000172, 000173 ; sentiers 000174 à 000178 vers les 5 POI | chien, chèvre (1-3) |
| N008_E013 | lisière | Kraal **Gharzuk** (`hamlet_gharzuk`, `farm_hamlet` / `hameau`) : chasseurs et charbonniers, gibier fumé, peaux, bois des palissades `[GD]` ; route 000173 vers Grakhul | chien, biche, lapin, renard |
| N007_E011 | lisière | POI **Affût de la Grande Chasse** (`lieu_affut_de_la_grande_chasse`, `poi_affut_de_la_grande_chasse`, `camp`) : camp de chasseurs, départ de la Grande Chasse (`fete_orques_grande_chasse`) `[GD]` ; route 000142 inchangée | biche, lapin, renard, corbeau |
| N007_E012 | plaine | Kraal **Thokrul** (`hamlet_thokrul`, `farm_hamlet` / `hameau`) : éleveurs, chèvres, bœufs et ânes de bât, peaux tannées `[GD]` ; route 000172 vers Grakhul | chèvre, bœuf (3-6), âne (2-4), chien, lapin |
| N007_E013 | plaine (Marche de l'Est) | POI **Ruines du fortin des Marches** (`lieu_ruines_fortin_des_marches`, `poi_ruines_fortin_des_marches`, `ruine`) : fortin impérial abandonné depuis la conquête de la Marche de l'Est par la Lune Noire, avant le T1 `[BD-A5 p.38-44]` ; le fortin est `[GD]` | araignée, corbeau, renard, lapin |

- **Routes** (`routes`) : 000172 Grakhul → Thokrul, 000173 Grakhul → Gharzuk (`road`, cases voisines,
  sans `waypoints`) ; sentiers 000174 à 000178 (`path`, sans écurie) de Grakhul vers les 5 POI.
- **Services** : 2 kraals (taille `hameau`) ; écuries d'après les routes `road` : Grakhul 4 (au lieu
  de 2), Thokrul et Gharzuk 1 ; 1077 → 1090 PNJ de service, tous Dzorak dans les kraals.
- **Faune** : les 8 cases hors Ghulvathan n'avaient aucune créature ; espèces existantes de niveau 1 à 10
  seulement. Sanglier (8-15), loup (5-12) et sanglier de guerre (15-25, N007_E014, hors région) dépassent
  la tranche : la Grande Chasse et le festin de sanglier restent un décor.
- **Points incertains** : noms ; le clan Ghazrak est inventé (aucun personnage de la BD) ; le totem ne dit
  rien de l'esprit d'Ogunta lié à l'anneau de Greldinard (Q22) ; Greldinard n'est pas évoqué ; l'arène
  touche la case de Ghulvathan, dont la position reste ouverte (section 17) ; la chèvre (1-3) et le chien
  sont les seuls animaux de Grakhul ; le totem, l'arène et l'affût pourraient porter des PNJ ou quêtes
  d'accueil (aucun créé).

> **v1.0.76** (section 16.5) : sentiers 000175 (Arène des Jeunes-Sangs) et 000177 (Affût de la Grande Chasse)
> supprimés, leurs lieux étant sur les routes 000125 et 000142.

### 15.5 Drakhenhal — Chevaliers-Dragons (v1.0.68)

Centre S004_W004 (`hameau_wyrmhallow`, v1.0.61). Les 9 cases étaient déjà générées. Le Palais des Maîtres
des Dragons et le Sanctuaire des Chevaliers Dragons (S003_W004, `poi_palais_passe` et
`poi_sanctuaire_chevaliers_dragons` dans le monde jouable) et Ekvhitorn (S005_W004, port du Royaume Drach)
sont dans la région mais **rien n'y est posé**, faune comprise. Thème : l'élevage et le dressage des
Chevaliers-Dragons — bergers qui nourrissent les dragons du Palais, haras des montures des écuyers, aire
de dressage, nids abandonnés (les œufs sont gardés dans les sous-sols du Palais, aucun commerce de dragons
ni d'œufs, v1.0.58), cairn du pacte ; le cairn est ajouté aux `lieux_de_culte` de
`religion_croyances_mineures` (culte du pacte). Routes selon la règle du propriétaire v1.0.65 : chaque
nouveau hameau est relié au voisin le plus proche (ici Drakhenhal, case voisine orthogonale, sans étape) ;
routes existantes inchangées (000124 vers le Palais, 000082 Palais → Ekvhitorn, 000017). Population
humaine : `RACE_FACTIONS` de `generate_city_services.py` inchangé. Script reproductible : `lore_v1068.py`
(appliqué au fichier v1.0.67).

| Case | Terrain | Contenu | Faune (niveaux) |
|---|---|---|---|
| S003_W003 | neiges éternelles | POI **Nids abandonnés des Crêtes** (`lieu_nids_abandonnes_des_cretes`, `poi_nids_abandonnes_des_cretes`, `ruine`) : aires de ponte désertées depuis des générations, coquilles brisées et ossements `[GD]` ; œufs dans les sous-sols du Palais (`city_dragon_palace`), vieux dragons et progéniture `[BD-T2]` ; aucun dragon n'y vit | vautour (1), corbeau (1-4), aigle (1), marmotte (1) |
| S003_W004 | neiges éternelles | Palais des Maîtres des Dragons et Sanctuaire des Chevaliers Dragons (inchangés, rien n'est posé) | inchangée |
| S003_W005 | neiges éternelles | POI **Cairn des Ailes tombées** (`lieu_cairn_des_ailes_tombees`, `poi_cairn_des_ailes_tombees`, `sanctuaire`) : chevaliers et dragons tombés en vol, serment des écuyers au pacte `[GD]` ; pacte `[BD-T2]`, rompu au T14 seulement `[BD-T14 p.21-23]` | aigle, corbeau, marmotte, chèvre (1-3) ; Grand Ancien (66-70) retiré |
| S004_W003 | montagne | Hameau **Krakhol** (`hamlet_cragfold`, `farm_hamlet` / `hameau`) : bergers, chèvres, moutons et bœufs dont une part monte au Palais pour nourrir les dragons `[GD]` ; route 000179 vers Drakhenhal | chèvre, mouton (1), bœuf (3-6), chien (2-6), marmotte |
| S004_W004 | montagne | **Drakhenhal** (hameau de départ) ; routes 000124 (Palais), 000179, 000180 ; sentiers 000181 à 000184 vers les 4 POI | chien, chèvre, mulet (1) |
| S004_W005 | montagne | Hameau **Bhridrak** (`hamlet_bridlecrag`, `farm_hamlet` / `hameau`) : élevage de montures (chevaux de montagne, mulets, poneys) des écuyers, selliers `[GD]` ; écuyers qui apprennent à monter (v1.0.61), « J'ai pas le droit de monter un dragon » `[BD-T2]` ; route 000180 vers Drakhenhal | cheval (3-8), mulet, poney (1), âne (2-4), chien |
| S005_W003 | montagne (Royaume Drach) | POI **Ruines du pont des Gorges** (`lieu_ruines_pont_des_gorges`, `poi_ruines_pont_des_gorges`, `ruine`) : pont suspendu et corps de garde abandonnés depuis des générations `[GD]` ; gorges et ponts suspendus du royaume des Chevaliers-Dragons `[BD]` (lieu distinct du pont de la Passe, `[BD-T2]`) | araignée (3-8), vautour, corbeau, marmotte |
| S005_W004 | plaine (Royaume Drach) | Ekvhitorn (ville portuaire, inchangée) | inchangée |
| S005_W005 | montagne (Royaume Drach) | POI **Aire de dressage des écuyers** (`lieu_aire_de_dressage_des_ecuyers`, `poi_aire_de_dressage_des_ecuyers`, `camp`) : selle de dragon sur poutre pivotante, lance, ordres en dracchen `[GD]` ; combat aérien `[BD]`, langue dracchen `[BD-T2]` | cheval, corbeau, aigle, chèvre ; dragon des Princes Dragons (40-48) retiré |

- **Routes** (`routes`) : 000179 Drakhenhal → Krakhol, 000180 Drakhenhal → Bhridrak (`road`, cases
  voisines, sans `waypoints`) ; sentiers 000181 à 000184 (`path`, sans écurie) de Drakhenhal vers les 4 POI.
- **Services** : 2 hameaux (taille `hameau`) ; écuries d'après les routes `road` : Drakhenhal 3 (au lieu
  de 1), Krakhol et Bhridrak 1 ; 1090 → 1102 PNJ de service, tous humains.
- **Faune** : bestiaire v1.0.58, pas de dragon adulte en zone débutant : le Grand Ancien
  (`creature_dragon_grand_ancien`) est retiré de S003_W005 (il reste en S002_W005 et S004_W006, hors
  région) et le dragon des Princes Dragons (`creature_dragon_fratus_t8`) de S005_W005 (il reste en
  S005_W006 et au Palais). Espèces existantes de niveau 1 à 10 seulement ; aucun dragonnet du bestiaire
  n'est dans la tranche (dragonnet-léopard 14-22), aucun n'est créé.
- **Points incertains** : noms ; les dragons du Palais (40-48) restent dans la case du Palais, au cœur de
  la région (lieu de la BD, non modifié) ; la note v1.0.61 de Drakhenhal dit les cases est et ouest en
  neiges éternelles alors que S004_W003 et S004_W005 sont en montagne (les hameaux suivent le terrain des
  cellules) ; le tribut de bétail pour les dragons et l'abandon des nids sont inventés ; aigle, vautour,
  marmotte, mulet, poney et mouton ont un niveau par défaut (1-1) ; l'aire de dressage et le cairn
  pourraient porter des PNJ ou quêtes d'accueil (aucun créé).

> **v1.0.76** (section 16.5) : Bhridrak passe en S004_W006 et Krakhol en S004_W002, hors de la région 3×3
> (`game_design.depart.region` inchangée), dont ils restent le haras et la bergerie ; routes 000180 et 000179
> allongées par leur ancienne case. Leurs animaux domestiques les suivent ; S004_W005 garde marmottes et corbeaux,
> S004_W003 sa marmotte. Le Palais (S003_W004) et Ekvhitorn (S005_W004) ne changent pas.

### 15.6 Durnhalde — Nains (v1.0.69)

Centre S007_E017 (`hameau_durnhalde`, v1.0.61). Les 9 cases étaient déjà générées et toutes en montagne
(aucune case volcanique, aucune rivière). Ghrunke Dash (S007_E016, cité naine, `ville_ghrunke_dash`) est
dans la région mais **rien n'y est posé**, faune comprise ; le cratère du volcan et le Grand Hall des nains
(S008_E014) ainsi que les cases volcaniques de l'ouest (S007_E015, S008_E015) sont hors région. Thème : les
mines et les forges qui font la réputation de Ghrunke Dash (« célèbre dans l'Empire pour la qualité de ses
métaux » `[BD-T3 pl.16]`, charbon `[BD-T9 p.12]`) — hameau minier, houillère, galeries effondrées, puits des
apprentis, convois de minerai, prospecteurs, autel des ancêtres ; l'autel est ajouté aux `lieux_de_culte` de
`religion_nains` (« Le Métal, le Feu et la Lave »). Routes selon la règle du propriétaire v1.0.65 : chaque
nouveau hameau est relié au voisin le plus proche, sans étape : Kholbrakh à Durnhalde (case voisine
orthogonale ; Ghrunke Dash n'est que diagonal), Ysenkhal à Kholbrakh (case voisine orthogonale ; Durnhalde
n'est que diagonal) ; routes existantes inchangées (000126 Durnhalde → Ghrunke Dash, 000148
Ghrunke Dash → hamlet_0196). Les PNJ de service des hameaux sont nains (`RACE_FACTIONS` de
`generate_city_services.py` : `faction_dwarves`). Script reproductible : `lore_v1069.py` (appliqué au
fichier v1.0.68).

| Case | Terrain | Contenu | Faune (niveaux) |
|---|---|---|---|
| S006_E016 | montagne | POI **Autel des Ancêtres** (`lieu_autel_des_ancetres`, `poi_autel_des_ancetres`, `sanctuaire`) : niche aux visages des ancêtres des clans, premier outil forgé déposé en offrande, marteaux frappés au sol `[GD]` ; rythme des marteaux, « nés du métal, du feu et de la lave » `[BD-T14 p.39]` | corbeau (1-4), chèvre (1-3), marmotte (1), aigle (1) |
| S006_E017 | montagne (nains de l'Est) | POI **Puits des Apprentis** (`lieu_puits_des_apprentis`, `poi_puits_des_apprentis`, `salle`) : mine de cuivre des apprentis de Durnhalde, niveaux profonds à vermine `[GD]` ; mines d'apprentissage de Durnhalde (v1.0.61) | rat (1), araignée (3-8), chèvre |
| S006_E018 | montagne (nains de l'Est) | POI **Galeries effondrées de la Vieille Veine** (`lieu_galeries_effondrees_vieille_veine`, `poi_galeries_effondrees_vieille_veine`, `ruine`) : veine de fer épuisée, galeries effondrées depuis des générations `[GD]` (aucune destruction de l'époque du jeu) ; tunnels nains `[BD-T5]` | rat, araignée, corbeau, marmotte |
| S007_E016 | montagne | Ghrunke Dash (grande ville, inchangée, rien n'est posé) | inchangée |
| S007_E017 | montagne (nains de l'Est) | **Durnhalde** (hameau de départ) ; routes 000126 (Ghrunke Dash), 000185 (Kholbrakh) ; sentiers 000187 à 000191 vers les 5 POI | chien, mulet, rat |
| S007_E018 | montagne (nains de l'Est) | POI **Camp des prospecteurs** (`lieu_camp_des_prospecteurs`, `poi_camp_des_prospecteurs`, `camp`) : tentes, tranchées d'essai, recherche de nouvelles veines `[GD]` ; paiement en gemmes `[BD-T3]` | vautour (1), aigle, marmotte, corbeau |
| S008_E016 | montagne | POI **Relais des convois de minerai** (`lieu_relais_des_convois`, `poi_relais_des_convois`, `camp`) : pesée et regroupement des convois de minerai et de charbon sous escorte avant Ghrunke Dash `[GD]` ; chars blindés et mercenaires nains `[BD-T3 pl.17-18]` | mulet, âne (2-4), poney (1), corbeau |
| S008_E017 | montagne (nains de l'Est) | Hameau de houilleurs **Kholbrakh** (`hamlet_kohlbrand`, `farm_hamlet` / `hameau`) : puits de charbon, meules de coke, bas fourneaux `[GD]` ; charbon `[BD-T9 p.12]` ; routes 000185 vers Durnhalde et 000186 vers Ysenkhal | mulet, âne, chien, chèvre, rat |
| S008_E018 | montagne (nains de l'Est) | Hameau minier **Ysenkhal** (`hamlet_eisenkehl`, `farm_hamlet` / `hameau`) : mines de fer étayées, terrils, treuils ; minerai à dos de mulet vers les forges de Ghrunke Dash `[GD]` ; route 000186 vers Kholbrakh (voisin orthogonal ; Durnhalde n'est que diagonal) | mulet (1), chien (2-6), chèvre, rat |

- **Routes** (`routes`) : 000185 Durnhalde → Kholbrakh, 000186 Kholbrakh → Ysenkhal (`road`, cases
  voisines, sans `waypoints`) ; sentiers 000187 à 000191 (`path`, sans écurie) de Durnhalde vers les 5 POI.
- **Services** : 2 hameaux (taille `hameau`) ; écuries d'après les routes `road` : Durnhalde 2 (au lieu
  de 1), Kholbrakh 2, Ysenkhal 1 ; 1102 → 1114 PNJ de service, tous nains dans les nouveaux hameaux.
- **Placement d'Ysenkhal** (contrôlé par `tools/world_gen`) : au nord (S006_E017), le corridor des
  départs (`connect_start_cities`) passait le long de S005_E017 (Baronnie de Moorks, géant brun 32-44,
  dragon noir 45-55), qui devenait jouable au contact de la région ; à l'est (S007_E018), le hameau rendait
  inaccessible un lieu procédural de la case (avertissement « chemin impossible vers …_mine_0 »). Ysenkhal
  est donc au sud-est (S008_E018) : corridor inchangé, 181 → 181 cellules générées, aucune ajoutée ni
  perdue, aucun nouvel avertissement du dry-run.
- **Faune** : les 8 cases hors Ghrunke Dash n'avaient aucune créature, aucune n'est retirée ; espèces
  existantes de niveau 1 à 10 seulement. La créature de lave (S008_E014), le géant de feu (S009_E014), les
  géants bruns et dragons noirs (S005_E015 à S005_E017) restent hors région.
- **Points incertains** : noms (consonance germanique alignée sur Durnhalde) ; le culte des ancêtres est
  inventé (la BD ne donne que le rythme des marteaux) ; l'« eau à l'est » de Ghrunke Dash `[BD-T3 pl.16]`
  n'a pas de rivière dans les cellules ; le Relais et l'Autel touchent la case de Ghrunke Dash, desservis par
  des sentiers depuis Durnhalde ; mulet, poney, rat, marmotte, aigle et vautour ont un niveau par défaut
  (1-1) ; l'autel et le puits pourraient porter des PNJ ou quêtes d'accueil (aucun créé).

### 15.7 Syllaërin — Hauts Elfes (v1.0.70)

Centre N007_W006 (`hameau_silverglade`, v1.0.61). Les 9 cases étaient déjà générées et toutes en forêt.
Northind (N007_W005, grande ville, `ville_northind`), le village Orkh (N008_W006, monde jouable,
`ville_orkh`) et la Porte 5 des enfers (N008_W007, `lieu_portail_enfer_5`, château abandonné « à l'écart
des routes ») sont dans la région mais **rien n'y est posé**, faune comprise ; N006_W005 a une rivière au
centre de la case (code `R` de la grille, le générateur pose les POI au centre) : **aucun lieu**, seulement
de la faune. Les Ruines du château de Thenhart (N009_W004) et les marais maudits plus au nord sont hors
région. Thème : les croyances des peuples des bois (« Mère Nature et les Vents », `religion_peuples_des_bois`,
v1.0.58) et la garde de la forêt elfique — bosquet sacré, autel des Vents, tour de guet, ruines anciennes ;
l'autel et le bosquet sont ajoutés aux `lieux_de_culte` de `religion_peuples_des_bois`. Routes selon la
règle du propriétaire v1.0.65 : chaque nouveau hameau est relié au voisin le plus proche, sans étape :
Ghwenaëth et Faernilh à Syllaërin (case voisine orthogonale ; Northind n'est que diagonal de
Ghwenaëth, le village Orkh que diagonal de Faernilh) ; routes existantes inchangées (000127
Syllaërin → Northind, 000077 et 000085 de Northind). Les PNJ de service des hameaux sont hauts elfes
(`RACE_FACTIONS` de `generate_city_services.py` : `faction_hauts_elfes`). Script reproductible :
`lore_v1070.py` (appliqué au fichier v1.0.69).

| Case | Terrain | Contenu | Faune (niveaux) |
|---|---|---|---|
| N006_W007 | forêt (forêt elfique) | POI **Bosquet des Pavanes** (`lieu_bosquet_des_pavanes`, `poi_bosquet_des_pavanes`, `sanctuaire`) : cercle d'arbres centenaires où les jeunes elfes apprennent les pavanes sacrées `[GD]` ; pavanes en l'honneur de Mère Nature `[BD-T14 p.19]` | biche (2-6), lutin (5-10), hibou (1), écureuil (1) |
| N006_W006 | forêt (Province de Northind) | Hameau de cueilleurs **Ghwenaëth** (`hamlet_greenbough`, `farm_hamlet` / `hameau`) : herboristes, séchoirs à herbes et à champignons `[GD]` ; route 000192 vers Syllaërin. POI **Autel des Vents** (`lieu_autel_des_vents`, `poi_autel_des_vents`, `sanctuaire`) à l'écart du hameau : premier message confié aux Vents `[GD]` ; Vents messagers `[BD-T12 p.6, 10]` | lapin (1-3), écureuil, biche, renard (2-5) |
| N006_W005 | forêt avec rivière (Province de Northind) | aucun lieu (rivière au centre de la case) | biche, loutre (1), renard, lapin |
| N007_W007 | forêt (forêt elfique) | Hameau de facteurs d'arcs **Faernilh** (`hamlet_fernhollow`, `farm_hamlet` / `hameau`) : arcs, bois d'if, replantation `[GD]` (`[BD-A4 p.6]`) ; route 000193 vers Syllaërin. POI **Tour des Flèches blanches** (`lieu_tour_des_fleches_blanches`, `poi_tour_des_fleches_blanches`, `camp`) à l'écart du hameau : tour de guet de bois vivant `[GD]` ; flèche à empennage blanc `[HS]` | biche, renard, corbeau (1-4), lutin |
| N007_W006 | forêt (Province de Northind) | **Syllaërin** (hameau de départ) ; routes 000127 (Northind), 000192, 000193 ; sentiers 000194 à 000197 vers les 4 POI | lapin, écureuil, renard |
| N007_W005 | forêt (Province de Northind) | Northind (grande ville, inchangée, rien n'est posé) | inchangée |
| N008_W007 | forêt (forêt elfique) | Porte 5 des enfers (lieu BD, inchangé, rien n'est posé) | inchangée (démon à tête de sanglier 30-40) |
| N008_W006 | forêt (Province de Northind) | village Orkh (monde jouable, inchangé, rien n'est posé) | inchangée (aucune) |
| N008_W005 | forêt (Province de Northind) | POI **Ruines du Temple sylvestre** (`lieu_ruines_du_temple_sylvestre`, `poi_ruines_du_temple_sylvestre`, `ruine`) : temple elfe abandonné depuis des générations, quand la forêt reculait devant les colons `[GD]` (`[BD-A4 p.4-6]` ; aucune destruction de l'époque du jeu, sans rapport avec l'incendie de Northind `[BD-T8]`) | araignée (3-8), corbeau, chouette (1), renard |

- **Routes** (`routes`) : 000192 Syllaërin → Ghwenaëth, 000193 Syllaërin → Faernilh (`road`, cases
  voisines, sans `waypoints`) ; sentiers 000194 à 000197 (`path`, sans écurie) de Syllaërin vers les 4 POI.
- **Services** : 2 hameaux (taille `hameau`) ; écuries d'après les routes `road` : Syllaërin 3 (au lieu
  de 1), Ghwenaëth et Faernilh 1 ; 1114 → 1127 PNJ de service, tous hauts elfes dans les nouveaux hameaux.
- **Corridor des départs** (`connect_start_cities`, contrôlé par `tools/world_gen`) : avec Ghwenaëth, le
  corridor ne passe plus par N006_W004 (forêt de la Province de Northind), qui est ajoutée explicitement à
  `generated_cells` (dernière ligne) ; avec Faernilh, il passe par N007_W008 (forêt elfique, sans
  créature ni lieu), désormais générée. L'ordre des villes compte (Kruskal) : les deux hameaux sont en fin
  de liste de `cities` (insérés après Syllaërin, ils ajoutaient aussi N004_W005). 181 → 182 cellules
  générées, aucune perdue, aucun nouvel avertissement du dry-run. Aucune case libre de la région ne
  laissait le corridor inchangé avec deux hameaux.
- **Faune** : les 5 cases libres et le centre n'avaient aucune créature, aucune n'est retirée ; espèces
  existantes de niveau 1 à 10 seulement. La fée (12-20) et les lutins de N009_W006 à N009_W008 restent hors
  région.
- **Points incertains** : noms (consonance anglaise alignée sur Syllaërin) ; le **démon à tête de
  sanglier (30-40)** reste dans la case de la Porte 5 des enfers (lieu BD non modifié, comme le Palais de
  Drakhenhal) : à retirer de N008_W007 si le propriétaire veut la région entièrement débutante (il resterait
  à la porte, `zones_chasse` `lieu_portail_enfer_5`) ; la Tour est de genre `camp` (aucun genre « tour »
  côté client) ; l'Autel et la Tour partagent la case d'un hameau (4 cases libres pour 6 lieux) ; le
  village-ambassade elfe `[HS]` n'est pas placé ; écureuil, loutre, hibou et chouette ont un niveau par
  défaut (1-1) ; le bosquet et l'autel pourraient porter des PNJ ou quêtes d'accueil (aucun créé).

> **v1.0.72** (section 16.1) : Syllaërin est déplacée seule en N007_W003 ; la région 3×3 reste centrée
> sur N007_W006. Les sentiers 000194 à 000197 partent de Ghwenaëth ou de Faernilh.

> **v1.0.76** (section 16.5) : sentier 000197 (Ruines du Temple sylvestre) supprimé, le lieu étant sur la route
> Syllaërin → Faernilh (000193).

### 15.8 Citadelle de la Légion — Légion infernale, carte des Enfers (v1.0.71)

Centre N000_E000 de la **carte des Enfers** (`citadelle_legion`, monde jouable seulement : pas de fiche
`villes`, v1.0.58). **Décisions du propriétaire (09/11/2026)**, notes `[DÉCISION] (v1.0.71)` sur
`faction_legion_infernale`, `regle_bestiaire_echelles` et `rule_niveaux_par_faction`, 3 entrées au registre :

1. **Coins ouverts** : la région 3×3 = les 9 cellules N001..S001 × W001..E001, toutes générées. Les coins
   gardent le code `M` (chaîne de montagnes) : `tools/world_gen` génère les cellules `M` comme sur le
   continent (S008_E009 à S008_E011) ; pentes médianes ≈ 20° (≈ 15° sur la croix), 91 % du sol sous 35°,
   donc praticable. La couronne N002/S002, W002/E002 reste `M`, non générée ([`ENFERS.md`](ENFERS.md) §1).
2. **Niveaux** : les Enfers sont une zone de départ de niveau 1 à 10 ; seuls les boss et les abords des
   portails peuvent être plus élevés. `regle_bestiaire_echelles` : « Enfers, volcan, boss mondiaux 55-70 »
   devient « volcan, boss mondiaux 55-70 ; Enfers (départ de la Légion infernale) 1-10, sauf boss et
   abords des portails » (autres tranches inchangées).
3. **Pas de hameau** : la Citadelle reste la seule ville ; services inchangés (1127 PNJ, la Citadelle n'a
   pas de fiche `villes`).

Le lore n'a pas de fiche `cells` pour les Enfers (N000_E000… sont des cases du continent) : les lieux
portent `cell` vide, `carte` `enfers` et `carte_cell` ; les créatures citent la case `enfers:<case>` dans
`zones_chasse` (pas de `creature_ids`). `game_design.depart.region` de la faction : `carte` `enfers`,
9 `cells`, `niveaux` [1, 10]. Toutes les cases de la croix portent un portail (I à IV sur les bras, V au
centre) : les POI sont dans les 4 coins, plus un poste de garde à 400 m du Portail I (placement du
générateur, POI sans ville dans la case), comme les Ruines de Wismerhill. L'Autel est ajouté aux
`lieux_de_culte` de `religion_enfers_princes_demons`. Script reproductible : `lore_v1071.py` (appliqué
au fichier v1.0.70).

| Case | Terrain | Contenu | Faune (niveaux) |
|---|---|---|---|
| N001_W001 | montagne (`M`, ouverte) | POI **Ruines du Bastion des Damnés** (`lieu_ruines_bastion_des_damnes`, `poi_ruines_bastion_des_damnes`, `ruine`) : bastion d'un maître de plan déchu, englouti par les coulées depuis des âges `[GD]` ; un maître par plan `[BD-A5 p.18]` | diablotin errant (1-4), salamandre (1) |
| N001_E000 | volcanique | Portail II (inchangé, rien n'est posé) | chien des cendres (2-6), salamandre ; petit démon (8-14, abords du portail) |
| N001_E001 | montagne (`M`, ouverte) | POI **Camp d'épreuve des Recrues** (`lieu_camp_epreuve_des_recrues`, `poi_camp_epreuve_des_recrues`, `camp`) : arène où la Légion éprouve les démons nés à la Citadelle `[GD]` | chien des cendres, diablotin errant |
| N000_W001 | volcanique | Portail III (inchangé, rien n'est posé) | chien des cendres, salamandre ; petit démon (abords) |
| N000_E000 | volcanique | **Citadelle de la Légion** (départ) et Portail V (inchangés) | diablotin errant, chien des cendres |
| N000_E001 | volcanique | Portail IV (inchangé, rien n'est posé) | chien des cendres, salamandre ; petit démon (abords) |
| S001_W001 | montagne (`M`, ouverte) | POI **Autel des Pactes** (`lieu_autel_des_pactes`, `poi_autel_des_pactes`, `sanctuaire`) : pactes payés en âmes ou en sang, serment des jeunes démons `[GD]` (religion v1.0.58) | diablotin errant, salamandre |
| S001_E000 | volcanique | Portail I (inchangé) ; POI **Poste de garde du Portail I** (`lieu_poste_garde_portail_1`, `poi_poste_garde_portail_1`, `camp`) à 400 m à l'est du portail `[GD]` | chien des cendres, salamandre ; petit démon (abords) |
| S001_E001 | montagne (`M`, ouverte) | POI **Faille des Cohortes** (`lieu_faille_des_cohortes`, `poi_faille_des_cohortes`, `faille`) : crevasse par où descendent les âmes `[GD]` ; « des milliers d'âmes » `[BD-T10 p.34]`, âmes « en cohortes » `[BD-T12 p.38]` | diablotin errant, chien des cendres |

- **Routes** : aucune. Le réseau routier du lore (`routes`) est fait de cases du continent et ne couvre
  pas les Enfers ; `tools/world_gen` ne relie que les villes du master (une seule aux Enfers : 0 route).
  Rien n'est forcé.
- **Faune** : aucune espèce démoniaque existante n'était dans 1-10 ; deux fiches `[GD]` alignées sur les
  archétypes de jeu déjà posés autour de la Citadelle (faune d'accueil des démons) : **Diablotin errant**
  (`creature_diablotin_errant`, 1-4, archétype 150) et **Chien des cendres** (`creature_chien_des_cendres`,
  2-6, archétype 151) ; salamandre (existante, 1). Le petit démon (8-14) est rattaché aux abords des
  portails I à IV (exception de la décision 2). Les espèces de haut niveau dont l'habitat cite les Enfers
  restent aux portes du continent et à la Porte du T12 (`zones_chasse` inchangées).
- **Générateur** : `Places.cpp` donne les mines procédurales des coins à la Légion (race `demons`) au lieu
  des nains (aucune ville démon sur le continent : sortie des Royaumes inchangée) ; tests `world_gen_tests`,
  `world_places_tests`, `start_locations_tests` passés à 9 cellules. 5 → 9 cellules générées.
- **Faune procédurale** : sur la carte des Enfers, `Population.cpp` (`CreatureFor`) ne tire plus par biome
  mais dans la tranche 1-10 : diablotins (150) près de la Citadelle, puis chiens des cendres (151), et
  ogres des collines (161, niveau 10) au plus loin ; plus d'élémentaire de braise (164, niveau 12). Les
  légionnaires (241) des mines des coins sont des PNJ d'ambiance de la Légion (hostiles aux seuls humains).
  Continent inchangé. Test `world_gen_tests` « faune de niveau 1 a 10 ».
- **Points incertains** : noms ; le poste de garde est sur la case du Portail I (à
  400 m) ; la région `region_enfers_t00` (Enfers des préquelles, hors carte) sert faute de région du lore
  pour la carte jouable ; le Bastion et l'Autel pourraient porter des quêtes d'accueil (aucune créée).

## 16. Corrections et ajouts du propriétaire

**Table des matières de la section 16** (lots du propriétaire de la branche `carte/corrections-v1.0.72`,
v1.0.72 → v1.0.107 ; la v1.0.108 n'est que documentation). Synthèse par version, impact jeu et
points ouverts : [`CHANGELOG_CARTE_v1.0.72-v1.0.108.md`](CHANGELOG_CARTE_v1.0.72-v1.0.108.md) ;
état du monde : [`ROYAUMES.md`](ROYAUMES.md) §11 ; éditeur : [`EDITEUR_LORE.md`](EDITEUR_LORE.md) ;
scripts : [`OUTILS_LORE.md`](OUTILS_LORE.md) ; index : [`README.md`](README.md).

| § | Version | Sujet | Résumé |
|---|---|---|---|
| [16.1](#161-corrections-v1072) | v1.0.72 | Corrections du propriétaire | 11 corrections du propriétaire : déplacements de villes, Vaerdhun sur sa colline, Vharholdt dans sa crevasse, Sanctuaire des Brisants, routes 000198-000206. |
| [16.2](#162-villes-moyennes-et-raid-de-la-mine-v1073) | v1.0.73 | Villes moyennes et raid de la mine | Trois villes moyennes (Fhelvakt, Hazhaëlin, Kholvard), Mine de la Traverse et son raid 10-15. |
| [16.3](#163-île-du-nord--île-de-la-trêve-v1074) | v1.0.74 | Île du Nord : Île de la Trêve | Île de la Trêve au nord : terrain fixé, région commune 45-60, 4 villes, ports, ligne maritime, raids et quêtes entre factions. |
| [16.4](#164-la-cité-redevient--syzygie--v1075) | v1.0.75 | La cité redevient « Syzygie » | La cité redevient « Syzygie » (fin de l'affichage « Aurore »). |
| [16.5](#165-corrections-de-routes-et-de-terrain-v1076) | v1.0.76 | Corrections de routes et de terrain | Tracés de routes (waypoints, jonctions) et corrections de terrain du lot 5. |
| [16.6](#166-île-de-la-trêve--relief-et-temples-v1077) | v1.0.77 | Île de la Trêve : relief et temples | Relief de l'Île de la Trêve (11 massifs), temples incas habités par les Hwakhari. |
| [16.7](#167-cellules-de-vaerdhun-et-des-brisants-décisions-du-1111-v1078) | v1.0.78 | Cellules de Vaerdhun et des Brisants, décisions du 11/11 | Cellules de Vaerdhun et des Brisants générées ; décisions du 11/11 (balisage, niveaux par faction). |
| [16.8](#168-raccordement-de-vaerdhun-au-monde-jouable-v1079) | v1.0.79 | Raccordement de Vaerdhun au monde jouable | Trois cases ouvertes pour relier Vaerdhun au monde jouable. |
| [16.9](#169-route-syzygie--vaerdhun-et-treuvhal-jouables-v1080) | v1.0.80 | Route Syzygie – Vaerdhun et Treuvhal jouables | Route Syzygie – Vaerdhun continue et Treuvhal jouable (3 cases). |
| [16.10](#1610-enfers-et-dragons-de-xygga-daprès-les-tomes-15-22-v1081) | v1.0.81 | Enfers et dragons de Xygga d'après les tomes 15-22 | Enfers (hiérarchie de Lucifer, 7 lieux, plans) et 11 dragons de Xygga cachés, d'après les tomes 15-22. |
| [16.11](#1611-les-douze-peuples-lointains-et-les-ophidiens-daprès-les-tomes-15-22-v1082) | v1.0.82 | Les douze peuples lointains et les Ophidiens d'après les tomes 15-22 | Les 12 peuples lointains (directions, comptoirs) et les Ophidiens (3 entrées cachées). |
| [16.12](#1612-palette-infernale-du-générateur-pour-les-enfers-v1083) | v1.0.83 | Palette infernale du générateur pour les Enfers | Palette infernale du générateur : roche rouge, basalte, cendre, lave ; ni herbe ni neige. |
| [16.13](#1613-route-frhozhol--der-hem-shelbem-par-le-deathtrap-canyon-v1084) | v1.0.84 | Route Frhozhol – Der Hem Shelbem par le Deathtrap Canyon | Route 000074 Frhozhol – Der Hem Shelbem imposée par le Deathtrap Canyon (S008_E010). |
| [16.14](#1614-balisage-des-zones-dangereuses-et-ancrages-manquants-v1085) | v1.0.85 | Balisage des zones dangereuses et ancrages manquants | Balisage des zones dangereuses (10 cellules, 5 balises) et ancrages de quêtes manquants. |
| [16.15](#1615-lieux-et-quêtes-de-moork-tsaroth-et-du-désert-de-loracle-v1086) | v1.0.86 | Lieux et quêtes de Moork, Tsaroth et du Désert de l'Oracle | Lieux et quêtes [GD] des cases jouables vides de Moork, Tsaroth et du Désert de l'Oracle. |
| [16.16](#1616-lieux-et-quêtes-des-gigantomorphes-de-la-via-magna-et-de-la-marche-de-lest-v1087) | v1.0.87 | Lieux et quêtes des Gigantomorphes, de la Via Magna et de la Marche de l'Est | Lieux et quêtes [GD] des Gigantomorphes, de la Via Magna et de la Marche de l'Est. |
| [16.17](#1617-ouverture-de-la-marche-de-lest-v1088) | v1.0.88 | Ouverture de la Marche de l'Est | Ouverture de la Marche de l'Est au jeu (45 cases, 5 villes, 40 lieux). |
| [16.18](#1618-quêtes-et-niveaux-du-royaume-des-nains-de-lest-v1089) | v1.0.89 | Quêtes et niveaux du Royaume des nains de l'est | Quêtes et niveaux du Royaume des nains de l'est (aucune case vide jouable). |
| [16.19](#1619-régions-et-niveaux-du-sud-centre-et-des-confins-du-midi-v1090) | v1.0.90 | Régions et niveaux du sud-centre et des Confins du Midi | 222 cases sans région rattachées ; régions et niveaux du sud-centre et des Confins du Midi. |
| [16.20](#1620-ouverture-dysenkhal--vozmarkh-et-des-routes-de-la-marche-v1091) | v1.0.91 | Ouverture d'Ysenkhal – Vozmarkh et des routes de la Marche | Ouverture de la route Ysenkhal – Vozmarkh et de 4 routes de la Marche coupées au mur invisible. |
| [16.21](#1621-régions-du-hors-série-et-provinces-v1092) | v1.0.92 | Régions du hors-série et provinces | Régions de référence = carte du hors-série ; anciennes régions devenues provinces. |
| [16.22](#1622-renommage-des-88-villes-aux-noms-anglais-v1093) | v1.0.93 | Renommage des 88 villes aux noms anglais | Renommage des 88 villes aux noms anglais (ni français ni anglais, style BD). |
| [16.23](#1623-noms-à-vérifier-hameaux-nains-et-description-dharrodh-v1094) | v1.0.94 | Noms à vérifier, hameaux nains et description d'Harrodh | Noms à vérifier tranchés (Kendrhir, Heusgly, hameaux nains), description d'Harrodh. |
| [16.24](#1624-placement-manuel-des-villes-et-des-lieux-v1095) | v1.0.95 | Placement manuel des villes et des lieux | Placement manuel des villes et lieux : mode Déplacer de l'éditeur, sync_positions.py, `position` au master. |
| [16.25](#1625-export-de-léditeur-sans-perte-de-données-v1096) | v1.0.96 | Export de l'éditeur sans perte de données | Export de l'éditeur sans perte (fusion à trois voies), test d'aller-retour. |
| [16.26](#1626-tracé-des-routes-à-la-souris-et-routes-qui-suivent-les-villes-v1097) | v1.0.97 | Tracé des routes à la souris et routes qui suivent les villes | Mode Tracer : routes à la souris, embranchements, routes et pontons qui suivent une ville déplacée. |
| [16.27](#1627-vérification-complète-de-la-sauvegarde-de-léditeur-v1098) | v1.0.98 | Vérification complète de la sauvegarde de l'éditeur | Vérification complète de la sauvegarde : formulaires sans perte, format octet pour octet. |
| [16.28](#1628-calques-de-la-carte-de-léditeur-v1099) | v1.0.99 | Calques de la carte de l'éditeur | Panneau des calques de la carte de l'éditeur, dont calques secrets. |
| [16.29](#1629-fiches-complètes--niveaux-étapes-de-quête-mines-formulaires-v10100) | v1.0.100 | Fiches complètes : niveaux, étapes de quête, mines, formulaires | Champs structurés : niveau_ref, niveau_par_faction, étapes de quête situées, type mine, formulaires, suppression. |
| [16.30](#1630-îlots-de-la-via-magna-rattachés-aux-territoires-orques-v10101) | v1.0.101 | Îlots de la Via Magna rattachés aux Territoires orques | Six îlots de la Via Magna rattachés aux Territoires orques. |
| [16.31](#1631-derniers-îlots-de-régions-et-de-provinces-v10102) | v1.0.102 | Derniers îlots de régions et de provinces | Derniers îlots de régions et de provinces (S009_W008, Forêt des Lutins). |
| [16.32](#1632-niveaux-niveaux-par-faction-ancrages-et-fiches-complétés-v10103) | v1.0.103 | Niveaux, niveaux par faction, ancrages et fiches complétés | Niveaux [GD] des régions et des raids, niveaux par faction, ancrages, fiches sans nom, références orphelines (89 restantes). |
| [16.33](#1633-ouverture-des-routes-de-vozmarkh-et-de-rhivkhar-v10104) | v1.0.104 | Ouverture des routes de Vozmarkh et de Rhivkhar | Ouverture des routes de Vozmarkh et de Rhivkhar (55 cases, 6 villes, 48 lieux). |
| [16.34](#1634-routes-du-jeu-tracées-daprès-le-lore-v10105) | v1.0.105 | Routes du jeu tracées d'après le lore | Le générateur suit les routes du lore (sync_routes.py, lore_roads). |
| [16.35](#1635-routes-manquantes-après-le-passage-aux-routes-du-lore-v10106) | v1.0.106 | Routes manquantes après le passage aux routes du lore | Routes manquantes recréées (11), 4 tracés corrigés, balises replacées, 68 cases ouvertes (481 jouables). |
| [16.36](#1636-le-gouffre-caché-de-deathtrap-canyon-et-sa-ville-v10107) | v1.0.107 | Le gouffre caché de Deathtrap Canyon et sa ville | Gouffre caché de Deathtrap Canyon et Thurvhal, point de réapparition secret ; torches et ambiance en données. |
| [16.37](#1637-lieux-secrets-cachés-aux-joueurs-v10110) | v1.0.110 | Lieux secrets cachés aux joueurs | Drapeau `secret` des POI, `secret_places.json` réservé au serveur et retiré du paquet client, case « Secret » de l'éditeur, `check_secrets.py`. |
| [16.38](#1638-666-cimetières-et-exploit-du-pèlerin-v10111) | v1.0.111 | 666 cimetières et exploit du pèlerin | Toujours 666 cimetières dans les Royaumes (contrôle CI) ; exploit [GD] pour les avoir tous visités. |
| [16.39](#1639-répartition-des-666-cimetières-v10112) | v1.0.112 | Répartition des 666 cimetières | Un cimetière au moins par cellule à terre : 71 cimetières isolés, 71 hameaux sans cimetière, total 666 contrôlé par le générateur. |
| [16.40](#1640-décisions-du-131126-v10113) | v1.0.113 | Décisions du 13/11/2026 | Noms [GD] validés, Xygga femelle et noms des dragons, année de jeu, niveaux, balisage, factions, Ghulvathan, références orphelines, arbitrages de lore. |
| [16.41](#1641-exploit-des-666-cimetières-et-lieux-secrets-découverts-v10114) | v1.0.114 | Exploit des 666 cimetières et lieux secrets découverts | Mécanique serveur par personnage : cimetières visités (rayon ou réapparition), lieux secrets révélés sur la carte du joueur, messages dans le chat, compteur de l'onglet Exploits. |
| [16.42](#1642-références-orphelines-tranchées-v10115) | v1.0.115 | Références orphelines tranchées | 42 → 0 : classes PNJ, butins [GD], dragon adulte, exploit de la mort d'Haghendorf, types de lieu, corrections en bloc ; `--strict` à la CI. |
| [16.43](#1643-quêtes-et-raids-sans-case-ancrés-v10116) | v1.0.116 | Quêtes et raids sans case ancrés | 52 quêtes ancrées par des étapes situées [GD], 4 raids placés, Empire du Jade hors carte. |
| [16.44](#1644-dialogues-contre-quêtes-lune-noire-et-lieux-du-t5-v10117) | v1.0.117 | Dialogues, contre-quêtes Lune Noire et lieux du T5 | 77 dialogues remplis, 4 contre-quêtes, Krak de Jhenner, citadelle et Passe de Heniak placés. |
| [16.45](#1645-couleur-du-nom-de-zone-torches-et-fond-sombre-du-gouffre-v10118) | v1.0.118 | Couleur du nom de zone, torches et fond sombre du gouffre | Niveaux des régions recopiés au master, teinte de la bannière ; lumières et ambiance des cellules lues par le client. |
| [16.46](#1646-routes-coupées-farvhenn--vestmhor-et-shaddrek--klehrwath-v10119) | v1.0.119 | Routes coupées Farvhenn – Vestmhor et Shaddrek – Klehrwath | 16 cases ouvertes, 3 villages jouables, 12 lieux [GD], 24 cimetières compensés (666 gardés). |
| [16.47](#1647-falaises-de-craie-de-la-côte-ouest-v10120) | v1.0.120 | Falaises de craie de la côte ouest | 7 cases (et leurs voisines côtières) en falaises blanches type Douvres : paroi d'environ 90 m, plateau herbeux, plage au pied. |
| [16.48](#1648-toutes-les-routes-coupées-ouvertes-en-deux-lots-v10121-v10122) | v1.0.121-v1.0.122 | Toutes les routes coupées ouvertes, en deux lots | 245 cases ouvertes (742 jouables), 34 villes et villages, 207 lieux [GD], cases « villages seulement » pour les cimetières (666 gardés). |
| [16.49](#1649-lave-des-enfers-lumineuse-et-mortelle-v10123) | v1.0.123 | Lave des Enfers lumineuse et mortelle | Canal A du splat = lave émissive (shader), masque serveur `lava_mask.lvmk`, mort en 3 s. |
| [16.50](#1650-lignes-maritimes-jouées-passeur-au-ponton-et-îles-ouvertes-v10124) | v1.0.124 | Lignes maritimes jouées, îles ouvertes | Passeur au ponton (4 lignes, 11 escales, traversée payante téléportée), îles de Hishtarland et de Dyprokh générées. |
| [16.51](#1651-bateaux-des-lignes-maritimes-à-bord-en-temps-réel-v10125) | v1.0.125 | Bateaux des lignes maritimes | Dromons visibles qui suivent les lignes (2 par ligne, 1 par navette, 8 m/s, 30 s à quai), embarquement au quai, marche libre sur le pont, étape payée au départ ; passeur retiré ; 46 cases de mer ouvertes. |
| [16.52](#1652-cellules-restantes-ouvertes-au-jeu-v10126) | v1.0.126 | Cellules restantes ouvertes | Toute la terre des Royaumes jouable : 542 cases ouvertes (1 337 cellules jouables), 529 lieux `[GD]`, Forteresse naine d'Heusgly jouable ; 666 cimetières gardés. |
| [16.53](#1653-lhynn-et-altenberg-au-bord-de-la-mer-v10127) | v1.0.127 | Ports de l'ouest au bord de la mer | Lhynn (N001_W011) et Altenberg (N005_W013) déplacées sur la côte, positions posées ; temple de Methraton et Seuil de Lhynn posés au nord de Lhynn. |
| [16.54](#1654-carte-du-monde-lot-1--données-villes-portuaires-au-bord-de-la-mer-v10128) | v1.0.128 | Carte du monde, lot 1 : données | Fiches Marn, Citadelle, Oracle et lieux du master ; Krak de Jhenner en ruine ; Tour Carrée = Grande Arche ; palais fusionnés ; tailles du lore ; 10 villes portuaires au bord de la mer. |
| [16.55](#1655-carte-du-monde-lot-2--rivières-principales-ruisseaux-et-ponts-v10129) | v1.0.129 | Carte du monde, lot 2 : eau | 8 rivières principales tracées, cours d'eau qui suivent les vallées, ≈ 190 ruisseaux, ponts de pierre et passerelles de bois. |
| [16.56](#1656-carte-du-monde-lot-3--montagnes-à-léchelle-des-pyrénées-grandes-collines-v10130) | v1.0.130 | Carte du monde, lot 3 : relief | Échelle 3 600 m, montagnes de 1 400 à 3 400 m (Pyrénées), neige vers 2 500 m, grandes collines, cols sur les routes du lore. |
| [16.57](#1657-carte-du-monde-lot-4--routes-moins-droites-v10131) | v1.0.131 | Carte du monde, lot 4 : routes | Points de passage décalés, terrain bruité, méandres amples, cols sinueux ; balises reposées au bord des routes. |
| [16.58](#1658-carte-du-monde-lot-5--tours-châteaux-phares-cascades-et-ponts-bâtis-v10132) | v1.0.132 | Carte du monde, lot 5 : lieux bâtis | Tours, châteaux, phares, cascades et ponts générés en jeu (73 lieux), Château de Garundel, Palais des Maîtres des Dragons bâti. |
| [16.59](#1659-carte-du-monde-lot-a--lacs-carte-remparts-et-bord-du-monde-v10133) | v1.0.133 | Carte du monde, lot A : lacs, carte, remparts | Tous les lacs visibles en jeu, carte sans carrés ni trait, fenêtre de carte redimensionnable qui suit le joueur, remparts posés sur le relief, mer au-delà des côtes. |
| [16.60](#1660-carte-du-monde--routes-soudées-plus-de-doublon-v10134) | v1.0.134 | Carte du monde : routes soudées | Plus de routes en double : corridors communs empruntés (jonctions exactes), portions déjà reliées non retracées, méandres gardés, chemins locaux arrêtés à la chaussée. |
| [16.61](#1661-carte-du-monde-remplissage-des-terres-ouvertes-v10135) | v1.0.135 | Carte du monde : remplissage | Prairies (couvre-sol du client : herbes hautes, fleurs, trèfle), bosquets et haies, petits lieux de décor (pierres levées, ruines, campements, champs clôturés), décor visible plus loin. |
| [16.62](#1662-camp-de-loracle-bâti-selon-le-plan-v10136) | v1.0.136 | Camp de l'Oracle bâti selon le plan | Rocher bleu octogonal (≈ 300 m, ≈ 90 m), 8 escaliers blancs et 8 portes, océan de tentes, 5 tentes pyramidales, menhirs bleus, chemin des échoppes au sud-ouest ; plus de maisons ni de palissade. |
| [16.63](#1663-atelier-décors--de-la-bd-au-jeu-v10137) | v1.0.137 | Atelier décors : de la BD au jeu | 182 objets génériques des tomes 1 à 5 modélisés (3 LOD, billboard), placés par le générateur ou au catalogue ; collection `decors` du lore ; signatures retirées ; enseignes à pictogramme ; tombes anciennes ; grands champs. |
| [16.64](#1664-atelier-décors--tomes-6-à-14-v10138) | v1.0.138 | Atelier décors : tomes 6 à 14 | 19 objets génériques (n° 195 à 213) modélisés et placés ; tomes 11 à 14 sans objet générique nouveau ; signatures retirées, Empire du Jade réservé à l'extension. |
| [16.65](#1665-rendu-lointain-et-océan-de-tentes-de-loracle-v10139) | v1.0.139 | Rendu lointain et océan de tentes de l'Oracle | Réserve matériaux 64 → 2048, LOD et billboards des arbres sombres, couvert des cultures, teinte aérienne au soleil réel ; quinze rangs de tentes de pèlerins (decor_214). |
| [16.67](#1667-camp-de-loracle--salles-intérieures-portes-de-cristal-et-camp-extérieur-v10141) | v1.0.141 | Camp de l'Oracle : salles intérieures, portes de cristal et camp extérieur | Rocher de cristal bleu, 8 grandes portes peintes sur socle de brique, escaliers de 6 m ; salle de l'Oracle (porte SO, quête) et salle des Échos (porte E, raid de 3+) ; passages conditionnels du shard ; tentes agrandies et de couleur, fanions, feux, bassins, menhirs de 3-5 m. |
| [16.68](#1668-kendrhir-daprès-le-tome-1-v10142) | v1.0.142 | Kendrhir d'après le tome 1 | Rempart de rondins de 20 m en reconstruction (pans d'origine, neufs, calcinés, brèches), tours, portes, contreforts obliques, donjon à flèche en chantier, maisons de planches, restes du siège (decor_231 à decor_237) ; clé `apparence` ; références du tome 1 réalignées sur le PDF. |
| [16.69](#1669-magistrya-ville-tour-v10143) | v1.0.143 | Magistrya, ville-tour | Aiguille de 600 m au milieu d'un lac, bâtiments distincts empilés et cages d'escalier du socle au palais du Magister (salle du trône, laboratoire) ; ponton, geôles ; habitants à altitude réelle. |
| [16.70](#1670-feyhin-lokcthat-daprès-le-tome-2-v10144) | v1.0.144 | Feyhin Lokcthat d'après le Tome 2 | Éperon de 3 gradins (+90 m) dans la boucle de la rivière, ville basse au pied de la falaise, long pont de pierre sur la rivière élargie, arène et geôles creusées, cathédrale au sommet, Porte 2 au pied de la falaise ; 7 objets (n° 242 à 248). |
| [16.71](#1671-lhynn-et-loracle-daprès-les-planches-rendu-lointain-v10145) | v1.0.145 | Lhynn et l'Oracle d'après les planches, rendu lointain | Salle du trône de Lhynn en longue nef (porte sculptée, statues, estrade pyramidale), plateforme de 70 m, haute baie de la façade ; Oracle en forme BD stricte (bloc arrondi, 2 portes, menhirs épars) ; silhouettes lointaines du bâti, nuages au-dessus du relief, plantes low-poly retirées. |
| [16.72](#1672-arbres-oracle-et-cartes-instanciées-v10146) | v1.0.146 | Arbres, Oracle et cartes instanciées | Arbres de même silhouette à toute distance ; Oracle à 8 portes (2 ouvertes), menhirs géants, salle de 200 m avec couloir, grand escalier et bassin de 100 m ; cartes instanciées (un exemplaire par groupe), carte « Intérieurs », salle des Échos instanciée. |
| [16.73](#1673-accès-sans-condition-de-nombre-v10147) | v1.0.147 | Accès sans condition de nombre | L'accès à une quête ou à un passage dépend de la quête et de ses conditions, jamais du nombre de joueurs ; porte E de l'Oracle ouverte au joueur seul. |
| [16.74](#1674-magistrya--lac-ponton-commerces-dans-les-étages-et-plongeoir-v10148) | v1.0.148 | Magistrya : lac, ponton, commerces dans les étages et plongeoir | Lac de 320 m, garde-corps solides (franchissables en sautant), une échoppe par service sur un palier (auberge au milieu de la tour), écurie sur la rive, plongeoir au sommet et exploit secret ; dégâts de chute sur la terre, l'eau amortit. |
| [16.73](#1673-accès-sans-condition-de-nombre-v10147) | v1.0.147 | Accès sans condition de nombre | La porte E de l'Oracle s'ouvre à un joueur seul : l'accès dépend de la quête et de ses conditions, jamais du nombre de joueurs. |
| [16.75](#1675-portails-et-carte-de-la-lune-v10149) | v1.0.149 | Portails et carte de la Lune | Moyens de déplacement mis au clair (PORTAILS.md) ; carte « lune » de 9 cases, base et départ de la Lune Noire ; arche au cœur de la Tour Carrée (Lune Noire libre, sinon quête d'incursion, Lune hostile) ; vers lunaires ; vortex vert ; fondu entre cartes. |
| [16.76](#1676-quêtes-donjons-raids-et-opérations-multifactions-v10150) | v1.0.150 | Quêtes, donjons, raids et opérations | Document de conception du propriétaire inscrit au lore ; champs `environnement` et `lieu_hote_id` sur les quêtes et les raids ; salle des Échos promise à un vrai donjon ; batailles passées rejouées en échos de l'Oracle ; QUETES_DONJONS.md |
| [16.77](#1677-la-salle-des-échos-devient-un-donjon-v10151) | v1.0.151 | Salle des Échos en donjon | Six sections puis l'arène, deux rencontres pivots, Gardien en trois phases, énigme de quatre leviers, trois secrets, raccourci, minuterie à l'arène, 5 joueurs ; objets à deux états et moteur de rencontre ; SALLE_DES_ECHOS.md |
| [16.78](#1678-moteur-de-quêtes-et-champ-des-épreuves-v10152) | v1.0.152 | Moteur de quêtes | Types, conditions de faction / classe / niveau, échec définitif, abandon, historique, aide après réussite, huit nouveaux objectifs ; Champ des épreuves du camp de l'Oracle (9 quêtes) ; QUETES.md |
| [16.79](#1679-portes-et-portails-de-loracle-v10153) | v1.0.153 | Portes et portails de l'Oracle | Grande porte SO ouverte à tous, sans portail ; plus de cercle au sol ; portail dans le plan de sa porte ; portail d'un levier caché tant que le levier est fermé ; décompte de donjon à droite |
| [16.80](#1680-escorte-et-infiltration-v10154) | v1.0.154 | Escorte et infiltration | PNJ escorté mortel sur trajet fixe ; cône de vision, mi-portée accroupi, jauge de 3 s ; échec à l'alerte générale seulement ; nouvelle tentative après 10 min ; deux épreuves de plus |
| [16.81](#1681-opérations-multifactions-difficultés-de-donjon-chariot-v10155) | v1.0.155 | Opérations, difficultés, chariot | Mission = quête réservée à des factions ; objet unique à port limité ; reliquaire disputé ; trois difficultés par donjon ; chariot du pèlerin ; quêtes de la Lune réservées |
| [16.82](#1682-cycle-lunaire-des-huit-portes-de-loracle-v10156) | v1.0.156 | Cycle lunaire des portes de l'Oracle | Une phase de lune par porte : nouvelle lune (noire) au N, pleine lune au S, croissance par l'est ; chaque phase en porte fermée et ouverte, réutilisable pour les raids. |
| [16.83](#1683-conditions-lunaires-v10157) | v1.0.157 | Conditions lunaires | La porte de l'Oracle de la phase du moment brille ; quêtes, passages et raids peuvent exiger des phases de la lune. |

### 16.1 Corrections v1.0.72

**Corrections du propriétaire (10/11/2026)**. Chaque fiche touchée porte une note `[DÉCISION] (v1.0.72)` ;
11 entrées sont ajoutées au registre `regle_canon_registre_decisions`. Les routes ne sont que dans le lore
(`routes`) : `tools/world_gen` trace ses propres routes entre les villes du master. Les déplacements, les
reliefs, les cours d'eau et le POI vont dans `world_master.json`. Les nouvelles routes sont numérotées de
000198 à 000206. Leur tracé (`waypoints`, quand il fait plus d'une case) est le plus court chemin hors mer et
hors chaînes de montagnes, et il évite les cases des autres villes `[INFÉRÉ]`. Scripts reproductibles :
`master_v1072.py` puis `lore_v1072.py`, appliqués aux fichiers v1.0.71.

| # | Correction | Ce qui change |
|---|---|---|
| 1 | Route 000066 Syzygie → Ostrevan supprimée | Chaîne Syzygie → Ordhrann (000123), Ordhrann → Thydmar (000166), **Thydmar → Ostrevan (000198)**, par N010_W009. |
| 2 | Vharholdt (`hamlet_wardholt`, N009_W009) au fond d'une crevasse, avec une mine | Fiche : topographie et notes. Lieu **Mine de Vharholdt** (`lieu_mine_de_wardholt`, `open_dungeon_poi`) `[GD]`. Monde jouable : relief `crevasse_wardholt` et mine au fond (voir plus bas). La route 000167 depuis Ordhrann reste la seule. |
| 3 | Route 000006 Lhynn → Altenberg supprimée | Lhynn → Haeldorf (000121), **Haeldorf → Lammerhin (000199)**, **Lammerhin → Altenberg (000200)**. |
| 4 | Ombhral (`hamlet_ambermead`) de N003_W010 à N003_W008 | **Gredhaim → Ombhral (000201)**, **Ombhral → Dys (000202)**. La route 000128 vers Haeldorf est gardée, avec un tracé par N002_W009 qui évite la case du hameau de Marn. La basse-cour, les bœufs et les chiens suivent la ferme ; le lapin reste en N003_W010. |
| 5 | Gredhaim (`hamlet_greyhedge`) de N001_W009 à N001_W008 | 000129 depuis Haeldorf passe par N002_W009. Les chèvres, les ânes et les chiens suivent la ferme ; le molosse et le renard restent. Voir 000130 ci-dessous. |
| 6 | Route terrestre 000151 Hishtarland → Zaltheim supprimée | La route maritime 000109 est gardée. Hishtarland (île, code `o`) n'est plus desservie que par les lignes 000108 et 000109. |
| 7 | La route 000085 Dys → Northind passe par Ghwenaëth | **Dys → Ghwenaëth (000203)**, par N005_W008 et N005_W007, et **Ghwenaëth → Northind (000204)**. |
| 8 | Syllaërin (`hameau_silverglade`, départ des Hauts Elfes) seul de N007_W006 à N007_W003 | 000127 vers Northind, 000192 vers Ghwenaëth et 000193 vers Faernilh sont retracées depuis N007_W003. 000193 passe par N007_W006, la case laissée libre, pour éviter Northind et le village Orkh. Les sentiers partent du hameau le plus proche : 000194 Ghwenaëth → Autel des Vents (même case), 000195 Faernilh → Bosquet des Pavanes, 000196 Faernilh → Tour des Flèches blanches (même case), 000197 Ghwenaëth → Ruines du Temple sylvestre. Pour le Bosquet et les Ruines, les deux hameaux sont à égalité : la région du lieu tranche. |
| 9 | Route Ghwenaëth → Magistrya | **Ghwenaëth → Sauken Glude of Magistrya (000205)**, par N005_W005 et N004_W004. |
| 10 | Vaerdhun (`town_0119`, N010_W015) perchée en haut d'une haute colline, deux rivières en partent | Fiche : topographie et hydrographie. Les rivières `riv_verdansur_sud` et `riv_verdansur_nord` existaient : elles naissent maintenant au pied de la colline, pas dans la ville. Monde jouable : relief `colline_verdansur` et deux `river_courses`. |
| 11 | « Événement » tout à gauche de N010_W016, au niveau des falaises, avec une route depuis Vaerdhun | POI **Sanctuaire des Brisants** (`poi_sanctuaire_des_brisants`, `sanctuaire`, fiche `lieu_sanctuaire_des_brisants`, `shrine_poi`) `[GD]` : croix de pierre et brasier au-dessus des brisants. Événement **Veillée des Feux des Brisants** (`fete_eglise_feux_des_brisants`, fête de `religion_eglise_lumiere`, 28e jour de la Lune des Feuilles) `[GD]` : les fidèles de Vaerdhun gardent les feux jusqu'à l'aube contre les naufrageurs. Le lieu est ajouté aux `lieux_de_culte`. **Vaerdhun → Sanctuaire (000206)**, de type `road` pour la procession. |

- **Route 000130** : elle sert toujours à rejoindre la Via Magna depuis Haeldorf sans traverser Lhynn,
  donc elle est gardée. Depuis N001_W008, N000_W008 est une chaîne de montagnes : la route passe par
  N000_W009 et rejoint la Via Magna en S001_W009 (deuxième case après Lhynn) au lieu de N000_W010.
- **Syllaërin** : `start_for` reste `["elfe"]`. `game_design.depart.cell` de `faction_hauts_elfes` vaut
  N007_W003, tandis que `game_design.depart.region` reste la région 3×3 centrée sur N007_W006.
  `region_id` du hameau suit sa case (`foret_elfique`). Test `world_gen_tests` : un départ doit être
  à 1 case de sa ville de référence, sauf l'elfe, admis à 2 cases de Northind. `start_locations.json`
  est une sortie du générateur, qui le réécrit à partir du master.
- **Axe économique** `axe_cote_ouest` : 000006 devient 000121, 000199, 000200 ; 000085 devient 000203,
  000204.
- **Renvois** : « Questions ouvertes » devient la section 17. Les deux renvois du lore (« section 16 »,
  « LORE_BD §16 ») sont corrigés.

**Réseau routier** (contrôle inspiré de `routes/reseau.py` : `MAXLEN` = 5, mer et chaînes de montagnes
bloquantes, villes traversées comptées comme étapes). Il compte 110 villes et hameaux et 152 routes.
Aucune route n'est trop longue ni ne traverse la mer ou une chaîne. La composante principale réunit
108 villes. Deux îles sont hors du réseau terrestre : **Dyprokh** (ligne 000111, comme avant) et
**Hishtarland**, desservie par les lignes maritimes 000108 et 000109 depuis la suppression de 000151.

**Services** : 1127 → 1137 PNJ de service. Les écuries suivent les routes `road` (au moins 1) :

| Ville | Écuries |
|---|---|
| Lhynn | 4 → 3 |
| Syzygie | 4 → 3 |
| Zaltheim | 3 → 2 |
| Dys | 3 → 4 |
| Magistrya | 2 → 3 |
| Vaerdhun | 2 → 3 |
| Haeldorf | 3 → 4 |
| Ombhral | 1 → 3 |
| Gredhaim | 2 → 3 |
| Lammerhin | 1 → 3 |
| Thydmar | 1 → 2 |
| Ghwenaëth | 1 → 4 |

**Monde jouable** (`world_master.json`, `tools/world_gen`) :

- **Section `reliefs`** (nouvelle). C'est un relief local ajouté au relief macro (`MacroHeight`), donc une
  fonction pure de la position : le raccord entre cellules est exact. Il est ancré sur le centre de la case
  de sa ville, et la ville y est posée, sans recherche de site.
  - `colline_verdansur` : sommet de 300 m de rayon, 130 m au-dessus du relief, pied à 1,4 km. Les deux
    cours tracés à la main `riviere_verdansur_sud` (N010_W015 → N009_W015 → N008_W015) et
    `riviere_verdansur_nord` (N010_W015 → N010_W014 → N011_W014 → N012_W014) remplacent la rivière
    automatique de ces cases. Ils naissent à 150 m au-delà du pied (`BuildMacroRivers`). Il n'y a pas
    de méandres sur le flanc, et le nord contourne Treuvhal.
  - `crevasse_wardholt` : massif de 1,5 km de rayon relevé de 110 m (contour ondulé, pente douce à
    l'extérieur), entaillé d'une fente à fond plat de 340 m de large, avec des parois raides de 70 m de
    large. La fente s'ouvre vers Ordhrann (N009_W010) et se
    ferme 260 m derrière le hameau. À 250 m, la grille des routes lisse les parois : le massif est donc
    fermé aux routes du générateur, qui n'entrent que par l'ouverture. La **mine** est un lieu procédural
    `mine` (nom « Mine de Vharholdt », peuple du hameau), posée au fond de la fente par `Places.cpp`
    (`<cellule>_crevasse_wardholt_mine`) et reliée par un chemin local.
- **POI décalé** : nouvelles clés `offset_x_m` / `offset_z_m` des `pois` (au plus 4,3 km). Le Sanctuaire
  des Brisants est à 3,2 km à l'ouest et 0,7 km au nord du centre de N010_W016, au sec.
- **Cellules générées** : 182 → 188. Gredhaim (N001_W008) et Syllaërin (N007_W003, en forêt sans
  rivière) sont ajoutées. Avec Syllaërin en N007_W003, le corridor des départs passe par N004_W003,
  N005_W003, N006_W003 et N007_W004. N003_W004, N004_W004, N005_W004 et N005_W005 sont gardées
  explicitement : aucune cellule n'est perdue. Le corridor ne change pas autour de Vharholdt.
- **Tests** : `world_gen_tests` gagne « reliefs » (sommet, rivières au pied, crevasse fermée, routes par
  l'ouverture, mine au fond, POI décalé).

**Ce qui n'est pas réel en jeu** :

- N010_W015 (Vaerdhun) et N010_W016 ne sont pas dans `generated_cells` (ajoutées en v1.0.78, §16.7). La colline, les rivières et le
  sanctuaire sont générés : carte du monde, `places.json`, et cellules dès qu'elles seront ajoutées. Ils
  ne sont pas jouables tant que ces cases sont derrière le mur invisible.
- Le générateur ne modèle pas de falaises : la côte y descend en pente douce.
- La Veillée des Feux des Brisants n'existe que dans le lore : il n'y a pas de système d'événements de
  monde côté serveur.

**Points incertains** :

- Les noms (Mine de Vharholdt, Sanctuaire des Brisants, Veillée des Feux des Brisants) et l'événement.
- La hauteur et l'emprise de la colline et de la crevasse.
- Ombhral et Gredhaim quittent la région 3×3 de Haeldorf, dont elles restent les fermes.
- Hishtarland n'a plus de route terrestre.
- Les sentiers à égalité de distance.

### 16.2 Villes moyennes et raid de la mine (v1.0.73)

**Décisions du propriétaire (10/11/2026)**. Chaque fiche touchée porte une note `[DÉCISION] (v1.0.73)`.
6 entrées sont ajoutées au registre `regle_canon_registre_decisions` : 3 villes, la mine, le raid, et une
entrée pour les routes. Noms, races et factions sont `[GD]` et restent à valider. Scripts reproductibles :
`master_v1073.py` puis `lore_v1073.py`, appliqués aux fichiers v1.0.72, puis
`tools/lore/generate_city_services.py`.

**Trois villes moyennes**. Elles ont la taille « ville » de la grille `game_design.cities_services`
(services complets, comme Iustarn). Chacune a une fiche `villes`, une entrée `cities` (`kind` « ville »)
dans `world_master.json` et une cellule générée. Le site choisi par le générateur est sec : pas de
rivière à moins de 300 m.

| Ville | Case | Race, faction `[GD]` | Type | Pourquoi |
|---|---|---|---|---|
| **Hazhaëlin** (`town_hazelgate`) | N007_E002 | Elfes des bois (`race_elfe_des_bois`, avec quelques marchands humains), neutre | `market_town` | Comptoir de lisière : la lisière de la forêt elfique est la strate des Elfes des bois `[HS]`. Les humains y commercent sans entrer dans la forêt. |
| **Fhelvakt** (`town_fellwatch`) | N009_W001 | Humains, Empire (`faction_empire`, `empire_hynn` au master) | `border_town` | Terres des Gigantomorphes : l'Empire en repousse les géants et ceux-ci restent le danger des marches `[HS]`. Ville de colons, de bûcherons (le bois de la région va à la reconstruction de Kendrhir) et de guet face aux géants. Elle ne coupe rien côté forêt elfique, dont les elfes rasent les villages de colons `[BD-A4]`. |
| **Kholvard** (`town_hollowgate`) | S001_W007 | Humains, Empire | `mining_town` | Plaine des Terres de l'Empereur traversée par la Via Magna (000120), dont elle devient une étape. Ville des mineurs de la Mine de la Traverse et des rouliers. |

- **N007_E002 plutôt que N007_E001** `[INFÉRÉ]`. Ce sont deux lisières sans rivière, libres. Sur le relief
  macro du générateur, N007_E002 est plus douce (écart type 18 m contre 21 m, pente moyenne 12 m contre
  14 m par 250 m). Elle est aussi plus près de l'eau : le lac N007_E005 (Mont des Neuf Pics) et la
  rivière N009_E005 sont à trois cases (quatre pour N007_E001). Enfin, Arkhanyra et Askhvir sont toutes deux à
  trois cases (Askhvir est à quatre cases de N007_E001).
- `mining_town` et `border_town` n'ont pas de taille par défaut dans la grille : le champ `taille` vaut
  « ville » dans les trois fiches.
- PNJ de Hazhaëlin : `RACE_VILLES` de `generate_city_services.py` (3 Elfes des bois pour 1 humain) et
  syllabes `NOMS` de `race_elfe_des_bois` (nouvelles).

**Raid de la mine**. Lecture retenue de la demande, **à confirmer** : Gredhaim (N001_W008) et Kholvard
(S001_W007) ne sont pas voisines. La mine est donc une galerie d'environ 14 km creusée sous N000_W008
(chaîne de montagnes), avec une entrée côté Gredhaim et une entrée côté Kholvard. Le raid la traverse
d'une entrée à l'autre.

- Lieu **Mine de la Traverse** (`lieu_mine_de_la_traverse`, `open_dungeon_poi`, N000_W008) `[GD]` :
  ancienne mine de fer impériale qui perçait la chaîne, abandonnée quand une couvée d'araignées géantes
  s'y est installée.
- Raid **La Mine de la Traverse** (`raid_mine_de_la_traverse`) : `min_teams` 1, `min_players_per_team` 5,
  `difficulty` 2, `location_ville_id` Kholvard, toutes factions. Titre « Passe-Galerie » `[GD]`.
- Niveau conseillé 10 à 15 : c'est l'échelle des départs de la Première Province et des Marches (1-15,
  `regle_bestiaire_echelles`). Les créatures existantes sont réutilisées : `animal_rat` (variante « rat des
  profondeurs ») et `animal_araignee` (« araignée géante »). Le boss est nouveau : **Mère des galeries**
  (`creature_mere_des_galeries`, `boss`, niveau 15, `raid_id`) `[GD]`. Les trois sont dans les
  `creature_ids` de N000_W008.
- Monde jouable : deux POI de genre `salle` (comme le Puits des Apprentis). `poi_mine_traverse_nord` est en
  N001_W008, décalé de 1,5 km à l'ouest et 3,6 km au sud, au pied de la chaîne, à 4,4 km de Gredhaim.
  `poi_mine_traverse_sud` est en S001_W007, décalé de 4 km à l'ouest et 4 km au nord, à 5,8 km de
  Kholvard. Le générateur ne sait poser une mine à une ville qu'au fond d'une crevasse (`reliefs`,
  v1.0.72) : la mécanique n'est pas branchée, pour ne pas mettre Gredhaim ni Kholvard dans une
  crevasse.

**Routes** (000207 à 000213) :

| Route | Type | Tracé |
|---|---|---|
| 000207 Hazhaëlin → Arkhanyra | `road` | N007_E002 → N006_E002 → N005_E002 → N004_E001 |
| 000208 Hazhaëlin → Askhvir | `road` | N007_E002 → N008_E003 → N009_E004 → N010_E005 |
| 000209 Fhelvakt → Hazhaëlin | `road` | N009_W001 → N009_E000 → N008_E001 → N007_E002 (hors forêt elfique) |
| 000210 Fhelvakt → Haevrin | `road` | N009_W001 → N010_W002 → N010_W003 → N011_W004 (par la côte, hors forêt elfique) |
| 000211 Kholvard → Skhaldrach | `road` | S001_W007 → S002_W007 → S003_W008 |
| 000212 Gredhaim → Mine de la Traverse | `path` | N001_W008 → N000_W008 |
| 000213 Kholvard → Mine de la Traverse | `path` | S001_W007 → N000_W008 |

Kholvard est aussi une étape de la Via Magna (000120). Le contrôle du réseau (`routes/reseau.py`,
`MAXLEN` = 5, en lecture seule) compte 113 villes et hameaux et 159 routes. Aucune route n'est trop
longue ni ne traverse la mer ou une chaîne. La composante principale réunit 111 villes, dont les trois
nouvelles. Seules Dyprokh et Hishtarland restent hors du réseau terrestre, desservies par leurs lignes
maritimes, comme en v1.0.72.

**Services** : 1137 → 1195 PNJ de service. Hazhaëlin en compte 17, Fhelvakt 19 et Kholvard 18. Une
écurie de plus pour Arkhanyra, Askhvir, Haevrin et Skhaldrach (une route `road` de plus chacune).

**Cellules générées** : 188 → 191 (N007_E002, N009_W001, S001_W007). Le corridor des départs ne change pas
et aucune cellule n'est perdue. L'entrée nord est dans N001_W008, déjà générée. Test `world_gen_tests` :
« villes v1.0.73 » (villes moyennes sur cellule générée, au sec, reliées par le générateur ; entrées de la
mine décalées vers la chaîne, au sec, à l'écart des villes).

**Ce qui n'est pas réel en jeu** :

- La galerie et le raid : le monde jouable n'a que les deux POI d'entrée. Il n'y a ni instance, ni
  souterrain, ni boss, ni récompense côté client ou serveur. Le passage souterrain ouvert après le raid
  n'existe que dans le lore.
- Les routes du lore : `tools/world_gen` trace ses propres routes entre les villes du master. Par exemple,
  il relie Fhelvakt à Syllaërin et Kholvard à Gredhaim, par la surface.
- Le générateur ne peut pas relier Fhelvakt à Dyprokh (île). L'avertissement « route impossible » vers
  Dyprokh vient maintenant de Fhelvakt au lieu de Whispers Hill ; celui d'Askhvir reste.

**Points incertains** :

- La lecture « galerie sous N000_W008 » et la longueur de la galerie.
- Les noms, races et factions des trois villes ; Elfes des bois neutres plutôt que Hauts Elfes.
- Le niveau du raid et du boss ; les récompenses.
- La route 000210 passe par N010_W003, une case du marais maudit autour de Haevrin.

### 16.3 Île du Nord : Île de la Trêve (v1.0.74)

**Décisions du propriétaire (10/11/2026, lot 3)**. Ce qu'il a fixé porte `[DÉCISION] (v1.0.74)` : le terrain,
la région à part entière commune à toutes les factions (Légion comprise) de niveau 45 à 60, les quatre cases de
villes, la ville-port de N017_W010, les ports avec ponton de Haevrin et d'Ostrevan, la route maritime et les
objectifs (quêtes entre factions, 3 raids simples, 1 raid multi-équipe). Tout le reste est `[GD]`, à valider :
noms, races, tailles, contrôle, tracés, quêtes, raids et créatures. 20 entrées sont ajoutées au registre
`regle_canon_registre_decisions`. Scripts reproductibles : `master_v1074.py` puis `lore_v1074.py`, appliqués
aux fichiers v1.0.73, puis `tools/lore/generate_city_services.py`.

**Terrain** (liste exacte du propriétaire, `cells` du lore et `grid` du master). Toute la zone N015-N023 ×
W008-W016 était en `deep_sea` ; les cases non listées y restent.

```
        W015 W014 W013 W012 W011 W010 W009
N023     .    -    -    -    -    -    -
N022     -    -    T    T    T    T    -      T = forest (20 cases)
N021     -    T    T    -    -    -    -      - = shallow_sea (34 cases)
N020     -    T    T    -    T    T    -      . = deep_sea
N019     -    T    T    -    T    T    -
N018     -    T    T    -    -    -    -
N017     -    -    T    T    T    T    -
N016     .    -    -    -    -    -    -
```

Fer à cheval de forêt autour d'une baie ouverte à l'est (W009), îlot au centre (N019-N020 × W010-W011).

**Générateur** (`tools/world_gen`). Le relief macro interpole les cases et les déforme d'environ une case :
la forêt émerge (40 à 140 m au-dessus de la mer) et son rivage passe dans les cases de haut-fond (le haut-fond
est à 26 m, la mer à 40 m). Les 20 cases de forêt **et** les 34 cases de haut-fond sont donc générées : sans
ces dernières, l'île serait coupée net au bord de ses cases terrestres, sans côte ni plage. Cellules générées :
191 → 245, aucune perdue. Hishtarland et Dyprokh (îles `o` ou haut-fond) ne sont pas générées et n'offraient
pas de précédent. Correction de `Output.cpp` : une île de forêt entourée de haut-fond n'a pas de case de côte,
et le code de couverture déformé y vaut souvent `-` (environ 30 % des terres de l'île). Une terre émergée sous
un code marin (` ` ou `-`) était un fond nu (splat « terre » à 0,9) ; elle est maintenant traitée comme une côte
(sable jusqu'à 1,5-6 m au-dessus de l'eau, prairie littorale au-dessus), dans le splat (`BaseSplat`) et dans
la carte du continent (`TerrainColor`). Cela touche aussi, sur le continent, les rares terres sous un code
marin en bord de côte. Le rivage à code `T` (environ 40 % du rivage de l'île) reste en forêt jusqu'à l'eau,
avec la bande de terre mouillée habituelle. Test `world_gen_tests` « ile v1.0.74 ».

**Région** `region_ile_de_la_treve` « Île de la Trêve » `[GD]` (lore) et `ile_de_la_treve` (master, W015-W009 ×
N016-N023). Zone commune à toutes les factions (« la Légion » lue comme la Légion infernale ; les Légions
Impériales sont aussi admises), niveau 45 à 60 pour toutes (`regle_bestiaire_echelles`,
`rule_niveaux_par_faction`). Règle proposée `rule_treve_des_comptoirs` `[GD]` : pas de combat dans l'enceinte des
quatre villes, combat ouvert hors les murs (sur le modèle de la zone neutre de l'Oracle).

**Villes** `[GD]` (fiches `villes`, `cities` du master, services par `generate_city_services.py`) :

| Ville | Case | Taille, type | Race | Contrôle | Rôle |
|---|---|---|---|---|---|
| **Brenhaval** (`town_brinehaven`) | N017_W010 | ville, `port_town` | humains et toutes races (PNJ) | neutre | port franc, départ de la ligne maritime, quartiers par bloc |
| **Duzhmoroth** (`town_duskmoor`) | N022_W010 | village, `fortress_town` | humains, Elfes noirs, Dzoraks, démons | Lune Noire | comptoir du bloc de la Lune Noire (Légion comprise) |
| **Thrival** (`town_truceholm`) | N019_W010 | hameau, `hamlet` | humains | neutre | îlot, Pierre de la Trêve, raid multi-équipe |
| **Lhantarn** (`town_lanternhold`) | N021_W014 | village, `fortress_town` | humains | Empire | comptoir du bloc de l'Empire (Lumière, Justice, Serpent) |

Les blocs suivent `game_design.faction_relations`. Services : 1195 → 1244 PNJ (Brenhaval 22, Lhantarn 11,
Duzhmoroth 8, Thrival 6 ; un capitaine de port de plus à Haevrin et Ostrevan). Brenhaval a une table de races
mêlées (`RACE_VILLES`) ; Lhantarn a un temple garanti (`ajustements` de la grille : chapelle des Ordres).

**Ports et liaisons**. Convention des ports existants : service `port` (`grille.ports` : Brenhaval, Thrival,
Haevrin, Ostrevan), champ `port` de la fiche (`ponton_cell` dans la case de la ville, `vers_cell` côté mer),
POI `port` au master (décalé au bord de l'eau : `poi_port_brinehaven`, `poi_port_truceholm`,
`poi_port_hayfen`, `poi_port_orderfen`), ligne `sea_lines` et routes `sea_route` avec `sea_line_id`.

| Route | Type | Tracé |
|---|---|---|
| 000214 Brenhaval → Camp du Cap | `road` | N017_W010 → N017_W011 → N017_W012 → N017_W013 |
| 000215 Camp du Cap → Lhantarn | `road` | N017_W013 → N018_W014 → N019_W014 → N020_W014 → N021_W014 |
| 000216 Lhantarn → Duzhmoroth | `road` | N021_W014 → N022_W013 → N022_W012 → N022_W011 → N022_W010 |
| 000217 Lhantarn → Tertre des Rois Noyés | `path` | N021_W014 → N020_W013 → N019_W013 |
| 000218 Lhantarn → Grottes des Naufrageurs | `path` | N021_W014 → N020_W014 → N019_W014 → N018_W014 |
| 000219 Duzhmoroth → Tanière du Jarl de Givre | `path` | N022_W010 → N022_W011 → N022_W012 |
| 000220 Thrival → Gouffre de la Baie | `path` | N019_W010 → N020_W011 |
| 000221 Brenhaval → Haevrin | `sea_route` (ligne du Nord) | N017_W010 → N016_W009 → N015_W008 → N014_W007 → N013_W006 → N012_W005 → N011_W004 |
| 000222 Haevrin → Ostrevan | `sea_route` (ligne du Nord) | N011_W004 → N012_W005 → N012_W006 → N012_W007 → N011_W008 |
| 000223 Brenhaval → Thrival | `sea_route` (navette) | N017_W010 → N018_W010 → N019_W010 |

- Ligne `ligne_maritime_du_nord` (`rule_ligne_maritime_du_nord`) : Brenhaval ↔ Haevrin ↔ Ostrevan, aller-retour,
  2 bateaux en positions opposées, pause de 30 s, eau navigable uniquement (comme la ligne du sud).
- **Îlot : navette plutôt que gué** (`navette_brinehaven_truceholm`, 1 bateau, comme Askhvir – Dyprokh). La
  case de haut-fond N018_W010 sépare l'îlot de Brenhaval : dans le générateur, environ 14 m d'eau sur 4 à 5 km.
  Un gué demanderait de changer le terrain fixé par le propriétaire.
- Le Camp du Cap (`lieu_camp_du_cap`, N017_W013) est un relais : la route directe Brenhaval → Lhantarn
  ferait six cases (au-delà de la limite de cinq du contrôle du réseau).
- Contrôle du réseau (`routes/reseau_check.py`, `--mer` pour compter les liaisons maritimes) : 117 villes et
  hameaux, 169 routes, aucune anomalie ; une seule composante avec les liaisons maritimes. Sans elles,
  l'île (Brenhaval, Duzhmoroth, Lhantarn), Thrival, Dyprokh et Hishtarland sont hors du réseau terrestre.

**Raids et lieux** (lieux du lore et POI du master, sur la forêt de l'île) :

| Raid | Équipes | Niveau | Lieu, POI | Boss `[GD]` | Ville |
|---|---|---|---|---|---|
| `raid_tertre_des_rois_noyes` Le Tertre des Rois Noyés | 1 × 5 | 45-50 | N019_W013, `ruine` | Roi noyé (50) | Lhantarn |
| `raid_grottes_des_naufrageurs` Les Grottes des Naufrageurs | 1 × 5 | 50-55 | N018_W014, `salle` (côte sud-ouest) | Capitaine Marée-Rouge (54) | Brenhaval |
| `raid_taniere_du_jarl` La Tanière du Jarl de Givre | 1 × 5 | 55-60 | N022_W012, `salle` (falaise nord) | Jarl de Givre (58) | Duzhmoroth |
| `raid_devoreur_des_brumes` Le Dévoreur des Brumes | 3 × 5, factions mêlées | 60 | N020_W011, `gouffre` (îlot) | Dévoreur des Brumes (boss mondial, 60) | Thrival |

Raid multi-équipe : `for_factions` vide (toutes) ; les équipes doivent venir d'au moins deux blocs (note
`[GD]`, le schéma n'a pas de champ pour cela). Créatures : réutilisées, `creature_geant_de_froid` (45-55, bras
nord, cohérent avec §5.1) et `creature_spectre` (40-52, tertre) ; nouvelles `[GD]`, `creature_loup_des_brumes`
(45-50, toute la forêt), `creature_naufrageur` (46-52) et les quatre boss. Les `creature_ids` des cases suivent
les `zones_chasse`.

**Quêtes entre factions** `[GD]` (`quests`, `region_id` de l'île) :

| Quête | Factions | Relation | Niveau |
|---|---|---|---|
| `quest_ile_gd_treve_des_brumes` La Trêve des Brumes | toutes | coopération (escorte des envoyés à Thrival) | 45 |
| `quest_ile_gd_bois_de_marine` / `quest_ile_gd_coupes_noires` | bloc Empire / bloc Lune Noire | affrontement (quête et contre-quête) | 47 |
| `quest_ile_gd_ambre_des_geants` / `quest_ile_gd_ambre_elfique` | Nains et Chevaliers-Dragons / Hauts Elfes | coopération et affrontement | 50 |
| `quest_ile_gd_ames_des_noyes` / `quest_ile_gd_repos_des_noyes` | Légion infernale et Lune Noire / Lumière et Justice | coopération et affrontement | 52 |
| `quest_ile_gd_chant_du_devoreur` Le Chant du Dévoreur | toutes | coopération, accès au raid multi-équipe | 55 |

**Ce qui n'est pas réel en jeu** :

- Les raids, les quêtes, la trêve et la formation d'équipes mêlées : seuls les POI d'entrée existent dans le
  monde jouable ; ni instance, ni boss, ni récompense côté client ou serveur.
- Les bateaux : aucune ligne maritime n'est jouée ; les POI `port` ne posent pas de ponton. L'île n'est
  accessible qu'en lore.
- Les routes du lore : le générateur relie Brenhaval à Duzhmoroth et Duzhmoroth à Lhantarn par la forêt ;
  Thrival n'a pas de route (« route impossible » vers Brenhaval, Duzhmoroth et Lhantarn), comme Ostrevan
  → Brenhaval (la plus courte liaison entre l'île et le continent passe par la mer).

**Points incertains** :

- Les noms (région, villes, lieux, raids, créatures), les tailles et le contrôle des villes.
- « La Légion » : Légion infernale retenue, Légions Impériales aussi admises.
- L'ordre des escales et le nombre de bateaux de la ligne du Nord.
- Le port d'Ostrevan : sa case ne touche pas l'eau dans le générateur ; le POI est au bord nord de la case,
  à 300 m de l'eau.
- Les niveaux des raids et des boss ; la règle de formation des équipes mêlées.

### 16.4 La cité redevient « Syzygie » (v1.0.75)

`[DÉCISION]` du propriétaire (10/11/2026) : `ville_sysigie` s'affiche **« Syzygie »**, le nom sous lequel les
lecteurs connaissent la cité pendant l'époque du jeu (T1-T11). L'affichage « Aurore » des v1.0.56 à v1.0.74
(§10 Q5, §7.2) est annulé.

- Nom de fondation « Cité d'Aurore » `[BD-A3 pl.7]` et « Aurore » : alias. Les **Portes d'Aurore** `[BD-T8 p.24-25]`
  gardent leur nom (nom de la BD).
- La cité et la principauté (région `syzygie`) portent le même nom, comme dans la BD.
- Toutes les mentions de la cité passent à « Syzygie » : lore (villes, zone `zone_sysigie`, quêtes, notes),
  `world_master.json` (`cities`, descriptions de POI), ROYAUMES.md et ce document. Le lac et le fleuve deviennent
  « lac de Syzygie » et « fleuve de Syzygie ».
- Identifiant inchangé (`ville_sysigie`) : aucun effet sur les sauvegardes ni sur le code.

### 16.5 Corrections de routes et de terrain (v1.0.76)

**Décisions du propriétaire (10/11/2026, lot 5)**. Chaque fiche touchée porte une note `[DÉCISION] (v1.0.76)` ;
13 entrées sont ajoutées au registre `regle_canon_registre_decisions`. Scripts reproductibles : `master_v1076.py`
puis `lore_v1076.py`, appliqués aux fichiers v1.0.75, puis `tools/lore/generate_city_services.py`.

**Tracés**. L'éditeur (`lune-noire-editor.html`) dessine une route par les centres des cases de ses `waypoints`
(identifiants de cases uniquement, pas de coordonnées de carte), ou en ligne droite entre `from_place` et
`to_place` sans `waypoints`. « Réaliser la forme » d'une route, c'est donc lui donner des `waypoints` qui évitent
la mer, la côte, les chaînes et les lacs, par les vallées et les cols. Une **jonction** (route qui part d'une
autre route) suit la convention de 000130 : `from_place` est une case du tracé de la route hôte, `from_ville_id`
et `from_lieu_id` sont vides ; la route hôte reçoit des `waypoints` explicites (même ligne qu'avant) pour porter
cette case.

| # | Demande | Ce qui change |
|---|---|---|
| 1 | Ostrevan – Haevrin passe dans la mer | 000095 : N011_W008 → N010_W007 → N010_W006 → N010_W005 → N011_W004, par la forêt et le marais au sud de la côte. |
| 2 | Tracer 000064, 000073, 000076 | **Lhynn → Dhuzmar** : N001_W010 → N000_W010 (sortie commune avec la Via Magna) → S001_W010 → S002_W011. **Dhuzmar → Klaerhin** : S002_W011 → S003_W012 → S003_W013 (Port Franc, déjà desservi par la ligne droite) → S004_W014 → S004_W015, par la plage. **Askhvir → Stohnvar** : N010_E005 → N010_E006 → N011_E007 → N012_E007 → N013_E007 → N014_E008, par la lisière, en retrait de la côte. |
| 3 | Sentier dans le sable Harndrecht – Ekvhitorn | **000224** (`path`) : S006_W008 → S006_W007 → S006_W006 → S006_W005 (plage) → S005_W004. |
| 4 | Village fantôme – forteresse naine, branche sur 000079 | Village Fantôme du Marais (`ville_village_fantome`, S003_E006) et Forteresse naine d'Heusgly (`ville_forteresse_naine_heureux_t11`, S006_E004). L'ancienne 000155 passait par la montagne (S005_E004). **000155** devient l'embranchement de 000079 Kholdvar → Frhozhol en **S007_E006** : S007_E006 → S006_E005 → S006_E004. Le village rejoint 000079 à Frhozhol par 000149 (déjà tracée). 000079 reçoit ses `waypoints` (S009_E004 → S008_E005 → S007_E006 → S006_E007 → S005_E008). |
| 5 | Réajuster Frhozhol – Der Hem Shelbem (000074) | La ligne droite franchissait la chaîne (Deathtrap Canyon). Nouveau tracé par le col entre les deux chaînes : S010_E010 → S009_E009 → S008_E008 → S007_E008 → S006_E008 → S005_E008. C'est aussi le passage du générateur. |
| 6 | Der Hem Shelbem S009_E010 → S010_E010 | Fiche, `cities` du master, lieu `lieu_der_hem_shelbem` (nécropole) et ses 7 espèces (morts-vivants, Shedu, roi-momie : `creature_ids` des cases et `zones_chasse`) ; extrémités de 000019, 000080, 000152 (tracés droits, au sec). |
| 7 | E020 : désert et zone rocheuse | S001_E020 à S003_E020 : `desert` (`~`). S004_E020 : **`arid_land`** (`:`), voir plus bas. |
| 8 | Supprimer Dhunfal → N015_E015 | 000146 Dhunfal → Nhorgast descendait de Dhunfal à N015_E015 puis remontait. Le tronçon Dhunfal → N015_E015 est supprimé, ainsi que le bout N015_E015 → N016_E016 qui ne menait plus nulle part. **000146** part de 000116 Mhorgad → Dhunfal en **N016_E016** : N016_E016 → N017_E017 → N018_E018. 000116 reçoit ses `waypoints`. |
| 9 | Règles des sentiers | Voir plus bas. |
| 10 | Bhridrak S004_W005 → S004_W006, Krakhol S004_W003 → S004_W002 | Fiches et `cities` ; routes 000180 et 000179 allongées par l'ancienne case ; animaux domestiques déplacés (marmottes et corbeaux en S004_W005, la marmotte reste en S004_W003). Les deux hameaux sortent de la région 3×3 de Drakhenhal (§15.5), qui ne change pas, comme Ombhral et Gredhaim en v1.0.72. |
| 11 | Ruines du prieuré → Lhumbrecht | 000140 (Orhendal) supprimé ; **000225** Lhumbrecht → Ruines du prieuré (`path`, cases voisines). |
| 12 | Gredhaim – Ombhral devient un sentier | 000201 : `type` `path`. |

**Zone rocheuse** (point 7). Le lore n'a pas de type « rocheux » utilisable par le générateur (`cliff` n'a pas de
code dans la grille du master). `arid_land` (terres arides) est retenu : sol de pierre et de terre sans dunes
(contrairement au désert), relief plat. La Tour Carrée de la Lune Noire, haute de trente étages, se dresse sur une
« plaine de terres désolées » ; la case continue aussi les terres arides de S003_E021 à S003_E023. `mountain` aurait
le plus de roche dans le splat, mais il lève un massif d'environ 250 m sous la tour.

**Règles des sentiers** (point 9, toute la carte). Un sentier qui a la même forme qu'une route est supprimé. Un
sentier s'arrête au premier croisement avec une route plus importante (`road` ou `imperial_road`). Le contrôle porte
sur les tracés dessinés par l'éditeur, le sentier étant orienté de son lieu vers sa ville. Si le lieu est déjà sur la
route (croisement à l'origine), le sentier n'a plus de longueur : il est supprimé. Le lieu reste desservi par la route
qui passe par sa case. Aucun lieu ni aucune ville ne perd son accès (contrôle dans le script).

| Sentier | Lieu → ville | Règle | Résultat |
|---|---|---|---|
| 000131 | Camp de manœuvres des Légions → Haeldorf | double 000199 | supprimé |
| 000133 | Ruines de la villa tharque → Haeldorf | double 000128 et 000129 | supprimé |
| 000169 | Lices des novices → Ordhrann | double 000166 (lices dans la case de Thydmar) | supprimé |
| 000170 | Camp des parjures → Ordhrann | lieu sur 000198 | supprimé |
| 000139 | Chapelle de l'ermite → Orhendal | lieu sur 000052 Dys → Iustarn | supprimé |
| 000175 | Arène des Jeunes-Sangs → Grakhul | double 000125 | supprimé |
| 000177 | Affût de la Grande Chasse → Grakhul | double 000142 | supprimé |
| 000197 | Ruines du Temple sylvestre → Ghwenaëth | double 000193, puis le quitte | supprimé |
| 000218 | Grottes des Naufrageurs → Lhantarn | double 000215 | supprimé |
| 000219 | Tanière du Jarl de Givre → Duzhmoroth | double 000216 | supprimé |
| 000138 | Calvaire des pèlerins → Orhendal | croise 000022 Iustarn → Altenberg | raccourci : **Altenberg** → Calvaire |
| 000141 | Camp des naufrageurs → Orhendal | croise 000200 Lammerhin → Altenberg | raccourci : **Lammerhin** → Camp |

Les tracés passent par les centres des cases : la nouvelle extrémité d'un sentier raccourci est le sommet de la route
hôte le plus proche du croisement. Pour 000022 et 000200, ce sont leurs extrémités. Pour 000141, Lammerhin et
Altenberg sont à égalité ; la ferme de la région de départ est retenue. Les autres sentiers ne doublent aucune route
et n'en croisent aucune. Les nouveaux sentiers 000224, 000225 et 000201 non plus.

**Réseau** (`routes/reseau.py --dry` et `reseau_check.py`, `MAXLEN` = 5). Avant : 117 villes et hameaux, 169 routes.
Après : **160 routes**, aucune anomalie. Une seule composante avec les liaisons maritimes. Sans elles, l'île de la
Trêve, Thrival, Dyprokh et Hishtarland restent hors du réseau terrestre, comme en v1.0.75. `reseau.py` ignore
les jonctions (extrémité sans ville) et voit la Forteresse d'Heusgly isolée. `reseau_check.py` (v1.0.76) raccorde
une jonction aux villes de sa route hôte : la forteresse est dans la composante principale.

**Services** : 1244 → 1241 PNJ de service. Une écurie de moins pour Dhunfal (5 → 4 : 000146 n'y arrive plus),
Ombhral et Gredhaim (3 → 2 : 000201 devient un sentier).

**Monde jouable** (`world_master.json`) : villes déplacées, grille (`~` en S001_E020 à S003_E020, `:` en S004_E020),
`generated_cells`. S004_W006 et S004_W002 sont ajoutées. Avec Bhridrak en S004_W006, le corridor des départs passe
par S004_W007 et non plus par S005_W008 et S006_W004 à S006_W008. Ces six cases sont gardées explicitement : aucune
n'est perdue. Cellules générées : **245 → 248**. S010_E010 l'était déjà. Test `world_gen_tests` « corrections v1.0.76 »
(villes déplacées sur cellule générée, au sec, reliées ; codes de la colonne E020).

**Ce qui n'est pas réel en jeu** :

- Les routes et sentiers du lore. `tools/world_gen` ne lit pas la collection `routes` ni les `waypoints` : il trace
  ses propres routes entre les villes du master (Kruskal, 2 plus proches voisines, A* sur le relief). Le jeu ne peut
  donc pas suivre ces tracés sans un changement du générateur, par exemple une section de routes imposées dans le
  master. Il relie déjà Der Hem Shelbem à Frhozhol par le même col. Il relie aussi Bhridrak à Harndrecht,
  Skhaldrach et Ekvhitorn.
- Les sentiers et les jonctions n'existent que dans le lore et l'éditeur.

**Points incertains** :

- La lecture du point 4 : la liaison village – forteresse emprunte 000149 et 000079, avec 000155 en embranchement.
  Pas de route directe du village jusqu'à 000079, qui doublerait 000149.
- La lecture du point 8 : le bout N015_E015 → N016_E016 est aussi supprimé, et le reste de 000146 est raccroché à
  000116.
- `arid_land` pour « zone rocheuse ».
- Bhridrak est sur les neiges éternelles (S004_W006). Le Grand Ancien (`creature_dragon_grand_ancien`, 66-70)
  chasse dans cette case, à côté du haras, hors de la région de départ ; rien n'est retiré.
- Aucune « Porte du Sud » n'existe dans le lore ni dans le master. Seuls le Palais des Maîtres des Dragons
  (S003_W004, inchangé, toujours relié par 000124 et 000082) et Ekvhitorn ont été vérifiés.
- La sortie commune de Lhynn avec la Via Magna (N000_W010) pour 000064.

### 16.6 Île de la Trêve : relief et temples (v1.0.77)

**Décisions du propriétaire (10/11/2026, lot 6)**, notées `[DÉCISION] (v1.0.77)` : le nom « Île de la Trêve » est gardé
et rendu visible ; l'île reçoit un dénivelé important (crêtes, falaises, vallées encaissées) ; de nombreux temples de style
inca, de tailles différentes, servent aux quêtes et aux raids ; ils sont **habités** par un peuple vivant de l'île ; les
raids et quêtes de la v1.0.74 s'y rattachent. Tout le reste est `[GD]`, à valider : peuple, faction, culte, noms, tailles,
PNJ, dialogues, quêtes, hauteurs. 6 entrées sont ajoutées au registre `regle_canon_registre_decisions`. Scripts
reproductibles : `master_v1077.py` puis `lore_v1077.py`, appliqués aux fichiers v1.0.76.

**Nom visible**. Les cellules du lore portaient toutes le nom technique `cell_<id>` et l'éditeur n'affichait aucun nom de
cellule (seulement l'identifiant de région au survol). Les 20 cellules terrestres de l'île ont `name` = « Île de la
Trêve ». L'éditeur (`lune-noire-editor.html` et sa copie `-v20`) écrit maintenant chaque nom propre de cellule une seule
fois sur la carte, au-dessus des cellules qui le portent, et l'affiche au survol et dans le titre de la fiche de cellule ;
le survol donne aussi le nom de la région. Il liste en outre tous les lieux d'une case (temple et entrée de raid) au lieu
du premier seulement. En jeu, la région du master garde son nom sans accents (« Ile de la Treve », convention du master).

**Relief**. Lore : 7 cases passent en `mountain` (pics et crêtes boisés au cœur des branches du fer à cheval) ; les 13
autres restent en `forest` (vallées, cols, plateaux des villes) ; `visual_elements` renseignés sur les 20 cases.

```
        W014 W013 W012 W011 W010
N022          T    ^    T*   D        ^ = mountain (pic ou crête boisée)
N021     L    ^                       T = forest ; T* = forest à falaises (massif côtier)
N020     ^    T         ^    T        D, L, B, t = Duzhmoroth, Lhantarn, Brenhaval, Thrival
N019     T*   ^         T    t
N018     T*   ^
N017          T    ^    T*   B
```

Générateur : la grille `^` avait été essayée. Elle déplaçait la côte de 2 à 4 km vers le large (la montagne, interpolée
avec le haut-fond, émerge dans les cases de mer : la baie se refermait) et retirait la forêt des sommets. La grille du
master **reste donc en `T`** et le relief vient d'un nouveau type de relief local du générateur, `massif` (section
`reliefs`, `tools/world_gen`) : ancré sur une case (`cell`, décalage `offset_x_m` / `offset_z_m`) et non sur une ville,
dôme lobé (rayon `foot_radius_m` ≤ 7 km, hauteur `height_m` ≤ 600 m) découpé par un bruit en crêtes (pics, crêtes,
ravins) ; il ne s'ajoute qu'aux terres déjà émergées, si bien que la côte ne bouge pas et que le relief monte d'un coup
au rivage (falaises). C'est le seul écart volontaire entre `terrain_type` du lore et la grille du master (noté dans les
cases et dans `_comment_reliefs`).

| Massif | Case | Hauteur, rayon | Décalage | Rôle |
|---|---|---|---|---|
| `massif_n020_w014` | N020_W014 | 550 m, 6,5 km | 2,5 km à l'ouest | plus haut sommet, falaises ouest |
| `massif_n019_w013` | N019_W013 | 520 m, 6,5 km | 1 km à l'ouest | crête du bras ouest |
| `massif_n022_w012` | N022_W012 | 500 m, 6,5 km | 2,5 km au nord | crête et falaise nord |
| `massif_n021_w013` | N021_W013 | 480 m, 6,5 km | 1,5 km au nord | pic au-dessus de Lhantarn |
| `massif_n018_w013` | N018_W013 | 480 m, 6,5 km | 1 km O, 2 km S | pic sud du bras ouest |
| `massif_n017_w012` | N017_W012 | 480 m, 6,5 km | 2,5 km au sud | crête du bras sud, falaises sud |
| `massif_n020_w011` | N020_W011 | 380 m, 5 km | 1,5 km à l'ouest | butte de l'îlot |
| `massif_n019_w014`, `_n022_w011`, `_n017_w011`, `_n018_w014` | côtes O, N, S, SO | 240 à 280 m, 4,5 km | 2,5 à 3 km vers la mer | falaises côtières |

Sonde du relief macro : sommets de 470 à 570 m au-dessus de la mer sur les 7 cases de montagne (moyenne 140 à 180 m),
10 à 13 % de pentes au-delà de 25° ; vallées et cols entre 30 et 80 m en moyenne. Les sites des quatre villes ne changent
pas (même position, au sec, écart de 10 m au bord du plateau) ; les routes du générateur non plus (Brenhaval –
Duzhmoroth, Duzhmoroth – Lhantarn ; Thrival sur l'îlot reste sans route, comme en v1.0.74). Avertissements du
générateur identiques à la v1.0.76. Test `world_gen_tests` « relief v1.0.77 » : côte inchangée (mêmes terres émergées
avec et sans massifs), sommets, falaises, villes, temples. Rendu de la carte du générateur : `ile_relief_v1077.png`.

**Peuple** `[GD]` : les **Hwakhari**, rameau humain descendant du peuple de la mer dont les rois reposent dans le Tertre des
Rois Noyés ; quand la mer a pris les cités basses, ils sont montés sur les crêtes. Fiches : race `race_huacani` (PNJ
seulement, comme `race_elfe_des_bois`), faction non jouable `faction_huacani` (environ 1 000 âmes), culte
`religion_huacani_soleil` « Le Soleil des Cimes » (`lore.religions`, convention v1.0.58 : Soleil des Cimes, Lune
d'Argent, Mère des Eaux, esprits des sommets ; les prêtres de la Brume gardent le Dévoreur endormi ; fêtes à placer dans
le calendrier). **Trêve** : les Hwakhari en sont les plus anciens garants ; la Pierre de la Trêve de Thrival est une de
leurs pierres d'alliance ; ils ont accepté les comptoirs à condition qu'on ne se batte ni dans les villes ni dans les
temples (note ajoutée à `rule_treve_des_comptoirs`). Neutres envers les deux blocs (`game_design.faction_relations`
inchangé), alliés des neutres, ennemis des hors-la-loi, des naufrageurs, des géants de froid et du Dévoreur ; méfiants
envers la Légion infernale et la Lune Noire.

PNJ (`persons`, un dialogue chacun) : Ataw Kantu, Fils du Soleil (Grand Sanctuaire) ; Willak Rumi, Gardien de la Brume
(Temple de la Brume) ; Sami Qori, gardienne des cordes-mémoires (Temple des Ancêtres Noyés) ; Tamaru, coureur des crêtes
(Oratoire du Col) ; Amaru le Renégat, prêtre qui veut réveiller le Dévoreur (ennemi).

**Temples** `[GD]` (fiches `lieux` `shrine_poi`, `faction_control` = `faction_huacani`, POI au sommet ou sur la terrasse,
décalés dans la case ; architecture : pierre taillée sans mortier, terrasses, escaliers taillés, portes trapézoïdales,
or ou argent) :

| Temple | Taille | Case | POI (hauteur) | Habitants | Rattachement |
|---|---|---|---|---|---|
| Grand Sanctuaire du Soleil | grand, 9 degrés, 32 m, 90 m | N020_W014 | `temple` (553 m) | ~400 | siège du Fils du Soleil |
| Temple des Ancêtres Noyés | grand, 7 degrés, 24 m, 70 m | N019_W013 | `temple` (524 m) | ~40 | raid du Tertre, 3 quêtes |
| Temple de la Brume | grand, 5 degrés, 20 m, 60 m | N020_W011 | `temple` (374 m) | ~60 | raid du Dévoreur, 2 quêtes |
| Temple du Givre | moyen, 4 terrasses, 14 m | N022_W012 | `temple` (548 m) | ~25 | raid du Jarl, 2 quêtes |
| Temple de la Mère des Eaux | moyen, 3 degrés, 12 m | N018_W014 | `temple` (268 m) | ~20 | raid des Naufrageurs |
| Temple de la Lune d'Argent | moyen, 4 degrés, 15 m | N018_W013 | `temple` (486 m) | ~30 | quête du Renégat |
| Temple des Cimes | moyen, 3 degrés, 10 m | N021_W013 | `temple` (507 m) | ~15 | quêtes du bois de marine |
| Temple des Terrasses | moyen, 3 degrés, 9 m | N017_W012 | `temple` (473 m) | ~80 | quête des terrasses |
| Oratoire du Col | petit, 2 terrasses, 3 m | N022_W013 | `sanctuaire` (38 m) | 2 | coureur des crêtes |
| Autel des Sources | petit, 3 bassins, 4 m | N019_W014 | `sanctuaire` (150 m) | 3 | coureur des crêtes |
| Oratoire de l'Aube | petit, 5 m | N017_W011 | `sanctuaire` (320 m) | 2 | coureur des crêtes |

**Raids et quêtes rattachés**. Les quatre lieux de raid de la v1.0.74 sont gardés et rattachés au temple de leur case :
le Tertre des Rois Noyés s'ouvre sous la terrasse basse du Temple des Ancêtres Noyés (800 m plus bas sur le flanc) ; les
Grottes des Naufrageurs sont au pied de la falaise du Temple de la Mère des Eaux, dont les naufrageurs volent le feu
sacré ; la Tanière du Jarl est la salle basse du Temple du Givre, prise par les géants ; le Gouffre de la Baie est scellé
par le Temple de la Brume (Porte du Gouffre). Descriptions et notes des quatre raids mises à jour ; leur ville de départ
(`location_ville_id`) ne change pas, le schéma n'ayant pas de champ de lieu. Les 8 quêtes de la v1.0.74 ont une étape
réécrite pour passer par un temple. Nouvelles quêtes `[GD]`, toutes factions : `quest_ile_gd_coureur_des_cretes` (45),
`quest_ile_gd_terrasses_affamees` (48), `quest_ile_gd_fil_des_ancetres` (50, ouvre le choix Âmes / Repos des noyés),
`quest_ile_gd_renegat_de_la_brume` (54, précède le Chant du Dévoreur).

**Réseau**. Neuf temples sont dans une case traversée par une route ou un sentier (000214, 000215, 000216, 000217,
000220). Deux sentiers sont ajoutés, chacun partant de la route la plus proche sans en doubler aucune : **000226**
Lhantarn → Temple des Cimes (N021_W014 → N021_W013) et **000227** Camp du Cap → Temple de la Lune d'Argent
(N017_W013 → N018_W013). Contrôle (`reseau_check.py --mer`) : 117 villes et hameaux, 162 routes, une composante, aucune
anomalie ; `reseau.py --dry` donne les mêmes propositions qu'en v1.0.76.

**Services** : inchangés (1241 PNJ, aucune ville ajoutée). Cellules générées : inchangées (248).

**Ce qui n'est pas réel en jeu** :

- Les temples : aucun modèle 3D de temple inca n'existe. Les 11 POI (`temple`, `sanctuaire`, genres existants) ne sont
  que des repères (nom sur la carte et le radar) ; ni édifice, ni terrasse, ni escalier ne sont posés.
- Les Hwakhari, leurs PNJ, dialogues et quêtes, la paix des sanctuaires : lore seulement (aucun PNJ placé, aucun spawner).
- Les sentiers du lore et les liens raid – temple : seuls les POI d'entrée existent, comme en v1.0.74.
- Le relief est réel (heightmaps des cellules après régénération) ; la forêt y reste celle du code `T` (conifères
  au-dessus de 300 m, pas d'arbre au-delà de 34° de pente).

**Points incertains** :

- Les noms (peuple, culte, temples, PNJ, quêtes), les tailles et le nombre d'habitants.
- Le peuple : rameau humain (nouvelle fiche de race PNJ) plutôt que race existante.
- Les hauteurs des massifs et la part des cases en `mountain` ; l'écart lore `mountain` / grille `T`.
- Le rattachement des raids : lieux de raid gardés à côté des temples plutôt que fusionnés avec eux.

### 16.7 Cellules de Vaerdhun et des Brisants, décisions du 11/11 (v1.0.78)

Lot 7 du propriétaire (11/11/2026).

**Cellules N010_W015 et N010_W016.** Vaerdhun (`town_0119`, colline de 130 m d'où partent les deux rivières) et le
Sanctuaire des Brisants (`poi_sanctuaire_des_brisants`, à 3,2 km à l'ouest du centre de N010_W016, contre les
falaises) existent depuis la v1.0.72 (§16.1, points 10 et 11). Leurs cases n'étaient pas générées pour une seule
raison : elles ne figuraient pas dans `generated_cells` de `world_master.json`. Ce ne sont pas des cases de départ, et
le corridor des départs (`connect_start_cities`) ne passe pas par là : la cellule générée la plus proche est
N010_W011 (Syzygie). Le relief (`colline_verdansur`), les deux cours `riviere_verdansur_sud` / `riviere_verdansur_nord`
et le POI décalé étaient déjà calculés par le générateur (carte du monde, `places.json`), mais aucune heightmap de
ces deux cases n'était produite.

- `generated_cells` : nouvelle dernière ligne `"N010_W015", "N010_W016"` (commentaire du master mis à jour).
- Cellules générées : **248 → 250** (sonde : liste master + corridors, avant / après). Aucune cellule perdue, corridor
  inchangé.
- Génération des deux cases seules (`--cells N010_W015,N010_W016`) sans erreur : 16 lieux procéduraux,
  385 bâtiments, 952 spawners. Rendu : sommet de la colline sous Vaerdhun (191 m), rivière sud qui part du pied de
  la colline, cours nord-est vers N010_W014, mer au bord ouest de N010_W016, sanctuaire au sec à moins de 2 km du rivage.
- Test `world_gen_tests` « cellules v1.0.78 » (cases dans `generated_cells`, Vaerdhun en N010_W015, sanctuaire
  dans les lieux de N010_W016).

**Décisions inscrites au registre** (`regle_canon_registre_decisions`, 5 entrées v1.0.78, une par fiche) :

| # | Décision du propriétaire | Fiches |
|---|---|---|
| 1 | Du contenu (quêtes, raids, monstres) de plus haut niveau peut exister dans une zone de niveau inférieur. Les chemins doivent être bien balisés pour faire comprendre au joueur de faible niveau qu'il entre dans une zone où les adversaires sont plus forts. But : obliger à visiter tout le monde. Exemple : Bhridrak (départ 1-10) partage sa case S004_W006 avec le Grand Ancien (66-70) ; les deux restent en place. | `rule_niveaux_par_faction`, `regle_bestiaire_echelles`, cellule `S004_W006` |
| 2 | Le nom « lac / fleuve de Syzygie » est conservé. `riv_fleuve_sysigie` (nom provisoire « [à nommer] » depuis la v1.0.55) devient « Fleuve de Syzygie », dans le lore et dans `river_courses` du master (champ `name`, non utilisé par le générateur). | `riv_fleuve_sysigie` |
| 3 | Le niveau d'une zone est relatif à la faction : une zone de faible niveau pour une faction ne l'est pas forcément pour les autres. Principe seulement : le détail par faction sera défini plus tard ; à partir du niveau 20 du joueur, beaucoup de choses changent. | `rule_niveaux_par_faction` |

La décision 1 assouplit la règle « pas de dragon adulte en zone débutant » appliquée en v1.0.68 (§15.5) et le point incertain de la v1.0.76 (§16.5) : le
Grand Ancien reste en S004_W006, déjà dans ses `zones_chasse` et les `creature_ids` de la case. Aucun niveau,
aucune créature et aucune case ne changent.

**Services** : inchangés (1241 PNJ). Aucun identifiant supprimé du lore.

**Ce qui n'est pas réel en jeu** :

- Les deux cases sont générées mais isolées : quatre cases non générées (N010_W012 à N010_W014) les séparent des
  autres cellules jouables. On n'y arrive pas à pied tant que le corridor n'est pas étendu.
- La route 000206 Vaerdhun → Sanctuaire n'existe que dans le lore : le générateur ne relie pas les POI par des routes.
  Le sanctuaire n'est qu'un repère (aucun modèle de croix ni de brasier), et la côte descend en pente douce (pas de
  falaise modélisée).
- La Veillée des Feux des Brisants : lore seulement (pas de système d'événements de monde côté serveur).
- Le balisage des chemins vers les zones plus fortes (décision 1) et les niveaux par faction (décision 3) : règles
  du lore, sans mécanisme en jeu.

**Points incertains** :

- Raccorder Vaerdhun au réseau jouable (cases N010_W012 à N010_W014, ou corridor vers Syzygie) : fait en v1.0.79 (§16.8).
- La forme du balisage (panneaux, avertissements de PNJ, couleur du nom de zone) et le seuil d'avertissement.

### 16.8 Raccordement de Vaerdhun au monde jouable (v1.0.79)

Lot 8 du propriétaire (11/11/2026). Les cases N010_W015 et N010_W016 (v1.0.78, §16.7) étaient générées mais isolées.
Le propriétaire valide l'ajout des trois cases qui les séparaient du reste du monde jouable.

| Case | Terrain (grille et fiche) | Contenu |
|---|---|---|
| N010_W012 | `plain` | Plaine de la région de Syzygie ; touche N010_W011 (déjà générée, rive ouest du fleuve de Syzygie). |
| N010_W013 | `plain` | Plaine ; la route Syzygie → Vaerdhun la traverse. |
| N010_W014 | `plain_with_river` | Rivière nord de Vaerdhun (`riviere_verdansur_nord`, vers N011_W014) ; routes vers Syzygie et Treuvhal. |

- `generated_cells` : nouvelle dernière ligne `"N010_W012", "N010_W013", "N010_W014"` (commentaire du master mis à jour).
  Les cases N010_W011 à N010_W016 forment une rangée continue : Vaerdhun et le Sanctuaire des Brisants sont
  accessibles à pied depuis Syzygie (par la rive ouest de N010_W011).
- Cellules générées : **250 → 253** (sonde : liste master + corridors, avant / après). Aucune cellule perdue, corridor
  inchangé.
- Fiches de cellules : terrain cohérent avec la grille du master, aucune modification de game design. Une note
  `[DÉCISION]` par case et une entrée au registre (`regle_canon_registre_decisions`, 3 entrées v1.0.79).
- Génération des cinq cases (`--cells N010_W012,...,N010_W016`) sans erreur : 40 lieux procéduraux, 777 bâtiments,
  2405 spawners.
- Test `world_gen_tests` « cellules v1.0.78 » étendu : rangée N010_W011 à N010_W016 générée.
- Rendu de preview : le sommet de la colline (191 m) sortait blanc en v1.0.78 parce que l'outil de rendu (hors dépôt)
  normalisait la couleur entre l'altitude minimale et maximale de l'image. Il utilise désormais une rampe en altitude
  absolue (neige au-dessus de 520-600 m, comme le jeu). Le jeu n'est pas concerné : le splat (`Output.cpp`) ne met de
  neige qu'à partir de 520 m, et le canal neige des cinq cases est à 0.

**Route lore.** La route 000083 Syzygie → Vaerdhun existe dans le lore, ainsi que 000024 Vaerdhun → Treuvhal
(N011_W014). Le générateur trace bien les deux.

**Ce qui n'est pas réel en jeu** :

- Le tracé de la route Syzygie → Vaerdhun du générateur passe aussi par N009_W012 (environ 2 km en sortant de
  Syzygie) et par N011_W013 – N011_W014 (environ 12 km, jusqu'à 5,5 km au nord de la rangée), non générées : sur ces
  tronçons, la route est derrière le mur invisible et le joueur doit couper à travers la plaine de la rangée N010.
  Treuvhal (N011_W014) et la route 000024 restent hors du monde jouable (jusqu'à la v1.0.80, §16.9).
- Depuis Syzygie, la route part vers l'ouest et entre dans N009_W012 avant la rangée N010 : le joueur la quitte
  en N009_W011 et rejoint N010_W012 à travers champs par la rive ouest du fleuve (N010_W011).

**Points incertains** :

- Générer aussi N009_W012, N011_W013 et N011_W014 (route continue et Treuvhal jouable), ou retracer la route dans la
  rangée N010 : à décider par le propriétaire. Décidé en v1.0.80 : les trois cases sont générées (§16.9).

### 16.9 Route Syzygie – Vaerdhun et Treuvhal jouables (v1.0.80)

Lot 9 du propriétaire (11/11/2026). Le tracé en jeu de la route 000083 Syzygie → Vaerdhun sortait de la rangée N010
(§16.8). Le propriétaire valide l'ajout des trois cases qu'il traverse ; Treuvhal devient accessible.

| Case | Terrain (grille et fiche) | Contenu |
|---|---|---|
| N009_W012 | `plain` | Plaine à la sortie ouest de Syzygie (N009_W011) ; la route 000083 y passe sur environ 2 km. |
| N011_W013 | `plain` | Plaine ; la route 000083 la traverse. |
| N011_W014 | `plain_with_river` | Treuvhal (`hamlet_0148`), rivière nord de Vaerdhun (`riviere_verdansur_nord`, vers N012_W014) ; routes 000083 et 000024. |

- `generated_cells` : nouvelle dernière ligne `"N009_W012", "N011_W013", "N011_W014"` (commentaire du master mis à jour).
- Cellules générées : **253 → 256** (sonde : liste master + corridors, avant / après). Aucune cellule perdue, corridor
  inchangé.
- Fiches de cellules : terrain cohérent avec la grille du master (région `syzygie`), aucune modification de game design.
  Une note `[DÉCISION]` par case et une entrée au registre (`regle_canon_registre_decisions`, 3 entrées v1.0.80).
- Génération des 21 cases N009–N011 × W016–W010 (`--cells`) sans erreur, aucun avertissement sur les trois nouvelles
  cases (487, 341 et 494 spawners).
- Test `world_gen_tests` « cellules v1.0.78 » étendu : les trois cases sont générées, Treuvhal est en N011_W014, et
  chaque point des routes Syzygie → Vaerdhun et Vaerdhun → Treuvhal est dans une cellule générée.

**Ce qui est réel en jeu** :

- Route 000083 Syzygie → Vaerdhun : tracé du générateur N009_W011 → N009_W012 → N010_W012 → N010_W013 → N011_W013 →
  N011_W014 → N010_W014 → N010_W015, entièrement dans des cases générées. Il passe par Treuvhal et emprunte ensuite le
  tracé de Vaerdhun → Treuvhal.
- Route 000024 Vaerdhun → Treuvhal : N010_W015 → N010_W014 → N011_W014, entièrement dans des cases générées ; elle ne
  sort vers aucune case non générée. Treuvhal n'a pas d'autre route au lore.
- Le générateur trace aussi une liaison Syzygie → Treuvhal (maillage des villes proches, sans route au lore), qui suit
  000083 de Syzygie à Treuvhal, dans les mêmes cases.

**Ce qui n'est pas réel en jeu** : la rivière nord de Vaerdhun continue au nord de Treuvhal vers N012_W014, non générée
(mur invisible au bord nord de N011_W014). Aucune route n'y mène ; rien n'est ajouté.

### 16.10 Enfers et dragons de Xygga d'après les tomes 15-22 (v1.0.81)

Lot 10 du propriétaire (11/11/2026). Sources : notes de lecture des tomes 15 à 22 (section 7 Enfers, section 9
dragons). Pages : T16 et T19 en pages du PDF (T16 : planches 4-5 de l'album = p.7, planches 6-7 = p.8), autres tomes
en pages lues. Chaque fiche issue de ces tomes porte sa source `[BD-T15 p.N]` à `[BD-T22 p.N]`. Script reproductible :
`lore_v1081.py` (appliqué au fichier v1.0.80) et `master_v1081.py` (insertion des POI dans les deux masters).

**Décisions inscrites au registre** (`regle_canon_registre_decisions`, 13 entrées v1.0.81, note `[DÉCISION] (v1.0.81)`
sur chaque fiche) :

| # | Décision du propriétaire | Fiches |
|---|---|---|
| 1 | À l'époque du jeu (T1-T11), **Lucifer est maître des Enfers** ; les T16-T22 (Lucifer disparu, Belzébuth régent puis maître) sont postérieurs et ne s'appliquent pas. | `char_lucifer_prince_tenebres` |
| 2 | Hiérarchie : Lucifer ; princes Belzébuth, Pazuzu, Proserpine et Helle (archidémonesses), Quetebah, Bellatrux ; dessous la mère de Wismerhill, la conseillère de Belzébuth, les ducs des abysses, les démons de cour, la garde rouge, Sorrow, Bourzigutt. | `regle_hierarchie_enfers` |
| 3 | Tous les personnages relevés sont retenus ; pas de noms inventés, désignation descriptive. | `regle_hierarchie_enfers` |
| 4 | Belzébuth, Roi des Mouches : grand prince **non jouable**, utilisable dans les histoires (T16 p.12). | `char_belzebuth` |
| 5 | Pazuzu règne sur les cieux des Enfers (T22 p.5) : fiche existante complétée, pas dupliquée. | `char_pazuzu` |
| 6 | Sorrow, « fille des Enfers » à six bras, est incluse. | `char_sorrow` |
| 7 | Crâne est un archimage de Methraton, pas un démon : fiche de PNJ à part, hors hiérarchie. | `char_archimage_crane` |
| 8 | Palais de Lucifer et mers de lave sur la carte des Enfers ; ce qui n'y tient pas devient des plans accessibles par portail depuis un lieu de la carte. | `regle_plans_infernaux` |
| 9 | Les dragons vivent dans le monde des Royaumes, chacun caché dans une grotte difficile à trouver ; **un dans un volcan** (Xygga). | `regle_dragons_de_xygga` |
| 10 | Xygga a **10 enfants** (premiers-nés). | `regle_dragons_de_xygga` |
| 11 | **Pas de noms** pour les dragons pour l'instant. | `regle_dragons_de_xygga` |
| 12 | **Genre de Xygga non tranché** : ne pas l'affirmer (le T16 emploie le masculin, la Nuée des Dragons dit « Père de tous les Drakkhs »). | `char_xygga` |
| 13 | Tomes 15-22 = **référence visuelle et technique**, sauf Enfers et dragons intégrés (rang 2 bis dans `regle_canon_priorite_sources`, étiquettes dans `regle_canon_etiquettes`, libellés de `tomes_config`). | `regle_canon_corpus` |

**Personnages** (17 fiches `persons` ajoutées, faction `faction_legion_infernale`, race `race_demon` sauf Crâne) :

| Rang | Fiche | Source |
|---|---|---|
| Maître | `char_lucifer_prince_tenebres` (complétée : nom secret « Nerheneïm », apparence du T15 à la place de l'ancien visuel « enchaîné » sans appui, trône, rang) | `[BD-T15 p.15, 24-25, 31]`, `[BD-T16 p.12-16]` |
| Princes | `char_belzebuth` (graphie « Belfébut » au T17) ; `char_pazuzu` (complétée) ; `char_proserpine` ; `char_helle` (distincte d'Hellaynnea) ; `char_quetebah` ; `char_bellatrux` | T16-T22 ; T22 p.5 ; T21 p.8 ; T19-T21 ; T22 p.20 ; T22 p.22 |
| Maîtres des plans | `char_fleur_du_mal` (Jardin des Supplices) ; le prince-pieuvre violet, le démon de flammes à tête de crâne, le prince vert pustuleux, le prince insectoïde violet (`char_maitre_plan_*`) | T18 p.16-18 ; T21 p.36 |
| Dessous | mère de Wismerhill (`char_princesse_elfique_t00`, complétée : avatar démoniaque, âme aux Enfers, sans nom) ; `char_demone_conseillere_belzebuth` ; `char_ducs_des_abysses` ; `char_demons_de_cour_enfers` (dont les conseillers de Lucifer du T15) ; `char_garde_rouge_enfers` ; `char_sorrow` (lié à `loot_sorrow`) ; `char_bourzigutt` (cité) | T22 p.4-6 ; T16 p.12-16 ; T15, T16, T20, T22 ; T18 p.18, T22 p.3-4 ; T19 PDF p.16-18 ; T15 p.26 |
| Hors hiérarchie | `char_archimage_crane` (« L'archimage de Methraton, maître des démons ») | T16 p.10-11, T22 p.16, 22 |

Les événements postérieurs au T14 (régence, guerre infernale, captures par Methraton) sont notés `[ÉPOQUE]` sur
chaque fiche. Deux champs `name` évitent des mots déjà portés par des noms de famille de PNJ de service
(`validate_city_services.py` refuse tout PNJ dont un mot reprend un nom des fiches) : la garde rouge s'appelle « La
garde du palais des Enfers » (« garde rouge » dans la description) et Crâne « L'archimage de Methraton, maître des
démons » (nom en description) ; de même, les grottes portent un nom de lieu sans couleur. `religion_enfers_princes_demons`
reçoit les princes (divinités, clergé de rang 1) et le palais (lieux de culte).

**Enfers : lieux** (15 fiches `lieux`, `carte` `enfers`, `region_enfers_t00`) :

| Case | Lieu (POI) | Source |
|---|---|---|
| N001_E000 | **Palais de Lucifer** (`poi_enfers_palais_de_lucifer`, `temple`) : nef gothique rouge à voûtes, piliers de crânes, sol vert au pentagramme, Grand Trône doré ogival sur une pyramide de visages hurlants et de damnés, bain de sang aux défenses d'ivoire ; 66-70 | T15 p.24, T16 p.12-15, T20 p.13-14 et p.30, T21 p.8, 42 |
| N001_E000 | Nef des Âmes (`poi_enfers_nef_des_ames`, `salle`) | T15 p.15 |
| N001_E000 | Plateau du Rituel (`poi_enfers_plateau_du_rituel`, `sanctuaire`) | T15 p.24, T17 p.16 |
| N000_W001 | **Mer de lave** (`poi_enfers_mer_de_lave`, `volcan`) : lave, basalte, fleuves et cascades de lave | T16 p.16, T17 p.16, T22 p.22 |
| N000_W001 | Seuil des Plans (`poi_enfers_seuil_des_plans`, `faille`) `[GD]`, accès aux plans | — |
| N000_E001 | Canyon des Falaises rouges (`poi_enfers_canyon_des_falaises_rouges`, `defile`) et Viaduc des Gueules de lave (même repère) | T16 p.16 |
| N000_E001 | Plateaux suspendus des Légions (`poi_enfers_plateaux_des_legions`, `camp`), pyramides inversées flottantes | T16 p.16, T20 p.30-33, T21 p.6-17 |
| N000_E000 | Pentacle étoilé de seuil : lié aux 5 Portes (pentagramme centré sur la Citadelle) ; sans POI | T20 p.14-21 |
| hors carte | Plans du Jardin des Supplices, des eaux sombres, du feu, de la maladie, des insectes, plan prison | T18 p.16-18, T21 p.36, T22 p.8-16 |

Les 4 coins et la case de la Citadelle ne changent pas ; la région de départ reste 1-10, les lieux puissants sont du
contenu balisé de plus haut niveau (décision v1.0.78). Test `world_gen_tests` « lieux v1.0.81 ».

**Dragons de Xygga** (`regle_dragons_de_xygga`) : 11 fiches `creatures` (`world_boss`, `unique`), 11 `lieux`
(`entree_cachee`), 11 POI `salle` du master des Royaumes, créature ajoutée aux `creature_ids` de chaque case.
Niveaux `[GD]` : premiers-nés **66-70**, comme le Grand Ancien (« une des créatures les plus puissantes de l'univers »,
T16 p.6) ; Xygga **70**, plafond actuel des boss mondiaux, au-dessus du Grand Ancien dont il est le premier ; endormi
(statufié au cœur du volcan jusqu'au T14) : rencontre narrative, combat à décider. Cases choisies sans ville, sans route
à moins de 4 km du centre, sans POI ni lieu, hors régions de départ ; grottes à plus de 1,5 km de toute route (test).

| Dragon (souffle) | Case | Milieu | Grotte (entrée) | En jeu |
|---|---|---|---|---|
| Xygga, Grand Dragon rouge (non montré ; feu `[GD]`) | S008_E012 | volcan (`V`) | Grotte du volcan endormi : fissure dans une coulée figée | **réelle** (cellule générée) |
| doré enflammé (feu jaune-orange) | N002_E004 | désert | Grotte de la falaise de grès : faille | lore seul |
| rouge à cornes (non montré) | S005_E001 | montagne (nains du sud) | Grotte de la vire : paroi | lore seul |
| jaune-vert épineux, tête de tricératops (jet vert acide) | N011_W005 | marais maudits | Grotte des racines du marais : sous-bois | lore seul |
| petit rouge épineux (non montré) | S007_E021 | montagne (nains de l'est) | Grotte de la crevasse de l'est | lore seul |
| blanc à cornes noires (non montré) | S006_W001 | montagne (Royaume Drach) | Grotte du surplomb : falaise | lore seul |
| noir aux ailes brunes (non montré) | N010_E012 | forêt | Grotte des ronces : sous-bois | **réelle** (cellule générée) |
| hydre (non montré) | N013_E017 | marais (Marches) | Grotte de la cascade du marais | lore seul |
| dragon de glace (givre blanc) | N021_E016 | montagne enneigée du grand nord | Grotte du glacier : crevasse | lore seul |
| dragon bleu (rayon bleu-cyan) | N008_W015 | côte (Syzygie) | Grotte marine de la côte ouest : falaise, marée basse | lore seul |
| oriental doré-orangé (flammes orange) | N006_E007 | forêt à rivière | Grotte derrière la cascade | lore seul |

Aucun dragon existant n'est déplacé ni modifié (Grand Ancien en S004_W006, Kruikna, « Cruik », dragon bleu de Pilou,
dragons noirs de Moork) ; le dragon bleu est noté distinct du dragon bleu de Pilou.

**Ce qui est réel en jeu** : les 7 POI des Enfers et les 11 POI de grottes (repère, nom, aplanissement de 40 m)
dans les cellules générées ; pour les grottes, seulement S008_E012 et N010_E012. Génération complète des Enfers sans
avertissement. **Lore seulement** : pas de lave, de palais ni de grotte modélisés, aucun PNJ ni boss (Lucifer, princes,
dragons) côté jeu, plans sans instance ni portail ; les 9 autres grottes sont dans des cellules non générées.

**Services** : inchangés (1241 PNJ). Aucun identifiant supprimé (57 ajoutés).

**Points incertains** : combat contre Xygga endormi ; noms des dragons (à donner) ; Seuil des Plans (nom, et
instances des plans) ; la démone conseillère de Belzébuth du T16 est-elle celle des T17-T18 ; « 666 légions de
666 666 démons » (T20) ne sont pas des effectifs de l'époque du jeu.

### 16.11 Les douze peuples lointains et les Ophidiens d'après les tomes 15-22 (v1.0.82)

Lot 11 du propriétaire (11/11/2026). Sources : notes de lecture des tomes 15 à 22, sections 2 (« les 12 peuples ») et
passages sur les Ophidiens ; pages comme en 16.10 (T16 et T19 en pages du PDF). Chaque fiche porte ses sources
`[BD-T15 p.N]` à `[BD-T22 p.N]`. Scripts reproductibles : `lore_v1082.py` et `peuples_data.py` (appliqués au fichier
v1.0.81), `master_v1082.py` (POI du master des Royaumes).

**Décisions inscrites au registre** (`regle_canon_registre_decisions`, 12 entrées v1.0.82, note `[DÉCISION] (v1.0.82)`
sur chaque fiche) :

| # | Décision du propriétaire | Fiches |
|---|---|---|
| 1 | **Option b** : les 12 civilisations humaines des T15-T22 existent dès maintenant comme **peuples lointains**, hors carte ; territoires non générés (ouverts plus tard) ; comptoirs, marchands, ambassadeurs, mercenaires et PNJ dans les grandes villes dès maintenant. | `regle_peuples_lointains` |
| 2 | **Placement par climat** : Nordiques au grand nord ; Égyptiens, Arabes et peuple turc ou persan dans les déserts du sud ; Aztèques et Amérindiens à l'ouest au-delà de l'océan ; Chinois, Mongols et Japonais à l'est ; Africains, peuple pâle et peuple sombre placés de façon cohérente. | `regle_peuples_lointains` |
| 3 | **Noms de la BD gardés** : Tsin, Empire Minghol, Azteca, Haaghen (alias Bjorn, T16), les Nordiques, Murata ; noms inventés dans le style de la BD pour les autres (ni français ni anglais), lieux en français. | `regle_peuples_lointains`, `char_murata` |
| 4 | **Indépendants à l'époque du jeu** : pas d'empereur Wismerhill, de gemmes au front, de religion de l'Unique, de Grand Conseil ni de légions de 12 000 (post-T14) : **référence visuelle future** ; apparences, cultures, architectures gardées en fiches. | `regle_peuples_lointains` |
| 5 | **Ophidiens = peuple ennemi souterrain**, hostile à tous : hommes-serpents télépathes (bulles vertes, « sss »), Empereur, Impératrice pondeuse, Prince Serpent, frères inférieurs (serpents espions), montures sauriennes, cités souterraines, écloserie. | `regle_ophidiens` |
| 6 | **Pas d'Ophidia Prime en surface** (elle est sur Terra Secunda) ; entrées cachées de haut niveau, balisées, en marais, jungle et montagne. | `regle_ophidiens` |
| 7 | Tomes 15-22 : peuples et Ophidiens intégrés au lore, en plus des Enfers et des dragons (`regle_canon_priorite_sources`, `regle_canon_etiquettes`, libellés de `tomes_config` mis à jour). | `regle_canon_corpus` |
| 8-11 | Quatre comptoirs dans des ports existants (ci-dessous). | `town_brinehaven`, `ville_altenberg`, `hishtarland`, `town_riverfold` |

**Peuples lointains** (12 fiches `factions`, type `peuple_lointain`, non jouables, `fiche_peuple` : statut du nom,
apparence, culture, architecture, territoire, climat, relations, sources ; 12 `lieux` hors carte, sans cellule). La BD
compte douze civilisations dont celle de Wismerhill (l'Empire, post-T14) ; le peuple turc ou persan, montré aux T16,
T17 et T18, complète les douze du propriétaire. Directions sur la carte de synthèse (flèches depuis le bord de la
grille) :

| Fiche | Peuple (nom) | Dirigeant | Direction | Comptoir | PNJ dans nos villes `[GD]` |
|---|---|---|---|---|---|
| `faction_nordiques` | **Les Nordiques** (BD, T17 p.15) | Haaghen (BD, `char_haaghen`) | nord | Brenhaval | Sigvhard Ulfrekk (ambassadeur, Lhynn) ; Rhagnvild Skaeldar (marchande, Brenhaval) ; Bjarnulf Haddrek (mercenaire, Feyhin Lokcthat) |
| `faction_vharnoct` | **Les Vharnoctes** `[GD]`, peuple sombre gothique | Nhecthyra `[GD]` | nord-nord-est | Brenhaval | Dhraegor Nokhtvael (envoyé, Moork) ; Ysmhera Vhaul (alchimiste, Sauken Glude) |
| `faction_empire_minghol` | **L'Empire Minghol** (BD, T15 p.36) | Ogtaïr Khaan `[GD]` | nord-est | Ryvaldh | Ghaldaï Mönkhur (ambassadeur, Lhynn) ; Temughar Oïrdan (maquignon, Syzygie) ; Khulaïn Sorghat (archère, Feyhin Lokcthat) |
| `faction_akhazumi` | **L'archipel d'Akhazumi** `[GD]`, japonais | Ryodhaï `[GD]` | est-nord-est | Ryvaldh | Tokhimaru Seïdan (rônin, Feyhin Lokcthat) ; Okhiyu Shiranhe (marchande, Ryvaldh) |
| `faction_empire_tsin` | **L'Empire de Tsin** (BD, T17 p.7, T19 PDF 31) | Tsin (BD, `char_tsin`) | est | Ryvaldh | Tshao Yunkhai (mandarin ambassadeur, Lhynn) ; Pheng Lhaosu (marchand, Ryvaldh) |
| `faction_kharzhad` | **Le Kharzhad** `[GD]`, turc ou persan | Ouzmerhid `[GD]` | sud-est | Ryvaldh | Ozhmeran Tchavhul (marchand, Lhynn) ; Faryzhad Ilkhaner (astrologue, Sauken Glude) |
| `faction_sheydhar` | **Les émirats du Sheydhar** `[GD]`, arabe | Rashkhal `[GD]` | sud-sud-est | Hishtarland | Zhaïd Al-Mourhan (caravanier, Moork) ; Qasrim Bhen-Haddar (mercenaire, Feyhin Lokcthat) ; Leïmara Sabhaït (épicière, Hishtarland) |
| `faction_nebkhara` | **Le royaume de Nebkhara** `[GD]`, égyptien | Tahmesyr `[GD]` | sud | Hishtarland | Haremkhet Sobhaïr (prêtre ambassadeur, Lhynn) ; Senmhoret Djhaïs (scribe-mage, Sauken Glude) ; Peribhes Khaïmut (marchand, Hishtarland) |
| `faction_nkhaloa` | **Le royaume de Nkhaloa** `[GD]`, africain | Oyombhé `[GD]` | sud-sud-ouest | Hishtarland | Obhangu Ndheri (marchand, Hishtarland) ; Kwesenda Mbhoro (lancière, Feyhin Lokcthat) |
| `faction_azteca` | **Azteca** (BD, T16 PDF 37-39) | l'Azteca (BD, `char_azteca`) | ouest-sud-ouest | Altenberg | Ixtlamhoc Tecuhal (prêtre ambassadeur, Lhynn) ; Citlalhua Yaotzin (marchande, Altenberg) |
| `faction_tahokhan` | **Les nations tahokhanes** `[GD]`, amérindien | Ahkenhwa `[GD]` | ouest-nord-ouest | Altenberg | Ohsakhe Tawendra (éclaireur, Altenberg) ; Mahtenha Kwisoh (marchande, Altenberg) |
| `faction_saelvhyr` | **Le Saelvhyr** `[GD]`, peuple pâle d'allure elfique | Elvhaïr `[GD]` | nord-ouest | Brenhaval | Ysilvaë Caerhaïn (envoyée, Northind) ; Thaelor Vhyssenn (armateur, Brenhaval) |

- **Dirigeants** : seuls les trois nommés par la BD ont une fiche `persons` (`char_haaghen`, `char_tsin`, `char_azteca`) ;
  les autres sont dans `leadership` de leur faction. Haaghen est distinct de l'Empereur Haaghendorf. Murata (`char_murata`,
  `companion_murata_t2`) vient de l'archipel d'Akhazumi (« son bateau a coulé », T2) ; aucun PNJ ne le remplace.
- **PNJ** : 28 fiches `persons` (`char_pl_*`, rôles `ambassadeur_peuple_lointain`, `marchand_peuple_lointain`,
  `mercenaire_peuple_lointain`, `erudit_peuple_lointain`) rattachées à leur ville par `ville_ids`, dans 10 villes : Lhynn (6),
  Feyhin Lokcthat (5, arène), Hishtarland (3), Altenberg (3), Sauken Glude (3), Brenhaval (2), Ryvaldh (2), Moork (2),
  Syzygie (1), Northind (1). **Ce ne sont pas des PNJ de service** : `generate_city_services.py` ne gère que les métiers de
  la grille (un exemplaire de service = un PNJ) ; ajouter ces PNJ à `service_npcs` fausserait les comptes de la grille.
  Leurs noms entrent dans les noms interdits aux futurs PNJ de service (`noms_interdits` lit `persons`) ; aucun mot ne
  recoupe un PNJ de service existant, ni un nom du lore, du master ou de `noms_proposition.md`.
- **Comptoirs** (ports existants, `features` et note de la ville) : **Brenhaval** (nord : Nordiques, Vharnoctes,
  Saelvhyr ; port franc, quai des indépendants), **Altenberg** (ouest : Azteca, Tahokhans ; statut du port mis à jour,
  destination régulière toujours à décider), **Hishtarland** (sud : Sheydhar, Nebkhara, Nkhaloa ; royaume indépendant
  du sud), **Ryvaldh** (est : Tsin, Minghol, Akhazumi, Kharzhad). Ryvaldh était `port_town` sans port : ajouté à
  `grille.ports` et champ `port` (ponton vers N006_E024) ; un capitaine de port créé. Aucune ligne maritime vers les
  terres lointaines.
- **Distinctions** : l'Empire du Jade (extension, est-sud-est, par les terres) et Tsin (plus loin, au-delà de la mer
  orientale) sont deux empires rivaux, game design du Jade inchangé ; Azteca n'est pas les Hwakhari (Île de la Trêve) ;
  les Tharques tiennent la mer de l'ouest, sur la route d'Azteca ; le Nebkhara se dit héritier de l'Erypt, qui reste le
  passé (M1-M3). Notes `[GD]` ajoutées sur `region_empire_jade`, `faction_huacani`, `empire_tharque`, `lieu_erypt`.
- **Référence visuelle future** (note `[ÉPOQUE]` sur chaque fiche) : couronne des douze rois, gemmes et opales au front,
  l'Unique et son clergé, Grand Conseil, légions de 12 000 (1 000 par civilisation), Cité des Opales, Garde d'Opale.

**Ophidiens** (`regle_ophidiens`) : `faction_ophidiens` (ennemie de toutes les factions et des douze peuples),
`race_ophidien`, 3 fiches `persons` sans nom (`char_empereur_ophidien`, `char_imperatrice_ophidienne`,
`char_prince_serpent`), 10 fiches `creatures`, 5 `lieux`. Niveaux `[GD]`, sous les dragons de Xygga (66-70) :

| Créature | Niveaux | Source |
|---|---|---|
| Guerrier ophidien, archer ophidien | 55-60 | T16 PDF 4-6, 44 ; T17 p.5, 15, 24-29 |
| Naja ophidien (sans jambes), saurien de guerre | 58-62 | T16 PDF 4-9 ; T17 p.5 |
| Seigneur au capuchon doré (quatre bras pour certains) | 60-63 | T15 p.36 ; T17 p.5, 15, 24-25 |
| Sauropode harnaché | 60-64 | T15 p.36 ; T17 p.24 ; T18 p.4, 6 |
| Frère inférieur (serpent espion) | 50-54 | T16 PDF 20 ; T20 p.11 |
| Prince Serpent (boss) | 64-66 | T16 PDF 4-9, 18 |
| Impératrice pondeuse, Empereur (« Grand Ophidien ») (boss de raid) | 66-67, 67-68 | T17 p.8, 20 ; T18 p.4-10 ; T20 p.11 |

| Lieu | Case | Milieu | En jeu |
|---|---|---|---|
| Puits des Lianes (`lieu_ophidiens_puits_des_lianes`, POI `poi_ophidiens_puits_des_lianes`, salle, à 2,3 km à l'ouest et 2,5 km au nord du centre) | N010_E010 | jungle de Leviathan | **réel** (cellule générée) |
| Bouche des Roseaux (`lieu_ophidiens_bouche_des_roseaux`) | N010_W003 | Marais maudits de Thenhart | lore seul |
| Faille des Mues (`lieu_ophidiens_faille_des_mues`), entrée principale | S011_E015 | montagnes du sud-est | lore seul |
| La Cité-Nid (capitale souterraine) et l'Écloserie | souterrain, sans cellule | — | lore seul |

Cases choisies sans ville ni lieu, hors des régions de départ, hors des cases des grottes de Xygga et à deux cases au
moins de chacune (pas de conflit avec les dragons, lot 10) ; abords balisés (têtes sur des piques, ossements, T17 p.5),
aucune route n'y mène ; le Puits des Lianes est à plus de 1,5 km des routes et à plus de 15 km de toute grotte (test).
N010_E010 touche en diagonale la région de départ de Grakhul (1-10) : contenu de plus haut niveau en zone basse, permis
s'il est bien balisé (décision v1.0.78). Les créatures sont ajoutées aux `creature_ids` des trois cases. Distincts de la
Maison du Serpent, du Serpent de Methraton et des serpents marins du Jade. Hors époque : Ophidia Prime, pacte de Xygga,
guerres contre l'empire de Wismerhill.

**Ce qui est réel en jeu** : le POI du Puits des Lianes (repère, nom, aplanissement) dans la cellule générée N010_E010.
**Lore seulement** : les 12 peuples, leurs terres, dirigeants et 28 PNJ (aucun PNJ placé ni spawner), les comptoirs
(fiches de villes ; Brenhaval et Altenberg sont générées mais rien n'y est ajouté côté jeu), les deux autres entrées,
la Cité-Nid, l'écloserie, les créatures et boss ophidiens (aucun spawner). Test `world_gen_tests` « lieux v1.0.82 ».

**Services** : 1242 PNJ (+1, capitaine de port de Ryvaldh). Aucun identifiant supprimé (77 ajoutés).

**Points incertains** : noms `[GD]` des peuples et dirigeants ; directions exactes ; le peuple turc ou persan peut
être deux peuples (vieillard au bonnet pourpre du T15, barbu au turban rouge du T18) ; instances de la Cité-Nid et de
l'écloserie ; butin ophidien ; destinations maritimes régulières des comptoirs.

### 16.12 Palette infernale du générateur pour les Enfers (v1.0.83)

Lot 12 du propriétaire (11/11/2026). Défaut corrigé : la carte générée des Enfers sortait verte (herbe, forêts,
neige sur les sommets des coins), alors que les Enfers de la BD sont roche rouge, basalte, cendre et lave. Sources
visuelles (notes de lecture des tomes 15-22, section 7) : canyon de falaises rouges striées, fleuves et cascades de
lave jaune-orange `[BD-T16 p.16]` ; plaine de lave jaune-orange, îlots de basalte noir à colonnes `[BD-T17 p.16]` ;
ciel de feu jaune-orange `[BD-T20 p.30-31]`, `[BD-T21 p.6]` ; « mer de flammes », falaises noires et lave
`[BD-T21 p.36]` ; paysage de lave `[BD-T22 p.22]`.

**Décision inscrite au registre** (`regle_canon_registre_decisions`, 1 entrée v1.0.83, note `[DÉCISION] (v1.0.83)` sur
`region_enfers_t00`) : palette des Enfers d'après les T15-22, sans herbe, forêt ni neige.

| Sortie de `tools/world_gen` (carte `enfers` seulement) | Avant (v1.0.82) | Après (v1.0.83) |
|---|---|---|
| Splat `terrain_splat.slap` (4 couches à couleur fixe côté client) | herbe, terre, roche, neige | **terre rouge-brun** (plaines, lave, chemins) et **roche** (pentes, coins `M`, hauts sommets) ; herbe et neige à 0 |
| Masque d'herbe `terrain_grass.grms`, densité forestière `terrain_forest.frms` | herbe sur les plaines | **vides** |
| Décor `scatter.bin` | conifères des coins, broussailles, fleurs, herbes hautes | **arbres morts** (calcinés) et rochers seulement |
| Carte du monde `world_map.png` | vert, brun, neige blanche | **roche rouge striée** par l'altitude, **basalte noir**, **cendre grise** au sommet, **lave jaune-orange** non ombrée ; abîme sombre hors carte |

**Lave** (`InfernalLavaAt`, fonction pure de la position) : mer de lave d'environ 1,7 km de rayon autour de chaque
lieu `volcan` (la Mer de lave de N000_W001) ; fleuves de lave sinueux de 80 à 120 m dans la croix volcanique `V`,
tenus à 0,55-0,95 km des villes et des lieux (Citadelle, portails, palais restent praticables). **Limite** : le client
n'a ni couche ni matériau de lave (4 couches fixes herbe, terre, roche, neige ; aucune couleur par zone) : en jeu, la
lave est un sol de terre rouge-brun, sans lueur ni dégâts ; le basalte noir et la cendre grise ne sont visibles que
sur la carte du monde. Une couche émissive de lave (shader, 5e canal ou palette par zone) reste à faire côté client,
non faite ici. **Fait en v1.0.123** (16.49) : lave lumineuse (canal A du splat) et mortelle en 3 s (serveur).

**Monde des Royaumes inchangé** : toutes les branches sont gardées par `IsInfernalMap` (carte `enfers`). Preuve : les
34 fichiers générés de trois cellules des Royaumes (N003_W009 forêt, N021_E015 sommets enneigés, S006_E013
volcanique) sont identiques octet pour octet avant et après, et la carte du continent rendue par le même code aussi.
Test `world_gen_tests` « palette v1.0.83 » (Enfers : aucun canal herbe ou neige, masques vides, décor sans plante
verte, lave sur la carte, aucun pixel vert ; Royaumes : herbe et masque d'herbe présents, pas de lave).

**Services** : 1242 PNJ (inchangé). Aucun identifiant ajouté ni supprimé.

### 16.13 Route Frhozhol – Der Hem Shelbem par le Deathtrap Canyon (v1.0.84)

**Décision du propriétaire (11/11/2026)** : la route 000074 passe **obligatoirement** par la cellule S008_E010.
Elle franchit la chaîne de montagnes par le **Deathtrap Canyon**, gorge qui sert de passage.

Nouveau tracé : S010_E010 (Der Hem Shelbem) → S009_E010 → **S008_E010** → S007_E009 → S006_E008 → S005_E008
(Frhozhol). Il remplace le passage par le col S009_E009 → S008_E008 décidé en v1.0.76 (§16.5).

**En jeu** : rien ne change pour l'instant. Le générateur ne lit pas les tracés du lore ; il continue de calculer
son propre passage. Toutes les cellules du nouveau tracé sont déjà générées.

### 16.14 Balisage des zones dangereuses et ancrages manquants (v1.0.85)

Lot 13 du propriétaire (corrections rapides validées le 12/11/2026), d'après le relevé de densité v1.0.84 (§4 et
anomalies). **Rien n'est déplacé**, aucun identifiant n'est supprimé. Scripts reproductibles : `lore_v1085.py`
(appliqué au fichier v1.0.84) et `master_v1085.py` (POI du master des Royaumes).

**Décisions inscrites au registre** (`regle_canon_registre_decisions`, 5 entrées v1.0.85, une par type de correction,
note `[DÉCISION] (v1.0.85)` ou `[INFÉRÉ] (v1.0.85)` sur chaque fiche) :

| # | Correction | Fiches |
|---|---|---|
| 1 | Balisage des contenus nettement plus forts que leur zone (décision 1 de §16.7) | 10 cellules, `rule_niveaux_par_faction`, `regle_dragons_de_xygga` |
| 2 | Whispers Hill : poche de bas niveau des Terres du Nord | `region_terres_nord_t00` |
| 3 | Abysses de la baie : lieu sous-marin voulu, conservé | `lieu_abysses_baie` |
| 4 | Raids rattachés à une case | 7 raids |
| 5 | Quêtes ancrées à une case | 19 quêtes |

**1. Balisage.** Même mécanisme que pour les Ophidiens (v1.0.82) : note de cellule « balisée » (`[DÉCISION]
(v1.0.85) Balisage du danger…`), note sur les fiches de créature et de lieu, et, dans une cellule générée, la balise
décrite dans un POI réel. Formes retenues (`rule_niveaux_par_faction`) : repère visible sur le passage (panneau,
stèle, cairn, borne ; POI `monolithe` si la case est générée), PNJ avertisseur au hameau ou à la ville voisine (note
« avertisseur » de la ville, pas de nouveau PNJ), légendes et ossements **sans révéler l'entrée** pour les grottes des
dragons, enceinte interdite et gardée pour les créatures d'une faction.

| Case | Menace (niveaux) | Zone | Balise |
|---|---|---|---|
| N013_E017 | Premier-né de Xygga, l'hydre (66-70) | Marches 1-15 | Légende de la « bête aux têtes de toutes les couleurs » à Dhemorr, carcasses à la lisière du « marais du sud » |
| N008_W015 | Premier-né, dragon bleu (66-70) | Syzygie 10-30 | Pêcheurs de Vaerdhun : « la côte du sud » et son rayon bleu ; rochers vitrifiés, carcasses gelées |
| N006_E007 | Premier-né, dragon oriental (66-70) | Forêt elfique 10-30 | Bûcherons de Feyhin Lokcthat : « la rivière du sud » ; arbres roussis, ossements |
| N010_E012 | Premier-né, dragon noir aux ailes brunes (66-70) | Orkland 18-45, voisin du départ de Grakhul | **Cairn des Os noircis** `[GD]` (POI réel, au sud de la case, à plus de 3 km de la grotte) ; chamans de Grakhul : « la forêt du nord » |
| N001_W010 | Dragons d'or (50-65), dragon de l'Empereur (42-50), golems (35-50) | Lhynn, départ des Légions 1-10 | Forces de l'Empire, pas de la faune : dragonnières interdites et gardées (gardes rouges, hérauts) ; golems avec les mages de bataille |
| N001_W010 | Raid du Défilé de Mordrek (boss 55) | — | Faux positif du relevé (« Lhynn » cité comme but des réfugiés) : raid rattaché au Défilé de Mordrek (N016_E013, Gigantomorphes 30-56) |
| N002_W008 | Dragons d'or (50-65), golems (35-50) | Terres de l'Empereur 10-30 | Élevages impériaux palissadés et gardés, panneaux « défense d'approcher » sur le chemin Ombhral – Gredhaim |
| N008_W007 | Gargouilles (40-50), démons à tête de sanglier (30-40) | Départ de Syllaërin 1-10 | **Stèle des Flèches blanches** `[GD]` (POI réel, 3 km au sud de la Porte 5) : flèches à empennage blanc des guetteurs [HS] ; avertisseur à Faernilh |
| S003_W004 | Dragons des Chevaliers-Dragons (40-48) | Départ de Drakhenhal 1-10 | Montures de la faction : sentinelles et dragons guetteurs interdisent l'accès hors faction [BD-T2 p.29-30] |
| N016_E019, N016_E020 | Trolls (26-40) | Marches 1-15 | Panneaux « TROLLS » [BD-A3 pl.16] ; à Grhaevan et Klindor, on conseille le feu [BD-A1 p.60] |

Les 6 couples restants du relevé (faune 1-15 de N011_E008 et N012_E008 en zone 30-56) sont traités au point 2.

**2. Whispers Hill.** La case N011_E008 porte le village vivant de Whispers Hill et les Ruines de Wismerhill (décision
v1.0.56), N012_E008 la Forêt de la Rencontre (T1) ; leur faune (loup, sanglier, lapin du T00, monstre de forêt du T1)
est de niveau 1-15, alors que les cases étaient rattachées aux Terres des Gigantomorphes (30-56). La région
`region_terres_nord_t00` (« Terres du Nord — Château en Ruine ») existait déjà, décrivait ces lieux et portait les
quêtes du T00, et les repères de `regle_bestiaire_echelles` donnent déjà « Terres du Nord » 1-15. Correction minimale :
`region_id` des deux cases, de Whispers Hill et de la Forêt de la Rencontre → `region_terres_nord_t00`, **enclave de
deux cases** dans les Terres des Gigantomorphes ; faune, villes et lieux inchangés. Sorties balisées par trois
**Bornes des Géants** `[GD]` (POI réels, borne gravée d'une empreinte de géant, à moins de 500 m de la route) : nord
(N012_E008, route de Stohnvar), ouest (N011_E008, route d'Askhvir), sud (N011_E008, routes de Feyhin Lokcthat et de
Ghulvathan). Le master (boîtes `regions`) n'est pas modifié.

**3. Abysses.** `lieu_abysses_baie` (S008_W005, mer profonde) est voulu sous la mer : fiche dictée par le propriétaire
(`rule_abysses_baie_acces`, 25/10/2026), entrée cachée « jamais indiquée ». Gardé en place, avec l'accès précisé : en
plongeant, potion de respiration aquatique bue, depuis le bateau de la ligne maritime du sud, dont l'étape 4 (route
000110, Zaltheim → Ekvhitorn) passe au-dessus de S008_W005. Terre la plus proche : plages de S006_W005 / S006_W006 (deux
cases au nord) et îles d'Hishtarland (S010_W006, deux cases au sud) ; ports : Ekvhitorn (S005_W004) et Brokhendt
(S008_W002), à trois cases.

**4. Raids.** Rattachés (note `[INFÉRÉ] (v1.0.85)`, `location_ville_id` quand le lieu est une ville, sinon id du raid
cité dans la fiche du lieu ou de la cellule) :

| Raid | Case | Appui |
|---|---|---|
| `raid_bataille_dis_t4` | N005_W009 (Dys) | marché de Dis [BD-T4 p.24-31] |
| `raid_t00_armee_ghorghor` | N011_E008 (Whispers Hill) | village en contrebas du château [BD-T00 p.32] |
| `raid_mordrek_t14` | N016_E013 (`lieu_defile_mordrek`) | nom du raid ; boss `creature_gigantomorphe` |
| `raid_dzoraks_marais_maudits_t11` | N010_W004 (marais de Thenhart) | case du marais au pied des Ruines de Thenhart [BD-T11] ; l'Arbre aux Ossements n'a pas de lieu |
| `raid_abysses_temple_englouti`, `raid_abysses_antre` | S008_W005 (`lieu_abysses_baie`) | description du raid |
| `raid_coeur_du_volcan` | S008_E014 (`lieu_volcan_cratere`) | `rule_volcan_acces` |

Restent sans case (note sur la fiche) : `raid_grande_bataille_plaine_t10` (Grande Plaine sans case),
`raid_t12_01_porte_des_enfers` (Porte du T12 « au cœur de l'Empire », distincte des 5 Portes),
`raid_marches_est_t14` (Marche de l'Est, 56 cases, lieu du duel non situé), `raid_orques_greldinard_t14` (aucun lieu).

**5. Quêtes.** 19 ancrées sans ambiguïté par le lieu ou la ville cités (id ajouté à `source_lore`, note
`[INFÉRÉ] (v1.0.85)`) : `quest_mort_du_pere` (Dys) ; `quest_plan_parsifal` (Syzygie) ;
`quest_village_fantome_feidreiva_t3` (Village Fantôme) ; `quest_automne_chateau_garundel_t3`,
`quest_visite_haazheel_chateau_t4` (fief de Garundel) ; `quest_t01_gd_tenir_les_rangs`, `quest_t01_gd_assaut_sacre`,
`quest_t01_gd_observer_le_signe` (Kendrhir) ; 9 quêtes du T00 au château (Ruines de Wismerhill) et 2 au village
(Whispers Hill). Quêtes ancrées : **87 → 106** sur 158.

Restent sans case (52) : région seule — 6 de l'Empire du Jade (extension hors carte), `quest_campagne_6mois_t4`
(campagne contre plusieurs vassaux), 4 du T00 (`butin_maigre`, `apprendre_chasse`, `joute_errante`,
`echo_invocation` : forêt ou fermes de la vallée, sans lieu précis), 4 des Marches (`defendre_cite_marches`, cité non
nommée ; `eclaireur_marches`, `voie_psychique`, `deux_lames`) ; sans lieu identifiable — 37 quêtes (lieu non nommé,
mobile ou multiple : Juggernaut, pyramide volante, Grande Plaine, Porte du T12, château loué par Haazheel, taverne,
forteresse naine abandonnée, palais non désigné, T12-T14 sans lieu dans leur fiche, etc.).

**Ce qui est réel en jeu** : les 5 POI de balise (`poi_balise_*`, `monolithe` : bannière de nom à l'approche,
aplanissement) dans des cellules générées. **Lore seulement** : avertisseurs des villes, panneaux, enceintes gardées,
légendes ; balises des cases non générées (N013_E017, N008_W015, N006_E007, N016_E019, N016_E020) ; changement de
région de Whispers Hill (le générateur ne lit pas les régions du lore) ; rattachements de raids et de quêtes. Aucun
système de niveau de zone ni de couleur de nom de zone côté jeu.

Test `world_gen_tests` « lieux v1.0.85 » (5 balises au sec dans des cellules générées ; cairn à plus de 3 km de la
grotte ; stèle à plus de 2 km de la Porte 5 ; bornes dans la poche, à moins de 500 m d'une route ; grotte toujours à
plus de 1,5 km des routes). **Services** : 1242 PNJ (inchangé). Aucun identifiant supprimé (5 lieux et 5 POI ajoutés).

**Points incertains** : noms `[GD]` des balises ; la Stèle compte-t-elle dans les POI de la région de Syllaërin
(ici non) ; la poche 1-15 de Whispers Hill n'est accessible que par des cases 30-56 ; case exacte de l'Arbre aux
Ossements.

### 16.15 Lieux et quêtes de Moork, Tsaroth et du Désert de l'Oracle (v1.0.86)

Lot 14 du propriétaire (priorité 2 validée le 12/11/2026), d'après le relevé de densité v1.0.84 (trous 1 à 4, 10,
17, 22, 25). Cible : les cases **jouables** (générées : `generated_cells` du master **et** corridors des départs,
`AddStartCorridors`) **vides** (ni ville, ni lieu, ni quête) de trois régions. Les cases de la Baronnie de Moork et
du Désert de l'Oracle viennent des corridors, celles des Terres désolées de la liste du master. Chaque case reçoit un
lieu `[GD]` avec un POI réel dans `pois` du master ; aucune nouvelle ville ni nouveau hameau, aucun identifiant
supprimé, aucune ville renommée. Scripts reproductibles : `data_v1086.py`, `lore_v1086.py` (appliqué au fichier
v1.0.85), `quests_v1086.py`, `master_v1086.py`.

**Règles respectées** : Tsaroth (`ville_tsaroth`, S009_E011) reste **sans service** et sans POI, aucun donneur de
quête n'y est placé, le camp de la Légion (départ des démons, retiré du monde principal) n'est pas recréé ; Moork
reste intacte (avant le T11) ; l'Oracle (extérieur, lieu du T2, §9) ne change pas : les lieux sont autour. Balisage
selon le mécanisme v1.0.85 (repère visible POI `monolithe`, avertisseurs aux villes voisines, légende sans révéler
l'entrée des grottes de dragon).

**Fiches de région ajoutées** (identifiants des boîtes `regions` du master, aucune case ne change de région) :
`terres_desolees` (« Terres désolées de Tsaroth ») et `desert_central` (« Désert de l'Oracle »). Repères de niveau
`[GD]` proposés, **à valider** (niveau relatif à la faction, `rule_niveaux_par_faction`) : Tsaroth 20-40 en surface
(nécropole 40-56 et cases volcaniques 55-70 balisées) ; Oracle 10-25 (comme la Via Magna) ; Moork inchangée (18-45),
avec un gradient : plaines de l'ouest 18-26, piste du sel 20-30, route de Ghrunke Dash 26-36, monts 32-55 balisés.

**Baronnie de Moork** (11 cases ; les 13 quêtes existantes étaient toutes à Moork : 5 quêtes ajoutées hors de la ville)

| Case | Lieu `[GD]` (lieu, POI, genre) | Niveaux |
|---|---|---|
| N002_E011 | **Tour de guet de la route de Shezhold** (`lieu_tour_guet_route_shadehold`, `poi_tour_guet_route_shadehold`, `camp`) | 18-24 |
| N000_E011 | **Ferme fortifiée pillée** (`lieu_ferme_fortifiee_pillee`, `poi_ferme_fortifiee_pillee`, `ruine`) | 18-22 |
| S001_E011 | **Camp des clans insoumis** (`lieu_camp_clans_insoumis`, `poi_camp_clans_insoumis`, `camp`) | 20-24 |
| S003_E011 | **Tertre des Chefs de clan** (`lieu_tertre_chefs_de_clan`, `poi_tertre_chefs_de_clan`, `sanctuaire`) | 20-26 |
| S002_E012 | **Puits de la Piste du sel** (`lieu_puits_piste_du_sel`, `poi_puits_piste_du_sel`, `camp`) | 22-28 |
| S002_E013 | **Salines de la baronnie** (`lieu_salines_baronnie`, `poi_salines_baronnie`, `camp`) | 22-30 |
| S002_E014 | **Fosses aux vers** (`lieu_fosses_aux_vers`, `poi_fosses_aux_vers`, `gouffre`) | 20-28 |
| S003_E015 | **Enclos des bêtes de guerre** (`lieu_enclos_betes_de_guerre`, `poi_enclos_betes_de_guerre`, `elevage`) | 28-36 |
| S003_E016 | **Fortin impérial en ruine** (`lieu_fortin_imperial_ruine`, `poi_fortin_imperial_ruine`, `ruine`) | 28-34 |
| S004_E016 | **Relais des convois de Ghrunke Dash** (`lieu_relais_convois_ghrunke_dash`, `poi_relais_convois_ghrunke_dash`, `camp`) | 26-32 |
| S005_E016 | **Borne des Monts de Moork** (`lieu_borne_monts_de_moork`, `poi_borne_monts_de_moork`, `monolithe`) | balise (32-55 au-delà) |

- `quest_moork_gd_clans_insoumis` « Les Clans insoumis » (niveau 18+) : town_0127 → lieu_tour_guet_route_shadehold → lieu_ferme_fortifiee_pillee → lieu_camp_clans_insoumis → lieu_tertre_chefs_de_clan → hamlet_0196
- `quest_moork_gd_piste_du_sel` « La Piste du sel » (niveau 22+) : ville_moork → lieu_salines_baronnie → lieu_puits_piste_du_sel → hamlet_0196
- `quest_moork_gd_fosses_aux_vers` « Les Fosses aux vers » (niveau 20+) : ville_moork → lieu_fosses_aux_vers
- `quest_moork_gd_fortin_des_pilleurs` « Le Fortin des pilleurs » (niveau 28+) : lieu_enclos_betes_de_guerre → lieu_fortin_imperial_ruine
- `quest_moork_gd_acier_de_ghrunke_dash` « L'Acier de Ghrunke Dash » (niveau 26+) : ville_moork → lieu_relais_convois_ghrunke_dash → lieu_borne_monts_de_moork → lieu_enclos_betes_de_guerre

**Terres désolées de Tsaroth** (15 cases ; corridor vide de l'ancien départ démon)

| Case | Lieu `[GD]` (lieu, POI, genre) | Niveaux |
|---|---|---|
| S006_E008 | **Tour de guet effondrée** (`lieu_tour_guet_effondree`, `poi_tour_guet_effondree`, `ruine`) | 20-24 |
| S006_E009 | **Puits de la Lisière** (`lieu_puits_de_la_lisiere`, `poi_puits_de_la_lisiere`, `camp`) | 20-26 |
| S007_E008 | **Ferme fortifiée abandonnée** (`lieu_ferme_fortifiee_abandonnee`, `poi_ferme_fortifiee_abandonnee`, `ruine`) | 22-26 |
| S007_E009 | **Bivouac des déserteurs** (`lieu_bivouac_des_deserteurs`, `poi_bivouac_des_deserteurs`, `camp`) | 24-30 |
| S008_E008 | **Relais de la Piste des Morts** (`lieu_relais_piste_des_morts`, `poi_relais_piste_des_morts`, `ruine`) | 24-30 |
| S008_E009 | **Mine de soufre abandonnée** (`lieu_mine_de_soufre_abandonnee`, `poi_mine_de_soufre_abandonnee`, `salle`) | 26-32 |
| S008_E011 | **Grotte aux chauves-souris** (`lieu_grotte_aux_chauves_souris`, `poi_grotte_aux_chauves_souris`, `salle`) | 30-38 |
| S009_E009 | **Statues brisées de la Voie antique** (`lieu_statues_voie_antique`, `poi_statues_voie_antique`, `ruine`) | 28-34 |
| S009_E010 | **Stèle des Deux Fois Nés** (`lieu_stele_des_deux_fois_nes`, `poi_stele_des_deux_fois_nes`, `monolithe`) | balise (40-56 au-delà) |
| S009_E012 | **Plaine des Cendres** (`lieu_plaine_des_cendres`, `poi_plaine_des_cendres`, `champ_bataille`) | 30-38 |
| S010_E011 | **Lande des Pierres dressées** (`lieu_lande_pierres_dressees`, `poi_lande_pierres_dressees`, `monolithe`) | 30-38 |
| S010_E012 | **Ravin de l'Ichor** (`lieu_ravin_de_l_ichor`, `poi_ravin_de_l_ichor`, `faille`) | 32-40 |
| S006_E015 | **Galerie naine abandonnée** (`lieu_galerie_naine_abandonnee`, `poi_galerie_naine_abandonnee`, `salle`) | 18-25 |
| S007_E015 | **Forge engloutie** (`lieu_forge_engloutie`, `poi_forge_engloutie`, `ruine`) | 55-62 |
| S008_E015 | **Cairn des Coulées** (`lieu_cairn_des_coulees`, `poi_cairn_des_coulees`, `monolithe`) | balise (55-70 au-delà) |

- `quest_tsaroth_gd_fuyards` « Les Fuyards de Tsaroth » (niveau 22+) : hamlet_0193 → lieu_tour_guet_effondree → lieu_bivouac_des_deserteurs → lieu_ferme_fortifiee_abandonnee
- `quest_tsaroth_gd_soufre` « Le Soufre de Tsaroth » (niveau 26+) : ville_moork → lieu_puits_de_la_lisiere → lieu_mine_de_soufre_abandonnee → lieu_grotte_aux_chauves_souris
- `quest_tsaroth_gd_voie_antique` « La Voie antique » (niveau 28+) : lieu_relais_piste_des_morts → lieu_deathtrap_canyon → lieu_statues_voie_antique → lieu_stele_des_deux_fois_nes
- `quest_tsaroth_gd_cendres` « Les Cendres de Tsaroth » (niveau 30+) : lieu_stele_des_deux_fois_nes → lieu_plaine_des_cendres → lieu_lande_pierres_dressees → lieu_ravin_de_l_ichor → hamlet_0193
- `quest_tsaroth_gd_galerie_des_coulees` « La Galerie des coulées » (niveau 18+) : ville_ghrunke_dash → lieu_galerie_naine_abandonnee → lieu_cairn_des_coulees

**Désert de l'Oracle** (10 cases ; 12 quêtes concentrées sur l'Oracle)

| Case | Lieu `[GD]` (lieu, POI, genre) | Niveaux |
|---|---|---|
| N000_E001 | **Campement des pèlerins** (`lieu_campement_des_pelerins`, `poi_campement_des_pelerins`, `camp`) | 10-14 |
| N000_E002 | **Cairn des Caravaniers** (`lieu_cairn_des_caravaniers`, `poi_cairn_des_caravaniers`, `monolithe`) | balise (66-70 au-delà) |
| N000_W001 | **Menhirs de la plaine de l'Oracle** (`lieu_menhirs_plaine_oracle`, `poi_menhirs_plaine_oracle`, `monolithe`) | 12-18 |
| N001_W001 | **Échoppes des faux devins** (`lieu_echoppes_faux_devins`, `poi_echoppes_faux_devins`, `camp`) | 10-16 |
| N001_W002 | **Oasis des Palmes noires** (`lieu_oasis_palmes_noires`, `poi_oasis_palmes_noires`, `etang`) | 12-18 |
| N002_W002 | **Relais des caravanes** (`lieu_relais_des_caravanes`, `poi_relais_des_caravanes`, `camp`) | 12-18 |
| N002_W003 | **Repaire des pillards du désert** (`lieu_repaire_pillards_desert`, `poi_repaire_pillards_desert`, `camp`) | 14-20 |
| N003_W004 | **Tour effondrée des mages** (`lieu_tour_effondree_des_mages`, `poi_tour_effondree_des_mages`, `ruine`) | 16-22 |
| S001_E002 | **Puits des Pèlerins** (`lieu_puits_des_pelerins`, `poi_puits_des_pelerins`, `sanctuaire`) | 10-14 |
| S001_E003 | **Tour de guet de Garundel** (`lieu_tour_guet_garundel`, `poi_tour_guet_garundel`, `ruine`) | 14-20 |

- `quest_oracle_gd_faux_devins` « Les Faux Devins » (niveau 10+) : ville_oracle_camp → lieu_echoppes_faux_devins → lieu_repaire_pillards_desert
- `quest_oracle_gd_caravane` « La Caravane de la Via Magna » (niveau 12+) : lieu_relais_des_caravanes → lieu_oasis_palmes_noires → lieu_campement_des_pelerins
- `quest_oracle_gd_menhirs` « Les Menhirs de la plaine » (niveau 14+) : sauken_glude_of_magistrya → lieu_tour_effondree_des_mages → lieu_menhirs_plaine_oracle
- `quest_oracle_gd_puits_des_pelerins` « Le Puits des Pèlerins » (niveau 10+) : ville_garundel_fief → lieu_puits_des_pelerins → lieu_tour_guet_garundel → lieu_cairn_des_caravaniers

**Sources des lieux.** Inventés `[GD]` sauf : « océan de tentes » de l'Oracle `[BD-T3]` (Campement des pèlerins) ;
échoppes de faux voyants à cinq pièces d'argent `[BD-T2 p.47]` ; tumulus de l'Oracle et ses menhirs sur la carte du
T3 `[BD-T3 pl.13]` ; plaine de Tsaroth « embrasement endigué par des flots d'ichor et de sang » `[BD-T5]` (Plaine des
Cendres, Ravin de l'Ichor) ; morts levés par la Lune Noire devant des pierres dressées `[BD-T5 p.30, page rognée,
lecture incertaine]` (Lande des Pierres dressées) ; soufre de Tsaroth, sel et Vers de Moork (économie v1.0.58,
`[BD-T6]` pour les vers) ; Greldinard maître des clans orques `[HS]` (clans insoumis : `[GD]`) ; Moork cité impériale
conquise (Q15 : Fortin impérial). Les placements sont `[INFÉRÉ]` (aucune case dans la BD).

**Balisage** (`[DÉCISION] (v1.0.86)` sur les cellules, avertisseurs sur les villes, notes sur les créatures) :

| Case | Menace | Balise | Avertisseurs |
|---|---|---|---|
| S005_E016 | géants bruns (32-44), dragon noir (45-55), au nord du départ de Durnhalde (1-10) | Borne des Monts de Moork (< 500 m de la route de Ghrunke Dash) | Durnhalde, Ghrunke Dash |
| S009_E010 | nécropole de Der Hem Shelbem (spectres, shedu, rois-momies, Prince Hors-Vivant ; 40-56) | Stèle des Deux Fois Nés (< 500 m de la route de Frhozhol) | Frhozhol, Saelvik |
| S007_E015, S008_E015 | coulées et volcan (55-70), à l'ouest de Ghrunke Dash et du Relais des convois de minerai | Cairn des Coulées (S008_E015) ; panneaux runiques (lore) en S007_E015 | Ghrunke Dash, Durnhalde |
| N002_E004 | premier-né de Xygga, dragon doré enflammé (66-70), case non générée | Cairn des Caravaniers (N000_E002, à plus de 15 km de la grotte, qu'il ne désigne pas) | Camp de l'Oracle |

**Faune** : aucune créature créée ; espèces existantes rattachées aux nouveaux lieux (`zones_chasse` et
`creature_ids`) : Vers de Moork (Fosses aux vers), bête de guerre de la Lune Noire (Enclos), deux fois nés (Plaine
des Cendres, Lande, Ravin), chauve-souris géante (Grotte), géant de feu (Forge engloutie), grandes mouches de
l'Oracle (Puits des Pèlerins), serpent (Oasis). Les adversaires humains (pillards, déserteurs, clans insoumis) sont
des PNJ hostiles génériques, sans fiche.

**Registre** (`regle_canon_registre_decisions`) : 3 entrées v1.0.86, une par région (`regions` :
`baronnie_de_moorks`, `terres_desolees`, `desert_central`).

**Ce qui est réel en jeu** : les 36 POI (bannière de nom à l'approche, aplanissement) dans des cellules générées.
**Lore seulement** : quêtes (aucun système de quête de monde ne lit ces fiches), PNJ donneurs et adversaires,
avertisseurs, panneaux de S007_E015, intérieurs (mine, grotte, fosses), eau de l'oasis (`etang` sans plan d'eau),
repères de niveau des régions (aucun niveau de zone côté jeu).

**Contrôles** : test `world_gen_tests` « lieux v1.0.86 » (36 lieux au sec, seuls sur leur case jouable, dans la boîte
de leur région, sauf S004_E016 et S005_E016, Baronnie de Moork par le lore mais hors de la boîte du master ; 4 balises `monolithe` ; Borne et Stèle à moins de 500 m d'une route ; Cairn des Coulées en case
volcanique ; Cairn des Caravaniers à plus de 15 km de la grotte, grotte toujours à plus de 1,5 km des routes ; Tsaroth
sans POI ni ville). Cellules générées : 256 (inchangé, corridors identiques). **Services** : 1242 PNJ (inchangé). Lieu renommé avant livraison : « Relais des convois d'acier »
→ « Relais des convois de Ghrunke Dash » (le mot « acier » entrait dans les noms interdits et invalidait des PNJ nains).

**Points incertains** : tous les noms `[GD]` ; repères de niveau de Tsaroth et de l'Oracle ; lecture des pierres
dressées du T5 p.30 ; quêtes ouvertes à toutes les factions alors que la baronnie est tenue par la Lune Noire
(contre-quêtes à définir) ; le Krak de Jhenner, la citadelle impériale et la Passe de Heniak `[BD-T5]` restent sans
case (non placés ici).

### 16.16 Lieux et quêtes des Gigantomorphes, de la Via Magna et de la Marche de l'Est (v1.0.87)

Lot 15 du propriétaire (12/11/2026), même méthode que le lot 14 (§16.15). Cible : les cases **jouables**
(`generated_cells` du master **et** corridors des départs, `AddStartCorridors`) **vides** (ni ville, ni lieu, ni
quête) de trois régions. Chaque case reçoit un lieu `[GD]` avec un POI réel dans `pois` du master ; aucune nouvelle
ville ni nouveau hameau, aucun identifiant supprimé, aucune ville renommée. Scripts reproductibles : `data_v1087.py`,
`lore_v1087.py` (appliqué au fichier v1.0.86), `quests_v1087.py`, `master_v1087.py`.

**Périmètre réel.** Terres des Gigantomorphes : 6 cases jouables vides, toutes autour de l'enclave de Whispers Hill
(N011_E008 et N012_E008, Terres du Nord 1-15, §16.14), qui n'est pas touchée. Via Magna : 5 cases. **Marche de
l'Est : aucune** — sa seule case générée, N007_E013 (région de départ de Grakhul), porte déjà les Ruines du fortin des
Marches ; aucun lieu n'y est ajouté, seulement 3 quêtes (lore seulement). Ouvrir des cases de la Marche au jeu
(`generated_cells`, ou corridor le long de la Via Magna par Horkher) reste à décider (décidé en v1.0.88 : §16.17).

**Repères de niveau `[GD]` proposés, à valider** (niveau relatif à la faction, `rule_niveaux_par_faction`) :
Gigantomorphes, lisière sud autour de Whispers Hill 28-36 (chaîne de Mordrek et centre 35-50, extrême nord 45-56) ;
Via Magna 10-30 détaillée (désert au nord de Sauken Glude 14-20, abords de Garundel 16-22, Harrodh – Shezhold
18-26) ; Marche de l'Est hors baronnie 15-28. Aucun contenu ajouté ne dépasse sa zone : pas de nouvelle balise ; les
Bornes des Géants (v1.0.85) restent les sorties balisées de l'enclave (1-15 → 28-36).

**Terres des Gigantomorphes** (6 cases ; les géants eux-mêmes restent au nord, d'où l'Empire les a repoussés `[HS]` :
la lisière n'en garde que les traces)

| Case | Lieu `[GD]` (lieu, POI, genre) | Niveaux |
|---|---|---|
| N010_E007 | **Coupe des bûcherons** (`lieu_coupe_des_bucherons`, `poi_coupe_des_bucherons`, `camp`) | 28-32 |
| N010_E008 | **Poste avancé abandonné** (`lieu_poste_avance_abandonne`, `poi_poste_avance_abandonne`, `ruine`) | 30-34 |
| N011_E007 | **Carrière des géants** (`lieu_carriere_des_geants`, `poi_carriere_des_geants`, `camp`) | 28-32 |
| N011_E009 | **Cercle de pierres des géants** (`lieu_cercle_pierres_des_geants`, `poi_cercle_pierres_des_geants`, `sanctuaire`) | 32-36 |
| N012_E007 | **Camp des trappeurs** (`lieu_camp_des_trappeurs`, `poi_camp_des_trappeurs`, `camp`) | 28-32 |
| N012_E009 | **Tanière des trolls** (`lieu_taniere_des_trolls`, `poi_taniere_des_trolls`, `salle`) | 32-36 |

- `quest_gigantomorphes_gd_bois_de_la_reconstruction` « Le Bois de la reconstruction » (niveau 28+) : town_0123 → lieu_coupe_des_bucherons → lieu_poste_avance_abandonne
- `quest_gigantomorphes_gd_pierre_des_geants` « La Pierre des géants » (niveau 30+) : town_0123 → lieu_carriere_des_geants → lieu_cercle_pierres_des_geants
- `quest_gigantomorphes_gd_taniere_des_trolls` « La Tanière des trolls » (niveau 32+) : town_0139 → lieu_camp_des_trappeurs → lieu_taniere_des_trolls
- `quest_gigantomorphes_gd_au_dela_des_bornes` « Au-delà des Bornes » (niveau 28+) : ville_whispers_hill → lieu_balise_borne_geants_nord → lieu_camp_des_trappeurs → lieu_carriere_des_geants

**Via Magna** (5 cases ; postes impériaux tous les 30 km, insécurité des voyageurs, légions en marche `[HS]`)

| Case | Lieu `[GD]` (lieu, POI, genre) | Niveaux |
|---|---|---|
| N004_E010 | **Poste de relais impérial** (`lieu_poste_relais_imperial`, `poi_poste_relais_imperial`, `camp`) | 18-24 |
| N004_W003 | **Camp des détrousseurs** (`lieu_camp_des_detrousseurs`, `poi_camp_des_detrousseurs`, `camp`) | 14-20 |
| N004_W004 | **Caravane ensablée** (`lieu_caravane_ensablee`, `poi_caravane_ensablee`, `ruine`) | 14-18 |
| S002_E003 | **Bivouac de la légion** (`lieu_bivouac_de_la_legion`, `poi_bivouac_de_la_legion`, `camp`) | 16-22 |
| S002_E004 | **Sanctuaire profané** (`lieu_sanctuaire_profane`, `poi_sanctuaire_profane`, `sanctuaire`) | 16-22 |

- `quest_via_magna_gd_courrier_imperial` « Le Courrier impérial » (niveau 18+) : horker → lieu_poste_relais_imperial → town_0136
- `quest_via_magna_gd_detrousseurs` « Les Détrousseurs de la piste » (niveau 14+) : sauken_glude_of_magistrya → lieu_camp_des_detrousseurs → lieu_caravane_ensablee
- `quest_via_magna_gd_legion_en_marche` « La Légion en marche » (niveau 16+) : ville_garundel_fief → lieu_bivouac_de_la_legion → lieu_sanctuaire_profane

**Marche de l'Est** (aucune case jouable vide ; quêtes en lore seulement, villes non générées)

- `quest_marche_est_gd_grain_de_la_marche` « Le Grain de la Marche » (niveau 18+) : hamlet_0201 → ville_moork
- `quest_marche_est_gd_laine_d_horkher` « La Laine d'Horkher » (niveau 18+) : city_horkher → lieu_poste_relais_imperial → horker
- `quest_marche_est_gd_registre_du_fortin` « Le Registre du fortin » (niveau 15+) : city_horkher → lieu_ruines_fortin_des_marches

**Sources des lieux.** Inventés `[GD]` sauf : géants repoussés vers le nord par l'expansion impériale `[HS]` (poste
avancé, carrière, cercle de pierres) ; bois et pierre pour la reconstruction de Kendrhir, peaux et gibier de
Stohnvar (économie v1.0.58) ; trolls et feu `[BD-A1 p.60]` ; postes impériaux, insécurité et légions de la Via
Magna `[HS]` ; grain vers Moork et laine de la Marche (économie v1.0.58). Placements `[INFÉRÉ]` (aucune case dans la
BD). Aucun nom propre inventé. Les noms ont été vérifiés contre les noms des PNJ de service (aucun mot repris).

**Règles respectées** : l'enclave de Whispers Hill garde ses 5 POI ; l'entrée ophidienne du Puits des Lianes
(N010_E010) n'est ni citée ni désignée (Cercle de pierres des géants placé au nord de N011_E009, à plus de 10 km) ;
aucune grotte de dragon dans les cases traitées ni à côté.

**Faune** : aucune créature créée ; espèces existantes rattachées (`zones_chasse`, `creature_ids`) : ogre (Coupe des
bûcherons, Cercle de pierres), troll (Tanière), loup (Camp des trappeurs), dragonnet-léopard (Poste de relais),
serpent (Caravane ensablée), renard infernal et mante géante (Sanctuaire profané). Détrousseurs et pillards : PNJ
hostiles génériques, sans fiche.

**Registre** (`regle_canon_registre_decisions`) : 3 entrées v1.0.87, une par région (`regions` :
`terres_des_gigantomorphes`, `via_magna`, `region_marche_est`).

**Ce qui est réel en jeu** : les 11 POI (bannière de nom à l'approche, aplanissement) dans des cellules générées.
**Lore seulement** : quêtes (aucun système de quête de monde ne lit ces fiches), PNJ donneurs et adversaires,
intérieurs (tanière), repères de niveau (aucun niveau de zone côté jeu), toute la Marche de l'Est (ouverte en v1.0.88, §16.17).

**Contrôles** : test `world_gen_tests` « lieux v1.0.87 » (11 lieux au sec, seuls sur leur case jouable, sans autre POI
ni ville ; boîte de région vérifiée pour N004_W003 et N004_W004, les autres cases étant rattachées par le lore hors
des boîtes du master ; enclave de Whispers Hill inchangée ; Cercle de pierres à plus de 10 km du Puits des Lianes).
Cellules générées : 256 (inchangé). **Services** : 1242 PNJ (inchangé).

**Points incertains** : tous les noms `[GD]` ; repères de niveau proposés ; quêtes ouvertes à toutes les factions ;
la Marche de l'Est reste hors du monde jouable (ouverte en v1.0.88, §16.17) ; la quête « Au-delà des Bornes » (28+) part de l'enclave 1-15.

### 16.17 Ouverture de la Marche de l'Est (v1.0.88)

Lot 16, décision du propriétaire (12/11/2026) : la Marche de l'Est est ouverte au jeu. Jusqu'ici, seule N007_E013
(Ruines du fortin des Marches, région de départ de Grakhul) était générée. Scripts reproductibles (hors dépôt) :
`select_v1088.py` (sélection des cases), `data_v1088.py`, `quests_v1088.py`, `lore_v1088.py` (appliqué au fichier
v1.0.87), `master_v1088.py`.

**Choix des cases.** L'emprise lore de `region_marche_est` compte 56 cases de terre (E013 à E020 de N002 à N007,
plus les confins E019-E020 de S003 à N001 ; la boîte `marche_de_lest` du master couvre E013-E020 × N004-N007) :
plus de 40, donc la région n'est pas ouverte en entier. Sont générées :

- les cases des **5 villes** : Horkher (`city_horkher`, N006_E014), Nykhfeld (`hamlet_0201`, N002_E015), Vlakmorh
  (`town_0131`, N004_E018), Ebhrazul (`town_0115`, N005_E020), Dhazkmer (`town_0126`, N001_E020) ;
- les cases des **routes** qui les relient entre elles et au monde déjà jouable : tracés du générateur (Horkher –
  Thokrul et Horkher – Gharzuk par N006_E013 et le fortin, Moork – Nykhfeld, Nykhfeld – Vlakmorh, Vlakmorh –
  Ebhrazul, Vlakmorh – Dhazkmer) **et** routes du lore (000120 Via Magna de Shezhold à Moork par Horkher et
  Nykhfeld, 000056 Horkher – Mhozrak, 000067 Moork – Nykhfeld, 000097 Nakhtvar – Nykhfeld, 000100, 000101,
  000102) ;
- une **case de marge** autour de chaque ville (dans la région) ;
- les **trous intérieurs** (case de la région bordée sur au moins 3 côtés par des cases jouables) : N003_E013,
  N004_E013, N004_E015, N004_E016, N005_E016, N003_E020.

Total : **45 cases** (39 dans la région, 6 voisines : N006_E013 Orkland, N004_E012 sans région au lore, N001_E012,
N001_E015, N000_E015, S001_E015 baronnie de Moork). Toutes touchent des cases jouables ; la zone est reliée à pied à
Grakhul, Shezhold, Nakhtvar, Mhozrak, Thokrul, Gharzuk et Moork. Le Fortin des Marches (N007_E013) est relié à
Horkher par N006_E013. `generated_cells` : 5 nouvelles dernières lignes (commentaire du master mis à jour).
Cellules générées : **256 → 301** (sonde : liste master + corridors, avant / après ; aucune perdue, corridors
inchangés).

Restent fermées : la forêt du nord (N007_E016 à N007_E020, N006_E016 à N006_E018), N002_E017 et N002_E018 (encoche
au nord de la baronnie) et les confins désertiques S001-S003 × E019-E020.

Cases générées : N007_E015, N006_E013, N006_E014, N006_E015, N006_E019, N006_E020, N005_E013, N005_E014, N005_E015, N005_E016, N005_E017, N005_E018, N005_E019, N005_E020, N004_E012, N004_E013, N004_E014, N004_E015, N004_E016, N004_E017, N004_E018, N004_E019, N004_E020, N003_E013, N003_E014, N003_E015, N003_E016, N003_E017, N003_E018, N003_E019, N003_E020, N002_E013, N002_E014, N002_E015, N002_E016, N002_E019, N002_E020, N001_E012, N001_E015, N001_E019, N001_E020, N000_E015, N000_E019, N000_E020, S001_E015.

**Lieux** : chaque nouvelle case vide (40 ; les 5 cases de villes ne reçoivent rien) reçoit un lieu `[GD]` avec POI
réel dans `pois` du master ; aucune nouvelle ville ni hameau, aucun identifiant supprimé, aucune ville renommée.
Repère 15-28 du lot 15 détaillé (**à valider**) : abords d'Horkher et de la Via Magna 15-22, Nykhfeld et la route
de Moork 20-26, forêt de Vlakmorh et confins d'Ebhrazul et de Dhazkmer 22-28. Aucun lieu ne dépasse 28 : pas de
nouvelle balise.

| Case | Lieu `[GD]` (lieu, POI, genre) | Niveaux |
|---|---|---|
| N004_E012 | **Barrage de péage de la Lune Noire** (`lieu_barrage_de_peage_lune_noire`, `poi_barrage_de_peage_lune_noire`, `camp`) | 16-20 |
| N005_E013 | **Relais incendié de la Via Magna** (`lieu_relais_incendie_via_magna`, `poi_relais_incendie_via_magna`, `ruine`) | 15-18 |
| N006_E013 | **Camp de troc des orcs** (`lieu_camp_de_troc_des_orcs`, `poi_camp_de_troc_des_orcs`, `camp`) | 15-18 |
| N007_E015 | **Cabanes des charbonniers** (`lieu_cabanes_des_charbonniers`, `poi_cabanes_des_charbonniers`, `camp`) | 16-20 |
| N006_E015 | **Bergerie fortifiée** (`lieu_bergerie_fortifiee`, `poi_bergerie_fortifiee`, `elevage`) | 15-18 |
| N005_E014 | **Moulin à vent pillé** (`lieu_moulin_a_vent_pille`, `poi_moulin_a_vent_pille`, `ruine`) | 16-20 |
| N005_E015 | **Repaire des braconniers** (`lieu_repaire_des_braconniers`, `poi_repaire_des_braconniers`, `camp`) | 17-21 |
| N004_E013 | **Champ de bataille de la conquête** (`lieu_champ_de_bataille_de_la_conquete`, `poi_champ_de_bataille_de_la_conquete`, `champ_bataille`) | 18-22 |
| N003_E013 | **Tertre des légionnaires** (`lieu_tertre_des_legionnaires`, `poi_tertre_des_legionnaires`, `sanctuaire`) | 18-22 |
| N004_E014 | **Grenier à blé réquisitionné** (`lieu_grenier_a_ble_requisitionne`, `poi_grenier_a_ble_requisitionne`, `camp`) | 18-22 |
| N003_E014 | **Poste de garde de la Lune Noire** (`lieu_poste_de_garde_lune_noire`, `poi_poste_de_garde_lune_noire`, `camp`) | 20-24 |
| N004_E015 | **Chapelle impériale désaffectée** (`lieu_chapelle_imperiale_desaffectee`, `poi_chapelle_imperiale_desaffectee`, `sanctuaire`) | 18-22 |
| N003_E015 | **Grange incendiée** (`lieu_grange_incendiee`, `poi_grange_incendiee`, `ruine`) | 20-24 |
| N002_E013 | **Bivouac des colporteurs** (`lieu_bivouac_des_colporteurs`, `poi_bivouac_des_colporteurs`, `camp`) | 20-24 |
| N002_E014 | **Enclos à bétail** (`lieu_enclos_a_betail`, `poi_enclos_a_betail`, `elevage`) | 20-24 |
| N001_E012 | **Campement des pêcheurs** (`lieu_campement_des_pecheurs`, `poi_campement_des_pecheurs`, `camp`) | 20-24 |
| N001_E015 | **Relais de la route de Moork** (`lieu_relais_de_la_route_de_moork`, `poi_relais_de_la_route_de_moork`, `camp`) | 22-26 |
| N000_E015 | **Tour à signaux de la baronnie** (`lieu_tour_a_signaux_de_la_baronnie`, `poi_tour_a_signaux_de_la_baronnie`, `ruine`) | 22-26 |
| S001_E015 | **Cimetière des captifs** (`lieu_cimetiere_des_captifs`, `poi_cimetiere_des_captifs`, `sanctuaire`) | 22-26 |
| N002_E016 | **Croix de carrefour profanée** (`lieu_croix_de_carrefour_profanee`, `poi_croix_de_carrefour_profanee`, `sanctuaire`) | 22-26 |
| N003_E016 | **Haras de la Lune Noire** (`lieu_haras_de_la_lune_noire`, `poi_haras_de_la_lune_noire`, `elevage`) | 22-26 |
| N003_E017 | **Camp des réfugiés** (`lieu_camp_des_refugies`, `poi_camp_des_refugies`, `camp`) | 22-26 |
| N003_E018 | **Tumulus de la plaine** (`lieu_tumulus_de_la_plaine`, `poi_tumulus_de_la_plaine`, `sanctuaire`) | 24-28 |
| N004_E016 | **Scierie abandonnée** (`lieu_scierie_abandonnee`, `poi_scierie_abandonnee`, `ruine`) | 22-26 |
| N004_E017 | **Tour de guet de la lisière** (`lieu_tour_de_guet_de_la_lisiere`, `poi_tour_de_guet_de_la_lisiere`, `ruine`) | 24-28 |
| N005_E016 | **Tanière du loup géant** (`lieu_taniere_du_loup_geant`, `poi_taniere_du_loup_geant`, `salle`) | 24-28 |
| N005_E017 | **Autel sylvestre de la Lune Noire** (`lieu_autel_sylvestre_lune_noire`, `poi_autel_sylvestre_lune_noire`, `sanctuaire`) | 24-28 |
| N005_E018 | **Repaire des trolls de la forêt** (`lieu_repaire_des_trolls_de_la_foret`, `poi_repaire_des_trolls_de_la_foret`, `salle`) | 26-28 |
| N004_E019 | **Camp de la patrouille noire** (`lieu_camp_de_la_patrouille_noire`, `poi_camp_de_la_patrouille_noire`, `camp`) | 24-28 |
| N005_E019 | **Ermitage en ruine** (`lieu_ermitage_en_ruine`, `poi_ermitage_en_ruine`, `ruine`) | 24-28 |
| N006_E019 | **Mine de fer abandonnée** (`lieu_mine_de_fer_abandonnee`, `poi_mine_de_fer_abandonnee`, `salle`) | 24-28 |
| N006_E020 | **Poste-frontière du nord** (`lieu_poste_frontiere_du_nord`, `poi_poste_frontiere_du_nord`, `camp`) | 24-28 |
| N004_E020 | **Domaine seigneurial confisqué** (`lieu_domaine_seigneurial_confisque`, `poi_domaine_seigneurial_confisque`, `ruine`) | 24-28 |
| N003_E019 | **Fosse aux ossements** (`lieu_fosse_aux_ossements`, `poi_fosse_aux_ossements`, `gouffre`) | 24-28 |
| N003_E020 | **Camp de chasse orque** (`lieu_camp_de_chasse_orque`, `poi_camp_de_chasse_orque`, `camp`) | 24-28 |
| N002_E019 | **Menhir du carrefour** (`lieu_menhir_du_carrefour`, `poi_menhir_du_carrefour`, `monolithe`) | 24-28 |
| N002_E020 | **Arène de lutte des orcs** (`lieu_arene_de_lutte_des_orcs`, `poi_arene_de_lutte_des_orcs`, `camp`) | 24-28 |
| N001_E019 | **Enclos des sangliers de guerre** (`lieu_enclos_des_sangliers_de_guerre`, `poi_enclos_des_sangliers_de_guerre`, `elevage`) | 24-28 |
| N000_E019 | **Tour ensablée** (`lieu_tour_ensablee`, `poi_tour_ensablee`, `ruine`) | 26-28 |
| N000_E020 | **Camp des nomades** (`lieu_camp_des_nomades`, `poi_camp_des_nomades`, `camp`) | 26-28 |

**Quêtes.** Les 3 quêtes v1.0.87 deviennent jouables (note `[DÉCISION] (v1.0.88)`) : « Le Grain de la Marche »
(Nykhfeld → Moork, route du générateur dans des cases générées), « La Laine d'Horkher » (Horkher → Poste de relais
impérial → Harrodh, par Thokrul et Mhozrak), « Le Registre du fortin » (Horkher → Ruines du fortin des
Marches). Donneurs : Horkher et Nykhfeld, désormais jouables. 2 quêtes `[GD]` ajoutées :

- `quest_marche_est_gd_peage_de_la_via_magna` « Le Péage de la Via Magna » (niveau 16+) : city_horkher → lieu_barrage_de_peage_lune_noire → lieu_relais_incendie_via_magna
- `quest_marche_est_gd_trolls_de_la_foret` « Les Trolls de la forêt » (niveau 26+) : town_0131 → lieu_scierie_abandonnee → lieu_taniere_du_loup_geant → lieu_repaire_des_trolls_de_la_foret

**Sources.** Inventés `[GD]` sauf : conquête de la Marche par la Lune Noire avant le T1 et règne de Greldinard
`[BD-A5 p.38-44]` (péage, poste de garde, champ de bataille, chapelle désaffectée, domaine confisqué) ; Horker
« alors marche de l'Empire » `[BD-THS p.23]` ; blé, bétail, laine, grain vers Moork, importation d'armes (économie
v1.0.58) ; trolls et feu `[BD-A1 p.60]`. Placements `[INFÉRÉ]`. Aucun nom propre inventé ; noms vérifiés contre les
PNJ de service (« Pierre levée du carrefour » renommé « Menhir du carrefour » avant livraison : « pierre » est un
prénom de PNJ). Le flot de barbares du T14 (`raid_marches_est_t14`) n'est pas utilisé (après le T11).

**Faune** : aucune créature créée ; espèces existantes rattachées (`zones_chasse`, `creature_ids`) : loup,
dragonnet-léopard, deux fois nés (champ de bataille, cimetière), corbeau, mammouth de trait, loup géant de guerre,
troll, ogre, sanglier de guerre.

**Règles respectées** : aucune grotte de dragon ni entrée ophidienne dans les cases ouvertes ou voisines (rien
ajouté, rien désigné) ; services inchangés (1242 PNJ).

**Registre** (`regle_canon_registre_decisions`) : 1 entrée v1.0.88 « Ouverture de la Marche de l'Est ».

**Ce qui est réel en jeu** : les 45 cases et leurs villes, les 40 POI, les routes du générateur entre les villes de
la Marche (6 tracés entièrement dans des cases jouables). **Ce qui ne l'est pas** :

- le générateur ne trace pas la **Via Magna** du lore entre Shezhold et Horkher ni entre Horkher et Nykhfeld
  (son réseau relie Horkher à Thokrul et Gharzuk, Nykhfeld à Moork et Vlakmorh) : on y marche à travers les
  plaines des cases ouvertes ; les lieux « sur la Via Magna » sont au bord de son tracé lore ;
- routes sortant de la zone vers des villes hors région, coupées au mur invisible : Ebhrazul – Rhivkhar (000104,
  par N007_E019/N007_E020), Ebhrazul – Ryvaldh (000160) et Ebhrazul – Grhavelt (000161) par E021, Dhazkmer –
  Dhuzvelt (000162) et Dhazkmer – Grhavelt par E021 (ouvertes en v1.0.91, §16.20) ;
- quêtes, PNJ donneurs et adversaires, intérieurs, repères de niveau (lore seulement, comme aux lots 14-15).

**Contrôles** : test `world_gen_tests` « cellules et lieux v1.0.88 » (45 cases générées et terrestres, aucune
isolée, toutes atteintes à pied depuis Grakhul ; 5 villes jouables ; 6 routes de la Marche entièrement dans des
cases jouables ; 40 lieux au sec, seuls sur leur case ; aucun POI sur les cases de villes ; fortin inchangé).
Génération de cases de la Marche avec le générateur sans erreur (voir le rapport du lot).

**Points incertains** : tous les noms `[GD]` ; repère 15-28 et son gradient ; marge d'une case (16 cases) et trous
intérieurs ; ouvrir aussi la forêt du nord, les confins du sud-est et les routes vers Rhivkhar, Ryvaldh,
Grhavelt et Dhuzvelt ; tracer la Via Magna dans le générateur ; quêtes ouvertes à toutes les factions alors que la
Marche est tenue par la Lune Noire.

### 16.18 Quêtes et niveaux du Royaume des nains de l'est (v1.0.89)

Lot 17 du propriétaire (12/11/2026), même méthode que les lots 14 et 15 (§16.15, §16.16). Cible : les cases
**jouables** (`generated_cells` du master **et** corridors des départs, `AddStartCorridors`) **vides** du Royaume des
nains de l'est (85 % de cases vides au relevé v1.0.84). Aucune case ouverte (`generated_cells` inchangé), aucune
ville, aucun identifiant supprimé, aucune ville renommée. Scripts reproductibles (hors dépôt) : `select_v1089.py`
(sonde : liste master + corridors), `quests_v1089.py`, `lore_v1089.py` (appliqué au fichier v1.0.88).

**Périmètre réel : aucune case jouable vide.** La région compte 95 cases de terre au lore (`region_id`) et la boîte
`royaume_des_nains_de_lest` du master en couvre 129 (E015-E024 × S016-S004) ; seules 9 cases de la région sont
jouables — le départ 3×3 de Durnhalde (§15.6), Ghrunke Dash comprise — et toutes portent déjà une ville, un hameau ou
un lieu (Durnhalde, Kholbrakh, Ysenkhal, Ghrunke Dash, Autel des Ancêtres, Puits des Apprentis, Galeries effondrées
de la Vieille Veine, Camp des prospecteurs, Relais des convois de minerai). Les 5 autres cases jouables de la boîte
(Monts de Moork, Relais des convois de Ghrunke Dash, Galerie naine abandonnée, coulées de l'ouest) sont rattachées à
d'autres régions et occupées depuis la v1.0.86. Comme pour la Marche de l'Est au lot 15 : **aucun lieu ni POI
ajouté**, le master n'est pas modifié ; le reste de la région (Vozmarkh, Mhordaal, Ghrondak, montagnes de l'est et
du sud) reste hors du monde jouable. L'ouvrir est une décision à prendre (comme en v1.0.88 pour la Marche).

**Quêtes** (5, `[GD]`, région de départ, toutes les étapes dans des cases générées ; aucun système de quête de monde
ne les lit encore). Elles font sortir les joueurs des trois hameaux du départ vers ses lieux, qui n'avaient aucune
quête, et vers Ghrunke Dash :

- `quest_nains_est_gd_premiere_descente` « La Première Descente » (niveau 1+, solo) : hameau_durnhalde → lieu_puits_des_apprentis
- `quest_nains_est_gd_premier_outil` « Le Premier Outil » (niveau 2+, solo) : hameau_durnhalde → lieu_autel_des_ancetres
- `quest_nains_est_gd_convoi_de_kohlbrand` « Le Convoi de Kholbrakh » (niveau 3+, solo) : hamlet_kohlbrand → lieu_relais_des_convois → ville_ghrunke_dash
- `quest_nains_est_gd_vieille_veine` « La Vieille Veine » (niveau 5+, group) : hamlet_eisenkehl → lieu_galeries_effondrees_vieille_veine
- `quest_nains_est_gd_filon_des_prospecteurs` « Le Filon des prospecteurs » (niveau 7+, solo) : hameau_durnhalde → lieu_camp_des_prospecteurs → ville_ghrunke_dash

**Niveaux proposés, à valider** (niveau relatif à la faction, `rule_niveaux_par_faction`). Dans le départ 1-10 :
Durnhalde, Autel des Ancêtres et Puits des Apprentis 1-4 ; Kholbrakh et Relais des convois de minerai 3-6 ; Ysenkhal
et Galeries effondrées de la Vieille Veine 5-8 ; Camp des prospecteurs 7-10 (champ `ambiance.niveau_menace` des 5
lieux, vide jusqu'ici). Au-delà, pour l'ouverture future : abords de Vozmarkh et routes d'Ysenkhal, Mhordaal et
Shaddrek 10-20 ; montagnes de l'est vers Ghrondak et sud de la région 18-30. Les zones plus fortes au contact du
départ restent celles balisées en v1.0.86 (Monts de Moork au nord, 32-55 ; coulées et volcan à l'ouest, 55-70) ;
aucune balise ajoutée (aucun contenu plus fort ajouté).

**Sources.** Lieux et hameaux du départ `[GD]` (v1.0.69) ; première taille des apprentis et mines d'apprentissage de
Durnhalde (v1.0.61) ; outil déposé à l'Autel et marteau frappé contre le sol (« nés du métal, du feu et de la lave »)
`[BD-T14 p.39]` ; charbon de Ghrunke Dash `[BD-T9 p.12]` ; mercenaires nains et paiement en gemmes `[BD-T3 pl.17-18]`.
Aucun nom propre inventé ; aucun lieu nommé, donc aucun mot ajouté à la liste des noms interdits des PNJ de service.

**Règles respectées** : aucune grotte de dragon ni entrée ophidienne n'est citée, désignée ou approchée (aucune
étape hors du départ 3×3 et de Ghrunke Dash, rien ajouté) ; Grand Hall des nains et cratère inchangés (rien ajouté
dans la zone 55-70).

**Faune** : aucune créature créée ni rattachée (rats, araignées, corbeaux, mulets et vautours sont déjà dans les
`creature_ids` des cases du départ depuis la v1.0.69).

**Registre** (`regle_canon_registre_decisions`) : 1 entrée v1.0.89 (`regions` : `royaume_des_nains_de_lest`).

**Ce qui est réel en jeu** : rien de nouveau (les 9 cases et leurs POI le sont depuis la v1.0.69). **Lore
seulement** : les 5 quêtes, leurs donneurs et les niveaux proposés.

**Contrôles** : test `world_gen_tests` « lieux v1.0.89 » (14 cases jouables dans la boîte du Royaume des nains de
l'est, aucune ouverte ; chacune porte une ville ou un POI ; les 5 lieux des quêtes dans leurs cases jouables).
Cellules générées : 301 (inchangé). **Services** : 1242 PNJ (inchangé).

**Points incertains** : noms et étapes des 5 quêtes ; gradient proposé ; quêtes de départ ouvertes aux autres
factions ; ouvrir une partie du royaume (Vozmarkh, route Ysenkhal – Vozmarkh) pour donner une suite 10-20 au départ
(route ouverte en v1.0.91, §16.20).

### 16.19 Régions et niveaux du sud-centre et des Confins du Midi (v1.0.90)

Lot 18 du propriétaire (priorité 3 validée le 12/11/2026), d'après le relevé de densité v1.0.84 (§1 et §5) : **222 cases
terrestres** n'avaient aucune région (ni `region_id` du lore ni boîte `regions` du master) ni niveau, surtout au
sud-centre (S003-S014 × W001-E014). Chacune est rattachée à une région ; aucune ville ni aucun lieu déplacé, aucune
ville renommée, aucune case ouverte (`generated_cells` inchangé), aucun identifiant supprimé. Scripts reproductibles
(hors dépôt) : `base_v1090.py` (grille, régions du lore, boîtes du master), `assign_v1090.py` (règles de
rattachement), `lore_v1090.py` (appliqué au fichier v1.0.89), `boxes_v1090.py` (étude des boîtes du master),
`carte_v1090.py` (rendu).

**Découpage selon le relief.** Le bloc central est fermé à l'ouest par les rocs du Royaume Drach, à l'est par la
chaîne du désert (M, E006-E007, de S009 à la côte) et le désert de Tsaroth, au nord par la Via Magna et Moork. Trois
milieux s'y distinguent : la forêt et le marais du T3 au nord, les plaines et la forêt de Melvhord à l'ouest de la
chaîne, le désert à l'est de la chaîne au sud de Tsaroth. D'où trois nouvelles régions `[GD]` ; les marges (côte sud
de Lhynn, bords de la Via Magna, côtes) vont aux régions existantes voisines.

**Nouvelles régions** (fiches `regions`, identifiants de même forme que les boîtes du master ; noms à valider) :

| Région | Cases | Terrain | Niveau de référence | Factions | Lien avec le lore |
|---|---:|---|---|---|---|
| **Forêt des Lutins** (`foret_des_lutins`) | 34 | Forêt et lisières (S001-S004, E002-E011), marais du Village fantôme (S003_E006), plaines de Mhillenz et de Frhozhol (S005-S006) | **14-24** : lisière nord-ouest (Mhillenz, Garundel, Via Magna) 14-18 ; cœur de la forêt 16-22 ; marais du Village fantôme 18-24 ; plaine de Frhozhol 20-24 | Neutres (Mhillenz, Frhozhol, Village fantôme) ; Empire et Lune Noire de passage | Nom `[BD-T3]` (forêt des lutins, `zone_cursed_forest`, `quest_foret_lutins_t3`, Iaun Reith) ; trajet du T3 Oracle → Ghrunke Dash → forêt → village → fief de Garundel ; étendue `[INFÉRÉ]` ; Frhozhol (« Le Souffle du volcan ») ; Porte 4 des enfers |
| **Val de Suthvarn** (`val_de_southport`) | 59 | Plaines de Kholdvar (S007-S009), forêt de Melvhord (S010-S013, E000-E004), plaines de Khlaybur et de Suthvarn, rivière de Suthvarn ; monts de l'ouest (S007-S009, E000-E001) au contact du Drach, chaîne du désert à l'est | **18-28** : Kholdvar et routes de Frhozhol et d'Heusgly 18-22 ; forêt de Melvhord 20-26 ; Khlaybur, Suthvarn et la côte 22-28 ; Porte 1 et contreforts du Drach (30-56) à baliser | Neutres ; Nains du sud (forteresse d'Heusgly au nord) ; Chevaliers-Dragons (frontière gardée du Drach ; suite naturelle après le départ de Drakhenhal) | Forteresse naine d'Heusgly `[BD-T9, BD-T11]` ; Royaume Drach interdit `[BD-T2]` ; rivière de Suthvarn ; Porte 1 des enfers |
| **Désert des Sels** (`desert_des_sels`) | 24 | Désert (S012-S014, E008-E012) prolongeant celui de Tsaroth, chaîne du désert (E007), plaines et lac de Klehrwath (S013-S014, E013-E014) | **24-36** : Saelvik et le lac 24-28 ; erg central 26-32 ; marge nord vers la Plaine des Cendres et Der Hem Shelbem 30-36 (nécropole 40-56 déjà balisée) | Neutres (Saelvik) ; Nains de l'est (Klehrwath, sel) ; Mort-vivants de Der Hem Shelbem au nord | Tsaroth et Der Hem Shelbem `[BD-T5]` ; sel gemme et sable à verre de Saelvik (v1.0.58) ; avertisseur de Saelvik (v1.0.86) |

Ambiances (fiches) : conte inquiétant de la forêt (lutins facétieux qui n'attaquent pas un groupe fort, brume et
arbres morts du marais le reste du siècle `[BD-T3 p.26-27, pl.25-30]`) ; campagne reculée du Val, loin de l'Empire,
sous les cimes interdites du Drach ; chaleur, mirages, croûtes de sel et caravanes du Désert des Sels, à l'ombre de
la nécropole.

**Cases rattachées à des régions existantes** (105 ; note `[INFÉRÉ] (v1.0.90)` sur chaque case et sur la fiche) :

| Région | Cases | Où | Repère |
|---|---:|---|---|
| Terres de l'Empereur | 48 | Côte sud de Lhynn (S001-S009, W016-W009) : Dhuzmar, Klaerhin, Aeskhol, Ghrepol (hameaux impériaux), Port Franc, forêt de Harndrecht, Porte 3 des enfers | 12-22 (côte près de Lhynn 12-16, Harndrecht 14-20, frontière d'Hishtarland 16-22) |
| Via Magna | 17 | Désert et lisières de N004-N000 (E007-E010), entre Harrodh, Shezhold et Moork, et N004_E012 (Barrage de péage) | 18-26 (tronçon Harrodh – Shezhold) |
| Royaume des nains de l'est | 21 | Côte orientale (E025, S004-S014), pointe sud des montagnes (S015-S016, E014), côte sud (S017, E014-E021) | 18-30 (sud de la région) |
| Terres désolées de Tsaroth | 6 | Colonne E007 (S006-S011) : plaine, chaîne et désert au bord du champ de bataille | 20-26 (abords de Frhozhol) |
| Marche de l'Est | 5 | Lisière nord de la forêt de Vlakmorh autour de Rhivkhar (N008, E016-E020) | 22-28 |
| Terres des Gigantomorphes | 3 | Côte de N010 (W001-E001) | lisière sud 28-36 |
| Syzygie, 1ère Province de l'Empire | 2 + 2 | Côtes de N012 (W009-W008) et de N006-N005 (W013) | 10-30 |
| Forêt elfique | 1 | Île de Dyprokh (N012_E002), jumelle de N012_E003 déjà dans la boîte `foret_elfique` | 10-30 |

Les villes et lieux de ces cases qui n'avaient pas de région reçoivent celle de leur case (`region_id`, note
`[INFÉRÉ] (v1.0.90)`) : 14 villes (dont Kholdvar, Suthvarn, Saelvik, Khlaybur, Mhillenz, Frhozhol, le Village
fantôme, Rhivkhar, Dyprokh, Thysskar, les quatre hameaux de la côte sud de Lhynn) et 4 lieux (Portes 1, 3 et
4 des enfers, Port Franc). Les régions déjà renseignées ne changent pas (Harrodh reste `via_magna`).

**Confins du Midi** (`confins_du_midi`). Boîte du master depuis la v1.0.52 (W004-E013 × S017-S015, 48 cases de terre,
§5.1 : « Plaines, chaîne du désert prolongée, terres arides, côte sud »), sans fiche, lieu, quête ni niveau. Fiche
ajoutée sous l'identifiant de la boîte et 48 cases rattachées. Identité `[GD]` : terres du bout du monde au sud du
continent — plaines agricoles et pâtures de Faervosk, pointe sud de la chaîne du désert, terres arides de Thistle
Creek au pied des montagnes naines, côte et villages de pêcheurs où les nouvelles de l'Empire arrivent avec des mois
de retard ; neutres, Nains de l'est au-delà des montagnes, cabotage d'Hishtarland. **Niveau de référence 22-34** :
ouest (Faervosk, plaines et côte, au sud du Val de Suthvarn) 22-28 ; est (Thysskar, terres arides, au sud du
Désert des Sels) 28-34. Cases non jouables : identité et niveau seulement, aucun lieu ni quête.

**Progression du sud-centre** (repères absolus de `regle_bestiaire_echelles` ; le niveau d'une zone reste relatif à
la faction, `rule_niveaux_par_faction`, et aucune faction ne démarre ici : départs les plus proches Drakhenhal à
l'ouest, Durnhalde à l'est) : Désert de l'Oracle et Via Magna (10-25) → **Forêt des Lutins 14-24** → **Val de
Suthvarn 18-28** (ouest, vers le Royaume Drach 30-56) et Terres désolées de Tsaroth 20-40 (est) → **Désert des Sels
24-36** → **Confins du Midi 22-34** ; à l'est, Baronnie de Moork 18-45 et sud du Royaume des nains de l'est 18-30.
Plus forts, déjà balisés : Der Hem Shelbem 40-56, volcan 55-70. Contenu plus fort que le repère dans ces régions
(faune du Village fantôme jusqu'à 30, abords des Portes 1, 3 et 4, contreforts du Drach) : balisage selon les formes
v1.0.85, à poser quand les cases seront remplies ; aucune balise ajoutée ici.

**Master inchangé.** Les régions du master sont des boîtes rectangulaires (`e_min`…`n_max`) ; le client retient la
plus petite boîte qui contient le joueur, écrit le nom de **chaque** boîte au centre de la carte (vue d'ensemble) et
l'annuaire MJ du shard en fait une entrée par boîte. Étude (`boxes_v1090.py`, boîtes qui ne changent la région affichée
d'aucune case déjà couverte) : le Désert des Sels tient dans une boîte (E007-E014 × S014-S012), mais il en faudrait 2
au Val de Suthvarn, **8** à la Forêt des Lutins et 13 pour les extensions des régions existantes, soit 21 boîtes et
autant d'étiquettes répétées sur la carte et d'entrées en double dans l'annuaire MJ. Le format ne le permet donc pas
proprement : rattachement **dans le lore seulement**, et pas de test « régions v1.0.90 » (rien à tester côté master).
Une liste de cases par région (ou une étiquette unique par identifiant de région) dans le master est une évolution à
décider.

**Règles respectées** : aucune grotte de dragon ni entrée ophidienne citée ou approchée (les monts de l'ouest du Val
s'arrêtent à S007) ; Tsaroth toujours sans service ; aucune créature créée ni rattachée.

**Registre** (`regle_canon_registre_decisions`) : 4 entrées v1.0.90 (`regions` : `foret_des_lutins`,
`val_de_southport`, `desert_des_sels`, `confins_du_midi`). Notes `[GD] (v1.0.90)` sur `regle_bestiaire_echelles`
(repères) et `rule_niveaux_par_faction`.

**Ce qui est réel en jeu** : rien de nouveau (26 des 222 cases étaient déjà générées, sans changement). **Lore
seulement** : régions, rattachements, niveaux.

**Contrôles** : aucune case terrestre sans région (0 sur 1259, contre 222) ; tests `world_gen_tests`,
`world_places_tests`, `start_locations_tests` inchangés et verts ; **Services** : 1242 PNJ (inchangé).

**Points à valider** : noms des trois régions ; limites (S001-S002 de la forêt, colonne E007 donnée à Tsaroth, côte
sud de Lhynn aux Terres de l'Empereur plutôt qu'une région propre, côtes S015-S017 de l'est aux nains) ; repères de
niveau ; Faervosk (S015_E001) garde `region_id = royaume_drach` (v1.0.52) alors que sa case est aux Confins ; forme
future des régions dans le master ; niveau des abords des Portes des enfers du continent.

### 16.20 Ouverture d'Ysenkhal – Vozmarkh et des routes de la Marche (v1.0.91)

Lot 19, décisions du propriétaire (12/11/2026) : ouvrir au jeu (A) la route Ysenkhal → Vozmarkh, suite 10-20 du
départ nain (mur invisible à la sortie du départ de Durnhalde jusqu'ici) ; (B) les 4 routes de la Marche de l'Est
coupées au mur invisible en v1.0.88 : Ebhrazul → Rhivkhar (000104), Ebhrazul → Ryvaldh (000160), Ebhrazul →
Grhavelt (000161), Dhazkmer → Dhuzvelt (000162). Même méthode qu'au lot 16 (§16.17). Scripts reproductibles (hors
dépôt) : `select_v1091.py` (sélection), `pick_v1091.py` (placement des POI d'après la sonde du générateur),
`data_v1091.py`, `quests_v1091.py`, `lore_v1091.py` (appliqué au fichier v1.0.90), `master_v1091.py`,
`carte_v1091.py` (rendu).

**Choix des cases.** Pour chaque route : cases de son tracé lore (waypoints ; Ysenkhal – Vozmarkh n'a pas de route au
lore : ligne droite), cases du tracé du générateur entre les mêmes villes, case de la ville d'arrivée, une case de
marge (terre) autour de chaque ville devenue jouable, puis trous intérieurs (case bordée sur au moins 3 côtés par des
cases jouables, itéré). Au nord de Vozmarkh, S008_E020 et S008_E021 (montagne, hors tracé) restent fermées.
Total : **57 cases** (`generated_cells`, 7 nouvelles dernières lignes, commentaire du master mis à jour), toutes
terrestres, aucune isolée. Cellules jouables (liste master + corridors) : **301 → 358**, aucune perdue.

| Route | Cases propres à la route (tracés lore + générateur) | Arrivée |
|---|---|---|
| A. Ysenkhal → Vozmarkh | S008_E019, S009_E019 (col) | Vozmarkh (`town_0125`, S009_E020) + marge S009_E021, S010_E019, S010_E020, S010_E021 : **7 cases** |
| B1. Ebhrazul → Rhivkhar | N007_E019, N007_E020, N008_E019 | Rhivkhar (`town_0132`, N008_E018) + marge N007_E017, N007_E018, N008_E017, N009_E017 à N009_E019 |
| B2. Ebhrazul → Ryvaldh | N004_E021, N005_E021, N005_E022, N006_E021, N006_E022 | Ryvaldh (`town_riverfold`, N006_E023) + marge N005_E023, N005_E024, N006_E024, N007_E022 à N007_E024 |
| B3. Ebhrazul → Grhavelt | N003_E022 (N004_E021 partagée avec B2) | Grhavelt (`town_greyfield`, N003_E023) + marge N002_E022 à N002_E024, N003_E024, N004_E022 à N004_E024 |
| B4. Dhazkmer → Dhuzvelt | N000_E021, N000_E022, N001_E021, S001_E022 | Dhuzvelt (`hamlet_dustfield`, S001_E023) + marge N000_E023, N000_E024, S001_E024, S002_E022 à S002_E024 |
| Trous intérieurs (B) | N006_E017, N006_E018 (forêt du nord de Vlakmorh), N007_E021, N003_E021, N002_E021, N001_E022 à N001_E024 | — |

Soit 50 cases pour (B) : 12 dans la Marche et ses abords (dont N009_E017 à N009_E019, dans la boîte Marches du Nord
du master, sans région au lore), 38 sur la côte orientale (boîte `rivage_des_geants`, région lore Terres des
Gigantomorphes). Le Dhazkmer – Grhavelt, le Ryvaldh – Grhavelt et le Grhavelt – Dhuzvelt du générateur sont aussi
entièrement dans des cases jouables. **Villes devenues jouables** : Vozmarkh, Rhivkhar, Ryvaldh, Grhavelt,
Dhuzvelt.

Cases générées : N009_E017, N009_E018, N009_E019, N008_E017, N008_E018, N008_E019, N007_E017, N007_E018, N007_E019, N007_E020, N007_E021, N007_E022, N007_E023, N007_E024, N006_E017, N006_E018, N006_E021, N006_E022, N006_E023, N006_E024, N005_E021, N005_E022, N005_E023, N005_E024, N004_E021, N004_E022, N004_E023, N004_E024, N003_E021, N003_E022, N003_E023, N003_E024, N002_E021, N002_E022, N002_E023, N002_E024, N001_E021, N001_E022, N001_E023, N001_E024, N000_E021, N000_E022, N000_E023, N000_E024, S001_E022, S001_E023, S001_E024, S002_E022, S002_E023, S002_E024, S008_E019, S009_E019, S009_E020, S009_E021, S010_E019, S010_E020, S010_E021.

**Lieux** : chaque nouvelle case vide (52 ; les 5 cases de villes ne reçoivent rien) reçoit un lieu `[GD]` avec POI
réel dans `pois` du master ; aucune nouvelle ville ni hameau, aucun identifiant supprimé, aucune ville renommée.
Repères **à valider** : route Ysenkhal – Vozmarkh et abords de Vozmarkh 10-20 (repère v1.0.89 ; col 10-15,
Vozmarkh et sa marge 14-20) ; abords de Rhivkhar et forêt du nord de Vlakmorh 22-28 (repère v1.0.90) ; côte
orientale de Ryvaldh à Dhuzvelt (sud du Rivage des Géants) **24-30** (routes au départ d'Ebhrazul et de Dhazkmer
24-28, côte et abords des ports 26-30, bord du désert 27-30), sous la lisière sud des Gigantomorphes (28-36). Aucun
lieu ne dépasse le repère de sa zone : pas de nouvelle balise.

| Case | Lieu `[GD]` (lieu, POI, genre) | Niveaux |
|---|---|---|
| S008_E019 | **Halte des muletiers du col** (`lieu_halte_des_muletiers_du_col`, `poi_halte_des_muletiers_du_col`, `camp`) | 10-13 |
| S009_E019 | **Borne-frontière renversée** (`lieu_borne_frontiere_renversee`, `poi_borne_frontiere_renversee`, `monolithe`) | 12-15 |
| S009_E021 | **Carrière des forçats** (`lieu_carriere_des_forcats`, `poi_carriere_des_forcats`, `camp`) | 14-18 |
| S010_E019 | **Ferme des chevriers nains** (`lieu_ferme_des_chevriers_nains`, `poi_ferme_des_chevriers_nains`, `elevage`) | 15-18 |
| S010_E020 | **Corps de garde de la route du sud** (`lieu_corps_de_garde_de_la_route_du_sud`, `poi_corps_de_garde_de_la_route_du_sud`, `camp`) | 16-20 |
| S010_E021 | **Puits de mine inondé** (`lieu_puits_de_mine_inonde`, `poi_puits_de_mine_inonde`, `salle`) | 17-20 |
| N009_E017 | **Cairn des voyageurs** (`lieu_cairn_des_voyageurs`, `poi_cairn_des_voyageurs`, `monolithe`) | 22-24 |
| N009_E018 | **Ferme abandonnée du nord** (`lieu_ferme_abandonnee_du_nord`, `poi_ferme_abandonnee_du_nord`, `ruine`) | 22-26 |
| N009_E019 | **Camp des chasseurs de loups** (`lieu_camp_des_chasseurs_de_loups`, `poi_camp_des_chasseurs_de_loups`, `camp`) | 22-26 |
| N008_E017 | **Chantier de flottage** (`lieu_chantier_de_flottage`, `poi_chantier_de_flottage`, `camp`) | 22-26 |
| N008_E019 | **Relais de la route du nord** (`lieu_relais_de_la_route_du_nord`, `poi_relais_de_la_route_du_nord`, `camp`) | 22-26 |
| N007_E017 | **Chêne aux pendus** (`lieu_chene_aux_pendus`, `poi_chene_aux_pendus`, `sanctuaire`) | 24-28 |
| N007_E018 | **Repaire de l'ogre de la forêt** (`lieu_repaire_de_l_ogre_de_la_foret`, `poi_repaire_de_l_ogre_de_la_foret`, `salle`) | 25-28 |
| N007_E019 | **Bac du passeur** (`lieu_bac_du_passeur`, `poi_bac_du_passeur`, `camp`) | 22-26 |
| N007_E020 | **Moulin à eau de la rivière** (`lieu_moulin_a_eau_de_la_riviere`, `poi_moulin_a_eau_de_la_riviere`, `camp`) | 24-28 |
| N006_E017 | **Pavillon de chasse impérial** (`lieu_pavillon_de_chasse_imperial`, `poi_pavillon_de_chasse_imperial`, `ruine`) | 24-28 |
| N006_E018 | **Camp des déserteurs** (`lieu_camp_des_deserteurs`, `poi_camp_des_deserteurs`, `camp`) | 26-28 |
| N007_E021 | **Pont effondré** (`lieu_pont_effondre`, `poi_pont_effondre`, `ruine`) | 24-28 |
| N007_E022 | **Pâturages de la côte** (`lieu_paturages_de_la_cote`, `poi_paturages_de_la_cote`, `elevage`) | 24-28 |
| N007_E023 | **Tour de guet côtière** (`lieu_tour_de_guet_cotiere`, `poi_tour_de_guet_cotiere`, `ruine`) | 26-30 |
| N007_E024 | **Épave échouée** (`lieu_epave_echouee`, `poi_epave_echouee`, `ruine`) | 26-30 |
| N006_E021 | **Relais de la route de Ryvaldh** (`lieu_relais_de_la_route_de_riverfold`, `poi_relais_de_la_route_de_riverfold`, `camp`) | 24-28 |
| N006_E022 | **Caravansérail des marchands** (`lieu_caravanserail_des_marchands`, `poi_caravanserail_des_marchands`, `camp`) | 25-29 |
| N006_E024 | **Marais salants** (`lieu_marais_salants`, `poi_marais_salants`, `camp`) | 26-30 |
| N005_E021 | **Ferme des colons** (`lieu_ferme_des_colons`, `poi_ferme_des_colons`, `elevage`) | 24-28 |
| N005_E022 | **Oratoire des voyageurs** (`lieu_oratoire_des_voyageurs`, `poi_oratoire_des_voyageurs`, `sanctuaire`) | 24-28 |
| N005_E023 | **Chemin de halage** (`lieu_chemin_de_halage`, `poi_chemin_de_halage`, `camp`) | 26-30 |
| N005_E024 | **Cimetière des marins** (`lieu_cimetiere_des_marins`, `poi_cimetiere_des_marins`, `sanctuaire`) | 26-30 |
| N004_E021 | **Gibet du carrefour** (`lieu_gibet_du_carrefour`, `poi_gibet_du_carrefour`, `ruine`) | 24-28 |
| N004_E022 | **Prairie des chevaux sauvages** (`lieu_prairie_des_chevaux_sauvages`, `poi_prairie_des_chevaux_sauvages`, `elevage`) | 24-28 |
| N004_E023 | **Grange aux dîmes** (`lieu_grange_aux_dimes`, `poi_grange_aux_dimes`, `ruine`) | 25-29 |
| N004_E024 | **Pêcherie de la côte** (`lieu_pecherie_de_la_cote`, `poi_pecherie_de_la_cote`, `camp`) | 26-30 |
| N003_E021 | **Hutte de la rebouteuse** (`lieu_hutte_de_la_rebouteuse`, `poi_hutte_de_la_rebouteuse`, `camp`) | 24-28 |
| N003_E022 | **Repaire des coupe-jarrets** (`lieu_repaire_des_coupe_jarrets`, `poi_repaire_des_coupe_jarrets`, `camp`) | 24-28 |
| N003_E024 | **Dolmen de la côte** (`lieu_dolmen_de_la_cote`, `poi_dolmen_de_la_cote`, `monolithe`) | 26-30 |
| N002_E021 | **Ossuaire du géant** (`lieu_ossuaire_du_geant`, `poi_ossuaire_du_geant`, `sanctuaire`) | 26-30 |
| N002_E022 | **Rucher de la forêt** (`lieu_rucher_de_la_foret`, `poi_rucher_de_la_foret`, `elevage`) | 26-30 |
| N002_E023 | **Menhirs des géants** (`lieu_menhirs_des_geants`, `poi_menhirs_des_geants`, `monolithe`) | 26-30 |
| N002_E024 | **Cabanes de pêcheurs abandonnées** (`lieu_cabanes_de_pecheurs_abandonnees`, `poi_cabanes_de_pecheurs_abandonnees`, `ruine`) | 26-30 |
| N001_E021 | **Source sacrée de la forêt** (`lieu_source_sacree_de_la_foret`, `poi_source_sacree_de_la_foret`, `sanctuaire`) | 24-28 |
| N001_E022 | **Fosse à loups** (`lieu_fosse_a_loups`, `poi_fosse_a_loups`, `gouffre`) | 24-28 |
| N001_E023 | **Ferme fortifiée de la côte** (`lieu_ferme_fortifiee_de_la_cote`, `poi_ferme_fortifiee_de_la_cote`, `elevage`) | 26-30 |
| N001_E024 | **Anse des naufrageurs** (`lieu_anse_des_naufrageurs`, `poi_anse_des_naufrageurs`, `camp`) | 26-30 |
| N000_E021 | **Puits de la piste** (`lieu_puits_de_la_piste`, `poi_puits_de_la_piste`, `camp`) | 24-28 |
| N000_E022 | **Bergerie des chevriers** (`lieu_bergerie_des_chevriers`, `poi_bergerie_des_chevriers`, `elevage`) | 25-29 |
| N000_E023 | **Rocher des vautours** (`lieu_rocher_des_vautours`, `poi_rocher_des_vautours`, `monolithe`) | 26-30 |
| N000_E024 | **Fortin côtier abandonné** (`lieu_fortin_cotier_abandonne`, `poi_fortin_cotier_abandonne`, `ruine`) | 26-30 |
| S001_E022 | **Carrière de la plaine aride** (`lieu_carriere_de_la_plaine_aride`, `poi_carriere_de_la_plaine_aride`, `camp`) | 26-30 |
| S001_E024 | **Tour à feu de la côte** (`lieu_tour_a_feu_de_la_cote`, `poi_tour_a_feu_de_la_cote`, `ruine`) | 26-30 |
| S002_E022 | **Tombeau des sables** (`lieu_tombeau_des_sables`, `poi_tombeau_des_sables`, `sanctuaire`) | 27-30 |
| S002_E023 | **Campement des pillards du désert** (`lieu_campement_des_pillards_du_desert`, `poi_campement_des_pillards_du_desert`, `camp`) | 27-30 |
| S002_E024 | **Crique des contrebandiers** (`lieu_crique_des_contrebandiers`, `poi_crique_des_contrebandiers`, `camp`) | 26-30 |

**Quêtes** (3, `[GD]`, toutes les étapes dans des cases générées) :

- `quest_nains_est_gd_route_de_voidmark` « La Route de Vozmarkh » (niveau 10+, solo) : hamlet_eisenkehl → lieu_halte_des_muletiers_du_col → lieu_borne_frontiere_renversee → town_0125 (suite du départ nain)
- `quest_nains_est_gd_carriers_de_voidmark` « Les Carriers de Vozmarkh » (niveau 15+, groupe) : hamlet_eisenkehl → lieu_ferme_des_chevriers_nains → lieu_carriere_des_forcats
- `quest_rivage_gd_cargaison_du_levant` « La Cargaison du levant » (niveau 24+, solo) : town_0115 → lieu_relais_de_la_route_de_riverfold → town_riverfold → lieu_epave_echouee → lieu_caravanserail_des_marchands

**Sources.** Inventés `[GD]` sauf : conquête de la Marche par la Lune Noire `[BD-A5]` (pavillon de chasse) ; géants
repoussés vers le nord et l'est `[HS]` (ossuaire, menhirs) ; Vozmarkh tenu par la Lune Noire (fiche) ; économie
v1.0.58 (minerai et pierre de taille de Vozmarkh, moulins, pêche et bois d'œuvre de Rhivkhar, chèvres et pierre de
Dhuzvelt) ; navires du levant à Ryvaldh (v1.0.82). Placements `[INFÉRÉ]`. Aucun nom propre inventé ; noms vérifiés
contre les PNJ de service (« Carrière de pierre de taille » renommée « Carrière des forçats » avant livraison :
« pierre » entre dans des noms de famille de PNJ).

**Faune** : aucune créature créée ; espèces existantes rattachées (`zones_chasse`, `creature_ids`) : ours, serpent,
chèvre, loup géant de guerre, ogre, corbeau, crabe, mouette, deux fois né, vautour.

**Registre** (`regle_canon_registre_decisions`) : 2 entrées v1.0.91 « Ouverture de la route Ysenkhal - Vozmarkh »
(`royaume_des_nains_de_lest`) et « Ouverture des routes de la Marche de l'Est » (`region_marche_est`).

**Routes encore coupées au mur invisible** (non suivies, à décider) : Vozmarkh – Mhordaal (000034, S011_E020),
Vozmarkh – Shaddrek, Vozmarkh – Ghrondak (générateur, par S010_E022 – S008_E024), Rhivkhar – Hilvakh
(000103, N009_E016 – N010_E016), Farvhenn – Rhivkhar (000105, N010_E019 – N011_E020) (ouvertes en v1.0.104, §16.33).

**Ce qui est réel en jeu** : les 57 cases, les 5 villes, les 52 POI, les 7 routes du générateur entre ces villes.
**Lore seulement** : quêtes, PNJ donneurs et adversaires, intérieurs, repères de niveau.

**Contrôles** : test `world_gen_tests` « cellules et lieux v1.0.91 » (57 cases générées et terrestres, aucune isolée ;
Vozmarkh atteint à pied depuis Durnhalde, la Marche et la côte depuis Grakhul ; 5 villes jouables ; 7 routes du
générateur et 16 cases des 5 tracés du lore dans des cases jouables ; 52 lieux au sec, seuls sur leur case ; aucun POI
sur les cases des villes ; S008_E020 et S008_E021 fermées). Le test « lieux v1.0.89 » compte désormais 21 cases
jouables dans la boîte du Royaume des nains de l'est (14 + 7). Génération de cases avec le générateur sans erreur.
**Services** : 1242 PNJ (inchangé).

**Points incertains** : tous les noms `[GD]` ; repère 24-30 de la côte orientale ; marge d'une case (dont la rangée
N009 et les forêts N006-N007 × E017-E018) ; quêtes ouvertes à toutes les factions ; Vozmarkh, ville de la Lune
Noire au cœur du royaume nain, comme suite du départ nain.

### 16.21 Régions du hors-série et provinces (v1.0.92)

Lot 20, décisions du propriétaire (12/11/2026) : les **régions de référence** sont celles de la carte p.4 du hors-série
« L'Empire de la Négation » `[HS]` ; une région peut être découpée en **provinces** ; les régions du lore qui ne sont pas
des régions HS deviennent des provinces de leur région HS (identifiant, nom, notes et niveaux inchangés). Attribution
des cases : celle de la proposition (recalage affine sur 8 repères, RMS 1,7 case ; centre de la case dans le polygone
HS ; hors cadre, région HS parente de la région actuelle ; repères et cases de la Via Magna forcés), avec trois
décisions : la zone non nommée Altenberg – Dys (38 cases) va aux Terres de l'Empereur ; le **sud sans frontière HS**
(157 cases) va à la région HS la plus proche parmi Nains du Sud, Drach, Nains de l'Est et Baronnie de Moork (distance
de grille à la case la plus proche de chaque région) ; la Forêt elfique et le Royaume des Nains de l'Est suivent le
hors-série. **La grille ne bouge pas** (terrain, forêts, montagnes, `generated_cells`) ; aucune case ouverte ou fermée,
aucun identifiant supprimé, aucune ville renommée. Scripts reproductibles (hors dépôt) : `assign_v1092.py`,
`lore_v1092.py` (appliqué au fichier v1.0.91), `carte_v1092.py` (rendu), `test_editeur_v1092.py` (Playwright).

**Modèle de données** (une seule collection, compatible avec l'éditeur et avec toutes les références `region_id`
existantes des villes, lieux, quêtes, créatures et factions) :

- `regions[].type` : `"region_hs"` (11 régions du hors-série, plus `nom_hs` = nom de la carte HS ; les noms du lore
  ne changent pas), `"province"` (12, plus `parent_region`), `"region"` (Île de la Trêve, hors HS, et les 5 régions
  sans case : Empire du Jade, Empire Tharque, Les Enfers, La Grande Plaine, Terra Secunda).
- `cells[].region_id` = région HS (ou Île de la Trêve) ; `cells[].province` = province, vide pour le cœur de la
  région. Une province n'est portée que par des cases de sa région parente.
- `villes[]` et `lieux[]` : `region_id` et `province` de leur case (sans case : une ancienne région devenue province
  passe en `province` et sa région parente en `region_id`).
- Quêtes, créatures, raids, factions : `region_id` inchangé (une province reste une fiche de `regions`).
- Rien n'est perdu : quand l'ancienne région d'une case, d'une ville ou d'un lieu n'est conservée ni en région ni en
  province, une note `[DÉCISION] (v1.0.92)` la rappelle (196 cases, 8 villes, 70 lieux) ; les 157 cases du sud portent
  une note `[INFÉRÉ] (v1.0.92)`.

| Région HS | Cases | Cœur | Provinces (cases) |
|---|---:|---:|---|
| Terres des Gigantomorphes | 232 | 225 | Terres du Nord — Château en Ruine (2) ; Marais Maudits de Thenhart (5) |
| Royaume des Nains de l'Est | 216 | 204 | Désert des Sels (12) |
| Terres de l'Empereur Wismerhill Ier | 149 | 118 | 1ère Province de l'Empire (27) ; Province de Northind (4) |
| Territoires orques | 148 | 92 | Territoires des Marches (56) |
| Via Magna | 140 | 106 | Forêt des Lutins (34) ; Désert de l'Oracle (0 : aucune case au lore, boîte du master) |
| Royaume des Nains du Sud | 127 | 58 | Val de Suthvarn (42) ; Confins du Midi (21) ; Terres désolées de Tsaroth (6) |
| Baronnie de Moork | 80 | 62 | Marche de l'Est (18) |
| Royaume Drach | 50 | 50 | — |
| Forêt elfique | 40 | 40 | — |
| Syzygie | 37 | 37 | — |
| Hishtarland | 20 | 20 | — |
| Île de la Trêve (hors HS) | 20 | 20 | — |

Total : 1259 cases terrestres. Le sud sans frontière se répartit en Nains de l'Est 56, Nains du Sud 56, Drach 28,
Baronnie 17. Provinces du sud, à la majorité de leurs cases : Confins du Midi (Nains du Sud 21, Drach 15, Nains de
l'Est 12), Terres désolées (Nains du Sud 6), Désert des Sels (égalité 12/12 entre Nains du Sud et Nains de l'Est,
départagée par la case de Saelvik : Nains de l'Est). Marche de l'Est : Baronnie selon la hiérarchie de la proposition ;
ses autres cases suivent le hors-série (Nains de l'Est 20, Orques 19, Via Magna 4). Cases d'anciennes provinces hors de
leur région parente : Val de Suthvarn 17 (Drach 11, Hishtarland 6), Confins 27, Désert des Sels 12, Northind 5
(Gigantomorphes 2, Forêt elfique 3).

**Villes qui changent de région HS** (ancienne région de la ville ou de sa case) : Sauken Glude of Magistrya (Via
Magna → Terres de l'Empereur), Faernilh (Forêt elfique → Terres de l'Empereur), Ostrevan (Syzygie →
Gigantomorphes), Dyprokh (Forêt elfique → Gigantomorphes), Nhorvaël (Forêt elfique → Orques, province Territoires des
Marches), Horkher (Marche de l'Est → Via Magna), Rhivkhar (Marche de l'Est → Orques), Ebhrazul et Dhazkmer (Marche de
l'Est → Nains de l'Est), Ekvhitorn (Drach → Nains du Sud), Melvhord (Drach → Hishtarland), Thysskar (Confins du
Midi → Nains de l'Est). 22 villes sans région en reçoivent une (dont Tsaroth → Baronnie de Moork, Der Hem Shelbem →
Nains du Sud, Ghrunke Dash et Klehrwath → Nains de l'Est, Harndrecht et Zaltheim → Drach, Hishtarland → Hishtarland).
Lieux : 70 changent de région HS (surtout Marche de l'Est et côte orientale vers les Nains de l'Est et les Orques).

**Niveaux de référence** : inchangés, portés par les notes des provinces (v1.0.86 – v1.0.91) ; une note v1.0.92 sur
chaque région HS liste ses provinces et ses cases.

**Master inchangé.** Les `regions` de `world_master.json` restent des boîtes rectangulaires servant d'étiquettes (la plus
petite boîte contenant le joueur, nom au centre de la carte, annuaire MJ) : les régions HS sont irrégulières (voir
§16.19), les y reporter demanderait des dizaines de boîtes ou un changement de format (liste de cases par région), à
décider. Aucun code C++ ni serveur ne lit les régions du lore.

**Éditeur legacy** (`lune-noire-editor.html` et sa copie `-v20`) : l'export conservait seulement `id`, `name`,
`description`, `notes` des régions ; il garde maintenant tous les champs (`type`, `parent_region`, `nom_hs`). Formulaire
de région : type et région parente (obligatoire pour une province), champs non édités conservés. Carte : le survol
affiche « Région › Province » ; l'éditeur de cellule a une liste « Province » (refusée si elle n'appartient pas à la
région choisie) et la liste « Région » n'offre plus les provinces. Cartes de régions : badge « Province de … » ou
« Région du hors-série » avec la liste des provinces ; compte de cellules par province. Testé avec Playwright
(chargement du JSON, export, survol et édition de N005_W012 Altenberg : Terres de l'empereur › 1ère Province de
l'Empire, aucune erreur JavaScript).

**Registre** (`regle_canon_registre_decisions`) : 5 entrées v1.0.92 (régions de référence HS, provinces, zone
Altenberg – Dys, sud sans frontière, Forêt elfique et Nains de l'Est selon le HS).

**Contrôles** : 1259 cases terrestres, toutes avec une région HS ; 12 provinces, toutes avec une région parente HS ;
aucune case, ville ou lieu avec une province d'une autre région ; aucun identifiant supprimé (régions 29, villes 121,
lieux 294, cellules 1932) ; terrain inchangé. **Services** : 1242 PNJ (inchangé).

**Points à valider** : Marche de l'Est éclatée (18 cases seulement restent dans la province) ; tracé des régions au
sud (Tsaroth à la Baronnie, Der Hem Shelbem aux Nains du Sud, Harndrecht et Zaltheim au Drach, alors que leurs
provinces ou voisins sont ailleurs) ; Hishtarland exclu des candidats du sud ; Désert des Sels coupé en deux ;
cœur des Nains de l'Est très étendu au sud-est ; noms du lore différents des noms HS (« Territoires orcques »,
« Baronnie de Moorks », « Royaumes des nains du sud ») : `nom_hs` ajouté, renommage à décider ; boîtes du master.

### 16.22 Renommage des 88 villes aux noms anglais (v1.0.93)

`[DÉCISION]` du propriétaire (12/11/2026, lot 21) : les noms propres des villes ne sont **ni français ni anglais**, dans le
style de la BD. Les 88 propositions de la liste du 11/11/2026 sont validées : 87 villes et hameaux et le peuple Huacani.
Méthode de la v1.0.75 (§16.4, Syzygie) : le nouveau nom remplace l'ancien partout où il désigne la ville (fiches, noms
de lieux et de provinces dérivés — « Val de Suthvarn », « Mine de Vharholdt », « Port de Haevrin » —, routes, cellules,
quêtes, raids, créatures, factions, règles, registre, notes, `world_master.json` `cities`/`pois`/`regions`/`interactables`,
`carte_export.json`, ROYAUMES.md, ce document, générateur de services, commentaires et libellés des tests C++), par mots
entiers, du plus long au plus court (paires proches : Duskmoor/Duskmere, Dustfen/Dustfield, Saltfen/Saltwick…) ;
élision ajustée (« d'Eaglewatch » → « de Haeldorf », « de Dawnmere » → « d'Orhendal »).

- **Identifiants inchangés** (`hamlet_*`, `town_*`, `poi_port_*`, `riv_verdansur_*`, `colline_verdansur`,
  `crevasse_wardholt`, `race_huacani`, `faction_huacani`, `religion_huacani_soleil`, `quest_abysses_*`…) : aucun effet
  sur les sauvegardes ni sur le code.
- **Alias** : l'ancien nom est ajouté en tête du champ `alias` de chaque fiche `villes` (alias existants gardés, ex.
  `Unnamed-66` de Brookend) et une note `[DÉCISION] (v1.0.93)` le rappelle ; peuple Huacani : note `[DÉCISION]` sur
  `race_huacani` et `faction_huacani` (ces collections n'ont pas de champ `alias`). Master : ancien nom dans `source`.
  `carte_export.json` : `name` renommé, `alias` garde l'ancien nom.
- **Leviathan** : la ville (`leviathan_jungle`, « Leviathan Jungle », « Leviathan » dans le master et les docs) devient
  Ghulvathan. Restent : la forêt « jungle de Leviathan » (site ophidien, v1.0.82), le Leviathan de la Porte des Enfers,
  « Ecaille de Leviathan », « Defenses du Leviathan » et le « titanesque Leviathan » (créature et butins).
- **Harrowdale** (`horker`) : `RENOMMAGES` du générateur de services passe à « Harrodh » ; le master affichait encore
  « Horker » pour cette ville (graphie THS de Horkher) : nom aligné sur le lore. Sa description du master (comté de George
  d'Horkher, BD-T6) reste celle de la vraie Horkher (`city_horkher`) : à corriger (corrigée en v1.0.94, §16.23).
- **Huacani** : adjectif en prose « huacani » → « hwakhari » ; étiquettes `tags` des quêtes (`huacani`) inchangées.
- Aucune citation de la BD ne contenait ces noms (tous `[GD]` ou repris de `carte_export.json`). Les anciennes copies
  `lune-noire-data-v18.json` et `-v19.json` ne sont pas modifiées. Section « À vérifier » de la proposition (Kendrhir
  Vale, Forteresse d'Heureux, Kohlbrand, Eisenkehl…) non traitée (tranchée en v1.0.94, §16.23).

| Groupe | Identifiant | Ancien nom | Nouveau nom |
|---|---|---|---|
| Terres de l'Empereur | `hameau_eaglewatch` | Eaglewatch | **Haeldorf** |
| Terres de l'Empereur | `hamlet_ambermead` | Ambermead | **Ombhral** |
| Terres de l'Empereur | `hamlet_greyhedge` | Greyhedge | **Gredhaim** |
| Terres de l'Empereur | `town_hollowgate` | Hollowgate | **Kholvard** |
| Terres de l'Empereur | `hamlet_0154` | Greypool | **Ghrepol** |
| Terres de l'Empereur | `hamlet_0172` | Saltfen | **Zaltheim** |
| Terres de l'Empereur | `hamlet_0174` | Harrowbrook | **Harndrecht** |
| Terres de l'Empereur | `hamlet_0175` | Ashhollow | **Aeskhol** |
| Terres de l'Empereur | `hamlet_0197` | Dustfen | **Dhuzmar** |
| Terres de l'Empereur | `hamlet_0214` | Clearfen | **Klaerhin** |
| 1ère Province de l'Empire | `hameau_dawnmere` | Dawnmere | **Orhendal** |
| 1ère Province de l'Empire | `hamlet_brightholm` | Brightholm | **Lhumbrecht** |
| 1ère Province de l'Empire | `hamlet_whitesheaf` | Whitesheaf | **Ysselhaim** |
| 1ère Province de l'Empire | `hamlet_lambsfold` | Lambsfold | **Lammerhin** |
| 1ère Province de l'Empire | `town_0129` | Justfall | **Iustarn** |
| Syzygie | `hameau_oathford` | Oathford | **Ordhrann** |
| Syzygie | `hamlet_tithemead` | Tithemead | **Thydmar** |
| Syzygie | `hamlet_wardholt` | Wardholt | **Vharholdt** |
| Syzygie | `hamlet_0189` | Orderfen | **Ostrevan** |
| Syzygie | `hamlet_0148` | Trueford | **Treuvhal** |
| Syzygie | `town_0119` | Verdansur | **Vaerdhun** |
| Royaume Drach | `hameau_wyrmhallow` | Wyrmhallow | **Drakhenhal** |
| Royaume Drach | `hamlet_cragfold` | Cragfold | **Krakhol** |
| Royaume Drach | `hamlet_bridlecrag` | Bridlecrag | **Bhridrak** |
| Royaume Drach | `hamlet_0157` | Scalebrook | **Skhaldrach** |
| Royaume Drach | `ville_equiton` | Equiton | **Ekvhitorn** |
| Royaume Drach | `town_0137` | Brookend | **Brokhendt** |
| Royaume Drach | `hamlet_0218` | Millford | **Melvhord** |
| Royaume Drach | `town_fairbrook` | Fairbrook | **Faervosk** |
| Royaume des nains de l'Est | `town_ironbrook` | Ironbrook | **Ghrondak** |
| Royaume des nains de l'Est | `town_0108` | Darkwater | **Mhordaal** |
| Royaume des nains de l'Est | `town_0125` | Voidmark | **Vozmarkh** |
| Territoires orcques | `leviathan_jungle` | Leviathan Jungle | **Ghulvathan** |
| Territoires orcques | `hamlet_0206` | Mossy Rock | **Mhozrak** |
| Forêt elfique / Province de Northind | `hameau_silverglade` | Silverglade | **Syllaërin** |
| Forêt elfique / Province de Northind | `hamlet_greenbough` | Greenbough | **Ghwenaëth** |
| Forêt elfique / Province de Northind | `hamlet_fernhollow` | Fernhollow | **Faernilh** |
| Forêt elfique / Province de Northind | `hamlet_0166` | Northfen | **Nhorvaël** |
| Forêt elfique / Province de Northind | `town_hazelgate` | Hazelgate | **Hazhaëlin** |
| Île de la Trêve (zone commune 45-60) | `town_brinehaven` | Brinehaven | **Brenhaval** |
| Île de la Trêve (zone commune 45-60) | `town_duskmoor` | Duskmoor | **Duzhmoroth** |
| Île de la Trêve (zone commune 45-60) | `town_truceholm` | Truceholm | **Thrival** |
| Île de la Trêve (zone commune 45-60) | `town_lanternhold` | Lanternhold | **Lhantarn** |
| Île de la Trêve (zone commune 45-60) | `faction_huacani`, `race_huacani` (peuple) | Huacani | **Hwakhari** |
| Terres des Gigantomorphes | `hamlet_0153` | Hayfen | **Haevrin** |
| Terres des Gigantomorphes | `town_0123` | Ashwick | **Askhvir** |
| Terres des Gigantomorphes | `town_0139` | Stonehaven | **Stohnvar** |
| Terres des Gigantomorphes | `town_coldhollow` | Coldhollow | **Khaldhol** |
| Terres des Gigantomorphes | `hamlet_fernhill` | Fernhill | **Vernhild** |
| Terres des Gigantomorphes | `hamlet_draketon` | Draketon | **Dhraegtun** |
| Terres des Gigantomorphes | `town_stonebridge` | Stonebridge | **Shtenbrak** |
| Terres des Gigantomorphes | `town_fellwatch` | Fellwatch | **Fhelvakt** |
| Terres des Gigantomorphes | `town_ile_ashwick` | Deepbrook | **Dyprokh** |
| Territoires des Marches et côte nord-est | `ville_moorgate` | Moorgate | **Mhorgad** |
| Territoires des Marches et côte nord-est | `ville_dunfold` | Dunfold | **Dhunfal** |
| Territoires des Marches et côte nord-est | `ville_ashcroft` | Ashcroft | **Askhrof** |
| Territoires des Marches et côte nord-est | `ville_haywick` | Haywick | **Hayvekh** |
| Territoires des Marches et côte nord-est | `town_0112` | Westmoor | **Vestmhor** |
| Territoires des Marches et côte nord-est | `town_0113` | Northgate | **Nhorgast** |
| Territoires des Marches et côte nord-est | `town_0117` | Greyhaven | **Grhaevan** |
| Territoires des Marches et côte nord-est | `town_0134` | Deepmoor | **Dhemorr** |
| Territoires des Marches et côte nord-est | `town_0135` | Runecroft | **Runhkar** |
| Territoires des Marches et côte nord-est | `highfall` | Highfall | **Hagfhal** |
| Territoires des Marches et côte nord-est | `farwatch` | Farwatch | **Farvhenn** |
| Marche de l'Est / Baronnie de Moorks | `shadowfen` | Shadowfen | **Shaddrek** |
| Marche de l'Est / Baronnie de Moorks | `town_0115` | Ebonvale | **Ebhrazul** |
| Marche de l'Est / Baronnie de Moorks | `town_0126` | Duskmere | **Dhazkmer** |
| Marche de l'Est / Baronnie de Moorks | `town_0127` | Nightward | **Nakhtvar** |
| Marche de l'Est / Baronnie de Moorks | `town_0131` | Blackmoor | **Vlakmorh** |
| Marche de l'Est / Baronnie de Moorks | `hamlet_0201` | Nightfield | **Nykhfeld** |
| Marche de l'Est / Baronnie de Moorks | `hamlet_0196` | Grimfen | **Ghrimfeth** |
| Marche de l'Est / Baronnie de Moorks | `town_0136` | Shadehold | **Shezhold** |
| Via Magna et Rivage des Géants (centre-est) | `horker` | Harrowdale | **Harrodh** |
| Via Magna et Rivage des Géants (centre-est) | `hamlet_0205` | Arcanefield | **Arkhanyra** |
| Via Magna et Rivage des Géants (centre-est) | `town_0132` | Rivercross | **Rhivkhar** |
| Via Magna et Rivage des Géants (centre-est) | `town_0133` | Hillwatch | **Hilvakh** |
| Via Magna et Rivage des Géants (centre-est) | `town_riverfold` | Riverfold | **Ryvaldh** |
| Via Magna et Rivage des Géants (centre-est) | `town_greyfield` | Greyfield | **Grhavelt** |
| Via Magna et Rivage des Géants (centre-est) | `hamlet_dustfield` | Dustfield | **Dhuzvelt** |
| Confins du Midi (sud) | `crossroads` | Crossroads | **Khrozrad** |
| Confins du Midi (sud) | `clearwater` | Clearwater | **Klehrwath** |
| Confins du Midi (sud) | `town_0114` | Southport | **Suthvarn** |
| Confins du Midi (sud) | `town_0118` | Saltwick | **Saelvik** |
| Confins du Midi (sud) | `town_0120` | Coldport | **Kholdvar** |
| Confins du Midi (sud) | `hamlet_0193` | Frosthollow | **Frhozhol** |
| Confins du Midi (sud) | `hamlet_0146` | Millend | **Mhillenz** |
| Confins du Midi (sud) | `hamlet_0217` | Claybury | **Khlaybur** |
| Confins du Midi (sud) | `hamlet_thistle_creek` | Thistle Creek | **Thysskar** |

**Remplacements** : 3 401 (lore 2 137, master 360, `carte_export.json` 64, LORE_BD.md 726 avant cette section,
ROYAUMES.md 10, `generate_city_services.py` 10, `WorldGenTests.cpp` 91, `Terrain.cpp` 3). **Registre** : 1 entrée v1.0.93.

**Contrôles** : aucun des 88 anciens noms hors alias, notes v1.0.93 et exceptions ci-dessus ; aucun identifiant ajouté
ni supprimé (lore, master, `carte_export.json`) ; services : 121 villes, 1242 PNJ inchangés (`generate_city_services.py`,
`validate_city_services.py`, `--check`) ; `world_gen_tests`, `world_places_tests`, `start_locations_tests` verts.

### 16.23 Noms à vérifier, hameaux nains et description d'Harrodh (v1.0.94)

`[DÉCISION]` du propriétaire (12/11/2026, lot 22) sur la section « À vérifier » de la liste du 11/11/2026 (§16.22).
Même méthode que la v1.0.93 : mots entiers (seul « Kendrhir Vale » est remplacé, jamais « Kendrhir » seul), ancien nom
en tête du champ `alias` de la fiche `villes`, note `[DÉCISION] (v1.0.94)`, ancien nom dans `source` du master, alias
dans `carte_export.json`, identifiants inchangés. Copies `lune-noire-data-v18.json` et `-v19.json` non modifiées.

| Identifiant | Ancien nom | Nouveau nom | Motif |
|---|---|---|---|
| `kendrhir_vale` | Kendrhir Vale | **Kendrhir** | La BD dit Kendrhir `[BD-T1]` ; « Vale » était un ajout anglais |
| `ville_forteresse_naine_heureux_t11` | Forteresse Naine d'Heureux (master : Forteresse d'Heureux) | **Forteresse naine d'Heusgly** | Cartouche `[BD-T11 p.36]` « l'ancienne forteresse naine d'Heusgly » (§7.1, §8.1) |
| `hamlet_kohlbrand` | Kohlbrand | **Kholbrakh** | Noms ni français ni anglais |
| `hamlet_eisenkehl` | Eisenkehl | **Ysenkhal** | Noms ni français ni anglais |

- **Kendrhir** : vérifié avant renommage, `kendrhir_vale` **est** la cité des Grands Mages du T1, en reconstruction
  (master `state` « reconstruction », notes `[BD-T1]`, `zone_kendrhir`, raids et quêtes du sac). Aucune autre fiche ni
  ville « Kendrhir » (lore, master, `carte_export.json`) : renommage sans fusion. Le libellé de bâtiment testé par
  `world_gen_tests` devient « (Kendrhir) ».
- **Heusgly** : dérivés renommés (« Forteresse d'Heusgly », « forteresse naine d'Heusgly », route 000155
  « Route Village Fantôme ↔ Forteresse d'Heusgly », « Ghrunke Dash, Heusgly »). Gardés : la note `[À VÉRIFIER BD-T11]`
  qui rappelle l'ancienne lecture « d'Heureux » et l'adjectif « Heureux d'être envoyé en ambassade » (personnage).
- **Kholbrakh, Ysenkhal** : dérivés renommés (« Le Convoi de Kholbrakh », route « Ysenkhal – Vozmarkh », « nains
  d'Ysenkhal »…) ; identifiants `hamlet_kohlbrand`, `hamlet_eisenkehl`, `quest_nains_est_gd_convoi_de_kohlbrand` et PNJ
  `pnj_hamlet_*` inchangés.
- **Gardés** (registre, sans renommage) : peuple « Les Hauts Elfes » (`faction_hauts_elfes`) ; Grakhul, Thokrul, Gharzuk,
  Ghazrak (`hameau_grakhul`, `hamlet_thokrul`, `hamlet_gharzuk`, `lieu_camp_de_guerre_ghazrak`) ; Les Nuées, La Légion
  infernale, Les Légions Impériales ; Marn (`hameau_marn`, master).
- **Nhorvaël** (`hamlet_0166`) reste **elfe** : la fiche n'avait ni faction ni race elfe (master `humains`/`neutre`, PNJ
  humains). Corrigé : `faction_control` `faction_hauts_elfes` (comme Ghwenaëth et Faernilh, hors de la Forêt elfique),
  master `race` « elfes », `faction` « elfe », 5 PNJ de service régénérés en hauts elfes (mêmes identifiants). Case
  N018_E009 et région (Territoires orcques, province Territoires des Marches, v1.0.92) inchangées.
- **Harrodh** (`horker`, N004_E009) : la description du master (comté de George d'Horkher, BD-T6) est remplacée par
  celle de sa fiche (cité marchande, étape de la Via Magna, route 000120 ; bois, gibier, miel, sel gemme) ; `source`
  corrigée (`[GD]`). La vraie **Horkher** (`city_horkher`, N006_E014, Marche) a sa propre entrée : description complétée
  (comté de George d'Horkher au nord de Moork, cartes BD-T6 p.35, 37), `source` `[BD] BD-T6`. Faction master de
  `horker` (`empire_hynn`, héritée de la même confusion) non modifiée : à confirmer.

**Remplacements** : 230 (lore 169, master 9, `carte_export.json` 1, LORE_BD.md 39 avant cette section, ROYAUMES.md 1,
`WorldGenTests.cpp` 11). **Registre** : 5 entrées v1.0.94 (Kendrhir, Heusgly, hameaux nains, noms gardés et Nhorvaël,
Harrodh/Horkher).

**Contrôles** : aucun ancien nom hors alias, notes et registre v1.0.94, §16.22 et exceptions ci-dessus ; aucun identifiant
ajouté ni supprimé (lore hors registre, master, `carte_export.json`) ; services : 121 villes, 1242 PNJ
(`generate_city_services.py`, `validate_city_services.py`, `--check`) ; `world_gen_tests`, `world_places_tests`,
`start_locations_tests` verts.

### 16.24 Placement manuel des villes et des lieux (v1.0.95)

`[DÉCISION]` du propriétaire (10/11 puis 12/11/2026, lot 23) : « Les villes, petites villes et hameaux ne sont pas
obligatoirement au milieu des cellules ; je veux les placer moi-même dans l'éditeur, et le jeu doit suivre ces
positions » (« tu places, le jeu suit »). Ce lot livre l'**outil** : **aucune ville ni aucun lieu n'est déplacé**
(toutes les positions sont à `null`), le monde généré est identique.

**Unité et format** (les mêmes du lore au générateur) : **mètres depuis le centre de la case** de 10 km, **X vers
l'est, Z vers le sud** (repère global du master ; le sud est vers le bas de la carte de l'éditeur), au plus
**±4300 m** par axe (le plateau aplani d'une capitale, ~300 m de rayon, reste dans la case : le générateur ne
traite une ville que dans la cellule de sa case). Choix : c'est déjà l'unité des décalages de POI (`offset_x_m`,
v1.0.72) et des massifs, aucune conversion côté jeu ; `null` = comportement actuel (centre de la case ou site
choisi par le générateur), `0, 0` = exactement au centre. Arrondi au mètre dans l'éditeur.

| Étape | Où | Champ |
|---|---|---|
| Lore (source) | `lune-noire-data.json`, fiches `villes` et `lieux` | `position_x_m`, `position_z_m` (`null` par défaut, ajoutés aux 121 villes et 294 lieux) |
| Master | `world_master.json`, `cities` et `pois` | `"position": { "x_m": …, "z_m": … }` (absente = automatique) |
| Générateur | `tools/world_gen` (`WorldMaster.cpp`, `Terrain.cpp`) | ville / POI posé exactement là, plateau aplani autour |

Les anciens `coord_x` / `coord_y` des villes (coordonnées de grille héritées de la v18, 7 villes renseignées, lus
par aucun outil) ne sont **pas** réutilisés : ils restent tels quels, l'éditeur ne les affiche plus.

**Chaîne lore → master → générateur** : aucun script ne recopiait les villes du lore vers le master (les deux sont
tenus à la main par les PR). Nouveau script `tools/lore/sync_positions.py` (`--check` : nouvelle étape du workflow `lore-city-services.yml`, déclenché aussi par `world_master.json`) :
le lore est la source ; une position du lore est écrite dans `position` du master (avec la case de la fiche si elle a
changé), une position `null` retire `position`. Correspondance : ville = même identifiant (116 villes) ; lieu
`lieu_x` = POI `poi_x`, sinon même nom dans la même case, sinon une petite table (portes des Enfers, lieux du T1,
temple de Methraton) : 232 POI. 47 fiches sans entrée au master (5 villes, 42 lieux) : une position posée y est
signalée et ignorée. Refus : position hors de la case, ville ancrée sur un relief (`reliefs` : Vaerdhun, Vharholdt),
deux fiches pour la même entrée. Édition chirurgicale du master (une ligne `position` après `cell`), contrôle
qu'aucune autre clé ne change. Le générateur refuse aussi ces cas (`position` hors ±4300 m, ville d'un relief).

**Générateur** : ville à position → centre = centre de la case + position, sans recherche de site (même pour une
ville de départ), plateau calculé comme avant (relevé au-dessus de la mer, avertissement si la position est dans
l'eau) ; routes, bâtiments, PNJ, départs (`start_locations.json`) suivent le centre. POI à position → posé exactement
là, ni écarté de la ville de sa case ni des autres POI (`offset_*` ignorés) ; les POI automatiques s'écartent de lui.
Lave des Enfers : distance comptée depuis la position.

**Éditeur** (`lune-noire-editor.html` et sa copie identique `-v20`) :

- Carte : chaque ville et chaque lieu à position est dessiné à sa position (un lieu à position a son propre
  marqueur et son nom ; les autres gardent le marqueur commun de la case) ; les routes rejoignent la ville ou le lieu
  d'extrémité à sa position ; info-bulle au survol (nom, type, case, position).
- Mode **« ✥ Déplacer »** (bouton ou touche **D**) : glisser-déposer d'une ville ou d'un lieu, dans sa case ou vers
  une autre case ; la case visée est encadrée et l'info-bulle donne la case et la position. Vers une autre case : case
  de la fiche (et `anchor_tile`), région et province reprises de la nouvelle case, ponton du port suivi s'il était
  dans l'ancienne case ; les routes qui citent la fiche ne sont pas retracées (le message en donne le nombre). Hors
  carte : refusé. Position ramenée à ±4300 m. Clic simple : ouvre la fiche.
- **Annuler** (bouton ou **Ctrl+Z**) : dernier déplacement, puis les précédents (pile de 100), case, région,
  province, position, port compris.
- Formulaires ville, lieu et éditeur de cellule : champs « Position X (m, est) » et « Position Z (m, sud) », vides =
  automatique ; refus d'un seul champ rempli ou d'une valeur au-delà de ±4300 m. Cartes des villes et des lieux :
  « 📐 X … · Z … ». Import JSON de villes : positions gardées. Export : positions gardées (nombre ou `null`), aucun
  autre champ touché.
- Fonctions ajoutées ou modifiées documentées (rôle, paramètres, effets de bord), règle de CLAUDE.md.

**Notice : déplacer une ville ou un lieu.**

1. Ouvrir l'éditeur, charger `lune-noire-data.json`, section **Carte** ; zoomer (×4 ou plus conseillé).
2. Cliquer **✥ Déplacer** (ou touche **D**) ; le curseur devient une main.
3. Glisser la ville ou le lieu à sa place (dans sa case ou une autre) ; **Ctrl+Z** ou **↶ Annuler** si besoin. Pour
   une valeur exacte : clic simple sur le marqueur, champs Position X / Z (mètres depuis le centre de la case).
4. **Exporter** le JSON et le remplacer dans le dépôt (les deux copies `lune-noire-data.json` et `-v20.json`), puis
   lancer `python3 tools/lore/sync_positions.py` (recopie au master) et régénérer le monde (CI). Dans une case à
   plusieurs lieux sans position, le marqueur commun déplace le premier ; recommencer pour le suivant.

**Preuve « monde inchangé »** : générateur avant et après (même master, `--cells N003_W009,N001_W010,N010_W016` :
hameau de départ, Lhynn à site cherché, Sanctuaire des Brisants décalé) : les 34 fichiers écrits sont identiques
octet pour octet (sha256) ; empreinte des centres et plateaux de toutes les villes, de tous les POI et lacs du
continent identique. `world_gen_tests` le vérifie aussi sur des sites relevés avant la modification.

**Tests** : `world_gen_tests` (`TestPlacementManuelV1095` : sans position, sites v1.0.94 de Lhynn, Altenberg,
Vaerdhun, Orhendal et de trois POI ; master temporaire où Altenberg et le temple de Methraton ont une position :
posés à 1 m près, plateau urbain aplani, autres villes et POI inchangés, `null` admis ; refus au-delà de 4300 m et
pour une ville de relief), `world_places_tests`, `start_locations_tests` verts. `sync_positions.py` testé sur une
copie (écriture, `--check`, retour à `null`, refus d'une ville de relief). Éditeur testé avec Playwright (Dys glissée
dans sa case puis vers N005_W008, région et province suivies, valeurs dans le formulaire et l'export, Calvaire des
pèlerins glissé puis annulé au bouton, deux Ctrl+Z : export final identique à l'export initial ; aucune erreur
JavaScript). **Registre** : 1 entrée v1.0.95. **Services** : 121 villes, 1242 PNJ inchangés.

**Limites** : routes du lore (cases) et services non retouchés par un déplacement ; une ville déplacée dans une
autre case garde ses routes du lore vers l'ancienne case (à reprendre) ; le master n'est mis à jour que par
`sync_positions.py` (une ville sans position dont la case change dans le lore n'est pas recopiée) ; villes de relief
non déplaçables ; lieux des Enfers (`carte`) hors de cette carte. Constat hors lot : l'export de l'éditeur perdait
déjà, avant la v1.0.95, `alternance` / `rule` de 12 arbres de compétences et convertit au chargement quelques
chaînes en listes (`game_design`, `hydrography`, `regles_transverses`) : à corriger dans un lot dédié.

### 16.25 Export de l'éditeur sans perte de données (v1.0.96)

Correction demandée par le propriétaire (12/11/2026) du constat de la v1.0.95 (§16.24) : l'export de l'éditeur
perdait `alternance` de 12 arbres de compétences (`skill_trees`) et `rule` de l'un d'eux, et le chargement
changeait des types (chaînes et objets mis en listes) dans `game_design`, `hydrography` et `regles_transverses`.

**Causes.** (1) `buildExportSchema()` réécrit chaque collection connue champ par champ (`skill_trees` : seulement
`class_id`, `branches`, `skills`) : tout champ non listé disparaît, et des valeurs par défaut s'ajoutent (`variants: []`
de deux classes). (2) `sanitizeDb()` parcourait tout le fichier et mettait en liste toute valeur d'une clé de sa liste
(`notes`, `terrain`, `services`…), où qu'elle soit : `terrains_principaux[].terrain` (chaîne) d'une règle,
`rivers[].source.notes` (chaîne) de l'hydrographie, `grille.tailles.*.services` (objet) de `game_design`. (3) Le
formulaire de ville, au renommage, régénérait l'identifiant (`autoGenId`), retirait le service `cimetiere` (absent de
sa liste), ajoutait `anchor_tile` et une quinzaine de champs descriptifs vides.

**Correction, générale** (`lune-noire-editor.html` et sa copie identique `-v20`) :

- Au chargement, l'éditeur garde le fichier tel que lu et la normalisation calculée juste après. À l'export, une
  **fusion à trois voies** (`mergeExportValue`) ne retient de la normalisation courante que ce qui a changé depuis le
  chargement ; tout le reste revient du fichier d'origine : champs inconnus de l'éditeur, types, ordre des clés.
  Objet modifié : fusion clé par clé (une clé retirée par l'utilisateur disparaît, une clé perdue par la
  normalisation revient) ; tableau modifié : éléments appariés par `id` (ou `class_id`), sinon par index, sinon par
  égalité. Vaut pour toute collection présente ou future, sans liste de champs à tenir.
- `sanitizeDb()` ne parcourt plus que les collections tableaux (et `cross_rules`), sur deux niveaux (champs d'une
  fiche et de ses sous-objets directs) ; seule une chaîne non vide (ou `null`) devient une liste, jamais un objet ni
  une chaîne vide. Sur `lune-noire-data.json`, le chargement ne change plus aucun type.
- Formulaire de ville : l'identifiant n'est plus régénéré quand on renomme une fiche existante (tous les formulaires,
  `autoGenId`) ; services hors liste gardés dans leur ordre ; `anchor_tile` et le ponton ne suivent la case que si elle
  change ; aucun champ vide ajouté (aussi pour le formulaire de lieu).
- **Aucun champ d'horodatage** n'est écrit à l'export (`meta` restitué tel quel). Seule différence possible avec le
  fichier : un flottant entier (`1.0`) est écrit `1` par JavaScript (même valeur JSON) ; l'export n'est donc pas
  octet pour octet celui de `json.dumps`, d'où la comparaison en JSON profond.

**Test d'aller-retour** `tools/lore/test_editor_roundtrip.py` (Playwright, Chromium sans affichage, ~3 s) : charge
le fichier, vérifie que le chargement ne change aucun type ni ne retire de champ, exporte sans modification (différence
vide attendue), renomme Dys par son formulaire et exporte (seule `villes[…].name` change). Comparaison stricte des types
(chaîne contre liste, booléen contre nombre), entier et flottant de même valeur égaux. Aucune écriture dans le dépôt.

```
pip install playwright && python3 -m playwright install chromium   # une fois
python3 tools/lore/test_editor_roundtrip.py                          # code de sortie 0 = OK
python3 tools/lore/test_editor_roundtrip.py --editeur legacy/world-builder-html/lune-noire-editor-v20.html \
        --donnees legacy/world-builder-html/lune-noire-data-v20.json
```

Avant la correction : 79 différences à l'aller-retour (12 arbres, 52 `terrain`, 8 `services`, 4 `source.notes`,
2 `variants`) et 18 au renommage ; après : 0 et 0, sur les deux copies. **CI** : le workflow `lore-city-services.yml`
ne lance que du Python standard (~10 s) et Playwright n'y est pas installé (navigateur à télécharger, ~150 Mo) ;
l'étape n'est pas ajoutée, le test se lance à la main après toute modification de l'éditeur.

**Données** : aucune fiche modifiée ; `meta.version` 1.0.96, registre : 1 entrée. **Services** : 121 villes,
1242 PNJ inchangés.

### 16.26 Tracé des routes à la souris et routes qui suivent les villes (v1.0.97)

Demande du propriétaire (12/11/2026) : tracer et modifier les routes dans la carte de l'éditeur ; validé : quand
une ville change de case, ses routes la suivent. Outil seulement : **aucune route, ville ni ligne maritime n'est
modifiée** dans ce lot (`meta.version` 1.0.97, registre : 1 entrée).

**Mode « 〰 Tracer »** (bouton ou touche **R**, `lune-noire-editor.html` et sa copie identique `-v20`) :

- **Créer** une route, un sentier ou une route maritime (`road`, `path`, `sea_route` de `route_types`, choisis dans
  la barre du mode) : clic sur une ville ou un lieu (départ), clics sur les cases du chemin, clic sur la ville ou le
  lieu d'arrivée. Les cases entre deux clics éloignés sont ajoutées (pas en diagonale puis en ligne droite) : les
  `waypoints` restent continus (8 voisines), comme les 59 tracés du lore. Format écrit : celui des routes existantes
  (`id` numérique suivant, `from_/to_place`, `from_/to_ville_id`, `from_/to_lieu_id`, `description`, `notes`,
  `waypoints`).
- **Modifier** : clic sur une route pour la sélectionner (noir, poignées blanches ; extrémités carrées) ; glisser un
  point le déplace (le tracé est recousu) ; glisser un segment insère un point ; **Alt+clic** ou clic droit sur un
  point le supprime (pas les extrémités). Une extrémité glissée sur une autre case reprend la ville ou le lieu de
  cette case (sinon jonction). Le type de la route sélectionnée se change dans la barre.
- **Embranchement** : **Maj+clic** sur une route part du point de cette route le plus proche ; la nouvelle route
  est une jonction au format du lore (comme 000155 qui part de 000079 en S007_E006 : `from_place` = case de la route
  hôte, `from_ville_id` et `from_lieu_id` vides), description « Embranchement de la route … en … ». Un point de la
  route hôte glissé ailleurs emmène les embranchements qui partaient de son ancienne case (si plus aucune route n'y
  passe).
- **Supprimer** : bouton « 🗑 Supprimer la route » de la barre (ou ✕ de la liste), confirmation dans une boîte
  modale HTML (`confirmDelete`), pas de `confirm()` natif ; les embranchements qui en partent sont signalés et gardés.
- **Annuler** : Ctrl+Z ou « ↶ Annuler », pile **commune** avec le mode Déplacer (100 actions ; chaque action
  sauvegarde routes, lignes maritimes et fiches touchées et les restaure en place). Pendant un tracé, Ctrl+Z et
  Retour arrière retirent le dernier point ; Échap abandonne ; Entrée ou double-clic termine sur la dernière case.

**Routes qui suivent une ville déplacée** (mode « ✥ Déplacer », quand la fiche change de **case**) :

- chaque route, sentier ou route maritime qui cite la ville (`from_/to_ville_id`, ou le lieu si l'extrémité n'a pas
  de ville) et dont l'extrémité était sur l'ancienne case passe sur la nouvelle : `from_place` / `to_place` et
  premier / dernier waypoint ; si la nouvelle case ne touche pas le point voisin, des cases de raccord sont insérées
  (une seule pour un déplacement d'une case) ; si le tracé passait déjà par la nouvelle case, la boucle est coupée ;
- **ponton** : chaque arrêt de la ville dans `db.sea_lines` (`stops[].ponton_cell`) et `port.ponton_cell` passent sur
  la case navigable la plus proche de la nouvelle position de la ville (centre de case + position manuelle ;
  `navigable_terrains` de la ligne, sinon côte, mer peu profonde, mer profonde) ; `port.vers_cell` est décalé
  d'autant ; les routes maritimes de la ville partent ou arrivent à ce ponton (premier / dernier waypoint) ;
- une extrémité qui citait la ville sans être sur son ancienne case n'est pas touchée (message) ; un déplacement dans
  la même case ne change ni routes ni ponton. Le message donne le nombre de routes suivies et le nouveau ponton.

Exemple du test : Brenhaval (N017_W010, deux lignes maritimes et un port) glissée en N017_W011 → route 000214
`N017_W011, N017_W012, N017_W013` (boucle coupée) ; pontons N016_W011 (mer peu profonde, la plus proche) ; route
maritime 000221 `N016_W011, N016_W010 (raccord), N016_W009, …` ; 000223 `N016_W011, N017_W010 (raccord), N018_W010,
N019_W010`.

**Notice : tracer une route.**

1. Charger `lune-noire-data.json`, section **Carte**, zoomer (×4 ou plus) ; cliquer **〰 Tracer** (ou touche **R**).
2. Choisir le type dans la barre (Route terrestre, Sentier, Route maritime).
3. Cliquer la ville ou le lieu de départ, puis les cases du chemin (les cases entre deux clics sont ajoutées), puis
   la ville ou le lieu d'arrivée : la route est créée et sélectionnée. Pour un **embranchement**, commencer par
   **Maj+clic** sur la route existante.
4. Retoucher : glisser un point, glisser un segment (nouveau point), Alt+clic ou clic droit (retirer un point) ;
   **🗑 Supprimer la route** puis « Supprimer » dans la boîte ; **Ctrl+Z** pour revenir en arrière.
5. **Exporter** le JSON et remplacer les deux copies (`lune-noire-data.json` et `-v20.json`) ; relancer les contrôles
   du lore (`generate_city_services.py --check`, `validate_city_services.py`, `sync_positions.py`). Le générateur
   (`tools/world_gen`) ne lit pas les routes du lore : il trace ses propres routes entre les villes du master par
   recherche de chemin ; une route tracée ici reste une donnée du lore (tracé de référence).
   **v1.0.105** : lancer aussi `tools/lore/sync_routes.py` ; le générateur suit désormais ces tracés (§16.34).

**Fonctions** ajoutées ou modifiées documentées (rôle, paramètres, effets de bord), règle de CLAUDE.md :
`cartePushUndo`, `carteUndo`, `carteFollowPlace`, `carteRouteSetEnd`, `carteNearestNavigableCell`,
`carteNormalizeWaypoints`, `carteTrace*`, `drawCarteTrace`, `carteApplyPlacement`, `carteSetMode`, `deleteRoute`…

**Test** `tools/lore/test_editor_routes.py` (Playwright, ~10 s ; `--captures <chemin>` écrit un GIF et un PNG) :
sentier Thrival → Lhantarn par deux clics (raccord N021_W012), point glissé, point inséré, point supprimé, tracé
continu ; embranchement depuis la route vers Duzhmoroth (jonction aux ids vides) ; suppression par la boîte HTML
puis Ctrl+Z ; Brenhaval déplacée (routes, routes maritimes, pontons suivis ; export intermédiaire : seuls `routes`,
`sea_lines` et Brenhaval changent) ; 6 Ctrl+Z, puis export identique à l'original (test d'aller-retour de §16.25) ;
aucune erreur console. Les deux copies de l'éditeur passent les deux tests.

**Limites** : les cases de raccord vont en ligne droite sans regarder le terrain (une route maritime peut couper une
pointe de terre, une route traverser la mer) : à retoucher avec le mode Tracer ; un ponton suit la ville vers la case
navigable la plus proche, pas forcément la plus logique ; le mode n'édite pas `description` ni `notes` d'une route
(formulaires existants à reprendre) ; routes du lore non lues par le générateur ; l'ancien mode « Créer une
route » (deux clics, ligne droite) est gardé.

### 16.27 Vérification complète de la sauvegarde de l'éditeur (v1.0.98)

Demande du propriétaire (12/11/2026) : « Assure-toi que l'export (sauvegarde) AU COMPLET fonctionne correctement. »
Outil seulement : **aucune donnée de lore modifiée** (`meta.version` 1.0.98, registre : 1 entrée).

**Chemins d'écriture de l'éditeur** (`lune-noire-editor.html` et sa copie identique `-v20`) : 28 fonctions
d'enregistrement (`saveFaction`, `saveClass`, `saveCompanion`, `saveRace`, `savePlaceTypes`, `saveLieu`, `saveVille`,
`saveExploit`, `saveQuestV2`, `saveMount`, `saveRaid`, `saveRegion`, `saveCellEdit`, `saveWeapon`, `saveServerCommand`,
`saveLoot`, `saveDialogue`, `saveCreature`, `saveTimelineEvent`, `saveSkillTree`, `saveRule`, `saveMeta`, `savePersonV2`,
`saveZone`, `saveLoreEditor`, `saveCompetence`, `saveRegle`, `saveRoute` ; `saveQuest` et `savePerson` renvoient aux
versions V2) ; 21 suppressions (`delete*`, boîte de confirmation HTML) et `deleteRule` ; éditions en ligne (libellé et
couleur des tomes, branches et compétences de l'arbre dans sa modale, types de lieux) ; carte : modes Déplacer et Tracer
(pile Ctrl+Z commune), ancien mode « Créer une route » ; import de villes (JSON collé, `confirmVilleImport`), fusion de
deux fiches (`executeMerge`), import d'un ancien JSON « BD » (`importV05`) ; `scaffoldAllSkillTrees`. Une seule sortie :
« Exporter JSON » (`exportJSON`) ; ni export partiel, ni CSV, ni sauvegarde automatique ou `localStorage`.

**Bugs trouvés et corrigés** (test `tools/lore/test_editor_forms.py`, avant → après) :

- **Formulaires** : « Enregistrer » sans rien modifier faisait 2 866 différences à l'export sur les 2 274 fiches des
  21 formulaires de fiches, enregistrées une à une : valeur absente des listes déroulantes remplacée par la première
  option ou vidée (type des compagnons, exploits, butins, zones ; rareté des butins ; faction des villes et lieux ; catégorie des règles ; école des compétences ;
  difficulté des créatures ; type, `ref_type`, `ref_id` de la chronologie ; faction, race des PNJ et dialogues…), champs
  non affichés supprimés (quêtes : `counter_quest_*`, `estimated_duration`, `rewards.*` ; raids : `rewards.*`), types
  changés (difficulté des raids 5 → "normal", `prerequisite` liste → chaîne), champs vides ajoutés, tomes réordonnés,
  `anchor_tile` réécrit sur la case, `familiar_families[].creature_ids` réordonné, `meta.canon` perdu.
  **Correction générale** : à l'ouverture d'un formulaire (`openModal`, `renderMeta`), l'éditeur calcule ce que le
  formulaire non modifié enregistrerait (« base » : la fonction d'enregistrement est appelée en mode capture et
  s'arrête à `formCapture`, avant toute écriture) ; à l'enregistrement, seule la différence base → saisie est appliquée
  à la fiche d'origine (`formMerge`, ou `formApply` pour un objet modifié en place : lore, meta, cellule), avec la
  fusion à trois voies de l'export (`mergeExportValue`). Un champ non touché garde valeur, type et place ; un champ vidé
  par l'utilisateur l'est vraiment. Liste blanche `FORM_CAPTURE_SAVES` : une fonction d'enregistrement non prévue n'est
  jamais appelée à l'ouverture. Création : champs vides qu'aucune fiche de la collection ne porte retirés (`formNew`).
- **Personnage** : le champ « Personnalité » écrasait aussi `description` ; il n'écrit plus que `personality` (à la
  création, `description` = personnalité comme avant).
- **Ville / lieu** : une case nouvelle (ou une création) donne sa `province` à la fiche, comme le mode Déplacer.
- **Export** : (1) la base de l'export partageait des objets avec `db` (`lore`) : une modification en place n'était jamais
  exportée (copie profonde) ; (2) un champ que la normalisation ne liste pas (couleur d'un tome, `region_id` d'un exploit…)
  n'était pas exporté : la fiche normalisée garde désormais tous les champs de la fiche ; (3) un champ absent du fichier
  n'est pas ajouté vide ; (4) une fiche dont l'identifiant est renommé reste appariée à son original.
- **Format du fichier** : l'export écrivait `1` au lieu de `1.0` (1 861 flottants entiers) et mettait en tête les clés
  numériques (`materiaux_butin` : 6001…6006 avant `_comment`). Il est maintenant **identique octet pour octet** au
  fichier du dépôt quand rien n'a changé : `json.dumps(indent=2, ensure_ascii=False)` (`pyJsonStringify`), UTF-8,
  caractères accentués non échappés, sans retour à la ligne final ; le fichier chargé est relu par `pyJsonParse` qui garde
  l'écriture des flottants et l'ordre des clés. Le fichier exporté remplace directement `lune-noire-data.json` et `-v20`.
- **Carte, Ctrl+Z** : annuler un déplacement restaurait toute la fiche (et toutes les routes) dans l'état d'avant, donc
  défaisait aussi une édition faite ensuite par un formulaire (nom de la ville déplacée). L'état « après » de chaque
  action est figé (`carteSealUndo`) et l'annulation ne défait que ce que l'action a changé (`carteUndoMerge`).
- **Import de villes** : une mise à jour remplaçait la fiche entière (services, port, région, `anchor_tile` perdus) ;
  seuls les champs non vides de l'import sont appliqués, notes réunies.

**Test** `tools/lore/test_editor_forms.py` (Playwright, ~4 min ; `--rapide` : 3 fiches par formulaire, ~1,5 min) :
format octet pour octet ; **toutes** les fiches de chaque formulaire enregistrées sans modification (2 274 fiches,
23 arbres, 20 règles de `cross_rules`, 371 cellules dont toutes celles avec ville, points importants ou province, types
de lieux, lore, meta) : `db` et export inchangés, base capturée pour chaque fiche ; un champ modifié (nom ; branche d'un
arbre, libellé et couleur d'un tome, région d'un exploit, rivière d'une cellule, texte d'une règle, ère du lore, source
des métadonnées) sur la fiche la plus riche, la plus pauvre et la première : seul ce chemin change, puis export identique
une fois la valeur remise ; création d'une fiche par formulaire puis suppression ; suppression de la fiche la plus citée
de chaque collection ; séquence mixte (Tracer, Déplacer Brenhaval, renommage par le formulaire, rivière d'une cellule,
2 Ctrl+Z : seuls le nom et la cellule changent) dont le fichier passe `validate_city_services.py`,
`generate_city_services.py --check` et `sync_positions.py --check` ; import partiel d'une ville ; aucune erreur console.
Les deux copies de l'éditeur passent ce test, `test_editor_roundtrip.py` et `test_editor_routes.py`.

```
python3 tools/lore/test_editor_forms.py            # code de sortie 0 = OK
python3 tools/lore/test_editor_forms.py --rapide
python3 tools/lore/test_editor_forms.py --editeur legacy/world-builder-html/lune-noire-editor-v20.html \
        --donnees legacy/world-builder-html/lune-noire-data-v20.json
```

**Limites** : 147 dialogues, 9 événements de chronologie et 3 règles transverses ont un nom vide dans les données :
l'éditeur refuse de les enregistrer tant qu'un nom n'est pas saisi (rien n'est perdu) ; les suppressions laissent les
références orphelines (ex. 1 172 citations de `race_human`, 239 de `faction_black_moon`) : l'éditeur ne les signale ni ne
les nettoie ; une ville créée n'a ni `taille` ni `service_npcs` tant que `generate_city_services.py` n'est pas relancé
(sans `--check`) ; une région créée sans type choisi n'a pas de `type` ; dans un champ liste modifié (cases à cocher), une
valeur inconnue des cases (ex. type de monture hors liste) n'est pas reprise ; fusion de deux fiches (`executeMerge`) et
import BD non testés en détail (actions volontaires qui réécrivent la fiche) ; l'écriture exacte des flottants suppose
un navigateur récent (Chrome, Edge ou Firefox actuels) ; Playwright n'est pas dans la CI (test à lancer à la main).

**Fonctions** ajoutées ou modifiées documentées (règle de CLAUDE.md) : `formCaptureBase`, `formCapture`, `formMerge`,
`formApply`, `formNew`, `pyJsonParse`, `pyJsonStringify`, `pyNumberText`, `PyJsonNum`, `_objKeys`, `_keepKeyOrder`,
`placeCellProvince`, `carteSealUndo`, `carteUndoMerge`, `mergeExportValue`, `buildExportSchemaBrut`,
`rememberExportSource`, `exportJSON`, `openModal`, `closeModal`, `toast`, `renderMeta`, toutes les fonctions `save*`
ci-dessus, `confirmVilleImport`, `carteUndo`, `carteAfterEdit`, `deleteRoute`.

### 16.28 Calques de la carte de l'éditeur (v1.0.99)

Demande du propriétaire (12/11/2026, lot 26) : afficher ou masquer des informations sur la carte de l'éditeur.
Outil seulement : **aucune donnée de lore modifiée** (`meta.version` 1.0.99, registre : 1 entrée).

**Panneau « Calques »** (`lune-noire-editor.html` et sa copie identique `-v20`), en colonne à gauche de la carte ; il
remplace la barre « Filtres » (ses 7 clés gardent leur nom et leur valeur par défaut). Cases à cocher groupées, légende
de chaque calque actif sous les cases, info-bulle au survol de chaque élément (marqueur, ou case pour les calques de
fond). L'état est **mémorisé dans le navigateur** (`localStorage`, clé `lcdlln-editeur-carte-calques-v1`, lu et écrit
sous `try/catch` : sans stockage, valeurs par défaut) ; ce sont des préférences d'affichage, jamais écrites dans le
JSON exporté.

| Groupe | Calque (clé) | Défaut | Donnée lue | Rendu |
|---|---|---|---|---|
| Fond | Régions du hors-série (`regions`) | inactif | `cells[].region_id` | couleur de fond, nom au centre des cases de la région |
| Fond | Provinces (`provinces`) | inactif | `cells[].province` | contour pointillé blanc, nom au centre |
| Fond | Niveaux de référence (`niveaux`) | inactif | voir ci-dessous | dégradé vert → jaune → rouge → violet (milieu de la fourchette), étiquette « 18-28 » à partir du zoom ×3, hachures = non renseigné |
| Fond | Densité (`densite`) | inactif | villes + lieux + quêtes ancrées par case | 4 paliers (1, 2-3, 4-6, 7+), nombre au centre |
| Fond | Cases jouables (`jouables`) | inactif | `generated_cells` de `world_master.json` | teinte cyan et bord de la zone jouable |
| Fond | Lacs & rivières, Îles | actifs | inchangés | inchangés |
| Lieux | Villes (`villes`) + sous-filtre **par taille** (`villes[].taille`) | actif, toutes | | |
| Lieux | Lieux remarquables (`lieux`) + sous-filtre **par type** (`lieux[].type`) | actif, tous | | grottes et entrées secrètes exclues |
| Lieux | Points importants (`poi`) | actif | | inchangé |
| Réseau | Routes, sentiers, routes maritimes (`routes`) | actif | | inchangé |
| Contenu | Quêtes (`quetes`) | inactif | `quests[].source_lore` | pastille bleue (nombre) ; survol : tracé des étapes |
| Contenu | Raids (`raids`) | inactif | `raids[]` | losange rouge, « niv. N » (boss) ou « zone a-b » |
| Contenu | Balises de danger (`balises`) | inactif | notes « Balisage du danger » des cases (v1.0.85+), lieux-balises | triangle jaune |
| Contenu | Peuples lointains (`peuples`) | inactif | `factions[].territory.direction` et `.comptoir` | flèche vers le bord de la carte, anneau doré du comptoir |
| 🔒 Secret | Dragons et grottes de Xygga (`dragons`) | **inactif à chaque ouverture** | lieux à `entree_cachee` dans une case où chasse un dragon boss mondial | étoile rouge, nom ; info-bulle : dragon et niveaux |
| 🔒 Secret | Entrées ophidiennes (`ophidiens`) | **inactif à chaque ouverture** | lieux à `entree_cachee` dans une case d'une créature `faction_ophidiens` | losange vert |

Les calques secrets ne sont jamais mémorisés actifs ; leurs lieux (11 grottes, 3 entrées) ne sont plus dessinés par le
calque « Lieux remarquables » (avant ce lot, ils l'étaient) ; une balise dont la menace cite un dragon ou les
Ophidiens n'en donne le texte que si le calque secret correspondant est coché. L'Entrée des Abysses (cachée, mais sans
dragon ni Ophidien) reste un lieu ordinaire.

**Règles de calcul** (`carteBuildLayers`, recalculé à chaque rendu de la carte et après chaque action) :

- **Niveaux** : région de départ d'une faction (`game_design.depart.region`, 1-10) > province de la case > région de la
  case. Les niveaux **ne sont pas un champ du lore** : ils sont écrits dans des notes (`regle_bestiaire_echelles`,
  `rule_niveaux_par_faction`, notes des provinces, §16.14 à §16.21). L'éditeur les reprend dans une table
  (`CARTE_NIVEAUX_REF`, 20 régions et provinces, source citée dans l'info-bulle). Sans repère : **Royaume des nains du
  sud** (cœur hors départ de Drakhenhal, 52 cases) et **Royaume d'Hishtarland** (20) : 72 cases hachurées « non
  renseigné ». Royaume des nains de
  l'est : 10-30 déduit de « 10-20 puis 18-30 » (v1.0.89). **Proposition** : un champ `niveau_ref: [min, max]` sur les
  fiches `regions`, que l'éditeur lirait à la place de la table.
- **Quêtes ancrées** : villes et lieux cités dans `source_lore` qui ont une case ; une quête compte sur chaque case
  qu'elle touche ; son tracé relie ces villes et lieux dans l'ordre de la fiche (les `steps` sont du texte libre, sans
  lieu). 72 quêtes sur 192 ont au moins un ancrage (les 106 « ancrées » du §16.14 comptaient aussi les ancrages par
  région ou par zone, non situables sur une case).
- **Raids** : case de `location_ville_id` (ville ou lieu), sinon lieu ou note de case qui cite l'identifiant du raid :
  23 placés, 15 sans case. **Niveau** : `level_max` du boss qui cite le raid, sinon « boss N » écrit dans la fiche ;
  connu pour 6 raids seulement, dont 5 placés (`raids` n'a pas de champ niveau) ; sinon le niveau de référence de la zone est affiché.
- **Balises** : 16 cases (notes « Balisage du danger ») et 9 lieux-balises (bornes, cairns, stèles).
- **Peuples lointains** : 12 directions, 4 comptoirs (Brenhaval, Altenberg, Hishtarland, Ryvaldh).
- **Densité** : villes + lieux (hors secrets) + quêtes ancrées ; le relevé v1.0.84 était hors dépôt, ce calque en
  reprend le principe.
- **Lieux par type** : les types existants (camp, ruines habitées, sanctuaire, donjon, passage, champ de bataille,
  autre, sans type…). **Pas de type « mine »** : les 6 mines du lore (Mine de Vharholdt, de la Traverse…) sont classées
  « autre », « donjon »… ; proposition : un type `mine_poi` dans `place_types`.

**Cases jouables** : voie choisie, la plus simple et sans toucher au lore : bouton **« Charger la carte du jeu… »** du
panneau, qui lit `game/data/world/royaumes/world_master.json` (289 `generated_cells`), garde la liste dans le
navigateur (`lcdlln-editeur-cases-jouables-v1`) et active le calque. Les corridors des départs (`AddStartCorridors`
du générateur) ne sont pas dans `generated_cells` : non montrés. Recopier la liste dans le lore aurait demandé un champ
de plus à tenir synchronisé.

**Performance** (Chromium sans affichage, rendu forcé, médiane de 5) : `drawCarte` avec les seuls calques historiques
×2 13 ms, ×6 44 ms, ×12 121 ms ; avec **tous** les calques ×2 27 ms, ×6 70 ms, ×12 171 ms. Le déplacement est le
défilement natif du conteneur (aucun redessin) ; un changement de zoom redessine une fois. Survol : 0,2 ms en médiane,
0,4 ms au 95e centile (aucun redessin du canvas : le tracé des quêtes est un calque SVG au-dessus).

**Notice : utiliser les calques.**

1. Charger `lune-noire-data.json`, section **Carte** ; le panneau « Calques » est à gauche.
2. Cocher les calques voulus ; ouvrir « par taille » / « par type » pour masquer des villes ou des lieux.
3. Pour les cases jouables : **📂 Charger la carte du jeu…**, choisir `game/data/world/royaumes/world_master.json`
   (une fois : la liste est gardée dans le navigateur ; recharger après une régénération du master).
4. Survoler un marqueur pour son détail ; survoler une pastille de quête affiche le tracé de ses étapes (numérotées).
5. Calques 🔒 **Secret** : à cocher seulement pour la conception (pas en partage d'écran avec des joueurs) ; ils sont
   décochés à chaque ouverture de l'éditeur.

**Test** `tools/lore/test_editor_layers.py` (Playwright, ~15 s ; `--captures <chemin>` écrit 4 PNG) : défauts (secrets
inactifs, grottes absentes), chargement du master, chaque case cochée puis décochée, chaque sous-filtre (15 types de
lieux, 7 tailles), grottes et entrées présentes seulement avec leur calque, niveaux d'une case de départ et de la poche
des Terres du Nord, survol d'une quête (info-bulle et tracé SVG, effacé à la sortie), info-bulles raid, balise, peuple,
niveau, état retrouvé après rechargement (secrets désactivés), `localStorage` qui lève une exception, mesures de
performance, export identique octet pour octet, aucune erreur console. Les deux copies passent ce test,
`test_editor_roundtrip.py`, `test_editor_routes.py` et `test_editor_forms.py --rapide`.

**Fonctions** ajoutées ou modifiées documentées (règle de CLAUDE.md) : `carteLayersLoad`, `carteLayersSave`,
`carteJouablesLoad`, `carteJouablesFrom`, `carteBuildLayers`, `carteNiveauColor`, `carteDensiteColor`,
`carteVilleVisible`, `carteLieuVisible`, `drawCarteCellLayers`, `drawCarteLayerBorders`, `carteLayerText`,
`drawCarteLayerMarkers`, `carteHitLayer`, `carteCellLayerTip`, `carteTipLayerExtra`, `carteQuestOverlay`,
`carteLayersLegendHTML`, `carteLayersPanelHTML`, `carteToggleSub`, `carteLoadMaster`, `carteToggleFilter`,
`carteComputeGeo`, `renderCarte`, `drawCarte`, `carteOnHover`, `carteTipHTML`.

**Limites** : niveaux tirés d'une table de l'éditeur (à tenir à jour tant qu'il n'y a pas de champ structuré) ; niveau
relatif à la faction (`rule_niveaux_par_faction`) non représenté ; étapes de quête = villes et lieux cités, pas les
`steps` ; aux petits zooms, les étiquettes se chevauchent (noms des peuples, des provinces) ; carte des Enfers hors de
cette carte.

### 16.29 Fiches complètes : niveaux, étapes de quête, mines, formulaires (v1.0.100)

Lot 27, demande du propriétaire (12/11/2026) : que les données structurées existent et soient éditables dans
l'éditeur, au lieu de vivre dans des notes de texte. **Aucune valeur inventée** : les champs ajoutés ne reprennent
que des repères déjà inscrits ; ailleurs ils restent `null` ou vides. `meta.version` 1.0.100, registre : 6 entrées
(une par point). Aucun identifiant supprimé ; master, générateur et C++ inchangés.

**1. Niveau de référence** — champ `niveau_ref` `{min, max}` (ou `null`) sur les 29 fiches `regions` et les 38 `raids`.

- Régions et provinces : 21 renseignées, d'après la table `CARTE_NIVEAUX_REF` de l'éditeur v1.0.99 (§16.28, elle-même
  sourcée par les notes, `regle_bestiaire_echelles` et §16.14 à §16.21) et la décision v1.0.71 pour les Enfers (1-10,
  départ de la Légion infernale, sans case sur le continent). `null` (8) : Royaume des nains du sud (cœur hors départ),
  Royaume d'Hishtarland, Empire du Jade, Empire Tharque, La Grande Plaine, Terra Secunda (aucun repère) ; Première
  Province de l'Empire et Province de Northind (provinces sans repère propre : le calque prend celui de leur région
  parente, 10-30, comme en v1.0.99).
- Raids : 5 renseignés d'après leur « niveau conseillé » (v1.0.73 – v1.0.74) : Mine de la Traverse 10-15, Tertre des Rois
  Noyés 45-50, Grottes des Naufrageurs 50-55, Tanière du Jarl 55-60, Dévoreur des Brumes 60. `null` (33) : tous les
  autres ; `raid_t12_01_porte_des_enfers` n'a qu'un boss de niveau connu (Hécatonchire 60-70, fiche de la créature),
  que le calque affiche toujours mais qui n'est pas recopié comme niveau conseillé.
- Éditeur : le calque Niveaux lit `niveau_ref` des fiches ; la table n'est plus qu'un **secours** pour un fichier
  antérieur (fiche sans le champ). Résultat case par case identique à la v1.0.99 (1 239 cases renseignées, 72 non
  renseignées), vérifié par le test. Formulaires de région et de raid : deux champs min / max (vide = non renseigné ;
  fourchette incomplète, inversée ou hors 1-100 refusée) ; le formulaire de raid rappelle le boss qui cite le raid. Le
  calque Raids affiche `niveau_ref` d'abord, sinon le boss, sinon la zone. Badges « Niv. » sur les cartes de régions
  et de raids.

**2. Niveaux par faction** — champ optionnel `niveau_par_faction` `{faction_id: {min, max}}` sur les régions, **vide
partout** (principe décidé en v1.0.78, détail à définir). Formulaire de région : tableau faction → min / max (ajout par
liste des factions, retrait ✕). Calque Niveaux : sélecteur « Faction » sous la case à cocher (« Référence » par défaut,
mémorisé dans le navigateur) ; pour la faction choisie, sa valeur (province, puis région) prime sur la région de départ et
sur `niveau_ref`.

**3. Étapes de quête situées** — champ `etapes_struct` sur les 192 quêtes : liste ordonnée de
`{texte, cell?, ville_id?, lieu_id?, pnj_id?}` ; le texte des étapes (`steps`) est **gardé tel quel**. Pré-remplissage
déterministe : une quête reçoit une étape par ligne de `steps` (même texte) dès qu'au moins une étape cite **exactement une**
ville, un lieu ou un PNJ existant (nom exact, mots entiers, la citation la plus longue l'emporte sur une citation incluse,
ou identifiant, ou identifiant de case) ; seules ces étapes reçoivent une référence (`ville_id` 123, `lieu_id` 83,
`pnj_id` 73) ; les étapes à plusieurs citations ou sans citation restent sans référence. 121 quêtes pré-remplies, 71 avec
`etapes_struct` vide. Formulaire de quête : éditeur « Étapes situées » (texte, listes ville / lieu / PNJ, case avec
liste, ↑ ↓ ✕, « + Étape », « Reprendre le texte des étapes ») ; étape sans texte ou case inconnue refusée. Calque
Quêtes : étapes situées en priorité (case explicite > lieu > ville > ville du PNJ s'il n'en a qu'une placée ; numéro du
tracé = rang de l'étape), sinon villes et lieux de `source_lore` comme avant. **Quêtes plaçables : 72/192 avant,
117/192 après** (97 par leurs étapes). Limites : beaucoup d'étapes citent un PNJ sans ville unique (Wismerhill, Pile-ou-Face…)
ou plusieurs lieux ; à compléter à la main dans le formulaire.

**4. Type « mine »** — `mine_poi` (« Mine », losange brun) ajouté à `place_types` ; 8 lieux reclassés (nom ou description
explicites) : Mine de Vharholdt, Mine de la Traverse, Mine de soufre abandonnée, Galerie naine abandonnée, Mine de fer
abandonnée, Puits de mine inondé (avant `open_dungeon_poi`), Puits des Apprentis (`open_dungeon_poi`, « mine de cuivre en
activité ») et Galeries effondrées de la Vieille Veine (`ruins_settlement`, « galeries d'une veine de fer épuisée »).
Non reclassés : carrières (des géants, des forçats, de la plaine aride), puits d'eau, relais des convois de minerai,
Fosses aux vers, Château de la Mort (forteresse aux mines d'esclaves). **Master** : les POI correspondants gardent leur
`kind` (`salle` pour 6, `ruine` pour la Vieille Veine ; Vharholdt n'a pas de POI) : le `kind` décrit la forme générée,
pas l'usage, et le générateur ne lit pas le type de lieu du lore (vérifié par le test) ; aucun changement du master ni du
C++, pas de nouvelle génération.

**5. Formulaires** — faction : bloc repliable « Fiche détaillée » (identité visuelle, dirigeants, structure militaire,
politique, territoire avec comptoir, fiche du peuple lointain ; `game_design` en JSON, invalide refusé, vide = retiré) ;
un sous-objet `null` reste `null` tant qu'aucun champ n'est saisi ; clés inconnues gardées. Race : accès aux classes
(`class_access`, avant non éditable) et notes de chaque affiliation. PNJ : champ « Description » (avant seulement à la
création). Toutes les clés des fiches `factions` (dont les 12 peuples lointains, les Ophidiens et les Hwakhari),
`races` et `persons` (dont la hiérarchie des Enfers) ont désormais un champ ; enregistrement sans perte (v1.0.98).

**6. Suppression** — la boîte HTML de suppression (21 collections, et désormais `deleteRule`, qui supprimait sans
demander) affiche le nombre de références à l'identifiant ailleurs dans le fichier, par collection (même définition que
`test_editor_forms.py` : valeurs chaîne égales à l'identifiant), ou « Aucune référence » ; « Annuler » ne change rien.
Les références ne sont pas nettoyées.

**Notice : niveaux et étapes.**

1. Charger `lune-noire-data.json`. **Régions** → ✎ : « Niveau de référence » (min, max) ; « Niveaux par faction » :
   choisir une faction, « + Faction », saisir min et max. **Raids** → ✎ : « Niveau conseillé ».
2. **Carte** → cocher « 📶 Niveaux de référence » ; liste « Faction » : « Référence » ou une faction (ses valeurs
   priment).
3. **Quêtes** → ✎ : « Étapes situées » ; « ⇣ Reprendre le texte des étapes » crée une étape par ligne du champ
   « Étapes » ; choisir ville, lieu, PNJ ou case ; ↑ ↓ pour l'ordre. Le survol d'une pastille du calque Quêtes montre le
   tracé numéroté.
4. **Exporter JSON** et remplacer les deux copies ; relancer les contrôles du lore.

**Test** `tools/lore/test_editor_fiches.py` (Playwright, ~20 s ; `--captures <chemin>` écrit le formulaire de quête et
celui de région) : valeurs des champs ajoutés, calque Niveaux identique à la table v1.0.99 et secours, formulaires de
région (niveau, refus, niveau par faction et sélecteur du calque) et de raid, éditeur d'étapes (ajout, listes, case,
ordre, suppression, refus, tracé numéroté, `steps` inchangé), quêtes plaçables, mines (formulaire, sous-filtre, POI du
master, générateur), formulaires de faction / race / PNJ (couverture des clés, modifications ciblées, 515 fiches
enregistrées sans modification), suppression (références comptées, Annuler, `deleteRule`), export final identique octet
pour octet, aucune erreur console. Les deux copies passent ce test, `test_editor_roundtrip.py`,
`test_editor_routes.py`, `test_editor_layers.py` et `test_editor_forms.py` (complet et `--rapide`).

**Fonctions** ajoutées ou modifiées documentées (règle de CLAUDE.md) : `niveauTxt`, `niveauParse`, `niveauFromInputs`,
`niveauInputsHTML`, `renderRegionNpf`, `regionNpfAdd`, `regionNpfRead`, `carteRegionNiveau`, `carteQuestEtapesPath`,
`carteNiveauFactionHTML`, `carteSetNiveauFaction`, `questEtapeOptions`, `questEtapeInfo`, `renderQuestEtapes`,
`questEtapeSet`, `questEtapeAdd`, `questEtapeDel`, `questEtapeMove`, `questEtapesFromText`, `questEtapesRead`,
`questEtapesCheck`, `factionSubFieldsHTML`, `factionSubRead`, `factionDetailHTML`, `affilNotesSet`, `addRaceClass`,
`renderRaceClassList`, `ficheReferences`, `confirmDeleteRef`, `deleteRule`, `openRegionForm`, `saveRegion`,
`openRaidForm`, `saveRaid`, `saveQuestV2`, `openFactionForm`, `saveFaction`, `openRaceForm`, `renderAffilList`,
`saveRace`, `savePersonV2`, `carteBuildLayers`, `carteQuestOverlay`, `carteLayersLoad`, `carteLayersSave`.

**Limites** : `niveau_par_faction` reste à remplir (décision de détail attendue) ; 8 régions et 33 raids sans niveau ;
71 quêtes sans étape située et 24 pré-remplies sans étape plaçable (PNJ sans ville unique, villes ou lieux sans case) ;
une case explicite l'emporte sur la ville ou le lieu de la même étape ; références orphelines signalées, pas nettoyées ;
Playwright hors CI.

### 16.30 Îlots de la Via Magna rattachés aux Territoires orques (v1.0.101)

**Décision du propriétaire (12/11/2026)** : six cases qui ne formaient que des îlots de la Via Magna au milieu des
Territoires orques (cases de route forcées en Via Magna au v1.0.92, §16.21) passent aux **Territoires orques** :
N003_E011 (Shezhold), N004_E012, N005_E013, N005_E014, N004_E014 et N006_E014 (Horkher).

Les villes (Horkher, Shezhold) et les lieux de ces cases suivent leur case. Aucune case n'est ouverte ni fermée ;
le terrain et la carte du jeu ne changent pas.

### 16.31 Derniers îlots de régions et de provinces (v1.0.102)

Recherche automatique des îlots (régions ou provinces coupées du reste) après le §16.30 ; deux cas, tranchés par le
propriétaire (12/11/2026) :
- **S009_W008** : case de côte séparée du reste d'Hishtarland par la mer → **Royaume Drach**.
- **Forêt des Lutins** : S001_E005 à S001_E007 ne touchaient la province qu'en diagonale → **S001_E008** (forêt) entre
  dans la province, désormais d'un seul tenant.

### 16.32 Niveaux, niveaux par faction, ancrages et fiches complétés (v1.0.103)

Lot 28 du propriétaire (12/11/2026) : compléter les données manquantes du lore, en autonomie. Tout ce qui est
proposé ici est **`[GD]` à valider** (note sur chaque fiche) ; les rattachements déduits sont `[INFÉRÉ]`. Aucun
identifiant supprimé ; terrain, cases, villes et PNJ de service inchangés (1242). `meta.version` 1.0.103, registre :
6 entrées (une par point). Script reproductible hors dépôt : `apply.py` (appliqué au fichier v1.0.102).

**1. Harrodh** (`horker`, N004_E009). La case est dans la **Via Magna** (cœur de la région, pas dans les îlots
passés aux Territoires orques en v1.0.101 : ceux-ci concernaient Shezhold et Horkher). La Via Magna est une route
impériale : « postes impériaux, villes ou caravansérails tous les 30 km », « il n'est pas rare de voir des légions
passer » `[HS]` ; Harrodh porte le maître de poste du courrier impérial (`quest_via_magna_gd_courrier_imperial`,
v1.0.87). **Décision `[GD]` : Harrodh reste à l'Empire** — `empire_hynn` au master (inchangé ; seule la `source` cite
la décision) et désormais `faction_control = faction_empire` au lore (vide avant). La valeur du master venait d'une
confusion avec Horkher ; elle est gardée parce qu'elle est cohérente avec la région. Les PNJ de service ne changent
pas (`faction_empire` n'est pas une clé de race du générateur de services). Voisins à l'est (Shezhold, Nakhtvar, péage
de N004_E012) : Lune Noire — Harrodh est la dernière cité impériale du tronçon vers Moork.

**2. Niveaux de référence** (`niveau_ref`) des régions et provinces qui n'en avaient pas :

| Région / province | Niveau | Raison |
|---|---|---|
| Royaumes des nains du sud (`royaumes_des_nains_du_sud`) | 10-30 | cœur du royaume hors départ de Drakhenhal : même repère que l'autre royaume nain (Nains de l'est 10-30) ; voisins Val de Suthvarn 18-28, Confins 22-34, Tsaroth 20-40 ; la nécropole de Der Hem Shelbem (40-56) et les coulées du volcan (55-70) restent des zones fortes balisées (v1.0.86) |
| Royaume d'Hishtarland (`region_hishtarland`) | 25-40 | royaume naval indépendant du sud-ouest, après le Val de Suthvarn (18-28) et avant le Royaume Drach (30-56) ; le raid de l'île d'Hishtarland ouvre les Abysses de la baie, dont les raids prennent ce repère (case de mer sans région) |
| 1ère Province de l'Empire (`region_premiere_province_empire`) | 10-22 | province du cœur de l'Empire (Altenberg, Dis) autour du départ de Dawnmere (1-10), comme la côte sud de Lhynn (12-22, v1.0.90) ; plus bas que le haut du repère de sa région (10-30) |
| Province de Northind (`region_northind`) | 12-24 | province frontalière brûlée au T8, voisine du départ de Syllaërin (1-10) et de la Forêt elfique (10-30) : début du repère de sa région |
| La Grande Plaine (`region_grande_plaine_bataille_t10`) | 45-55 | champ de la Grande Bataille du T10, sans case (hors de la carte du continent) : contenu de fin de campagne, sous le volcan (55-70) |
| Empire du Jade (`region_empire_jade`) | null | contenu d'extension |
| Empire Tharque (`region_empire_tharque`) | null | contenu d'extension |
| Terra Secunda (`region_terra_secunda`) | null | contenu d'extension |
| Les Enfers (`region_enfers_t00`) | 1-10 (confirmé) | décision du propriétaire du 09/11/2026 (v1.0.71, §15.8) : « Région de départ des Enfers (Légion infernale) : 9 cellules, niveau 1 à 10 sauf boss et abords des portails » |

Toutes les cases terrestres ont maintenant un niveau (calque de l'éditeur : 0 case hachurée au lieu de 72).

**Raids** : 31 niveaux proposés, 2 à `null` (Empire du Jade, extension) ; les 5 niveaux de la v1.0.100 sont gardés.
Règle `[GD]` : (a) boss connu (créature dont `raid_id` est le raid, ou boss qui le cite) → `[niveau max − 5, niveau max]` ;
(b) sinon zone du raid (province, sinon région de sa case ; raid sans case : zone de son nom) : `L = min + (max − min) × f`,
f = 0,25 / 0,5 / 0,75 / 1 pour les difficultés 2 / 3 (et « normal » ou vide) / 4 / 5, au moins `min + 5`, +5 pour
3 équipes ou plus, fourchette `[L − 5, L]` ; (c) planchers des raids de fin d'histoire, contenu fort balisé
(décision v1.0.78) : Héroïque 45, Légendaire 50, Mythique 55, Apocalyptique 60. Contrôle : la règle (b) redonne la
Mine de la Traverse (10-15). Abysses (case de mer sans région) : zone d'Hishtarland, région d'accès (le raid de
l'île les débloque).

| Raid | Niveau | Base |
|---|---|---|
| `raid_succube_marais` | 17-22 | zone Forêt des Lutins 14-24, difficulté 4, 2 équipe(s) |
| `raid_demons_village_fantome` | 17-22 | zone Forêt des Lutins 14-24, difficulté 4, 2 équipe(s) |
| `raid_bataille_oracle` | 15-20 | zone Via Magna 10-30, difficulté 3, 2 équipe(s) |
| `raid_garundel` | 10-15 | zone Via Magna 10-30, difficulté 2, 2 équipe(s) |
| `raid_bataille_dis_t4` | 11-16 | zone 1ère Province de l'Empire 10-22, difficulté 'normal', 2 équipe(s) |
| `raid_bataille_tsaroth_t5` | 45-50 | zone Baronnie de Moorks 18-45, difficulté 5, 3 équipe(s) |
| `raid_assaut_horkher_t6` | 33-38 | zone Territoires orcques 18-45, difficulté 4, 2 équipe(s) |
| `raid_pillage_marches_t1` | 1-6 | zone Territoires des Marches 1-15, difficulté 2, 1 équipe(s) |
| `raid_sac_kendrhir_t1` | 38-43 | zone Terres des Gigantomorphes 30-56, difficulté 3, 1 équipe(s) |
| `raid_grande_bataille_kendrhir_t1` | 51-56 | zone Terres des Gigantomorphes 30-56, difficulté 5, 2 équipe(s) |
| `raid_grande_marche_lune_noire_t9` | 45-50 | zone Baronnie de Moorks 18-45, difficulté 5, 3 équipe(s) |
| `raid_plaine_altenberg_t4` | 11-16 | zone 1ère Province de l'Empire 10-22, difficulté 3, 2 équipe(s) |
| `raid_campagne_vassaux_t4` | 10-15 | zone Via Magna 10-30, difficulté 2, 1 équipe(s) |
| `raid_invocation_methraton_t7` | null | extension (Empire du Jade) |
| `raid_bataille_necropolis_jade_t7` | null | extension (Empire du Jade) |
| `raid_bataille_der_hem_shelbem_t8` | 50-55 | zone Royaumes des nains du sud 10-30, difficulté 'Légendaire', 2 équipe(s) ; plancher 50 des raids « Légendaire » (contenu fort balisé, décision v1.0.78) |
| `raid_siege_northind_t8` | 45-50 | zone Province de Northind 12-24, difficulté 'Héroïque', 2 équipe(s) ; plancher 45 des raids « Héroïque » (contenu fort balisé, décision v1.0.78) |
| `raid_t00_armee_ghorghor` | 3-8 | zone Terres du Nord — Château en Ruine 1-15, difficulté '', 2 équipe(s) |
| `raid_grande_bataille_plaine_t10` | 55-60 | zone La Grande Plaine 45-55, difficulté 'Mythique', 2 équipe(s) ; plancher 55 des raids « Mythique » (contenu fort balisé, décision v1.0.78) (raid sans case : zone déduite du nom ou de la région) |
| `raid_assaut_palais_lhynn_t10` | 50-55 | zone Terres de l'empereur 10-30, difficulté 'Légendaire', 2 équipe(s) ; plancher 50 des raids « Légendaire » (contenu fort balisé, décision v1.0.78) |
| `raid_bataille_finale_lhynn_t11` | 50-55 | zone Terres de l'empereur 10-30, difficulté 'Légendaire', 2 équipe(s) ; plancher 50 des raids « Légendaire » (contenu fort balisé, décision v1.0.78) |
| `raid_dzoraks_marais_maudits_t11` | 50-55 | boss creature_dzorak_marais_t11 (raid_id ou boss qui cite le raid) niveau 55 |
| `raid_t12_01_porte_des_enfers` | 65-70 | boss creature_hecatoncheire_t12 (raid_id ou boss qui cite le raid) niveau 70 |
| `raid_t13_bataille_finale_moork` | 60-65 | zone Terres de l'empereur 10-30, difficulté 'Apocalyptique', 2 équipe(s) ; plancher 60 des raids « Apocalyptique » (contenu fort balisé, décision v1.0.78) |
| `raid_mordrek_t14` | 50-55 | boss creature_gigantomorphe (raid_id ou boss qui cite le raid) niveau 55 |
| `raid_marches_est_t14` | 17-22 | zone Marche de l'Est 15-28, difficulté '', 2 équipe(s) (raid sans case : zone déduite du nom ou de la région) |
| `raid_orques_greldinard_t14` | 27-32 | zone Territoires orcques 18-45, difficulté '', 2 équipe(s) (raid sans case : zone déduite du nom ou de la région) |
| `raid_t01_gd_defense_kendrhir` | 38-43 | zone Terres des Gigantomorphes 30-56, difficulté 3, 1 équipe(s) |
| `raid_t01_gd_contre_grande_bataille` | 51-56 | zone Terres des Gigantomorphes 30-56, difficulté 5, 2 équipe(s) |
| `raid_ile_hishtarland` | 28-33 | zone Royaume d'Hishtarland 25-40, difficulté 3, 1 équipe(s) |
| `raid_abysses_temple_englouti` | 40-45 | zone Royaume d'Hishtarland 25-40, difficulté 5, 3 équipe(s) |
| `raid_abysses_antre` | 35-40 | zone Royaume d'Hishtarland 25-40, difficulté 5, 2 équipe(s) |
| `raid_coeur_du_volcan` | 61-66 | boss creature_lave_volcan (raid_id ou boss qui cite le raid) niveau 66 |

**3. Niveaux par faction.** Règle `[GD]` (note de `rule_niveaux_par_faction` et `mechanique_jeu`) :

1. Île de la Trêve : même niveau pour toutes les factions (décision v1.0.74).
2. Région ou province qui contient le départ de la faction : niveau de référence (le carré 3×3 du départ reste 1-10).
3. Sans faction maîtresse, maître allié, neutre ou relation inconnue : niveau de référence.
4. Maître **ennemi** : territoire « de faction » : min = max(référence min + 5, **20**), max = min(70, max(référence max + 5,
   min + 5)) — on n'y entre pas avant le niveau 20 (« à partir du niveau 20 du joueur beaucoup de choses changent », v1.0.78).

Relations : blocs de `game_design.faction_relations` (Empire : Lumière, Justice, Serpent, avec l'Empire de Hynn ; Lune
Noire : Lune Noire, Dzorak, Légions impériales, Hauts Elfes ; Nains et Chevaliers-Dragons alliés entre eux, neutres avec
les blocs, ennemis des Elfes ; Elfes neutres avec l'Empire) ; Hors-La-Loi (statut acquis) ennemis de tous ; Archimages
et Légion infernale, absents de la matrice : neutres. Aucune alliance inventée. Maître d'une région : faction dont
`region_id` / `region_ids` la cite, sinon faction qui tient ses villes, sinon aucun ; une province prend le maître de sa
région sauf faction propre. Champ rempli pour 24 fiches (11 régions du hors-série, Île de la Trêve, 12 provinces) × 12
factions jouables ; vide pour les 5 régions sans case. Valeurs **différentes de la référence** (territoire ennemi) :

| Région / province | Référence | Maître | Factions en territoire ennemi (niveau) |
|---|---|---|---|
| Terres des Gigantomorphes | 30-56 | aucun (terres sauvages des géants) | — |
| Forêt elfique | 10-30 | Les Hauts Elfes (region_ids des Hauts Elfes) | Chevaliers-Dragons, Nains, Hors-La-Loi (20-35) |
| Territoires orcques | 18-45 | Dzorak (Orcs) (region_ids des Dzorak) | Chevaliers de la Lumière, Chevaliers de la Justice, Maison du Serpent, Hors-La-Loi (23-50) |
| Royaume des nains de l'est | 10-30 | Nains (region_ids des Nains) | Les Hauts Elfes, Hors-La-Loi (20-35) |
| Baronnie de Moorks | 18-45 | La Lune Noire (toutes ses villes à la Lune Noire (Moork)) | Chevaliers de la Lumière, Chevaliers de la Justice, Maison du Serpent, Hors-La-Loi (23-50) |
| Via Magna | 10-30 | aucun (route commune (postes impériaux, villes neutres et de la Lune Noire)) | — |
| Royaumes des nains du sud | 10-30 | Nains (region_ids des Nains) | Les Hauts Elfes, Hors-La-Loi (20-35) |
| Royaume Drach | 30-56 | Chevaliers-Dragons (les Chevaliers-Dragons en interdisent l'accès [BD-T2]) | Les Hauts Elfes, Hors-La-Loi (35-61) |
| Terres de l'empereur | 10-30 | L'Empire de Lhynn (region_ids de faction_empire) | La Lune Noire, Dzorak (Orcs), Hors-La-Loi (20-35) |
| Territoires des Marches | 1-15 | aucun (seigneurs locaux des Marches, aucune faction jouable [BD-T1]) | — |
| 1ère Province de l'Empire | 10-22 | Chevaliers de la Lumière (region_id des Chevaliers de la Lumière) | La Lune Noire, Dzorak (Orcs), Les Légions Impériales, Hors-La-Loi (20-27) |
| Province de Northind | 12-24 | L'Empire de Lhynn (province impériale (région parente)) | La Lune Noire, Dzorak (Orcs), Les Légions Impériales, Hors-La-Loi (20-29) |
| Terres du Nord — Château en Ruine | 1-15 | aucun (aucune faction) | — |
| Marais Maudits (de Thenhart) | 40-56 | aucun (aucune faction) | — |
| Syzygie | 10-30 | Chevaliers de la Justice (region_ids des Chevaliers de la Justice) | La Lune Noire, Dzorak (Orcs), Les Légions Impériales, Hors-La-Loi (20-35) |
| Marche de l'Est | 15-28 | La Lune Noire (province de la Baronnie (région parente)) | Chevaliers de la Lumière, Chevaliers de la Justice, Maison du Serpent, Hors-La-Loi (20-33) |
| Royaume d'Hishtarland | 25-40 | aucun (royaume indépendant hors factions jouables) | — |
| Île de la Trêve | 45-60 | aucun (zone commune (décision v1.0.74)) | — |
| Terres désolées de Tsaroth | 20-40 | Nains (province naine (région parente)) | Les Hauts Elfes, Hors-La-Loi (25-45) |
| Désert de l'Oracle | 10-25 | aucun (Oracle neutre) | — |
| Forêt des Lutins | 14-24 | aucun (aucune faction) | — |
| Val de Suthvarn | 18-28 | Nains (province naine (région parente)) | Les Hauts Elfes, Hors-La-Loi (23-33) |
| Désert des Sels | 24-36 | Nains (province naine (région parente)) | Les Hauts Elfes, Hors-La-Loi (29-41) |
| Confins du Midi | 22-34 | Nains (province naine (région parente)) | Les Hauts Elfes, Hors-La-Loi (27-39) |

Éditeur (les deux copies) : avec une faction choisie dans le calque Niveaux, **le carré de départ de cette faction garde
1-10** avant sa valeur `niveau_par_faction` (sinon il aurait pris la référence de la région qui le contient) ;
`carteBuildLayers` (commentaire mis à jour) et la légende du calque. `test_editor_fiches.py` adapté aux données v1.0.103
(niveaux ajoutés, valeurs par faction, 0 case sans niveau, départ à 1-10 avec la faction choisie).

**4. Ancrages.** Quêtes plaçables (calque de l'éditeur) : **117 → 133 / 192**. Règle v1.0.85 / v1.0.100 : le nom, la
description ou les étapes citent un seul lieu situé (nom exact en mots entiers, ou nom sans sa parenthèse finale,
ex. « Camp de l'Oracle ») ; l'identifiant est ajouté à `source_lore` avec une note `[INFÉRÉ] (v1.0.103)`. Ancrées :

| Quête | Lieu | Case |
|---|---|---|
| `quest_village_fantome` (Le Village Fantôme du Marais) | `ville_village_fantome` | S003_E006 |
| `quest_apprentissage_hizin` (L'Apprentissage Psychique d'Hizin) | `kendrhir_vale` | N015_E012 |
| `quest_consultation_oracle_t3` (La Question de l'Oracle) | `ville_oracle_camp` | N000_E000 |
| `quest_bataille_oracle_camp_t3` (La Bataille du Camp de l'Oracle) | `ville_oracle_camp` | N000_E000 |
| `quest_der_hem_shelbem_t8` (La Vallée des Morts) | `ville_der_hem_shelsem` | S010_E010 |
| `quest_tresor_necropole_t8` (Le Trésor de Der Hem Shelbem) | `ville_der_hem_shelsem` | S010_E010 |
| `quest_prise_altenberg_t8` (La Prise d'Altenberg — Le Glaive de Justice) | `ville_altenberg` | N005_W012 |
| `quest_priere_archange_t8` (La Prière de l'Archange Gabriel) | `ville_altenberg` | N005_W012 |
| `quest_northind_en_flammes_t8` (Northind en Flammes) | `ville_northind` | N007_W005 |
| `quest_entrainement_magie_t8` (L'Apprenti Magicien de Moork) | `ville_moork` | S002_E015 |
| `quest_t13_01_victoire_etrange` (Une Victoire Etrange) | `ville_lhynn` | N001_W010 |
| `quest_t13_02_mobilisation_haazheel` (La Rage de la Lune Noire) | `ville_moork` | S002_E015 |
| `quest_resurrection_masse_t14` (La Résurrection de Masse) | `ville_lhynn` | N001_W010 |
| `quest_exode_vents_t14` (Les Vents Passent) | `ville_lhynn` | N001_W010 |
| `quest_volcan_1_ville_der_hem_shelsem` (Le Souffle du volcan — Der Hem Shelbem) | `ville_der_hem_shelsem` | S010_E010 |
| `quest_ile_gd_fil_des_ancetres` (Le Fil des Ancêtres) | `lieu_tertre_des_rois_noyes` | N019_W013 |

Écartées malgré une citation unique : `quest_traversee_armee_haazheel_t3` (Lhynn n'est que la destination de l'armée) ; `quest_conseil_guerre_imperial_t8` (Northind n'est que le but de la marche décidée au conseil) ; `quest_cles_northind_t8` (les clefs sont remises à l'Empereur, pas forcément à Northind).
Deux quêtes déjà plaçables par leurs étapes le deviennent aussi par `source_lore` grâce aux corrections d'identifiants
(point 6 : Horkher, fief de Garundel) : 90 quêtes ancrées sans les étapes situées (72 avant).

Raids placés : **23 → 32 / 38** : `location_ville_id` ajouté (Der Hem Shelbem, Northind, Lhynn ×3 dont
`raid_t13_bataille_finale_moork`, nommé « Bataille Finale de Lhynn » ; `lieu_abysses_baie` ×2, rattachement v1.0.85 qui
n'était qu'en note), identifiant orphelin `ville_horkher` → `city_horkher` (Assaut d'Horkher), note de la case de
Tbarak pour la Campagne des Marches (départ de la horde ; `location_ville_id` garde la région). Restent sans case :
`raid_invocation_methraton_t7`, `raid_bataille_necropolis_jade_t7`, `raid_grande_bataille_plaine_t10`, `raid_t12_01_porte_des_enfers`, `raid_marches_est_t14`, `raid_orques_greldinard_t14` (Jade : extension ; Grande Plaine : sans case ; Porte du T12,
Marche de l'Est et Greldinard : lieu non situé, décision v1.0.85).

**Quêtes encore non plaçables (59)**, à situer à la main (formulaire « Étapes situées ») :

- sans région ni lieu identifiable (lieu non nommé, mobile ou multiple, tomes 9-14 sans lieu) (39) : `quest_pacte_dzorak`, `quest_pyramide_volante`, `quest_teleporation_demoniaque`, `quest_loyaute_ghorghor`, `quest_iaun_reith`, `quest_rencontre_urmarcht_t3`, `quest_neuf_femmes_avant_transformation_t9`, `quest_rituel_seigneur_negation_t9`, `quest_grande_coalition_t9`, `quest_prince_hors_vivant_t8`, `quest_rituel_puissance_t8`, `quest_conseil_guerre_imperial_t8`, `quest_cles_northind_t8`, `quest_fratus_vassal_t8`, `quest_recrutement_chevaliers_dragons_t9`, `quest_dragons_princes_reponse_t10`, `quest_rituel_gemme_negation_t10`, `quest_preparation_grande_bataille_t10`, `quest_cadeaux_compagnons_t11`, `quest_dejouer_complot_tharque_t11`, `quest_t12_01_le_pere_retrouve`, `quest_t12_02_vengeance_urmacht`, `quest_t12_03_pretre_indesirable`, `quest_t12_04_oracle_assiege`, `quest_t12_05_fermer_la_porte`, `quest_t12_06_pyramide_archimages`, `quest_t12_07_conseil_imperial`, `quest_t13_03_anneaux_negation`, `quest_t13_04_consultation_oracle`, `quest_t13_05_invocation_methraton`, `quest_t13_06_seigneurs_negation_reunion`, `quest_t13_07_derniere_nuit`, `quest_secret_divinite_t14`, `quest_liberer_oracle_t14`, `quest_exode_preparer_t14`, `quest_exode_dernier_passage_t14`, `quest_exode_dragons_t14`, `quest_sept_epees_empereur`, `quest_audience_oracle_hs`.
- zone_cursed_forest (1) : `quest_foret_lutins_t3`.
- zone_marches (1) : `quest_traversee_armee_haazheel_t3`.
- Territoires des Marches (6) : `quest_apprendre_a_chasser_t1`, `quest_t01_gd_defendre_cite_marches`, `quest_t01_gd_eclaireur_marches`, `quest_t01_gd_voie_psychique`, `quest_t01_gd_deux_lames`, `quest_t01_gd_consulter_oracle`.
- Empire du Jade (6) : `quest_voyage_empire_jade_t7`, `quest_invocation_methraton_t7`, `quest_politique_jade_t7`, `quest_revelations_vents_t7`, `quest_rituel_soleil_noir_t7`, `quest_alliance_finale_jade_t7`.
- Les Enfers (1) : `quest_t00_jeu_cruel_intro`.
- Terres du Nord — Château en Ruine (5) : `quest_t00_gd_traque_origines`, `quest_t00_gd_butin_maigre`, `quest_t00_gd_apprendre_chasse`, `quest_t00_gd_joute_errante`, `quest_t00_gd_echo_invocation`.

**5. Fiches sans nom.** 147 dialogues, 9 événements de chronologie et 3 règles transverses reçoivent un nom descriptif
en français, écrit d'après leurs répliques, leurs notes et leur identifiant (ex. « Dialogue — L'Oracle et Wismerhill :
« Qui est mon père ? » (T3) », « Fratus brûle Northind et s'enfuit (T8) », « Prophétie de l'Oracle : les deux joueurs
perdront ») ; identifiants et contenu inchangés. Les 32 dialogues `dial_t10_NN`, vides et cités nulle part, sont
nommés « Dialogue du tome 10 n° NN (vide, à écrire) » ; 45 autres dialogues sans réplique (T6, T8, T9, T13) sont
nommés d'après leur identifiant et leurs notes. Plus aucune fiche sans nom : toutes sont enregistrables dans l'éditeur.

**6. Références orphelines.** `tools/lore/check_references.py` (Python standard, documenté) : 160 champs de référence
(table `REFERENCES`), identifiants connus = `id` des fiches de premier niveau, de `lore`, de `hydrography` et des
compétences des arbres ; valeurs de forme identifiant seulement ; cases des Enfers `enfers:<case>` acceptées. Exclus :
champs d'énumération (`type`, `category`, `tags`), `faction_control` (texte libre et clés du générateur de services :
`lune_noire`, `empire_humain`), registre des décisions. Sortie : une ligne par orpheline avec une suggestion difflib ;
`--strict` sort en erreur s'il en reste. Ajouté au workflow `.github/workflows/lore-city-services.yml` en **rapport non
bloquant** (il en reste).

Avant : 177 références orphelines. **Corrigées : 88** (ancien identifiant ou faute, une seule cible
possible ; note `[INFÉRÉ] (v1.0.103)` sur la fiche quand elle a des notes) :

| Ancien | Corrigé | Nombre |
|---|---|---:|
| `ville_horkher` | `city_horkher` | 10 |
| `faction_tharque` | `empire_tharque` | 10 |
| `faction_garde_noire` | `la_garde_noire` | 9 |
| `race_dragon_knight` | `chevaliers-dragons` | 8 |
| `companion_succubus_t3` | `hellavnnea_la_succube` | 8 |
| `zone_dis` | `dys` | 4 |
| `companion_hellavnnea` | `hellavnnea_la_succube` | 3 |
| `race_humain` | `race_human` | 3 |
| `ville_dis` | `dys` | 3 |
| `item_nepher` | `loot_nepher` | 2 |
| `item_bepher` | `loot_bepher` | 2 |
| `zone_garundel_fief` | `ville_garundel_fief` | 2 |
| `dragon_adult` | `dragon` | 2 |
| `race_giant` | `geants` | 2 |
| `faction_maison_taureau` | `maison_du_taureau` | 2 |
| `faction_maison_serpent` | `maison_du_serpent` | 2 |
| `faction_maison_oiseaux` | `maison_des_oiseaux_blancs` | 2 |
| `faction_archimages` | `les_archimages` | 2 |
| `item_wismerhill_sword_forged` | `loot_epee_wismerhill_forgee` | 1 |
| `item_regeneration_ring` | `loot_anneau_regeneration` | 1 |
| `zone_garundel_fief` | `zone_garundel_castle_base` | 1 |
| `dragon_juvenile` | `dragon` | 1 |
| `class_assassin` | `Assassin` | 1 |
| `region_baronnie_moork` | `baronnie_de_moorks` | 1 |
| `ville_ghrunkedash` | `ville_ghrunke_dash` | 1 |
| `classe_guerrier` | `class_warrior` | 1 |
| `classe_mage` | `class_mage` | 1 |
| `classe_archimage` | `Archimage` | 1 |
| `race_nain` | `race_dwarf` | 1 |
| `char_lucifer` | `char_lucifer_prince_tenebres` | 1 |

`zone_garundel_fief` n'est corrigé que là où la cible est sûre : `ville_ids` et `source_lore` → `ville_garundel_fief`,
`region_id` de la quête de l'automne au château → `zone_garundel_castle_base` (« base de Wismerhill, automne T3 »).

**Restent 89 références (36 identifiants), à trancher** : pas de fiche correspondante ou plusieurs cibles
possibles : `faction_demons` ×30, `race_menthat` ×11, `race_half_dark_elf` ×6, `battlefield_poi` ×4, `zone_garundel_fief` ×3, `class_artisan` ×3, `class_bard` ×2, `monde_entier` ×2, `forest_poi`, `quest_brule_le_passe_t4`, `quest_premier_jour_baron_t6`, `exploit_mort_haghendorf_t11`, `class_succube`, `loot_poussiere_feerie`, `loot_bille_de_ruse`, `loot_antenne_mante`, `loot_ecaille_dragon_jeune`, `loot_sang_de_dragon`, `loot_oeil_renard_infernal`, `loot_carapace_insecte_oracle`, `loot_ecaille_demon_majeur`, `loot_armure_cramoisie_demoniaque`, `serpent_mystique`, `citadelle_legion`, `race_orc`, `classe_samourai`, `classe_seigneur_des_tenebres`, `classe_necromancien`, `classe_alchimiste`, `creature_dragon_adult`, `class_noble`, `faction_gods`, `race_half_demon`, `class_pretre`, `race_elfe`, `quest_fermer_porte_enfers_hs`.
Principales : `faction_demons` (30 : démons, Lucifer, succubes — créer une faction des démons ou rattacher à la Légion
infernale / aux Nuées ?), `race_menthat` (11 : les Menthats sont une classe `menthats`, pas une race), `race_half_dark_elf`
(6 : Wismerhill ; race `demi-demon_elfique` ?), types de lieu `battlefield_poi` / `forest_poi` absents de `place_types`,
classes inexistantes (artisan, barde, succube, noble, samouraï…), 9 butins de créatures sans fiche, `citadelle_legion`
(départ de la Légion infernale : la Citadelle n'a pas de fiche ville).

**Contrôles** : `generate_city_services.py --check`, `validate_city_services.py` (121 villes, 1242 PNJ), `sync_positions.py
--check`, `check_references.py` (rapport) ; les deux JSON identiques, format `json.dumps(indent=2, ensure_ascii=False)`
sans retour à la ligne final ; `test_editor_roundtrip.py`, `test_editor_forms.py --rapide`, `test_editor_layers.py`,
`test_editor_fiches.py` (les deux copies de l'éditeur) ; master : `world_gen_tests`, `world_places_tests`,
`start_locations_tests` (seule la `source` d'Harrodh change, aucune génération).

**Ce qui n'est pas réel en jeu** : niveaux de zone, niveaux par faction et niveaux de raid sont des données du lore et
de l'éditeur ; aucun code du jeu ni du serveur ne les lit.

**Points à valider** : faction d'Harrodh ; tous les niveaux `[GD]` (en particulier Hishtarland 25-40, Grande Plaine
45-55, raids de Kendrhir 38-56 dans les Gigantomorphes alors que l'histoire du T1 est un début, planchers des raids
Légendaires à Lhynn) ; décalage +5 / seuil 20 des territoires ennemis ; Marches sans maître ; Hishtarland et Via Magna
sans maître ; les orphelines restantes.

### 16.33 Ouverture des routes de Vozmarkh et de Rhivkhar (v1.0.104)

Lot 29, décision du propriétaire (12/11/2026) : ouvrir au jeu les 5 routes restées coupées au mur invisible en
v1.0.91 (§16.20) : Vozmarkh → Mhordaal (000034), Vozmarkh → Shaddrek, Vozmarkh → Ghrondak (générateur), Rhivkhar →
Hilvakh (000103), Farvhenn → Rhivkhar (000105) ; puis, si les villes devenues jouables ouvrent d'autres routes coupées
vers une ville proche (4 cases au plus), les ouvrir aussi. Même méthode qu'aux lots 16 et 19 (§16.17, §16.20).
Scripts reproductibles (hors dépôt) : `select_v1104.py`, `pick_v1104.py`, `data_v1104.py`, `quests_v1104.py`,
`lore_v1104.py` (appliqué au fichier v1.0.103), `master_v1104.py`, `test_v1104.py`, `doc_v1104.py`, `carte_v1104.py`.

**Choix des cases.** Pour chaque route : cases de son tracé lore (waypoints, sinon ligne droite entre les villes ;
sans route au lore : ligne droite), cases du tracé du générateur entre les mêmes villes, case de la ville d'arrivée,
une case de marge (terre) autour de chaque ville devenue jouable, puis trous intérieurs (case bordée sur au moins
3 côtés par des cases jouables, itéré). La ligne droite Vozmarkh – Ghrondak passe par S008_E022, qui reste fermée
(la route du générateur passe par S010_E022 – S009_E024, entièrement ouverte). Total : **55 cases**
(`generated_cells`, 7 nouvelles dernières lignes, commentaire du master mis à jour), toutes terrestres, aucune
isolée (le sud est relié à pied à Durnhalde, le nord à Grakhul). Cellules jouables (liste master + corridors) :
**358 → 413**, aucune perdue ; routes du générateur inchangées.

**Routes ouvertes en cascade** (ville devenue jouable ↔ ville proche) : Mhordaal – Khrozrad (000026, 2 cases),
Shaddrek – Khrozrad (générateur), Mhordaal – Ghrondak (000163), Shaddrek – Mhordaal (000033), Hilvakh – Gharzuk
(générateur, 3 cases, Gharzuk déjà jouable). Khrozrad n'a pas d'autre route : la cascade s'arrête là.

| Route | Cases propres à la route (tracés lore + générateur) | Arrivée et marge |
|---|---|---|
| A1. Vozmarkh → Mhordaal (000034) | — (S010_E020 déjà jouable) | Mhordaal (`town_0108`, S011_E020) + S011_E021, S012_E019 à S012_E021 |
| A2. Vozmarkh → Shaddrek (générateur) | S011_E019, S012_E019 | Shaddrek (`shadowfen`, S011_E018) + S010_E017, S010_E018, S011_E017, S012_E017, S012_E018 |
| A3. Vozmarkh → Ghrondak (générateur) | S010_E022, S010_E023, S009_E023, S009_E024, S008_E023 (ligne) | Ghrondak (`town_ironbrook`, S008_E024) + S007_E023 à S007_E025, S008_E025, S009_E025 |
| B1. Rhivkhar → Hilvakh (000103) | N009_E016 | Hilvakh (`town_0133`, N010_E016) + N009_E015, N010_E015, N010_E017, N011_E015 à N011_E017 |
| B2. Farvhenn → Rhivkhar (000105) | N010_E019, N010_E020 | Farvhenn (`farwatch`, N011_E020) + N010_E021, N011_E019, N011_E021, N012_E019 à N012_E021 |
| C1-C4. Mhordaal, Shaddrek, Ghrondak, Khrozrad | S011_E021, S012_E020 (et cases de A1-A3) | Khrozrad (`crossroads`, S013_E020) + S013_E019, S013_E021, S014_E019 à S014_E021 |
| C5. Hilvakh → Gharzuk (générateur) | N008_E014, N009_E014 | — |
| Trous intérieurs | S009_E017, S009_E018 (montagne au sud du départ de Durnhalde), S009_E022, N008_E015, N008_E016, N010_E018, N011_E018 | — |

Soit 32 cases au sud (Royaume des nains de l'est) et 23 au nord (Territoires orcques, dont N011_E018 à N011_E020,
N012_E019 et N012_E020 dans la province des Territoires des Marches). **Villes devenues jouables** : Mhordaal,
Shaddrek, Ghrondak, Khrozrad, Hilvakh, Farvhenn. N011_E017 porte Khurden (lieu BD, POI `poi_khurden` inchangé) :
aucun lieu ajouté. Aucune case ne change de région ni de province : `niveau_par_faction` inchangé.

Cases générées : N012_E019, N012_E020, N012_E021, N011_E015, N011_E016, N011_E017, N011_E018, N011_E019, N011_E020, N011_E021, N010_E015, N010_E016, N010_E017, N010_E018, N010_E019, N010_E020, N010_E021, N009_E014, N009_E015, N009_E016, N008_E014, N008_E015, N008_E016, S007_E023, S007_E024, S007_E025, S008_E023, S008_E024, S008_E025, S009_E017, S009_E018, S009_E022, S009_E023, S009_E024, S009_E025, S010_E017, S010_E018, S010_E022, S010_E023, S011_E017, S011_E018, S011_E019, S011_E020, S011_E021, S012_E017, S012_E018, S012_E019, S012_E020, S012_E021, S013_E019, S013_E020, S013_E021, S014_E019, S014_E020, S014_E021.

**Lieux** : chaque nouvelle case vide (48 ; les 6 cases de villes et celle de Khurden ne reçoivent rien) reçoit un
lieu `[GD]` avec POI réel dans `pois` du master, décalage choisi par la sonde du générateur (au sec, hors route,
rivière, lac et ville) ; aucune nouvelle ville ni hameau, aucun identifiant supprimé. Niveaux d'après `niveau_ref`
(v1.0.103), **à valider** : abords nord de Farvhenn (province des Territoires des Marches, 1-15) 12-15 ; abords de
Farvhenn et de Hilvakh (Territoires orcques, 18-45) 20-26 ; routes de Vozmarkh (Royaume des nains de l'est, 10-30)
12-28 (montagne au sud de Durnhalde 12-17, Shaddrek et Mhordaal 16-24, Khrozrad 20-28, route et côte de Ghrondak
18-26). Aucun lieu ne dépasse le repère de sa zone : pas de nouvelle balise. Les 4 galeries et puits de mine prennent
le type de lieu `mine_poi` (v1.0.100), POI de forme `salle`.

| Case | Lieu `[GD]` (lieu, POI, genre) | Niveaux |
|---|---|---|
| N012_E019 | **Enclos des bouviers** (`lieu_enclos_des_bouviers`, `poi_enclos_des_bouviers`, `elevage`) | 12-15 |
| N012_E020 | **Séchoir à lin** (`lieu_sechoir_a_lin`, `poi_sechoir_a_lin`, `camp`) | 12-15 |
| N011_E019 | **Moulin des maraîchers** (`lieu_moulin_des_maraichers`, `poi_moulin_des_maraichers`, `camp`) | 13-15 |
| N011_E018 | **Vigie de la crête** (`lieu_vigie_de_la_crete`, `poi_vigie_de_la_crete`, `ruine`) | 13-15 |
| N012_E021 | **Coupe de bois des orcs** (`lieu_coupe_de_bois_des_orcs`, `poi_coupe_de_bois_des_orcs`, `camp`) | 20-24 |
| N011_E021 | **Campement des maquignons** (`lieu_campement_des_maquignons`, `poi_campement_des_maquignons`, `elevage`) | 20-24 |
| N010_E021 | **Tertre des chefs de guerre** (`lieu_tertre_des_chefs_de_guerre`, `poi_tertre_des_chefs_de_guerre`, `sanctuaire`) | 22-26 |
| N010_E020 | **Relais de la route de Farvhenn** (`lieu_relais_de_la_route_de_farvhenn`, `poi_relais_de_la_route_de_farvhenn`, `camp`) | 20-24 |
| N010_E019 | **Poste de péage orque** (`lieu_poste_de_peage_orque`, `poi_poste_de_peage_orque`, `camp`) | 21-25 |
| N010_E018 | **Cercle des menhirs** (`lieu_cercle_des_menhirs`, `poi_cercle_des_menhirs`, `monolithe`) | 22-26 |
| N011_E015 | **Tanière des loups de guerre** (`lieu_taniere_des_loups_de_guerre`, `poi_taniere_des_loups_de_guerre`, `salle`) | 24-26 |
| N011_E016 | **Camp des marchands d’esclaves** (`lieu_camp_des_marchands_d_esclaves`, `poi_camp_des_marchands_d_esclaves`, `camp`) | 22-26 |
| N010_E015 | **Hutte du chaman orque** (`lieu_hutte_du_chaman_orque`, `poi_hutte_du_chaman_orque`, `sanctuaire`) | 22-26 |
| N010_E017 | **Campement du lac** (`lieu_campement_du_lac`, `poi_campement_du_lac`, `camp`) | 20-24 |
| N009_E014 | **Abattis de la lisière** (`lieu_abattis_de_la_lisiere`, `poi_abattis_de_la_lisiere`, `camp`) | 20-24 |
| N009_E015 | **Halte des caravanes orques** (`lieu_halte_des_caravanes_orques`, `poi_halte_des_caravanes_orques`, `camp`) | 20-24 |
| N009_E016 | **Poteaux de guerre du carrefour** (`lieu_poteaux_de_guerre_du_carrefour`, `poi_poteaux_de_guerre_du_carrefour`, `monolithe`) | 20-24 |
| N008_E014 | **Granges de Gharzuk** (`lieu_granges_de_gharzuk`, `poi_granges_de_gharzuk`, `elevage`) | 20-24 |
| N008_E015 | **Charbonnière de la lisière** (`lieu_charbonniere_de_la_lisiere`, `poi_charbonniere_de_la_lisiere`, `camp`) | 22-26 |
| N008_E016 | **Arbre aux crânes** (`lieu_arbre_aux_cranes`, `poi_arbre_aux_cranes`, `sanctuaire`) | 24-26 |
| S009_E017 | **Refuge de montagne** (`lieu_refuge_de_montagne`, `poi_refuge_de_montagne`, `camp`) | 12-16 |
| S009_E018 | **Ancienne galerie de prospection** (`lieu_galerie_de_prospection`, `poi_galerie_de_prospection`, `salle`, type de lieu `mine_poi`) | 13-17 |
| S010_E017 | **Belvédère nain** (`lieu_belvedere_nain`, `poi_belvedere_nain`, `ruine`) | 16-20 |
| S010_E018 | **Mine éboulée de Shaddrek** (`lieu_mine_eboulee_de_shaddrek`, `poi_mine_eboulee_de_shaddrek`, `salle`, type de lieu `mine_poi`) | 17-21 |
| S011_E017 | **Col des contrebandiers** (`lieu_col_des_contrebandiers`, `poi_col_des_contrebandiers`, `camp`) | 18-22 |
| S012_E017 | **Gîte des carriers** (`lieu_gite_des_carriers`, `poi_gite_des_carriers`, `camp`) | 18-22 |
| S012_E018 | **Aiguille des vautours** (`lieu_aiguille_des_vautours`, `poi_aiguille_des_vautours`, `monolithe`) | 20-24 |
| S011_E019 | **Relais des trois routes** (`lieu_relais_des_trois_routes`, `poi_relais_des_trois_routes`, `camp`) | 16-20 |
| S012_E019 | **Champs d’orge des nains** (`lieu_champs_d_orge_des_nains`, `poi_champs_d_orge_des_nains`, `elevage`) | 18-22 |
| S011_E021 | **Rive des lavandières** (`lieu_rive_des_lavandieres`, `poi_rive_des_lavandieres`, `camp`) | 18-22 |
| S012_E020 | **Potence de la Lune Noire** (`lieu_potence_de_la_lune_noire`, `poi_potence_de_la_lune_noire`, `ruine`) | 18-22 |
| S012_E021 | **Puits d’extraction de Mhordaal** (`lieu_puits_d_extraction_de_mhordaal`, `poi_puits_d_extraction_de_mhordaal`, `salle`, type de lieu `mine_poi`) | 20-24 |
| S013_E019 | **Carrière de Khrozrad** (`lieu_carriere_de_khrozrad`, `poi_carriere_de_khrozrad`, `camp`) | 20-24 |
| S013_E021 | **Forge de la crête** (`lieu_forge_de_la_crete`, `poi_forge_de_la_crete`, `ruine`) | 22-26 |
| S014_E019 | **Caveau des anciens nains** (`lieu_caveau_des_anciens_nains`, `poi_caveau_des_anciens_nains`, `sanctuaire`) | 24-28 |
| S014_E020 | **Pont de corde de la gorge** (`lieu_pont_de_corde_de_la_gorge`, `poi_pont_de_corde_de_la_gorge`, `camp`) | 22-26 |
| S014_E021 | **Tanière de l’ours** (`lieu_taniere_de_l_ours`, `poi_taniere_de_l_ours`, `salle`) | 24-28 |
| S010_E022 | **Auberge brûlée de la route de l’est** (`lieu_auberge_brulee_de_la_route_de_l_est`, `poi_auberge_brulee_de_la_route_de_l_est`, `ruine`) | 18-22 |
| S010_E023 | **Chariots renversés** (`lieu_chariots_renverses`, `poi_chariots_renverses`, `ruine`) | 18-22 |
| S009_E022 | **Ermitage de la montagne** (`lieu_ermitage_de_la_montagne`, `poi_ermitage_de_la_montagne`, `sanctuaire`) | 20-24 |
| S009_E023 | **Ferme des mineurs** (`lieu_ferme_des_mineurs`, `poi_ferme_des_mineurs`, `elevage`) | 18-22 |
| S009_E024 | **Salines de Ghrondak** (`lieu_salines_de_ghrondak`, `poi_salines_de_ghrondak`, `camp`) | 20-24 |
| S008_E023 | **Galerie de Ghrondak** (`lieu_galerie_de_ghrondak`, `poi_galerie_de_ghrondak`, `salle`, type de lieu `mine_poi`) | 20-24 |
| S007_E023 | **Poste de guet nain** (`lieu_poste_de_guet_nain`, `poi_poste_de_guet_nain`, `ruine`) | 22-26 |
| S007_E024 | **Sépultures des mineurs** (`lieu_sepultures_des_mineurs`, `poi_sepultures_des_mineurs`, `sanctuaire`) | 22-26 |
| S007_E025 | **Phare nain éteint** (`lieu_phare_nain_eteint`, `poi_phare_nain_eteint`, `ruine`) | 22-26 |
| S008_E025 | **Fumoir à poisson** (`lieu_fumoir_a_poisson`, `poi_fumoir_a_poisson`, `camp`) | 20-24 |
| S009_E025 | **Plage d’échouage des barques** (`lieu_plage_d_echouage_des_barques`, `poi_plage_d_echouage_des_barques`, `camp`) | 20-24 |

**Quêtes** (3, `[GD]`, `etapes_struct` rempli : une étape par ligne, avec la ville ou le lieu cité ; toutes les
étapes dans des cases générées) :

- `quest_nains_est_gd_col_des_contrebandiers` « Le Col des contrebandiers » (niveau 18+, solo) : shadowfen → lieu_col_des_contrebandiers → lieu_refuge_de_montagne → hamlet_eisenkehl
- `quest_nains_est_gd_sel_de_ghrondak` « Le Sel de Ghrondak » (niveau 18+, solo) : town_ironbrook → lieu_salines_de_ghrondak → lieu_chariots_renverses → lieu_auberge_brulee_de_la_route_de_l_est → town_0108
- `quest_orcs_gd_convoi_de_khurden` « Le Convoi de Khurden » (niveau 22+, groupe) : town_0133 → lieu_camp_des_marchands_d_esclaves → lieu_khurden → lieu_taniere_des_loups_de_guerre

**Sources.** Inventés `[GD]` sauf : convoi d'esclaves vers Khurden `[BD-A2 pl.14-17]` (camp des marchands d'esclaves,
quête du convoi) ; Vozmarkh, Mhordaal et Shaddrek tenus par la Lune Noire (fiches) ; économie v1.0.58 (minerai et
pierre de taille de Mhordaal, Shaddrek et Khrozrad ; poisson et sel marin de Ghrondak ; lin, moulins et maraîchage de
Farvhenn ; bois de chauffe de Hilvakh) ; Ghrondak « village minier nain sur la côte » (fiche, v1.0.52). Placements
`[INFÉRÉ]`. Aucun nom propre inventé ; noms vérifiés contre les PNJ de service (« Mine de cuivre éboulée » renommée
« Mine éboulée de Shaddrek » et « Pic des vautours » renommé « Aiguille des vautours » avant livraison : « cuivre » et
« pic » entrent dans des noms de PNJ).

**Faune** : aucune créature créée ; espèces existantes rattachées (`zones_chasse`, `creature_ids`) : loup, corbeau,
deux fois né, cheval, loup géant de guerre, sanglier de guerre, chèvre, vautour, troll, ours, serpent, crabe, mouette.

**Registre** (`regle_canon_registre_decisions`) : 1 entrée v1.0.104 « Ouverture des routes de Vozmarkh et de
Rhivkhar ».

**Routes encore coupées au mur invisible** (non suivies, à décider) : Farvhenn – Vestmhor (000106, par N012_E020 –
N014_E018) et Shaddrek – Klehrwath (000071, par S012_E016 – S014_E015). Vestmhor et Klehrwath restent fermées.

**Ce qui est réel en jeu** : les 55 cases, les 6 villes, les 48 POI, les 10 routes du générateur entre ces villes.
**Lore seulement** : quêtes, PNJ donneurs et adversaires, intérieurs, niveaux.

**Contrôles** : test `world_gen_tests` « cellules et lieux v1.0.104 » (55 cases générées et terrestres, aucune
isolée ; le sud atteint à pied depuis Durnhalde, le nord depuis Grakhul ; 6 villes jouables ; 10 routes du générateur
et les 21 cases des 6 tracés du lore dans des cases jouables ; 48 lieux au sec, seuls sur leur case ; aucun POI sur
les cases des villes ; Khurden seul sur sa case ; S008_E022, S012_E016 et N013_E019 fermées). Le test « lieux
v1.0.89 » compte désormais 50 cases jouables dans la boîte du Royaume des nains de l'est (21 + 29). Génération de
6 cases avec le générateur sans erreur (Mhordaal, Ghrondak, Hilvakh, Farvhenn, S012_E019, N011_E016).
**Services** : 1242 PNJ (inchangé).

**Points incertains** : tous les noms `[GD]` ; niveaux 12-15 au nord de Farvhenn (province 1-15) contre 20-26 sur la
route de Rhivkhar ; marges en haute montagne autour de Shaddrek et de Khrozrad ; cascade limitée aux villes à 4 cases
au plus ; quêtes ouvertes à toutes les factions.

### 16.34 Routes du jeu tracées d'après le lore (v1.0.105)

Lot 30, décision du propriétaire (12/11/2026) : le générateur du jeu (`tools/world_gen`) **suit les tracés des routes
du lore** (collection `routes` : type, `from_/to_place`, ville ou lieu, `waypoints`, embranchements) au lieu de
calculer seul ses routes entre les villes. `meta.version` 1.0.105 ; registre : 1 entrée « Routes du jeu tracées
d'après le lore » ; note `[DÉCISION] (v1.0.105)` sur la Via Magna (000120). Aucun identifiant supprimé, aucune route
du lore modifiée.

**Chaîne lore → master → générateur.**

1. **Lore** : routes tracées dans l'éditeur (mode « 〰 Tracer », §16.26).
2. **Script `tools/lore/sync_routes.py`** (nouveau, Python standard, idempotent, `--check`, ajouté au workflow CI
   « Lore — services des villes » avec son test `tools/lore/test_sync_routes.py`) : recopie les routes terrestres
   dans `game/data/world/royaumes/world_master.json`, clé **`lore_roads`** (une ligne par route, ordre du lore,
   insérée avant `extra_lakes` ; édition chirurgicale, contrôle que rien d'autre ne change) :
   `{ "id", "type": road | imperial_road | path, "from", "to", "waypoints" }`. `from` / `to` = ville du master (même
   id), POI du master (lieu `lieu_x` → `poi_x`, règle de `sync_positions.py`, plus une table : sentiers 000212 et
   000213 vers les entrées nord et sud de la Mine de la Traverse ; `lieu_der_hem_shelbem` → ville
   `ville_der_hem_shelsem`), ou `""` (jonction / extrémité sans entrée au master). `waypoints` = cases du tracé,
   extrémités comprises ; sans tracé au lore : `[départ, arrivée]`. Bilan : **154 routes** (road 123, imperial_road 1,
   path 30) ; 8 routes maritimes non recopiées ; 7 extrémités vides : 3 jonctions (000130, 000146, 000155) et
   4 extrémités sans entrée au master (Palais des Maîtres des Dragons ×3, Tsaroth), avertissements du script.
3. **Générateur** (`tools/world_gen/lib/Roads.cpp`, `BuildMacroRoads`) : lit `lore_roads` (`WorldMaster.cpp`,
   validation stricte : id unique, type connu, extrémité connue, cases dans la grille) et trace chaque route :
   - **ancres** : ville ou POI d'extrémité ; pour chaque case intermédiaire, la ville du lore de la case (la route y
     passe et y est **coupée** : un tronçon par paire de villes, rues rayonnantes et approches pavées aux deux bouts),
     sinon le nœud praticable (grille de 250 m) le plus proche du centre, à plus de 600 m des bords ; pas en diagonale
     entre deux cellules jouables dont une voisine commune ne l'est pas : la route passe par le **coin commun** (elle
     ne coupe plus le coin d'une cellule non générée, derrière le mur invisible) ;
   - **entre deux ancres**, le même A* que le réseau du générateur (pente, eau, relief, crevasses fermées, rivières
     franchies à gué, fusion sur les routes déjà tracées), pénalisé ×8 hors des cellules jouables et des cases de la
     route ; ancre enclavée (POI au pied d'une falaise, grotte côtière) : départ du nœud franchissable le plus proche
     (≤ 1,5 km) et dernier tronçon droit (≤ 3 km) ; détour de plus de 3 × la distance : segment refusé (tronçon coupé) ;
   - **lissage** comme avant (RDP par segment, méandres ±110 m nuls à moins de 600 m d'une ancre et jamais hors du
     tracé, Chaikin), profil en long global (pente ≤ 16 %, sentiers ≤ 18 %) : raccord exact aux frontières ;
   - **types** : `imperial_road` = voie de 7 m (grande route : approches pavées, patrouilles impériales) ; `road` = 5 m
     (7 m entre deux grandes villes) ; `path` = sentier de 3,2 m (pas de voyageurs, tracé « chemin » sur la carte) ;
   - **embranchements** : routes aux deux extrémités nommées d'abord, puis les autres ; une extrémité vide part du
     point d'une route du lore déjà tracée dans sa case (le plus proche de l'ancre voisine), sinon du point praticable
     de la case. Ex. : 000155 part de 000079 en S007_E006, 000130 arrive sur la Via Magna en S001_W009 ;
   - **routes maritimes** : non tracées ; le générateur n'a pas de mécanisme de ponton (les pontons restent une
     donnée du lore, `sea_lines`).

**Routes du générateur gardées ou supprimées.** Le réseau historique (Kruskal + 2 voisines, 157 routes) est toujours
calculé, à l'identique, et sert aux **corridors des villes de départ** (`AddStartCorridors`) : les **cellules jouables
ne changent pas (413, liste identique)**. Une de ses routes n'est gardée en jeu que si elle fait partie de ces
corridors (30 routes) **et** que les routes du lore ne relient pas déjà ses deux villes à pied (tronçons entièrement
dans des cellules jouables, détour ≤ 1,5 ×) : **13 gardées**, 17 remplacées par le lore, 127 abandonnées. Les 7 villes
de départ restent reliées entre elles par des routes entièrement jouables (vérifié). Hors corridors, une case sans
route du lore n'a plus de route (les chemins locaux des lieux procéduraux restent).

**Via Magna.** Tracée en jeu sur tout son parcours (9 tronçons coupés aux villes : Lhynn, Kholvard, Magistrya, Camp
de l'Oracle, fief de Garundel, Harrodh, Shezhold, Horkher, Nykhfeld, Moork), voie de 7 m. **De Shezhold à Moork par
Horkher et Nykhfeld, elle est entièrement dans des cellules jouables** (N003_E011 → N004_E012 → N005_E013 → N005_E014 →
N006_E014 → … → N002_E015 → … → S002_E015) ; avant, ces cases n'avaient aucune route. Entre Lhynn et Magistrya et
entre Garundel et Harrodh, elle traverse des cases non générées (le lore y passe, les cases ne sont pas ouvertes).

**Preuve d'impact** (génération `--cells` avant / après, 6 cellules : N002_W010 Haeldorf, départ ; N001_W010 Lhynn ;
N004_E012 et N005_E013 Via Magna entre Shezhold et Horkher ; N004_E014 Via Magna de la Marche entre Horkher et
Nykhfeld ; N004_E018 Vlakmorh, Marche) :

| Cellule | Routes avant (générateur) | Routes après |
|---|---|---|
| N002_W010 | Haeldorf – Lhynn, Marn – Haeldorf | 000121 Haeldorf – Lhynn, 000128, 000129, sentiers 000132, 000134, 000199 ; Marn – Haeldorf gardée (corridor) |
| N001_W010 | Haeldorf – Lhynn, Gredhaim – Lhynn, Lhynn – hameau 0197 | Via Magna 000120, 000121, 000064 ; Lhynn – hameau 0197 gardée (corridor) |
| N004_E012, N005_E013 | aucune | Via Magna Shezhold – Horkher |
| N004_E014 | aucune | Via Magna Horkher – Nykhfeld |
| N004_E018 | 3 routes du générateur (Vlakmorh – Ebhrazul, Dhazkmer, Nykhfeld) | les 3 routes du lore 000100, 000101, 000102 entre les mêmes villes |

Ce qui change : routes et chemins locaux ; en conséquence, les **lieux procéduraux** (tirés à l'écart des routes ou
près d'elles) et leurs chemins, le décor, les bâtiments des rues rayonnantes, les voyageurs et patrouilles des routes
(`amb_route_*`), le splat et l'herbe. Ce qui ne change pas : **plateaux des villes** (même altitude au centimètre),
POI et villes du master (positions calculées avant les routes), lacs et étangs (`water.bin` identique sauf N004_E018,
où les étangs, tirés à l'écart des routes, changent), `zone.json` (sauf N002_W010), cellules jouables ; spawners de faune et des villes : 457 à 480
par cellule identiques au bit près, les autres sont ceux des lieux procéduraux déplacés. Relief : 0,6 à 1,2 % des
échantillons changent ; hors des routes (30 m), des lieux procéduraux (300 m) et de leurs chemins (approchés),
l'écart résiduel médian est de 0,2 à 0,3 m (chemins locaux tracés par A*).

**Rendu** : `routes_jeu_v1105.png` (rapport du lot) — continent, réseau du générateur avant à gauche, routes du lore
tracées et routes du générateur gardées à droite, tracés du lore en surimpression, cellules jouables encadrées.

**Contrôles** : `world_gen_tests` (nouveau test « routes du lore v1.0.105 » : chaque route passe dans chaque case de son
tracé, 153 sur 154 tracées ; embranchements 000155 et 000130 raccordés à leur hôte ; 413 cellules jouables ; Via
Magna Shezhold – Moork dans des cellules jouables ; routes du générateur gardées = corridors de départ, N011_W013
sans route parasite ; types ; deux constructions identiques) ; tests existants adaptés : l'île de la Trêve compte
les routes du lore vers ses POI, les balises v1.0.85-86 et les routes des lots v1.0.91 et v1.0.104 sont vérifiées
sur le réseau du générateur (`g.generatorRoads`), qui a servi à les placer. `test_sync_routes.py` (--check,
idempotence, résultat identique au master, routes maritimes ignorées, refus). Contrôles du lore inchangés (1242 PNJ,
89 références orphelines).

**Limites** :

- **000017** (Atmosphère → Palais des Maîtres des Dragons, S003_W004) n'est pas tracée : la case est enclavée, le
  seul chemin faisait le tour du continent (363 km) ; le Palais n'a pas d'entrée au master ;
- **22 cellules jouables perdent leur route** (routes du générateur sans équivalent au lore, hors corridors) :
  N000_E022, N001_E022, N002_E022, N002_E023, N004_E023, N005_E023, N006_E021 (Ebhrazul – Grhavelt, Dhazkmer –
  Grhavelt), N008_E014, N009_E014, N009_E015 (Hilvakh – Gharzuk, ouverte au lot 29), N008_W006, N011_W013
  (Syzygie – Vaerdhun), N018_W012 à N021_W012 et N021_W011 (Brenhaval – Duskmoor sur l'île de la Trêve, remplacée
  par les routes du lore par l'ouest), S007_E008, S008_E008, S009_E009 (ancienne route du départ démon), S008_E019,
  S009_E019. **Orkh** (`ville_orkh`) n'a plus de route (aucune au lore) ; Truceholm en gagne une (sentier 000220). À
  tracer dans l'éditeur si ces liaisons doivent exister ;
- les **balises** posées le long des routes du générateur (Bornes des Géants ×3, Stèle des Deux Fois Nés, v1.0.85-86)
  sont maintenant à 1,5 à 6 km de la route la plus proche : à replacer (position manuelle) ou à relier par un tracé
  du lore ;
- une route du lore entre deux zones ouvertes peut traverser des cases non générées (le lore y passe ; 15 passages,
  ex. Via Magna Garundel – Harrodh) : on y bute sur le mur invisible ; les cases ne sont pas ouvertes ici ;
- quelques coins de cases non générées coupés sur 100 à 400 m quand le tracé lore n'a pas de case entre deux cases
  jouables (000010, 000072, 000097, 000148, 000205) ;
- routes maritimes et pontons non tracés ; les routes du lore n'ont pas de largeur propre (déduite du type).

### 16.35 Routes manquantes après le passage aux routes du lore (v1.0.106)

Lot 30b, décision du propriétaire (12/11/2026) : corriger les régressions du lot 30 (§16.34, « Limites »). Objectif : chaque
ville et hameau jouable a au moins une route du lore qui le relie au réseau jouable ; aucune cellule jouable qui avait une
route au v1.0.104 n'en est privée sans raison documentée ; balises de route à moins de 500 m d'une route ; plus de passage
d'une route du lore par une case non générée entre deux zones jouables. `meta.version` 1.0.106 ; registre : 4 entrées (une
par point). Aucun identifiant supprimé (PNJ de service compris). Scripts reproductibles (hors dépôt, appliqués au fichier
v1.0.105) : `routes_v1106.py` (données des routes et des ouvertures), `holes_v1106.py`, `pick_v1106.py`, `data_v1106.py`,
`balises_v1106.py`, `lore_v1106.py`, `master_v1106.py`, `ana.py` et `conn.py` (contrôles), `carte_v1106.py`, `doc_v1106.py`.

**1. Routes créées ou corrigées.** Chaque liaison perdue a d'abord été cherchée au lore : aucune n'y existait (les routes
perdues étaient des routes du générateur). Deux données du lore étaient fausses : **Orkh** (`ville_orkh`, BD-T5) n'avait
**pas de case** au lore (`cell` vide) : elle reçoit celle du master (N008_W006, forêt) et la région de la case ; le **Hameau de
Marn** n'existe qu'au master (ancienne ville de départ, aucune fiche au lore) : la route qui y mène a une extrémité vide au lore,
rattachée à `hameau_marn` par la table `EXTREMITES` de `tools/lore/sync_routes.py` (aucune référence orpheline). Routes
créées `[GD]` (type `road` entre villes, `path` vers un lieu, une piste muletière ou secondaire ; tracés par des cases
jouables, loin des grottes et entrées cachées) :

| Route | Type | Liaison | Tracé (cases) | Longueur en jeu | Motif |
|---|---|---|---|---|---|
| 000228 | road | Northind → Village Orkh | N007_W005 → N008_W005 → N008_W006 | 22,9 km | Orkh n'avait aucune route au lore (v1.0.105 : plus de route en jeu) ; tracé de la route du générateur du v1.0.104 (forêt, par N008_W005) |
| 000229 | road | Gharzuk → Hilvakh | N008_E013 → N008_E014 → N009_E014 → N009_E015 → N010_E016 | 47,3 km | route ouverte au lot 29 (v1.0.104, Hilvakh - Gharzuk, générateur) sans tracé au lore ; par les Granges de Gharzuk, l'Abattis de la lisière et la Halte des caravanes orques |
| 000230 | road | Syzygie → Treuvhal | N009_W011 → N010_W012 → N010_W013 → N011_W013 → N011_W014 | 50,2 km | route du générateur du v1.0.104 (Syzygie - Treuvhal et Vaerdhun par N011_W013) sans équivalent au lore ; la plaine côtière jusqu'au hameau |
| 000231 | road | Ryvaldh → Grhavelt | N006_E023 → N005_E023 → N004_E023 → N003_E023 | 34,4 km | route du générateur du v1.0.104 (Ryvaldh - Grhavelt) sans équivalent au lore ; le long de la côte par le Chemin de halage et la Grange aux dîmes |
| 000232 | road | Grhavelt → Dhazkmer | N003_E023 → N002_E023 → N002_E022 → N001_E022 → N001_E021 → N001_E020 | 57,9 km | route du générateur du v1.0.104 (Dhazkmer - Grhavelt) sans équivalent au lore ; par les Menhirs des géants, le Rucher de la forêt et la Fosse à loups |
| 000233 | path | Dhuzvelt → Bergerie des chevriers | S001_E023 → N000_E022 | 18,3 km | la Bergerie des chevriers (v1.0.91) est « sur la piste qui monte vers Dhazkmer » ; route du générateur du v1.0.104 par N000_E022 sans équivalent au lore |
| 000234 | road | Ebhrazul → Ryvaldh | N005_E020 → N006_E021 → N006_E022 → N006_E023 | 37,5 km | le Relais de la route de Ryvaldh (N006_E021, v1.0.91) est « sur la route qui mène d'Ebhrazul au port de Ryvaldh » : route du générateur du v1.0.104 ; 000160 (par le Gibet du carrefour et l'Oratoire des voyageurs) est gardée |
| 000235 | path | Ysenkhal → Vozmarkh | S008_E018 → S008_E019 → S009_E019 → S009_E020 | 33,2 km | la Halte des muletiers du col (S008_E019, v1.0.91) est sur le passage du minerai d'Ysenkhal vers Vozmarkh ; route du générateur du v1.0.104 ; sentier de col (montagne) |
| 000236 | path | embranchement de 000074 → Der Hem Shelbem | S006_E008 → S007_E008 → S008_E008 → S009_E009 → S010_E010 | 53,8 km | ancienne route du départ des démons (cellules gardées au master depuis v1.0.61) ; le Relais de la Piste des Morts (S008_E008) et les Statues de la Voie antique (S009_E009) sont sur ce passage ; la route 000074 reste imposée par le Deathtrap Canyon (v1.0.84) : sentier secondaire, embranchement de 000074 en S006_E008 |
| 000237 | road | Haeldorf → Marn | N002_W010 → N003_W009 | 17,6 km | Marn n'avait aucune route au lore (en jeu : route Marn - Haeldorf du générateur, gardée au v1.0.105 comme corridor de départ) ; le Hameau de Marn n'existe qu'au master (ancienne ville de départ, sans fiche au lore) : extrémité vide au lore, rattachée à hameau_marn par la table EXTREMITES de tools/lore/sync_routes.py |
| 000238 | road | Whispers Hill (La Colline aux Murmures) → Feyhin Lokcthat | N011_E008 → N010_E008 → N009_E007 → N008_E007 | 40,5 km | sortie sud de la poche de Whispers Hill (route du générateur du v1.0.104, Borne des Géants du sud) ; Feyhin Lokcthat n'était reliée au reste du jeu par aucune case |

Tracés corrigés (`[DÉCISION]` sur la route, tracé d'avant cité) :

| Route | Correction | Longueur en jeu |
|---|---|---|
| 000017 | S001_W003 → S002_W003 → S003_W004 : non tracée au v1.0.105 (case du Palais enclavée par les neiges éternelles, chemin libre de 363 km) : tracé imposé par la Passe des Dragons (S002_W003, [DÉDUCTION BD-T2 p.27]), route de 28,6 km ; les cases de la passe et de l'Atmosphère sont ouvertes | 28,6 km |
| 000072 | N000_E000 → N000_E001 → S001_E002 → S001_E003 → S002_E003 → S003_E003 : tracé posé par des cases jouables (le tracé libre coupait le coin de S002_E002, non générée) | 57,3 km |
| 000094 | N008_E007 → N008_E008 → N008_E009 → N008_E010 → N007_E011 → N006_E011 : tracé libre de 87 km par le nord (N009_E007, non générée) ; tracé direct par la forêt, cases N008_E008 et N008_E009 ouvertes | 59,4 km |
| 000203 | N005_W009 → N006_W008 → N006_W007 → N006_W006 : retracée par des cases jouables (N006_W008, N006_W007) au lieu de N005_W008 et N005_W007, non générées : même longueur | 39,0 km |

Gardée telle quelle : **000160** (Ryvaldh → Ebhrazul par le Gibet du carrefour et l'Oratoire des voyageurs, lieux qui la
citent) ; la route 000234 rend la sienne au Relais de la route de Ryvaldh. **000074** reste imposée par le Deathtrap Canyon
(v1.0.84) : l'ancienne route du départ des démons (cases S006_E008 à S009_E009, gardées au master depuis la v1.0.61) devient un
sentier secondaire, embranchement de 000074 (000236, Piste des Morts).

**Les 22 cellules perdues au v1.0.105** : 17 retrouvent une route (Ebhrazul – Grhavelt – Dhazkmer – Dhuzvelt : 000231 à
000234 ; Hilvakh – Gharzuk : 000229 ; Orkh : 000228 ; Syzygie – Treuvhal : 000230 ; départ démon : 000236 ; Ysenkhal –
Vozmarkh : 000235). **Exception documentée** : N018_W012, N019_W012, N020_W012, N021_W011 et N021_W012, cases de
**haut-fond de la baie de l'Île de la Trêve** (`shallow_sea`) : la route Brenhaval – Duzhmoroth du générateur ne faisait
qu'en longer les bords ; l'île est desservie par les routes du lore de l'ouest (000214 à 000216) ; tracer une route dans
la baie demanderait une chaussée, que le lore n'a pas. Truceholm (Thrival, îlot) garde son seul sentier (000220).

**Services** : nouvelles sorties terrestres → `generate_city_services.py` ajoute 14 palefreniers (écuries) : 1242 → **1256**
PNJ. 000017 reste de type `road` (en `path`, le Palais aurait perdu une sortie et un PNJ d'écurie).

**2. Route 000017 (Atmosphère → Palais des Maîtres des Dragons).** Le tracé libre échouait (case du Palais enclavée par
les neiges éternelles, seul chemin de 363 km). Solution : le **col** — la case S002_W003, que les notes de l'Atmosphère
nomment l'entrée de la **Passe des Dragons** `[DÉDUCTION BD-T2 p.27-29]`, est ajoutée au tracé (S001_W003 → S002_W003 →
S003_W004) : la route est tracée en jeu (28,6 km, pente ≤ 16 %). Les cases de la passe et de l'Atmosphère, et
celles de la route Magistrya – Atmosphère (000010, BD-T2 : même route depuis Magistrya), sont ouvertes (groupe D). Le
Palais reste sans entrée au master : la route finit au point praticable de sa case (comme 000124 depuis Drakhenhal).

**3. Balises de route.** Les balises posées le long de routes du générateur qui ne sont plus tracées sont **replacées** :
position manuelle (`position_x_m` / `position_z_m` du lore → `sync_positions.py` → `position` du master) à 70 m du bord
d'une route du lore, à la sortie de la poche qu'elles balisent (choix plus cohérent que de tracer une route pour elles :
leur rôle est de marquer la sortie par les routes existantes). Descriptions du master et notes mises à jour.

| Balise | Case | Position (m) | Route |
|---|---|---|---|
| Borne des Géants du nord | N011_E008 | 2787, -3862 | 000143, route de Kendrhir, sortie nord-est de la poche (avant : N012_E008, route de Stohnvar du générateur ; un premier point, à 3 m au-dessus de la mer, a été écarté) |
| Borne des Géants de l'ouest | N011_E008 | -3443, 4105 | 000144, route d'Askhvir, sortie sud-ouest |
| Borne des Géants du sud | N011_E008 | -2015, 4199 | 000238, route de Feyhin Lokcthat, sortie sud |
| Stèle des Deux Fois Nés | S009_E010 | 553, 3234 | 000074, route de Der Hem Shelbem, au nord de la nécropole |

Borne des Monts de Moork : déjà à 373 m d'une route (route du générateur gardée, corridor de Ghrunke Dash) ; inchangée.
Stèle des Flèches blanches (N008_W007) : balise de la Porte 5, posée hors route en v1.0.85 (« à 3 km au sud du château »),
hors du contrôle ; Borne-frontière renversée (S009_E019) : 41 m du sentier 000235.

**4. Passages des routes du lore par des cases non générées.** Les 15 passages relevés au v1.0.105 (10 passages réels et
5 coins coupés) :

| Route | Passage au v1.0.105 | Solution |
|---|---|---|
| 000064 Lhynn – Dhuzmar | S001_W010 | ouverte (groupe A) |
| 000120 Via Magna Lhynn – Kholvard | N000_W009, S001_W009, S001_W008 | ouvertes (A) |
| 000120 Via Magna Kholvard – Magistrya | N000_W007 à N002_W004 (6 cases) | ouvertes (C) |
| 000120 Via Magna fief de Garundel – Harrodh | N000_E004 à N004_E008 (9 cases) | ouvertes (E), sauf N001_E005 (voisine de la grotte du premier-né doré, N002_E004) : la route passe par N000_E006 |
| 000148 Ghrunke Dash – Ghrimfeth | S006_E014 (coin, 880 m), S005_E014 à S003_E012 | ouvertes (F) ; S006_E014 (coulées) car les deux voisines du pas diagonal S006_E015 → S005_E014 étaient fermées |
| 000150 Village fantôme – Garundel | S002_E005 | ouverte (G) |
| 000203 Dys – Ghwenaëth | N005_W008, N005_W007 | **retracée** par N006_W008 et N006_W007, jouables (même longueur) |
| 000209 Fhelvakt – Hazhaëlin | N009_E000, N008_E000, N008_E001, N007_E001 | ouvertes (H) |
| 000211 Kholvard – Skhaldrach | S002_W007, S002_W008 | ouvertes (B) |
| 000094 Feyhin Lokcthat – Mhozrak | N009_E007 (tracé libre de 87 km par le nord) | **retracée** par N008_E008 et N008_E009 (ouvertes, I), 60 km ; N009_E007 ouverte pour 000238 |
| 000010 Magistrya – Atmosphère | N001_W003 (2 coins) | ouvertes avec la Passe des Dragons (D) |
| 000072 Camp de l'Oracle – Mhillenz (coin de S002_E002) | 200 m | **retracée** par S001_E003 (cases jouables) |
| 000097 Shezhold – Nykhfeld (coin de N002_E012) | 160 m | N002_E012 ouverte (J) : les deux voisines du pas diagonal étaient fermées |

Un passage non relevé au v1.0.105 est apparu au contrôle de connexité : **Fhelvakt et Hazhaëlin** (cases isolées décidées
en v1.0.73) n'étaient reliés qu'entre eux. Les routes du lore d'**Arkhanyra** (000086 depuis Magistrya, 000091 depuis le
Camp de l'Oracle, 000207 vers Hazhaëlin) sont ouvertes (groupe K) : Arkhanyra (`hamlet_0205`, N004_E001) devient jouable.
De même Kholvard (case isolée, reliée par la Mine de la Traverse) et Feyhin Lokcthat (case isolée) sont reliés à pied.

**Cases ouvertes** (68, `generated_cells`, 8 nouvelles dernières lignes, commentaire du master mis à jour) : 48 cases de
passage, puis 20 **trous intérieurs** (case terrestre bordée sur au moins 3 côtés par des cases jouables, itéré), hors cases
sensibles (grottes de dragons, entrées ophidiennes et leurs 8 voisines) et hors chaîne de la Mine de la Traverse (N000_W008,
N001_W007, gardées fermées : le passage y est souterrain). Toutes terrestres. Cellules jouables : **413 → 481**.

| Groupe | Motif | Cases |
|---|---|---|
| A | Via Magna Lhynn - Kholvard (000120) et route Lhynn - Dhuzmar (000064) | N000_W009, S001_W009, S001_W008, S001_W010 |
| B | route Kholvard - Skhaldrach (000211) | S002_W007, S002_W008 |
| C | Via Magna Kholvard - Magistrya (000120) | N000_W007, N000_W006, N001_W006, N001_W005, N002_W005, N002_W004 |
| D | Passe des Dragons : route Magistrya - Atmosphère (000010) et route Atmosphère - Palais des Maîtres des Dragons (000017) | N001_W003, N000_W003, S001_W003, S002_W003 |
| E | Via Magna fief de Garundel - Harrodh (000120) | N000_E004, N000_E005, N000_E006, N001_E006, N002_E006, N002_E007, N003_E007, N003_E008, N004_E008 |
| F | route Ghrunke Dash - Ghrimfeth (000148) | S006_E014, S005_E014, S005_E013, S004_E013, S003_E013, S003_E012 |
| G | route Village fantôme - fief de Garundel (000150) | S002_E005 |
| H | route Fhelvakt - Hazhaëlin (000209) | N009_E000, N008_E000, N008_E001, N007_E001 |
| I | routes de Feyhin Lokcthat : Whispers Hill - Feyhin Lokcthat (000238) et Feyhin Lokcthat - Mhozrak (000094) | N009_E007, N008_E008, N008_E009 |
| J | route Shezhold - Nykhfeld (000097) | N002_E012 |
| K | routes d'Arkhanyra : Magistrya - Arkhanyra (000086) et Hazhaëlin - Arkhanyra (000207) ; Fhelvakt et Hazhaëlin reliés au réseau jouable | N002_W001, N003_W001, N003_E000, N004_E000, N004_E001, N005_E001, N005_E002, N006_E002 |
| T | trous intérieurs | N000_E003, N000_W002, N001_W004, N003_E012, N003_W002, N006_E001, N009_E008, S001_E005, S002_W009, S003_E005, S003_E014, S003_W007, S004_E011, S005_E015, S003_W006, S004_E012, S004_E014, S004_E015, S005_E010, S005_E012 |

**Lieux** : un lieu `[GD]` par case vide (64), POI réel dans `pois` du master, décalage choisi par la sonde du générateur
(au sec, hors route, rivière, lac et ville) ; Moros (`poi_moros`, cité, BD-T12), l'Atmosphère, Haawling Spines et Arkhanyra
gardent leur entrée, rien n'est ajouté sur leur case. La Passe
des Dragons porte le nom de la BD `[DÉDUCTION BD-T2]`. Niveaux d'après `niveau_ref` et les lieux voisins, **à valider**. Noms
vérifiés contre les PNJ de service (« Pierre aux elfes », « Pierres levées du sel » et « Rond des fées » renommés « Menhir aux
elfes », « Menhirs du sel » et « Cercle des fées » : « pierre » et « rond » entrent dans des noms de PNJ).

| Case | Lieu `[GD]` (lieu, POI, genre) | Niveaux |
|---|---|---|
| N000_W009 | **Bornes milliaires de la Via Magna** (`lieu_bornes_milliaires_de_la_via_magna`, `poi_bornes_milliaires_de_la_via_magna`, `monolithe`) | 10-14 |
| S001_W009 | **Relais de poste impérial** (`lieu_relais_de_poste_imperial`, `poi_relais_de_poste_imperial`, `camp`) | 12-16 |
| S001_W008 | **Champs de la Couronne** (`lieu_champs_de_la_couronne`, `poi_champs_de_la_couronne`, `elevage`) | 12-16 |
| S001_W010 | **Prés de la route de Dhuzmar** (`lieu_pres_de_la_route_de_dhuzmar`, `poi_pres_de_la_route_de_dhuzmar`, `elevage`) | 10-14 |
| S002_W009 | **Moulin à vent abandonné** (`lieu_moulin_a_vent_abandonne`, `poi_moulin_a_vent_abandonne`, `ruine`) | 12-16 |
| S002_W007 | **Halte des charrois de Kholvard** (`lieu_halte_des_charrois_de_kholvard`, `poi_halte_des_charrois_de_kholvard`, `camp`) | 14-18 |
| S002_W008 | **Fours à minerai de Kholvard** (`lieu_fours_a_minerai_de_kholvard`, `poi_fours_a_minerai_de_kholvard`, `camp`) | 14-18 |
| S003_W007 | **Ancienne galerie de Kholvard** (`lieu_ancienne_galerie_de_kholvard`, `poi_ancienne_galerie_de_kholvard`, `mine`) | 15-19 |
| S003_W006 | **Abri des bergers de la corniche** (`lieu_abri_des_bergers_de_la_corniche`, `poi_abri_des_bergers_de_la_corniche`, `camp`) | 12-16 |
| N000_W006 | **Croix des pèlerins de Moros** (`lieu_croix_des_pelerins_de_moros`, `poi_croix_des_pelerins_de_moros`, `sanctuaire`) | 15-19 |
| N001_W006 | **Puits de Moros** (`lieu_puits_de_moros`, `poi_puits_de_moros`, `camp`) | 16-20 |
| N001_W005 | **Tombeaux des caravaniers** (`lieu_tombeaux_des_caravaniers`, `poi_tombeaux_des_caravaniers`, `sanctuaire`) | 16-20 |
| N002_W005 | **Fortin de la Via Magna** (`lieu_fortin_de_la_via_magna`, `poi_fortin_de_la_via_magna`, `ruine`) | 15-19 |
| N002_W004 | **Citerne impériale** (`lieu_citerne_imperiale`, `poi_citerne_imperiale`, `ruine`) | 14-18 |
| N001_W004 | **Nid des scarabées géants** (`lieu_nid_des_scarabees_geants`, `poi_nid_des_scarabees_geants`, `salle`) | 15-19 |
| N001_W003 | **Camp des pèlerins de la Passe** (`lieu_camp_des_pelerins_de_la_passe`, `poi_camp_des_pelerins_de_la_passe`, `camp`) | 14-18 |
| N000_W003 | **Bivouac sous l’Atmosphère** (`lieu_bivouac_sous_l_atmosphere`, `poi_bivouac_sous_l_atmosphere`, `camp`) | 14-18 |
| S002_W003 | **Passe des Dragons** (`lieu_passe_des_dragons`, `poi_passe_des_dragons`, `defile`) | 18-24 |
| N000_W002 | **Mas abandonné de la plaine** (`lieu_mas_abandonne_de_la_plaine`, `poi_mas_abandonne_de_la_plaine`, `ruine`) | 12-16 |
| N000_E003 | **Scierie de la lisière** (`lieu_scierie_de_la_lisiere`, `poi_scierie_de_la_lisiere`, `camp`) | 15-19 |
| N000_E004 | **Lisière des bûcherons de Garundel** (`lieu_lisiere_des_bucherons_de_garundel`, `poi_lisiere_des_bucherons_de_garundel`, `camp`) | 16-20 |
| N000_E005 | **Chapelle de la Via Magna** (`lieu_chapelle_de_la_via_magna`, `poi_chapelle_de_la_via_magna`, `sanctuaire`) | 16-20 |
| N000_E006 | **Campement des gardes de la Voie** (`lieu_campement_des_gardes_de_la_voie`, `poi_campement_des_gardes_de_la_voie`, `camp`) | 17-21 |
| N001_E006 | **Relais des sables** (`lieu_relais_des_sables`, `poi_relais_des_sables`, `ruine`) | 18-22 |
| N002_E007 | **Arche de la Voie** (`lieu_arche_de_la_voie`, `poi_arche_de_la_voie`, `ruine`) | 18-22 |
| N003_E007 | **Tertre des voyageurs perdus** (`lieu_tertre_des_voyageurs_perdus`, `poi_tertre_des_voyageurs_perdus`, `sanctuaire`) | 18-22 |
| N003_E008 | **Bivouac des caravaniers d’Harrodh** (`lieu_bivouac_des_caravaniers_d_harrodh`, `poi_bivouac_des_caravaniers_d_harrodh`, `camp`) | 18-24 |
| N004_E008 | **Postes de guet d’Harrodh** (`lieu_postes_de_guet_d_harrodh`, `poi_postes_de_guet_d_harrodh`, `ruine`) | 18-24 |
| S006_E014 | **Fumerolles de la Baronnie** (`lieu_fumerolles_de_la_baronnie`, `poi_fumerolles_de_la_baronnie`, `gouffre`) | 24-30 |
| S005_E014 | **Gibet de la Baronnie** (`lieu_gibet_de_la_baronnie`, `poi_gibet_de_la_baronnie`, `ruine`) | 26-32 |
| S005_E013 | **Caravansérail pillé** (`lieu_caravanserail_pille`, `poi_caravanserail_pille`, `ruine`) | 24-30 |
| S004_E013 | **Camp des esclavagistes de Moork** (`lieu_camp_des_esclavagistes_de_moork`, `poi_camp_des_esclavagistes_de_moork`, `camp`) | 22-28 |
| S003_E013 | **Puits amer** (`lieu_puits_amer`, `poi_puits_amer`, `camp`) | 22-28 |
| S003_E012 | **Menhirs du sel** (`lieu_menhirs_du_sel`, `poi_menhirs_du_sel`, `monolithe`) | 20-26 |
| S003_E014 | **Tranchée des forçats** (`lieu_tranchee_des_forcats`, `poi_tranchee_des_forcats`, `salle`) | 22-28 |
| S004_E012 | **Tour de signaux de Moork** (`lieu_tour_de_signaux_de_moork`, `poi_tour_de_signaux_de_moork`, `ruine`) | 21-27 |
| S004_E014 | **Bergerie des nomades** (`lieu_bergerie_des_nomades`, `poi_bergerie_des_nomades`, `elevage`) | 22-28 |
| S004_E015 | **Autel de la Lune Noire** (`lieu_autel_de_la_lune_noire`, `poi_autel_de_la_lune_noire`, `sanctuaire`) | 24-30 |
| S005_E015 | **Abri sous roche des contrebandiers** (`lieu_abri_sous_roche_des_contrebandiers`, `poi_abri_sous_roche_des_contrebandiers`, `salle`) | 26-32 |
| S005_E012 | **Tombes ensablées** (`lieu_tombes_ensablees`, `poi_tombes_ensablees`, `sanctuaire`) | 20-26 |
| S002_E005 | **Cercle des fées** (`lieu_cercle_des_fees`, `poi_cercle_des_fees`, `sanctuaire`) | 16-22 |
| S001_E005 | **Souche creuse des lutins** (`lieu_souche_creuse_des_lutins`, `poi_souche_creuse_des_lutins`, `salle`) | 16-20 |
| S003_E005 | **Clairière des mantes** (`lieu_clairiere_des_mantes`, `poi_clairiere_des_mantes`, `camp`) | 16-22 |
| S004_E011 | **Ferme des orties** (`lieu_ferme_des_orties`, `poi_ferme_des_orties`, `elevage`) | 20-26 |
| S005_E010 | **Chaumière de l’herboriste** (`lieu_chaumiere_de_l_herboriste`, `poi_chaumiere_de_l_herboriste`, `camp`) | 20-26 |
| N009_E000 | **Empreintes du géant** (`lieu_empreintes_du_geant`, `poi_empreintes_du_geant`, `monolithe`) | 30-34 |
| N008_E000 | **Camp des chasseurs de géants** (`lieu_camp_des_chasseurs_de_geants`, `poi_camp_des_chasseurs_de_geants`, `camp`) | 30-34 |
| N008_E001 | **Ossements de géant** (`lieu_ossements_de_geant`, `poi_ossements_de_geant`, `monolithe`) | 30-35 |
| N007_E001 | **Poste de guet elfe** (`lieu_poste_de_guet_elfe`, `poi_poste_de_guet_elfe`, `ruine`) | 20-26 |
| N009_E007 | **Abattis des géants** (`lieu_abattis_des_geants`, `poi_abattis_des_geants`, `camp`) | 30-34 |
| N008_E008 | **Fosse aux bêtes de Feyhin** (`lieu_fosse_aux_betes_de_feyhin`, `poi_fosse_aux_betes_de_feyhin`, `salle`) | 26-30 |
| N008_E009 | **Camp des rabatteurs orcs** (`lieu_camp_des_rabatteurs_orcs`, `poi_camp_des_rabatteurs_orcs`, `camp`) | 28-32 |
| N009_E008 | **Affût des chasseurs de Feyhin** (`lieu_affut_des_chasseurs_de_feyhin`, `poi_affut_des_chasseurs_de_feyhin`, `camp`) | 26-30 |
| N002_E012 | **Tour de guet orque** (`lieu_tour_de_guet_orque`, `poi_tour_de_guet_orque`, `ruine`) | 18-24 |
| N003_E012 | **Parc à chevaux des orcs** (`lieu_parc_a_chevaux_des_orcs`, `poi_parc_a_chevaux_des_orcs`, `elevage`) | 18-23 |
| N003_W002 | **Tumulus de la plaine de Magistrya** (`lieu_tumulus_de_la_plaine_de_magistrya`, `poi_tumulus_de_la_plaine_de_magistrya`, `sanctuaire`) | 12-16 |
| N002_W001 | **Halte des pèlerins de l’Oracle** (`lieu_halte_des_pelerins_de_l_oracle`, `poi_halte_des_pelerins_de_l_oracle`, `camp`) | 12-16 |
| N003_W001 | **Vergers abandonnés** (`lieu_vergers_abandonnes`, `poi_vergers_abandonnes`, `elevage`) | 12-16 |
| N003_E000 | **Champs d’orge d’Arkhanyra** (`lieu_champs_d_orge_d_arkhanyra`, `poi_champs_d_orge_d_arkhanyra`, `elevage`) | 13-17 |
| N004_E000 | **Moulin d’Arkhanyra** (`lieu_moulin_d_arkhanyra`, `poi_moulin_d_arkhanyra`, `camp`) | 13-17 |
| N005_E001 | **Menhir aux elfes** (`lieu_menhir_aux_elfes`, `poi_menhir_aux_elfes`, `monolithe`) | 16-20 |
| N005_E002 | **Clairière des chasseurs elfes** (`lieu_clairiere_des_chasseurs_elfes`, `poi_clairiere_des_chasseurs_elfes`, `camp`) | 16-20 |
| N006_E001 | **Ruines du domaine elfique** (`lieu_ruines_du_domaine_elfique`, `poi_ruines_du_domaine_elfique`, `ruine`) | 18-22 |
| N006_E002 | **Cabane du garde-forestier** (`lieu_cabane_du_garde_forestier`, `poi_cabane_du_garde_forestier`, `camp`) | 18-22 |

**Contrôles (a)/(b)/(c)** (`ana.py`, `conn.py` sur une sonde du générateur, puis test C++) : (a) aucune ville ou hameau jouable
sans route du lore (extrémité ou à moins de 400 m) ; toutes les villes jouables sont reliées à pied aux 7 départs par des
routes entièrement jouables, sauf les 4 villes de l'Île de la Trêve (réseau propre) ; (b) 3 Bornes des Géants et Stèle à
70 m d'une route, Borne des Monts de Moork à 373 m ; (c) aucune route du lore ne sort des cellules jouables pour y revenir.
**Exceptions documentées** : 43 routes du lore mènent à une zone fermée et s'arrêtent au mur invisible (ex. Northind –
Haevrin, Hazhaëlin – Askhvir, Fhelvakt – Haevrin) : ce ne sont pas des passages entre deux zones jouables ; baie de l'Île
de la Trêve (ci-dessus). 165 routes du lore tracées sur 165 (000017 comprise) ; 10 routes du générateur gardées (13 au
v1.0.105 : Marn – Haeldorf, Lhynn – Dhuzmar et fief de Garundel – Village fantôme sont désormais doublées par des routes du lore
entièrement jouables).

**Ce qui est réel en jeu** : les 68 cases, 64 POI, les 11 routes créées et les 4 tracés corrigés, les positions des 4
balises. **Lore seulement** : niveaux, intérieurs, noms `[GD]`.

**Rendu** : `routes_jeu_v1106.png` (rapport du lot) — routes tracées en jeu au v1.0.105 (gauche) et au v1.0.106 (droite),
cases ouvertes en jaune, routes créées ou corrigées en vert, balises de route.

**Tests** : `world_gen_tests`, nouveau test « routes v1.0.106 » ((a), (b), (c), 68 cases terrestres, 11 routes créées
tracées, 000017 par S002_W003, 64 lieux au sec seuls sur leur case, baie de l'île sans route) ; tests adaptés : « lieux
v1.0.85/86 » (balises mesurées sur les routes tracées en jeu), « lieux v1.0.89 » (52 cases dans la boîte du Royaume des
nains de l'est : S004_E015 et S005_E015 en plus), « routes du lore v1.0.105 » (000017 tracée, 481 cellules, case témoin
sans route : N019_W012), « placement v1.0.95 » (seules les 4 balises ont une position manuelle). Contrôles du lore :
services 1256 PNJ, 89 références orphelines (inchangé), `sync_routes.py --check`, `sync_positions.py --check`.

**Points incertains** : tracés `[GD]` des 11 routes (à revoir dans l'éditeur) ; Piste des Morts en double de 000074 ;
ouverture de 68 cases sans demande explicite case par case (méthode des lots 16, 19, 29) ; niveaux 30-35 sur la route
Fhelvakt – Hazhaëlin (Gigantomorphes 30-56) contre 20-26 côté elfe ; baie de l'Île de la Trêve laissée sans route.


### 16.36 Le gouffre caché de Deathtrap Canyon et sa ville (v1.0.107)

Lot 32, idée du propriétaire (12/11/2026, validée : lieu Deathtrap Canyon S008_E010, habitants = peuple oublié
neutre) : « un gouffre qui n'est pas facilement visible ; le seul moyen pour les joueurs de le trouver est de mourir
et d'aller au point de résurrection, qui doit se trouver au fond du gouffre avec une ville. Le gouffre est un peu
sombre et éclairé de torches parsemées. » `meta.version` 1.0.107 ; registre : 1 entrée ; script reproductible hors
dépôt `lore_v1107.py` (appliqué au fichier v1.0.106) et `master_v1107.py`. Aucun identifiant supprimé.

**Lore** (tout est `[GD]` à valider, sauf la décision elle-même) :

| Fiche | Contenu |
|---|---|
| `lieu_gouffre_des_revenus` — **Gouffre des Revenus** (type `gouffre_poi`, nouveau type « Gouffre ») | fosse fermée dans la crête, **2,3 km à l'est de la gorge** que suit la route 000074 (§16.13), sans route ni sentier ; `secret: true`, `entree_cachee: true` ; position 2300 m est, 200 m nord du centre de S008_E010 |
| `lieu_fente_des_revenus` — **Fente des Revenus** (`passage_poi`) | galerie taillée (fente de 12 m, ≈ 1,5 km, pente régulière ≈ 15 %) qui remonte du fond vers une entrée cachée par des éboulis, ≈ 730 m à l'est de la route ; `secret`, `entree_cachee` ; position = l'entrée (750 m est, 650 m sud) |
| `ville_thurvhal` — **Thurvhal** (village, `secret: true`) | village au centre du fond ; `faction_control` `faction_neutral` ; services générés (8 PNJ dont le **fossoyeur** et le cimetière) ; PNJ nains et humains (`RACE_VILLES` de `generate_city_services.py`) |
| `faction_ghaurdes` — **les Ghaurdes** (`peuple_oublie`, neutre, non jouable) | mineurs nains du soufre et du sel et exilés humains (déserteurs, bannis) bloqués au fond par un éboulement il y a des générations ; ils ont rouvert la Fente sans la montrer ; ils accueillent les « revenus » (les morts du canyon qui se réveillent à leur cimetière, au pied de la Pierre d'Appel, vestige de la cité antique du canyon) |
| `char_gd_mhaldra` (Mhaldra, Ancienne, naine) ; `char_gd_kerreth` (Kerreth, guide de la remontée, humain) | PNJ nommés de Thurvhal ; le fossoyeur est le PNJ de service `pnj_ville_thurvhal_cimetiere_01` |
| `quest_gd_les_revenus` (niv. 30), `quest_gd_la_remontee` (32), `quest_gd_ce_que_garde_le_gouffre` (38, groupe) | découverte (réveil au cimetière, fossoyeur, Mhaldra, embouchure de la Fente) ; remontée (serment, Fente, éboulis, retour : l'accès par le haut est connu) ; secret du gouffre (stèle jumelle de la Pierre d'Appel dans les ruines du canyon, gardée par les spectres) ; `etapes_struct` situées |
| `regle_gouffre_des_revenus` | règle « découverte par la mort » (aucune règle de réapparition spéciale, voir plus bas) |
| `cells` S008_E010 | note `[DÉCISION] (v1.0.107)` |

**Niveaux** : région Baronnie de Moorks (18-45) ; le canyon porte déjà ses créatures (chauves-souris géantes 30-40,
spectres 40-52) et ses lieux voisins (mine de soufre 26-32, grotte aux chauves-souris 30-38, stèle et nécropole 40-56,
balisée) : le fond est un **refuge sans monstre**, les quêtes vont de 30 à 38. Pas de nouvelle créature ni de balise.

**Secret** : la ville et les deux lieux ont `secret: true`. Éditeur (`lune-noire-editor.html` et sa copie `-v20`) :
nouveau calque **🔒 « Lieux et villes cachés »** (`caches`), désactivé à chaque ouverture comme les dragons et les
Ophidiens ; sans lui, la ville et les lieux ne sont pas dessinés (ni calque Villes, ni Lieux remarquables, ni densité,
ni sous-filtres) ; info-bulle « secret — ville cachée, hors de la carte publique ». Jeu : la ville secrète est absente
de `places.json` `cities` (carte du monde, bannières, radar), de la carte du continent et des rues et bâtiments de
`map_features.bin` ; elle est recopiée dans `secret_cities` (non lu par le client) pour un futur mécanisme de découverte
(v1.0.110 : `secret_cities` remplacé par `secret_places.json`, réservé au serveur, voir 16.37).

**Générateur** (`tools/world_gen`) : nouveau relief **`gouffre`** au master (`gouffre_des_revenus`, ancré sur
`ville_thurvhal`, qui a une position manuelle : **le gouffre suit la ville**, `sync_positions.py` l'admet pour ce seul
type de relief) et clé **`secret`** des villes.

- Fosse **creusée** (jamais de relèvement), appliquée en dernier dans `MacroHeight` : fond plat à **410 m** = point le
  plus bas du pourtour (64 directions, à `floor_radius_m` × 1,13 + `wall_m` + 100 m) − `depth_m` (85 m) ; pourtour moyen
  ≈ 556 m, donc **≈ 146 m sous le terrain environnant** (85 à 230 m selon le côté) ; fond de 380 m de rayon (contour
  lobé ± 13 %, ≈ 800 m de large), parois abruptes sur 45 m (≥ 83 m de haut juste derrière le fond) ;
- **galerie de la Fente** (4 points depuis le centre du gouffre) : sol au niveau du fond tant qu'elle traverse le fond,
  puis pente régulière (14,6 %) jusqu'au terrain de l'entrée (608 m) ; fente de 6 m de demi-largeur, parois de 10 m ;
  à ciel ouvert (la heightmap ne fait pas de tunnel) ; l'entrée est derrière une crête (622 m) qui la cache de la
  route ;
- routes : le gouffre et la galerie sont fermés à l'A* ; la ville secrète n'entre ni dans le réseau du générateur ni
  comme ancre de case d'une route du lore : **la route 000074 et tout le réseau sont identiques au bit près** ;
- ni lieu procédural, ni étang, ni faune dans le gouffre et la galerie ; le peuple des lieux procéduraux des cellules
  voisines ne change pas (une ville secrète est ignorée hors de sa cellule) ;
- **torches** : le mesh `Torch_Metal` (déjà utilisé aux portes des villes) est un vrai décor (`scatter.bin`) :
  **36** : au pied des parois du fond (une tous les ~140 m de pourtour) et dans la galerie (une tous les 70 m, en quinconce), aucune dehors ; éboulis de l'entrée
  (jusqu'à 9 blocs de `Rock_Medium_*`, passage laissé libre).

**Ce qui est réel en jeu et ce qui attend le client** :

| Élément | État |
|---|---|
| Relief (fosse, parois, galerie, entrée) | réel (heightmap, splat, collisions du terrain) |
| Thurvhal (bâtiments, rues, PNJ d'ambiance, auberge) | réel (cellule générée) |
| Cimetière neutre et auberge | réels (`respawn_points.txt` de cell_s008_e010, lus par le shard) |
| Torches (mesh), éboulis | réels (décor) |
| Lumière des torches | **donnée** : `world.point_lights` du zone.json (36 lumières « torch », allumées jour et nuit) ; le client ne lit qu'un fichier global (`lights/dynamic_lights.json`, 64 au plus) : à brancher |
| Fond « sombre » | **donnée** : `world.ambiance_zones` du zone.json (disque, altitudes du fond et du bord, `darkness` 0,65) ; aucun réglage d'ambiance par zone au client : à faire |
| Carte publique | ville absente ; bannière d'entrée, radar et ambiance sonore de ville absents dans Thurvhal (v1.0.110 : la ville n'est plus du tout dans les données du client, voir 16.37) |

**Réapparition** (vérifiée dans le code du shard) : `ServerApp::InitRespawnPoints` concatène au démarrage les
`zones/<cellule>/respawn_points.txt` de toutes les cellules générées ; ces fichiers sont écrits par le générateur
(`Population.cpp`) : un cimetière (faction `-`, neutre) et une auberge par ville du lore et par hameau procédural, les
services `cimetiere` du lore n'y jouent aucun rôle. `ServerApp::HandleRespawnRequest` choisit, sur la même carte,
le point du type demandé **le plus proche du lieu de mort en distance horizontale (X, Z)**, filtré par
`IsGraveyardEligibleForRespawn` (`RespawnRules.h` : un cimetière neutre est éligible partout). Le système ne connaît
pas la profondeur : la distance horizontale suffit, le gouffre étant sous la crête du canyon. Il suffisait donc de
poser une ville au fond pour que son cimetière soit le plus proche : **aucune modification du shard ni de la règle**.

Étendue (relevé sur 24 cellules générées avant / après, grille de 100 m) : le cimetière de Thurvhal (102372, 79839,
y 411) gagne **85,6 % de S008_E010** (toute la crête et la gorge ; seuls le coin nord-ouest, vers les hameaux de
S007_E009, et la bordure sud, vers le hameau de S009_E010, gardent leur cimetière), **tout le disque de 4 km** autour du
POI Deathtrap Canyon, 54,7 % de S008_E011 (la crête jusqu'à la Grotte aux chauves-souris, case sans cimetière) et une
frange de 0,5 à 1,5 % de S008_E009 et S009_E010 (et des cases non jouables S007_E010 / S007_E011, derrière le mur
invisible). Aucun autre point ne change de cimetière. **Zone du canyon garantie** (test) : disque de 3 km autour du
POI, route 000074 dans ce disque, gouffre et galerie, pour toutes les factions.

**Preuve « monde inchangé ailleurs »** : générateur avant / après sur 24 cellules (les 22 cellules jouables de S005 à
S010 × E008 à E013, plus N002_W010 et N011_E008) : 265 fichiers, **seuls les 8 fichiers de cell_s008_e010 changent**
(terrain, splat, herbe, décor, bâtiments, spawners, respawns, zone.json) ; dans S008_E010, la faune perd 2 groupes
(dans le gouffre), la ville gagne 16 PNJ d'ambiance ; les 28 lieux procéduraux et les routes ne bougent pas.

**Rendu** : `gouffre_v1107.png` (rapport du lot) — vue de dessus de S008_E010 et zoom (gorge et route 000074, galerie,
entrée, gouffre, ville, cimetière, torches), coupe route → éboulis → galerie → fond → paroi est, relief avant en
pointillé.

**Tests** : `world_gen_tests`, nouveau test « gouffre v1.0.107 » (profondeur et fond plat, parois ≥ 80 m, galerie
régulière ≤ 30 %, relief identique hors de la boîte du gouffre, ville au fond, route 000074 et tout le réseau
identiques au monde sans gouffre, aucune route dans le gouffre ni vers Thurvhal, entrée à 500-1000 m de la route,
autres villes, POI et cellules jouables inchangés, cellule déterministe, ni lieu procédural ni faune dans le gouffre,
cimetière neutre au fond, torches et données, S008_E011, S009_E010 et S007_E009 identiques octet pour octet au monde
sans gouffre, `places.json`, réapparition au cimetière du gouffre pour une mort dans le canyon — copie de la règle du
shard avec `IsGraveyardEligibleForRespawn` sur les cimetières de toutes les cellules jouables assez proches pour
concurrencer — et inchangée ailleurs) ; tests adaptés : « placement v1.0.95 » (Thurvhal, seule ville à position), « routes v1.0.106 » (la ville secrète, sans
route par construction, est hors du décompte des villes reliées).
`world_places_tests`, `start_locations_tests`, `respawn_rules_tests`. Éditeur : `test_editor_layers.py` (calque
`caches` : défaut inactif, jamais mémorisé, ville et lieux dessinés seulement avec lui, info-bulle) et
`test_editor_roundtrip.py` sur les deux copies, `test_editor_routes.py`, `test_editor_forms.py --rapide`,
`test_editor_fiches.py`. Lore : services 1256 → 1264 PNJ (`generate_city_services.py`, `--check`,
`validate_city_services.py`), `sync_positions.py --check` (2 avertissements attendus : les lieux secrets n'ont pas
d'entrée au master), `sync_routes.py --check`, 89 références orphelines (inchangé).

**Déploiement** : le code du shard ne change pas, mais ses **données** changent : `respawn_points.txt` de
cell_s008_e010 (nouveau cimetière et auberge), lu au démarrage du shard → monde régénéré (CI) puis **redémarrage du
shard** avec ces données ; le client doit recevoir la même cellule (terrain, décor, zone.json).

**Points incertains** : noms `[GD]` (Gouffre des Revenus — « revenus » au sens de « revenants » —, Thurvhal, Ghaurdes,
Mhaldra, Kerreth, Fente) ; une partie de S008_E011 (Grotte aux chauves-souris) renvoie aussi au gouffre (pas de
cimetière plus proche) ; galerie à ciel ouvert faute de tunnels ; écurie générée par la grille (1 minimum) au fond d'un
gouffre ; lumières et ambiance sombre à brancher côté client ; mécanisme de « lieu découvert » à définir.

### 16.37 Lieux secrets cachés aux joueurs (v1.0.110)

**Décision du propriétaire (13/11/2026)** : « option a » du point 65 de la vérification finale. Un lieu
secret ne doit jamais être lisible par un joueur, ni sur la carte du jeu ni dans les fichiers du client.

**Constat (v1.0.109)** : le générateur recopiait **tous** les POI du master dans `places.json` (livré au
client) avec position exacte et description : les 11 grottes des dragons de Xygga et l'entrée ophidienne du
Puits des Lianes apparaissaient sur la carte du jeu une fois leur zone découverte (3 sont sur des cellules
générées : S008_E012, N010_E012, N010_E010). La ville secrète Thurvhal était écartée de la liste publique
mais recopiée dans `secret_cities` du même fichier.

**Règle** :

| Où | Effet de `secret: true` |
|---|---|
| Lore (`villes`, `lieux`) | case **« 👁️ Secret »** des formulaires lieu et ville de l'éditeur ; décochée = champ retiré (lieu public) ; calques secrets inchangés (dragons, Ophidiens, « Lieux et villes cachés ») |
| Master (`cities`, `pois`) | clé `"secret": true` ; interdite pour une ville de départ (v1.0.107), un portail relié (`link`) et une extrémité de route du lore (`lore_roads`, refus du générateur) |
| `places.json` (client) | ville et POI secrets **absents** (carte du jeu, bannières, radar, son de ville) ; plus de clé `secret_cities` |
| `secret_places.json` (nouveau) | `world/<monde>/secret_places.json`, même schéma que `places.json` (`"secret": true`, `cities`, `pois`) ; supprimé s'il n'y a aucun secret (Enfers) |
| Paquet client Windows | `secret_places.json` **retiré** (`Copy-GameData -StripServerOnly`, `.github/scripts/package-windows.ps1`), contrôle d'absence ; il reste dans le paquet serveur (deploy/docker) |
| Shard | l'annuaire des MJ (`GmPlaceDirectory`, `/tp`, `/places`, position) lit aussi `secret_places.json` : détail préfixé « secret · » |
| Terrain | inchangé : le lieu est toujours généré (aplanissement, décor) ; seul son affichage est caché |

**Lieux secrets (15)** : au master, 12 POI — `poi_grotte_xygga`, les 10 `poi_grotte_premier_ne_*`,
`poi_ophidiens_puits_des_lianes` — et la ville `ville_thurvhal` ; au lore seulement (pas de POI au master),
`lieu_gouffre_des_revenus` et `lieu_fente_des_revenus`. Restent **publics** : l'Entrée des Abysses
(`entree_cachee` sans `secret`, un lieu connu de la BD), la Bouche des Roseaux et la Faille des Mues (entrées
ophidiennes sans POI au master). `[GD]` : liste à revoir par le propriétaire.

**Contrôle** : `tools/lore/check_secrets.py` (workflow « Lore — services des villes ») échoue si une fiche
secrète au lore ne l'est pas au master (ou l'inverse), si un secret du master n'a pas de fiche liée, ou si une
route du lore mène à un lieu secret. Tests : `world_gen_tests` (places.json sans aucun secret, secret_places.json
avec tous), `gm_place_directory_tests` (lieux secrets marqués), `test_editor_fiches.py` (case Secret cochée,
décochée, export identique).

**Reste à faire** : un mécanisme de **lieu découvert** (le serveur révèle un secret au joueur qui l'a trouvé,
par exemple en entrant dans son rayon) ; sans lui, un lieu secret n'apparaît jamais sur la carte du joueur. **Fait en v1.0.114** (16.41).

### 16.38 666 cimetières et exploit du pèlerin (v1.0.111)

**Décision du propriétaire (13/11/2026)** : le monde des Royaumes compte **toujours exactement 666 cimetières**
(points de réapparition `graveyard` des `respawn_points.txt` des cellules jouables, un par ville du lore et par
hameau procédural, dont celui de Thurvhal au fond du Gouffre des Revenus). Ce nombre est celui de la génération
v1.0.110 (481 cellules). Tout ajout de cimetière (par exemple des cimetières isolés pour les cases qui n'en ont
pas) doit être compensé ailleurs.

**Contrôle** : la CI `build-linux` compte les cimetières après la génération du monde et **échoue** s'il n'y en a
pas exactement 666.

**Exploit** `exploit_pelerin_des_666_tombes` [GD] « Le Pèlerin des Six Cent Soixante-Six Tombes », type
`exploration`, titre « Pèlerin des Tombes » : visiter les 666 cimetières. Mécanique serveur faite en v1.0.114 (16.41) ; prévue ici (cimetières
visités mémorisés par personnage, réapparition forcée non comptée, cimetière secret de Thurvhal compris).

**État mesuré (v1.0.110)** : 81 cases jouables sans cimetière ; par endroits le cimetière le plus proche est à
une vingtaine de kilomètres. Répartition revue en v1.0.112 (16.39).

### 16.39 Répartition des 666 cimetières (v1.0.112)

**Décision du propriétaire (13/11/2026)** : « choix 1 », redistribuer **à nombre constant**. Précision : une cellule
n'est pas limitée à un seul lieu ou élément de décor ; une ville ou un hameau et plusieurs éléments de décor peuvent
y cohabiter (un cimetière isolé s'ajoute donc sans difficulté).

**Avant** (v1.0.110) : 666 cimetières, tous attachés à une ville du lore ou à un hameau procédural ; 81 cellules
jouables sans cimetière ; jusqu'à une vingtaine de kilomètres du cimetière le plus proche.

**Règle** (master, section `graveyards`) :

| Clé | Valeur | Effet |
|---|---|---|
| `target` | 666 | `tools/world_gen` **échoue** si une génération complète (sans `--cells`) ne donne pas exactement ce nombre ; la CI `build-linux` le recompte aussi |
| `fill_empty_cells` | true | une cellule générée sans cimetière reçoit un **cimetière isolé** : au bord de la route la plus proche du centre de la case (côté sec et libre), sinon sur le premier point praticable autour du centre ; cercle de pierres et chandelier ; point de réapparition neutre |
| `without_graveyard` | 71 hameaux (95 depuis v1.0.119, 16.46 ; 129 depuis v1.0.122, 16.48 ; 131 depuis v1.0.124, 16.50) | hameaux procéduraux privés de cimetière (l'auberge reste) pour compenser |
| `village_only_cells` (v1.0.121) | 245 cases des lots de routes (16.48) + 7 des îles (16.50) + 542 cellules restantes (16.52) ; + 46 cases de mer sous les trajets des bateaux, ajoutées par le générateur (16.51) | seuls les villes et villages du lore y ont un cimetière : ni isolé, ni de hameau |

**Choix des 71 hameaux** : un à un, celui dont le cimetière est le plus proche d'un autre cimetière (cimetières isolés
comptés au centre de leur case), seulement dans une cellule qui garde au moins un cimetière. Calculé sur la génération
v1.0.110 ; si le générateur change les hameaux, le total ne fera plus 666 et la génération échouera : refaire le choix.

**Cellules de mer** : 10 des 81 cellules sans cimetière sont en pleine mer (autour de l'Île de la Trêve) : aucun site à
terre, pas de cimetière isolé (avertissement du générateur). Les 10 hameaux d'abord retenus dont le cimetière était le plus
isolé l'ont gardé : 71 cimetières isolés, 71 hameaux sans cimetière.

**Après** : chaque cellule jouable à terre a au moins un cimetière ; distance maximale au cimetière le plus proche réduite
d'environ moitié (mesure sur une grille de 1 km, mer comprise : ≈ 23,6 km → ≈ 12,8 km).

**Tests** : `world_gen_tests` (`TestCimetieresV1111` : master, cimetière isolé dans N011_E018, aucun sans
`fill_empty_cells`, hameau de N001_E011 sans cimetière).

### 16.40 Décisions du 13/11/2026 (v1.0.113)

Réponses du propriétaire aux questions ouvertes de la branche carte (CHANGELOG §4), toutes inscrites au registre
(`regle_canon_registre_decisions`, version 1.0.113) et dans `game_design.decisions_13_11`.

| Sujet | Décision |
|---|---|
| Noms `[GD]` | **Validés en bloc** (villes moyennes, Île de la Trêve, Hwakhari, gouffre, balises, lieux et quêtes des ouvertures, régions du sud-centre…) ; l'étiquette `[GD]` reste pour dire leur origine |
| Xygga | **Femelle**, « la Grande Dragonne rouge » (master et lore) |
| Premiers-nés `[GD]` | Vhaëlgorn (doré enflammé), Kharzhaëd (rouge à cornes), Thrögnavyr (tête de tricératops), Skhiraz (petit rouge épineux), Ysvaërnoth (blanc à cornes noires), Mordhakhal (noir aux ailes brunes), Ylghydrath (hydre), Frizhaldûr (glace), Azhvaëlin (bleu), Lhung-Tsaëm (oriental) |
| Calendrier | Année de jeu **3417 AO** `[GD]` ; noms des lunes et des jours validés |
| Niveaux | Raids de Kendrhir **38-56** gardés ; raids de fin 45/50/55/60 ; règle de faction **+5, seuil 20** |
| Balisage | **Couleur du nom de zone** selon l'écart de niveau (seul signal) |
| Harrodh | **Empire** |
| Île de la Trêve | « La Légion » = **Légion infernale et Légions impériales** |
| Zones de la Lune Noire | **Contre-quêtes** Lune Noire pour les quêtes ouvertes à tous (à écrire) |
| Ghulvathan | **N009_E011** (comme en jeu) ; question close |
| `faction_demons` (30 réf.) | → `faction_legion_infernale` |
| `race_half_dark_elf` (6 réf.) | → `race_dark_elf` |
| `race_menthat` (11 réf.) | race PNJ **créée**, rattachée à la Lune Noire |
| Hishtarland, Dyprokh | **Bateau** (lignes maritimes à rendre jouables) |
| Exploit des 666 cimetières | visite = **entrer dans le rayon OU y réapparaître** |
| Lieux secrets | **révélés sur la carte du joueur dès qu'il y entre** (pour lui seul) |
| Routes coupées | **ouvrir** les 2 routes coupées et les 43 routes arrêtées à une zone fermée |

**Arbitrages de lore `[GD]`** (demandés au propriétaire, à relire) :
- **Oracle** (v1.0.145 : forme BD stricte du T2 p.44 — 16.71 ; v1.0.146 : huit escaliers et huit portes, seules SO et E s'ouvrent — 16.72) : la rampe et l'escalier de briques du T2 et les huit escaliers blancs du T3 coexistent (deux vues du
  même site) ; lacs du destin (T11), colline à sanctuaire (T12) et antre (T14) sont après l'époque du jeu.
- **Heusgly** : aucune planche ne la dit « proche de Moork » ; elle reste en S006_E004.
- **Palais du Maître des Dragons** : un seul palais ; « au-delà des sept régions » est une façon de parler.

Références orphelines : 89 → **42** (33 identifiants). Au passage, une affiliation en double de `race_dzorak` à la
Lune Noire (sans note) est retirée.

### 16.41 Exploit des 666 cimetières et lieux secrets découverts (v1.0.114)

**Décisions du propriétaire (13/11/2026)** : mise en jeu des règles de 16.38 et 16.40, affichage « message discret +
compteur ».

| Règle | Effet en jeu |
|---|---|
| Cimetière visité | le personnage **vivant** entre dans un rayon de **15 m** autour du cimetière, **ou** y réapparaît après une mort (le cimetière choisi par le serveur au respawn) ; Royaumes seulement (pas les Enfers) |
| Exploit | `exploit_pelerin_des_666_tombes` « Le Pèlerin des Six Cent Soixante-Six Tombes » (exploration, titre « Pèlerin des Tombes ») débloqué **par personnage** au 666e cimetière ; jamais si le monde chargé ne compte pas exactement 666 cimetières identifiés |
| Lieu secret découvert | un lieu de `secret_places.json` (ville : son `radius_m` ; lieu sans rayon : **40 m**) est révélé **pour toujours** sur la carte de **ce** personnage dès qu'il entre dans son rayon ; rien d'un lieu secret n'est envoyé à un autre joueur |
| Messages | message système dans le chat : « Cimetière visité (124/666) », « Lieu découvert : <nom> », « Exploit débloqué : <titre> » |
| Compteur | « Cimetières visités : N/666 » en tête de l'onglet Exploits de la fiche personnage ; l'exploit débloqué rejoint la liste |
| Carte du monde | lieux secrets découverts dessinés d'une étoile turquoise (nom au survol, « Lieu secret découvert ») |

**Identifiant des cimetières** : `tools/world_gen` écrit un jeton final `gy=<id>` sur chaque ligne `graveyard` de
`respawn_points.txt` — id de la ville ou du hameau (`CityDef::id`), `isole_<cellule>` pour un cimetière isolé (ex.
`isole_cell_n011_e018`), id de la ville d'ancrage pour le cimetière importé du hameau de Marn (`hameau_marn`). La faction
(`-` si neutre) précède toujours le jeton : un ancien parseur l'ignore. Le générateur échoue si un cimetière n'a pas d'id
ou si deux ids se répètent ; la CI `build-linux` vérifie aussi 666 ids uniques.

**Serveur** : shard `src/shardd/world/DiscoveryProgress` (index spatial des cimetières et des lieux secrets, état par
personnage), à 4 Hz par joueur avec la carte à découvrir ; tables `character_graveyard_visits` et
`character_secret_discoveries` (migration 0086, écrites par INSERT IGNORE dans la transaction de sauvegarde), déblocage dans
`character_exploit_unlocks`. Messages UDP `DiscoveryState` (105, à l'entrée en jeu) et `DiscoveryEvent` (106), fiables,
`kProtocolVersion` 21. Le master ajoute les exploits de portée personnage du personnage en jeu à la liste des exploits.

**Limites** : pas de colonne « titre de joueur » au catalogue des exploits (le titre est cité dans la description) ; sans
base de données (ou migration 0086 absente) le suivi est désactivé pour la session ; un cimetière dont l'id change à une
régénération du monde n'est plus compté pour les personnages qui l'avaient visité.

### 16.42 Références orphelines tranchées (v1.0.115)

**Décisions du propriétaire (13/11/2026)** : les 42 références orphelines restantes (16.32, 16.40) sont tranchées ;
`tools/lore/check_references.py` passe à **0** et devient bloquant (`--strict`) dans la CI `lore-city-services`.

| Cas | Traitement |
|---|---|
| 8 classes citées sans fiche | fiches **PNJ non jouables** (`playable: false`, `npc: true`, [GD]) : `class_bard`, `class_succube`, `class_artisan`, `class_samourai`, `class_seigneur_des_tenebres`, `class_necromancien`, `class_alchimiste`, `class_noble` ; arbres de talents existants du barde et de l'artisan gardés ; `classe_*` des butins renommés `class_*` |
| 9 butins de créatures | fiches [GD] : poussière féerique, bille de ruse (lutin), antenne de mante, écaille et sang de jeune dragon (prélevés à la mue, le dragon juvénile n'est pas à tuer), œil de renard infernal, carapace d'insecte de l'Oracle, écaille de démon majeur, armure cramoisie démoniaque |
| Dragon adulte | `creature_dragon_adult` : fiche générique des dragons adultes qui parlent le Draakhs (hors bestiaire, sans zone de chasse) |
| Récompense du raid de Lhynn | exploit `exploit_mort_haghendorf_t11` « La Chute du Trône », titre « Tombeur d'Empereur » [GD] |
| Types de lieu | `forest_poi` (Forêt) et `battlefield_poi` (Champ de bataille) ajoutés à `place_types` |
| `monde_entier` | mot-clé admis par `check_references.py` (règle qui s'applique au monde entier) |
| `citadelle_legion` | ville du master des Enfers : `check_references.py` lit aussi les villes et lieux de `game/data/world/enfers/world_master.json` |
| Corrections évidentes | `zone_garundel_fief` → `ville_garundel_fief` ; `race_orc` → `race_orkh` ; `race_half_demon` → `demi-demon_elfique` (Wismerhill) ; `class_pretre` → prêtres de Grâce et de Jugement ; `race_elfe` → hauts elfes et elfes des bois ; `faction_gods` → Église de Lumière et panthéon d'Erypt (bouclier de Methraton) ; 2 conditions de quête « quête » → « exploit » (`exploit_brule_le_passe_t4`, `exploit_premier_jour_baron_t6`) ; `quest_fermer_porte_enfers_hs` → `quest_t12_05_fermer_la_porte` ; race du Serpent Héraut de Methrhton vidée (créature mystique, pas une race) |

### 16.43 Quêtes et raids sans case ancrés (v1.0.116)

**Décisions du propriétaire (14/11/2026)** : je propose une case par quête d'après la BD et la fiche (**[GD], à relire**) ;
l'Empire du Jade reste hors carte ; la Grande Bataille de la Plaine est une instance dont l'entrée est dans une ville ;
les quêtes et raids de région connue sont placés en bloc. Restent sans case : les 6 quêtes et 2 raids de l'Empire du Jade
(contenu d'extension) et `quest_t00_jeu_cruel_intro`, qui se passe aux Enfers (palais de Lucifer, case `enfers:N001_E000`,
écrite en note : l'éditeur refuse une case des Enfers dans une étape située). Ancrage = `etapes_struct` : une quête qui
n'en avait pas reçoit les étapes de `steps` (mêmes textes, règle de l'éditeur) et la ville, le lieu ou la case sur sa
première étape ; une quête sans `steps` reçoit une étape `[GD]` écrite dans les deux ; sinon le lieu est ajouté à l'étape
existante qui s'y passe et qui ne cite pas déjà un PNJ (une seule référence par étape).

| Ancrage | Quêtes |
|---|---|
| Lhynn (palais impérial) | conseil de guerre impérial et Clefs de Northind (T8) ; dîner des compagnons, étape 4, et complot tharque, étape 3 (T11) ; T12 01, 02, 03, 07 ; T13 03, 06, 07 ; secret de la divinité, préparation de l'exode (T14) ; Sept Épées de l'Empereur |
| Temple de Methraton (Lhynn) | Éveil de Methraton (T12 06), alliance avec Methraton (T13 05) |
| Seuil de Lhynn | dernier passage et nuée des dragons (exode, T14) |
| Camp de l'Oracle | Oracle assiégé (T12 04), heure de l'attaque (T13 04), Oracle libéré (T14), audience de Netzharine (HS), consultation de l'Oracle (Marches) |
| Moork | Neuf Mères (étape 2 ; étape 5 : forteresse naine d'Heusgly), rituel de la Négation, Grande Coalition (étape 5) (T9) ; Fratus vassal (T8) ; réponse des Princes Dragons, Juggernaut stationné devant Moork (T10) |
| Fief de Garundel | loyauté de Ghorghor ; Veille du Destin (T10, rassemblement avant la Grande Plaine) |
| Autres villes | Pacte des Dzorak : Tbarak ; téléportation démoniaque : Sauken Glude de Magistrya (succube) ; Chevaliers-Dragons (T9) : Palais des Maîtres des Dragons |
| Autres lieux | Pyramide volante : Haawling Spines ; Prince Hors-Vivant et transfert de puissance (T8) : Der Hem Shelbem ; Gemme des Sombres Splendeurs (T10) : Plaine des Cendres ; Urmarcht (T3, château loué) : Mas abandonné de la plaine ; traversée de l'armée de Haazheel (T3) : Menhirs de la plaine de l'Oracle |
| Forêt des Lutins | Iaun Reith ; forêt des Lutins (T3, étape 1 ; étape 5 : Village fantôme du marais) |
| Porte des Enfers du T12 | Fermer la Porte : case N000_W009 (bout de la Route Noire, cœur de l'Empire) |
| Territoires des Marches | Tenir les Marches : Hazol ; éclaireur : Tbarak ; voie psychique : Dhunfal ; deux lames : Klindor ; art de la chasse (T1, étape 2) : Forêt de la Rencontre |
| Terres du Nord (1-15) | origines du seigneur et leçon démoniaque : Ruines de Wismerhill ; butin du Bey : Whispers Hill ; chasse et joute errante : Forêt de la Rencontre |

| Raid | Ancrage |
|---|---|
| Grande Bataille de la Plaine (T10) | instance, entrée au **fief de Garundel** (à mi-chemin de Lhynn et de Moork) ; la Plaine reste hors carte |
| Porte des Enfers (T12) | note de la case **N000_W009** (bout de la Route Noire), contenu de haut niveau balisé |
| Défense des Marches de l'Est (T14) | **Champ de bataille de la conquête** (Marche de l'Est, 18-22) |
| Orques de Greldinard (T14) | **Camp des rabatteurs orcs** (Territoires orcques, 28-32) |
| Methraton et Nécropole du désert (T7) | hors carte (Empire du Jade) |

### 16.44 Dialogues, contre-quêtes Lune Noire et lieux du T5 (v1.0.117)

**Décision du propriétaire (14/11/2026)** : avancer en autonomie sur les données restantes. Tout est `[GD]`, à relire.

**Dialogues** : plus aucun dialogue vide (220 dialogues).
- Les 32 `dial_t10_NN` sont écrits, 4 par quête du tome 10 (Prophétie de l'Archer, Voie tracée, Refus du Commandeur,
  Don des Princes Dragons, Armada tharque, Gemme des Sombres Splendeurs, Veille du Destin, Incompétence providentielle),
  avec nom, PNJ, faction, race et ville ; la note donne la quête liée.
- Les 45 dialogues sans réplique (T6, T8, T9, T13) sont remplis d'après leur titre et leurs notes `[BD]`.
- Répliques **originales** écrites pour le jeu : aucune réplique de la BD n'est recopiée. `Vous` désigne le joueur.

**Contre-quêtes Lune Noire** (décision du 13/11, 16.40) : 15 quêtes ouvertes à tous sont ancrées dans les zones de la
Lune Noire (Baronnie de Moork, Territoires orcques). Une contre-quête n'a de sens que si la quête va contre les intérêts
de la Lune Noire : 4 contre-quêtes, pour le bloc Lune Noire (`faction_black_moon`, `dzorak_orcs`), liées dans les deux
sens (`counter_quest_id`, `counter_quest_factions`, `has_counter_quest`) ; la quête d'origine reste ouverte à tous.

| Quête ouverte à tous | Contre-quête Lune Noire |
|---|---|
| Le Registre du fortin (rendre le registre des terres à Horkher) | `quest_marche_est_gd_terres_des_capitaines` : le registre va aux scribes de Moork |
| La Laine d'Horkher (laine vers Harrodh, terre d'Empire) | `quest_marche_est_gd_droit_de_laine` : faire payer le droit de passage de la Via Magna |
| Le Péage de la Via Magna (démasquer les péagers) | `quest_marche_est_gd_silence_du_peage` : effacer les preuves, faire taire le témoin |
| Le Convoi de Khurden (libérer les captifs) | `quest_orcs_gd_le_convoi_doit_passer` : escorter le convoi jusqu'à Khurden |

Les 11 autres servent la baronnie (convois et contrats de Moork, soufre, acier, grain, trolls de la forêt, fortin des
pilleurs) ou relèvent du gouffre secret de Thurvhal : pas de contre-quête.

**Lieux du T5** (lore seulement, pas d'entrée au master) : sur la route de Moork à Tsaroth, Krak de Jhenner en S006_E012
(première place impériale tombée), citadelle impériale en S008_E011 (dernière place forte avant la Faille), Passe de
Heniak en S008_E009 (tenue par les impériaux, évitée par Greldinard). Restent volontairement sans entrée au master :
Tsaroth (camp retiré du continent, test « Tsaroth sans POI ni ville », 16.15) et le Palais des Maîtres des Dragons (la
route 000017 finit au point praticable de S003_W004, où se trouve le Sanctuaire des Chevaliers Dragons, 16.35).

### 16.45 Couleur du nom de zone, torches et fond sombre du gouffre (v1.0.118)

**Décisions du propriétaire** (13/11/2026, 16.40) : le balisage de niveau passe par la seule **couleur du nom de zone** ;
priorité au rendu après les données. Code client et générateur : **⚠️ client à redéployer** (pas de changement
serveur ni de protocole).

**Couleur du nom de zone.**
- `tools/lore/sync_levels.py` recopie `regions[].niveau_par_faction` du lore dans le master
  (`regions[].levels` = `{ "<faction de jeu>": [min, max] }`, factions de `game/data/races/factions.json`), par
  édition chirurgicale ; `--check` dans la CI `lore-city-services`. 17 régions sur 19 ont des niveaux (Forêt
  occidentale et Rivage des Géants n'ont pas de région au lore) ; correspondances de régions et de factions en tête
  du script (ex. `marche_de_lest` → `region_marche_est`, `empire_hynn` → `faction_legions_imperiales`).
- `tools/world_gen` lit `levels` (refus si hors de 1..70 ou min > max) et l'écrit dans `places.json`
  (`regions[i].levels[j] = { faction, min, max }`) ; la CI Linux vérifie 17 régions avec niveaux.
- Client : la bannière « Vous entrez à … » colore le titre selon l'écart entre le niveau du personnage (XP courante,
  sinon niveau d'entrée) et la bande de la région affichée pour sa faction (`ZoneLevelToneFor`, seuil de 5 niveaux,
  le même que la règle des niveaux par faction) :

| Teinte | Condition |
|---|---|
| Rouge | niveau < min − 5 (dangereuse) |
| Orange | min − 5 ≤ niveau < min (difficile) |
| Jaune | min ≤ niveau ≤ max (à son niveau) |
| Vert | max < niveau ≤ max + 5 (facile) |
| Gris | niveau > max + 5 (sans intérêt) |
| Or pâle (habituel) | niveaux de la région inconnus, ou personnage sans faction |

**Torches du gouffre** (`world.point_lights`, 16.36). Le client ajoute les lumières de chaque cellule chargée à
`DynamicLightSystem` (repère de rendu, décalées au rebase, retirées au changement de carte) ; une torche permanente
est allumée dès l'arrivée. L'UBO de la passe Lighting n'a que 64 places : on garde les 64 lumières les plus proches de
la caméra (distance moins rayon).

**Fond sombre du gouffre** (`world.ambiance_zones`, 16.36). Assombrissement au point du joueur (cylindre entre
`floor_y` et `top_y`, bord adouci sur le dernier quart du rayon et 4 m en hauteur), lissé sur ≈ 1,5 s : soleil
atténué de 92 %, ambiant de 75 % et plafond d'auto-exposition ramené à celui de la nuit, à `darkness` = 1.

**Tests** : `world_places_tests` (lecture des niveaux, seuils, cas inconnus, région figée à l'armement de la
bannière), `dynamic_light_system_tests` (ajout, rebase, retrait, 64 plus proches), `world_gen_tests` (niveaux du
master triés, 17 régions). **Non vérifié** : rendu à l'écran (pas de GPU dans l'environnement de développement), à
regarder en jeu au fond du gouffre de Thurvhal.

**Reste à faire** : ~~lave des Enfers émissive et blessante (16.12)~~ (fait en v1.0.123, 16.49) ; ouverture des 2 routes coupées et des routes
arrêtées à une zone fermée ; lignes maritimes vers Hishtarland et Dyprokh.

### 16.46 Routes coupées Farvhenn – Vestmhor et Shaddrek – Klehrwath (v1.0.119)

**Décisions du propriétaire (14/11/2026)** : ouvrir d'abord les **2 routes coupées seulement** (les autres par lots ensuite) ;
un lieu `[GD]` par case vide ; cimetières compensés en retirant ceux d'autres hameaux (666 gardés). Même méthode qu'au
lot 29 (16.33) : cases du tracé lore, case d'arrivée et une case de marge (terre) autour de la ville devenue jouable ;
puis les contrôles de `world_gen_tests` (routes v1.0.106 (a) et (c)) écartent ce qui ferait une ville jouable sans
route vers les départs ou une route qui ressort puis rentre dans la zone jouable.

**Cases** (`generated_cells`, 2 nouvelles dernières lignes ; 412 → 428 listées, 481 → 497 jouables avec les corridors) :

| Route | Cases ouvertes | Villages devenus jouables |
|---|---|---|
| 000106 Farvhenn – Vestmhor | N013_E017 à N015_E019 sauf N015_E017 (8 cases, Territoires des Marches) | Vestmhor (`town_0112`, N014_E018), Dhemorr (`town_0134`, N014_E017) |
| 000071 Shaddrek – Klehrwath | S013_E015 à S015_E016 et S014_E014 (8 cases, Désert des Sels et montagnes des nains de l'est) | Klehrwath (`clearwater`, S014_E015) |

**Écartées après contrôle** : N015_E017 (Mhorgad, `ville_moorgate`, case de marge) : ses deux routes (000116 vers Dhunfal,
000154 vers Hoengardt) mènent à des zones fermées, Mhorgad aurait été jouable sans route vers les départs ; S013_E014
(marge ouest de Klehrwath) : la route 000080 (Der Hem Shelsem – Ville 0118) y passait entre deux cases fermées.
**Tracé imposé** : 000071 passe par S012_E017 et S013_E016 (col de Klehrwath) au lieu de couper par S012_E016 et
S013_E017 (haute montagne, restées fermées) ; tracé du lore modifié, recopié au master par `sync_routes.py`.

**Lieux `[GD]`** (lore + POI du master, même identifiant `lieu_x` / `poi_x`, à relire) :

| Case | Lieu | Genre | Niveaux |
|---|---|---|---|
| N013_E018 | Pâturages de Dhemorr | élevage | 13-15 |
| N013_E019 | Tour de guet effondrée | ruine | 13-15 |
| N014_E019 | Charbonnière de Vestmhor | camp | 14-15 |
| N015_E018 | Bauge des sangliers | camp | 14-15 |
| N015_E019 | Chapelle sylvestre | sanctuaire | 14-15 |
| S014_E014 | Étang salé | étang | 22-24 |
| S013_E015 | Galeries effondrées | salle | 22-26 |
| S013_E016 | Col de Klehrwath | défilé | 22-24 |
| S014_E016 | Ermitage de la falaise | sanctuaire | 24-26 |
| S015_E014 | Tour naine effondrée | ruine | 24-28 |
| S015_E015 | Salle des ancêtres | salle | 25-28 |
| S015_E016 | Cairn des mineurs | monolithe | 25-28 |

N013_E017 garde la grotte secrète de l'hydre (16.10) : pas de nouveau lieu. Deux noms proposés d'abord (« Mine de cuivre
abandonnée », « Ermitage de pierre ») reprenaient des mots interdits par le contrôle des noms de PNJ (`validate_city_services`) :
renommés.

**Cimetières** : les 16 cases en apportent 24 (3 villages, 15 hameaux, 6 cimetières isolés en montagne). 24 hameaux de
plus passent dans `without_graveyard` (71 → 95), choisis par la règle du 16.39 (un à un, celui dont le cimetière est
le plus proche d'un autre, dans une cellule qui en garde au moins un) appliquée aux 16 cases et aux cases générées à
4 cases au plus (64 cases) ; le reste du monde est inchangé. **Total vérifié** : génération complète, 666 cimetières.

**Restent à ouvrir** (ouvertes en v1.0.121-v1.0.122, 16.48) : les 43 routes qui s'arrêtent à une zone fermée (dont celles de Mhorgad). Ouvertes toutes en
cascade (même méthode, sans limite de distance), elles ajouteraient environ 316 cases et une quarantaine de villes
(plus de 800 cases jouables) : à faire par lots.

**Tests** : `world_gen_tests` (`TestRoutesCoupeesV1119` : 16 cases, 3 villages, 12 lieux, extrémités des routes
jouables, tracé par le col ; 497 cellules jouables ; 58 cases dans la boîte des nains de l'est ; 95 hameaux sans
cimetière ; N013_E019 ouverte).

### 16.47 Falaises de craie de la côte ouest (v1.0.120)

**Décision du propriétaire (14/11/2026)** : N005_W012, N006_W012, N007_W013, N008_W013, N009_W016, N010_W016 et
N011_W015 sont des falaises, au rendu de falaises de craie comme celles de Douvres (photo de référence : paroi blanche
presque verticale, prairie au sommet, plage de galets étroite au pied, mer turquoise).

**Réalisation** (générateur, relief `falaise` `falaises_de_craie_ouest` du master ; dimensions `[GD]`) :

| Élément | Valeur | Effet |
|---|---|---|
| Cases | les 7 cases + leurs voisines côtières (`,` `_`), 21 au total | le rivage réel, déformé par le bruit, tombe souvent dans la case côtière voisine |
| Côte | masque « sous la mer » lissé sur 408 m, mer reliée au large | les marais côtiers piquetés d'îlots deviennent une côte nette ; les îlots sont noyés, les mares comblées |
| Plage | `beach_m` = 30 m | au niveau du rivage, au pied de la paroi |
| Paroi | `height_m` = 90 m (± 15 % le long de la côte) sur `wall_m` = 24 m | pente d'environ 75° (heightmap de 4,9 m) |
| Plateau | prairie relevée de 90 m | s'éteint en pente douce sur `fade_m` = 1,5 km hors des cases ; Altenberg (N005_W012) est sur le plateau |
| Couleur | paroi blanche | couche « neige » du splat (seule couche claire du client), liseré blanc sur la carte du monde |

**Limites** : la craie utilise la texture de neige du client (pas de texture de craie dédiée) ; les îles au large
proche ont aussi leurs falaises ; non vérifié à l'écran (pas de GPU dans l'environnement de développement).

**Tests** : `world_gen_tests` (`TestFalaiseV1120` : relief chargé, paroi raide et bande de craie en N007_W013, aucun
effet loin des cases, relief déterministe) ; génération des cellules N004_W012, N005_W012, N006_W012 et N010_W016 ;
génération complète (666 cimetières).

### 16.48 Toutes les routes coupées ouvertes, en deux lots (v1.0.121-v1.0.122)

**Décisions du propriétaire (14/11/2026)** : ouvrir **toutes** les routes coupées (les routes du lore qui allaient
d'une zone jouable à une zone fermée), lot par lot : par région, routes courtes d'abord, puis le reste ; un lieu
`[GD]` par case vide ; **cases sans cimetière admises** : les cimetières restent **666** ; au-delà, une case
nouvellement ouverte n'a de cimetière que si un village du lore en a un.

**Méthode** (même règle qu'en 16.33 et 16.46, appliquée en cascade) : pour chaque route dont une seule extrémité
est jouable, cases du tracé du lore (balises comprises), case d'arrivée et une case de marge (terre) autour d'elle ;
la ville d'arrivée devenue jouable peut à son tour ouvrir ses routes. Les cellules des corridors des villes de départ
(jouables sans être listées) comptent comme jouables. Puis les contrôles de `world_gen_tests` (routes v1.0.106 (a) et
(c)) : une route du lore jouable aux deux bouts ne doit plus traverser de case fermée (cases ajoutées au besoin),
chaque ville jouable doit être reliée à pied aux départs.

**Générateur** (`tools/world_gen`) :

| Élément | Effet |
|---|---|
| `graveyards.village_only_cells` (master) | cellules où **seuls les villes et villages du lore** ont un cimetière : ni cimetière isolé (`fill_empty_cells`), ni cimetière de hameau procédural ; une telle case peut n'en avoir aucun. Les 245 cases ouvertes par les deux lots y sont |
| `--graveyard-report <fichier>` | recensement des cimetières par cellule (`cellule nombre id@x:z …`), écrit avant le contrôle des 666 : sert à choisir les hameaux de `without_graveyard` |

**Lot 1 — routes courtes (v1.0.121)** : 15 routes de 2 cases au plus, plus 3 routes devenues jouables aux deux bouts
qui passaient par des cases fermées (000053, 000080, 000208).

| Route | Cases |
|---|---|
| 000021 Syzygie – Iustarn | 4 |
| 000025 Klehrwath – Saelvik | 7 |
| 000038 Vestmhor – Grhaevan | 7 |
| 000040 Nhorgast – Grhaevan | 6 |
| 000041 Nhorgast – Runhkar | 6 |
| 000053 Zaltheim – Harndrecht | 8 (+ S006_W009) |
| 000055 Feyhin Lokcthat – Askhvir | 8 |
| 000142 Mhozrak – Grakhul | 7 |
| 000154 Hoengardt – Mhorgad | 6 |
| 000165 Thysskar – Saelvik | 7 |
| 000198 Thydmar – Ostrevan | 7 |
| 000211 Kholvard – Skhaldrach | 5 |
| 000028 Hagfhal – Nhorgast | 6 |
| 000054 Harrodh – Mhozrak | 6 |
| 000157 Vernhild – Hagfhal | 7 |
| 000080 Der Hem Shelbem – Saelvik | S011_E010, S011_E011, S012_E011, S012_E012 |
| 000208 Hazhaëlin – Askhvir | N008_E003 |

103 cases listées dans `generated_cells`, dont **11 déjà jouables** par les corridors de départ (N004_E009, N004_E010,
N005_E010, N005_E011, N006_E011, N006_E012, N007_W011, S003_W008, S003_W009, S004_W007, S004_W008 : elles gardent
leurs cimetières, hors `village_only_cells`) ; **92 cases nouvelles**. **82 lieux `[GD]`** (un par case vide, 6 d'entre
eux sur des cases de corridor restées vides).

**Lot 2 — le reste (v1.0.122)** : les 17 dernières routes coupées, plus 7 cases de routes devenues jouables aux deux
bouts (N016_E008 et N017_E008 de 000069 Stohnvar – Nhorvaël, N009_W005 de 000077, S006_E006 de 000079, N010_W006 de
000095 Ostrevan – Haevrin, N010_W001 et N010_W002 de 000210 Fhelvakt – Haevrin).

| Route | Cases | Route | Cases |
|---|---|---|---|
| 000057 Ghrepol – Zaltheim | 8 | 000158 Dhraegtun – Hagfhal | 9 |
| 000073 Dhuzmar – Klaerhin | 9 | 000159 Shtenbrak – Hagfhal | 9 |
| 000076 Askhvir – Stohnvar | 9 | 000048 Ghrepol – Aeskhol | 5 |
| 000077 Northind – Haevrin | 8 | 000068 Kholdvar – Khlaybur | 10 |
| 000079 Kholdvar – Frhozhol | 11 | 000078 Khlaybur – Melvhord | 10 |
| 000116 Mhorgad – Dhunfal | 11 | 000164 Faervosk – Khlaybur | 8 |
| 000143 Kendrhir – Whispers Hill | 8 | 000062 Brokhendt – Melvhord | 6 |
| 000145 Tbarak – Dhunfal | 9 | 000063 Suthvarn – Khlaybur | 9 |
| 000156 Khaldhol – Tbarak | 7 | | |

**153 cases nouvelles**, **125 lieux `[GD]`**.

**Bilan** : 428 → **684** cases listées, 497 → **742** cases jouables (avec les 58 cellules de corridor) ; **34 villes
et villages** du lore deviennent jouables (Aeskhol, Askhrof, Askhvir, Brokhendt, Dhraegtun, Dhunfal, Faervosk, Ghrepol,
Grhaevan, Haevrin, Hagfhal, Hayvekh, Hazol, Hoengardt, Kendrhir, Khaldhol, Khlaybur, Kholdvar, Klaerhin, Klindor,
Melvhord, Mhorgad, Nhorgast, Nhorvaël, Ostrevan, Runhkar, Saelvik, Shtenbrak, Stohnvar, Suthvarn, Tbarak, Thysskar,
Vernhild, Zaltheim) ; **plus aucune route du lore coupée** (hors routes maritimes).

**Cases sensibles** : la règle des lots de trous intérieurs (jamais une case de grotte de dragon ou d'entrée ophidienne
ni ses 8 voisines, 16.35) n'a pas été appliquée aux cases **sur le tracé d'une route ou en marge d'une ville** (comme en
16.46 pour la grotte de l'hydre) : ouvrir toutes les routes l'impose. Cases concernées : N010_W003, case de la **Bouche
des Roseaux** (entrée ophidienne, toujours lore seul : aucun POI, la route Fhelvakt – Haevrin traverse la case ; le
lieu `[GD]` « Tourbière aux feux follets » y est placé) et ses voisines N009_W004, N010_W002, N010_W004, N011_W004
(Haevrin) ; N011_W005 (grotte du premier-né tricératops, sous le POI déjà existant « Grotte des racines du marais ») et
ses voisines autour de Haevrin ; voisines de la grotte de l'hydre (N013_E016, N014_E016), du premier-né blanc
(S007_W001, S007_W002) et du premier-né oriental (N005_E008). Les grottes restent secrètes (`entree_cachee`), sans
route qui y mène.

**Lieux `[GD]`** (207, lore + POI du master, même identifiant `lieu_x` / `poi_x`, à relire) : choisis selon le terrain
et la région de chaque case (fermes et élevages en plaine, camps de chasseurs et charbonniers en lisière, ruines et
tours sur la côte, cols et grottes en montagne, camps orcs dans les Territoires orcques, ouvrages nains dans les
royaumes nains, sites des géants dans les Terres des Gigantomorphes). Niveaux : moyenne des lieux existants à 3 cases
au plus, bornée par la région (repère `niveau_ref`) ; à défaut, bas de la région. Liste complète : `lieux` du lore
(notes « v1.0.121 » / « v1.0.122 ») et `pois` du master (`[GD v1.0.121` / `[GD v1.0.122`). Six noms proposés d'abord
reprenaient des mots interdits par le contrôle des noms de PNJ (`validate_city_services` : pierre, rouge, pic,
marteau) ou un identifiant de POI déjà pris : renommés (Dalle du serment, Menhirs dansants, Halte du sable ocre,
Coupe de bois de Hazhaëlin, Auberge de la Chope d'or, Sommet des neiges éternelles).

**Cimetières** : les 245 cases nouvelles sont dans `graveyards.village_only_cells` : seuls les villes et villages du
lore y ont un cimetière ; les cases vides n'en ont aucun (plus de cimetière isolé), les hameaux procéduraux non plus
(auberge seule). Les 11 cases de corridor listées au lot 1 en sont exclues (elles gardent les leurs). Recensement
(`--graveyard-report`) après les deux lots : 700 cimetières, soit 34 de trop (les villages devenus jouables) ;
**34 hameaux** de plus passent dans `without_graveyard` (95 → **129**), choisis par la règle du 16.39 (un à un, celui
dont le cimetière est le plus proche d'un autre, dans une cellule qui en garde au moins un) parmi les cellules à
4 cases au plus des lots. **Total vérifié** : génération complète, 666 cimetières.

**Tests** : `world_gen_tests` (`TestRoutesLotsV1121` : 245 cases villages seulement, 82 + 125 lieux, plus aucune route
coupée, N019_E018 sans cimetière, S014_E013 avec celui de Saelvik ; 742 cellules jouables ; routes v1.0.106 (a) et
(c)) ; génération complète (666 cimetières).

### 16.49 Lave des Enfers lumineuse et mortelle (v1.0.123)

**Décisions du propriétaire (15/11/2026)** : la lave tue en **3 secondes** (comme le simulateur client existant), le
serveur fait foi ; rendu « lueur pulsante » : lave en fusion orange-jaune émissive, croûte sombre qui dérive
lentement, non assombrie la nuit. Fin de la limite notée en 16.12 (lave = sol de terre, sans lueur ni dégâts).

| Côté | Élément | Effet |
|---|---|---|
| Générateur (`tools/world_gen`, carte `enfers`) | splat `terrain_splat.slap` | la lave (`InfernalLavaAt`) passe dans le **canal A** (neige, toujours vide aux Enfers) au lieu de teinter la terre ; un chemin ou l'emprise d'un lieu bâti efface la lave (croûte refroidie : les routes restent praticables, comme le viaduc) |
| | `zone.json` | `render.terrain.lava_layer = true` |
| | `lava_mask.lvmk` (nouveau, `src/shared/world/LavaMask.h`) | canal A en blocs de ≈ 20 m (512² au plus, moyenne) et altitude la plus haute du sol du bloc ; écrit seulement si la cellule a de la lave (les 9 en ont, ≈ 1,3 Mo chacune) ; inclus dans le paquet serveur (extension non exclue) |
| Client (`TerrainRenderer`, `terrain.frag`, `lighting.frag`) | rendu | `lava_layer` → UBO `terrainOrigin.z = 1`, `terrainOrigin.w` = temps ; le canal A n'échantillonne plus la neige : couleur procédurale (bruit fractal qui dérive, croûte noire fendue, lave rouge à jaune), normale lisse, rugosité 0,45-0,85 ; émission écrite dans **GBufferC.a = 1 − émission** (toutes les autres géométries écrivent 1) ; `lighting.frag` ajoute `albedo × émission × 6` après l'éclairage, avant le brouillard (la lave brille de jour comme de nuit, le bloom l'auréole) |
| Serveur (`LavaHazard`, `ServerApp::TickLava`) | dégâts | masques chargés au démarrage (`InitLavaHazard`) ; à chaque tick, un joueur vivant des Enfers est « dans la lave » si le bloc sous lui vaut au moins 0,5 et qu'il n'est pas à plus de 1,5 m au-dessus du sol ; message « La lave vous brûle : sortez-en, elle tue en 3 secondes ! » à l'entrée ; **mort après 3 s cumulées** (sortir remet à zéro) : PV à 0, état mort, menace et auras retirées, événement de combat sans attaquant (comme `/kill`), sauvegarde, « Vous avez péri dans la lave. » ; MJ invincible épargné |

**Vérifié** : portails, départs et point de réapparition des Enfers hors de la lave (masque à 0) ; lave ≥ 0,5 sur
13 % de N000_W001 (mer de lave), 0,2 à 6 % des autres cellules (fleuves). Tests : `lava_hazard_tests` (format,
seuils, hauteur, mort à 3 s, sortie, mort, hors Enfers), `world_gen_tests` (« lave v1.0.123 » : canal A, masque =
blocs moyennés du splat, `lava_layer`). **Limites** : les pas sur la lave sonnent comme sur la neige (carte des sols
du client = couche dominante) ; les mobs ne brûlent pas ; pas de particules ni de lumières de rive.

**Aucun opcode ni migration** : la mort passe par l'événement de combat existant.

### 16.50 Lignes maritimes jouées (passeur au ponton) et îles ouvertes (v1.0.124)

**Décisions du propriétaire (15/11/2026)** : traversée « 1 + 2 » (d'abord un **passeur au ponton**, puis un bateau
visible dans un lot suivant) ; **les 4 lignes** du lore ; **îles générées** (Hishtarland, Dyprokh).

| Ligne (lore `sea_lines`) | Escales (ville, case du ponton) | Prix |
|---|---|---|
| Ligne maritime du sud (boucle) | Ekvhitorn S006_W004, Brokhendt S008_W002, Hishtarland S011_W006, Zaltheim S008_W010 | 10 or par étape (plus court sens) |
| Ligne maritime du Nord (aller-retour) | Brenhaval N017_W010, Haevrin N011_W004, Ostrevan N011_W008 | 10 or par étape |
| Navette Askhvir – Dyprokh | Askhvir N010_E005, Dyprokh N012_E002 | 5 or |
| Navette Brenhaval – Thrival | Brenhaval N017_W010, Thrival N019_W010 | 5 or |

Prix `[GD]` à valider. **Ponton d'Ekvhitorn** : déplacé `[GD]` de S005_W004 (plaine fermée par les montagnes, sans
mer) à S006_W004, la case de côte juste au sud.

**Chaîne** :

| Étape | Élément | Effet |
|---|---|---|
| Lore → master | `tools/lore/sync_sea_lines.py` (CI : `--check`) | section `sea_lines` du master (escales : ville, case ; boucle ; prix d'une étape) ; un dialogue de passeur par escale `game/data/dialogues/passeur_<ligne>_<k>.json` (un choix « Embarquer pour X (N or) » par autre escale, action `sea_travel`, `seaLine`, `seaStop` ; « Pas aujourd'hui. ») |
| Générateur (`BuildSeaPontons`, après les agglomérations) | ponton | dans la case du ponton, le point de terre ferme le plus proche de la ville (pente < 18°, 0,8 à 12 m au-dessus de la mer, libre) qui a la mer franche à 20, 45 et 70 m dans une direction ; le **capitaine du port** (PNJ, dialogue du passeur) se tient à 3 m côté terre, face à la mer ; génération complète refusée si une escale n'a pas son ponton |
| | `world/royaumes/sea_lines.json` (nouveau, serveur) | lignes, escales (ville, nom, point d'arrivée x, y, z, regard), prix |
| Client | dialogue | action `sea_travel` → `SeaTravelRequest` (nouveau message 107, client → shard, canal fiable, rétro-additif) puis fin du dialogue |
| Serveur (`SeaLines`, `ServerApp::HandleSeaTravelRequest`) | traversée | joueur vivant, à 30 m au plus du ponton d'une escale de la ligne (escale de départ), escale d'arrivée différente ; prix = étapes × prix (or) ; débarquement au ponton d'arrivée (`TransferToMap`, même carte) ; messages système (refus, or manquant, « vous débarquez à X ») ; or rendu si le débarquement échoue |

**Îles** : Hishtarland (S010_W006, S010_W007, S011_W005, S011_W006, S011_W007) et Dyprokh (N012_E002, N012_E003),
7 cases ajoutées à `generated_cells` et à `graveyards.village_only_cells` ; **5 lieux `[GD]`** sur les cases vides
(Arsenal de Hishtarland, Phare du cap Hishtar, Criques des pêcheurs de corail, Vignes du Hishtarland, Forêt de l'île
de Dyprokh). Pas de route terrestre : test des routes (a) adapté (Hishtarland et Dyprokh desservies par la mer, comme
l'Île de la Trêve a son réseau). Cimetières : Hishtarland et Dyprokh gardent le leur (villes du lore), les cases vides n'en ont pas ; recensement à 668, **2 hameaux** de plus sans cimetière (`choose_graveyards.py`, 129 → 131) ; **666** vérifiés.

**Bilan** : 691 cases listées, 749 jouables. ~~**Reste** : bateau visible~~ (fait en v1.0.125, 16.51 : le passeur est
retiré au profit des bateaux).

### 16.51 Bateaux des lignes maritimes, à bord en temps réel (v1.0.125)

**Décisions du propriétaire (15/11/2026)** : traversée **« à bord en temps réel »** (le bateau suit la ligne, on
voyage dessus) ; **2 bateaux par ligne, 8 m/s** (30 s d'arrêt à chaque quai) ; **« bateau seul »** : le passeur
téléporteur de la v1.0.124 est retiré ; modèle **Sketchfab via Blender** : le **dromon** (« Dromon medieval ship »
de Mitro123, licence CC BY 4.0, crédit dans `game/data/models/props/ships/dromon/CREDITS.md`) ; à bord :
**libre sur le pont**.

| Ligne | Bateaux (lore `boats`) | Escales (ville, case du ponton) | Étapes (trajet du générateur) |
|---|---|---|---|
| Ligne maritime du sud (boucle) | 2 | Ekvhitorn S006_W004, Brokhendt S008_W002, Hishtarland S011_W006, **Zaltheim S009_W010** | 4 (≈ 26, 68, 48, 80 km) |
| Ligne maritime du Nord (aller-retour) | 2 | Brenhaval N017_W010, Haevrin N011_W004, **Ostrevan N012_W007** | 2 (≈ 104, 63 km) |
| Navette Askhvir – Dyprokh | 1 | Askhvir N010_E005, Dyprokh N012_E002 | 1 (≈ 48 km) |
| Navette Brenhaval – Thrival | 1 | Brenhaval N017_W010, Thrival N019_W010 | 1 (≈ 19 km) |

Le lore donne 1 bateau aux deux navettes (`boats`) : gardé (« 2 par ligne » vaut pour les lignes). Longueurs
mesurées sur le trajet macro (le trajet final, de quai à quai, en diffère de peu). À 8 m/s, une étape de 26 km dure
≈ 55 min, celle de 104 km ≈ 3 h 40 : la vitesse est un réglage du shard (`boats.speed_mps`, défaut 8).

`[GD]` **Ports de Zaltheim et d'Ostrevan** : leurs cases (S008_W010, N011_W008) n'ont pas de pleine mer, seulement
des mares sous le niveau de la mer ; ports posés sur la côte la plus proche (S009_W010, ≈ 7 km au sud du hameau ;
N012_W007, ≈ 8 km au nord-est). `[GD]` **Prix** : l'étape (10 or, 5 pour une navette) est payée **au départ du
quai** ; un passager sans l'or est débarqué avant le départ.

**Chaîne** :

| Étape | Élément | Effet |
|---|---|---|
| Lore → master | `tools/lore/sync_sea_lines.py` (CI `--check`) | `sea_lines` du master + `boats`, `stop_seconds` ; dialogues `capitaine_port_<ligne>_<k>.json` (renseignements : escales, nombre de bateaux, prix, « montez à bord quand le navire attend au quai » ; un choix de fin) ; les 11 dialogues `passeur_*` sont supprimés |
| Générateur (macro, `BuildMacroSeaRoutes`) | trajets grossiers | pleine mer = relief grossier (250 m) à 3 m sous la mer au moins, dans une composante d'au moins 500 nœuds (les mares en sont exclues) ; A* (8 voisins, large préféré : coût majoré près des côtes) entre les eaux les plus proches des deux villes |
| Générateur (`AddSeaRouteCells`, génération complète) | cases de mer | cases traversées par les trajets et voisines à moins de 1,5 km : **46 cases** ajoutées (749 → **795 jouables**), « villages seulement » (pas de cimetière : 666 gardés) — sans elles le client n'aurait ni eau ni décor sous le bateau |
| Générateur (`BuildSeaPontons`) | ponton et quai | le ponton doit avoir, en plus de la mer à 20, 45 et 70 m, un **quai** (30 m au large) relié à la pleine mer en ligne droite (eau sur tout le segment) : jamais une mare ni une lagune fermée ; capitaine du port (dialogue `capitaine_port_*`) |
| Générateur (`BuildSeaLegPaths`) | trajets définitifs | de quai à quai : quai → pleine mer → A* restreint aux cases générées → pleine mer → quai, simplifié en lignes droites (6 km au plus) qui restent en mer ; génération complète refusée si une étape n'a pas de trajet |
| | `world/royaumes/sea_lines.json` (schéma 2) | par escale : ponton (débarquement) et quai (`dock_x`, `dock_z`, `dock_yaw_deg`, bateau parallèle à la côte) ; par ligne : `boats`, `stop_seconds`, étapes `legs` (sens aller) ; `sea_level_m` |
| Serveur (`BoatFleet`, `sea_lines_tests`) | horaire | cycle par ligne (boucle 0 → … → n-1 → 0, aller-retour 0 → … → n-1 → … → 0), 30 s à chaque quai, vitesse constante, bateaux espacés d'une fraction égale du cycle ; pose = fonction pure du temps ; virages de 40 m aux sommets, sortie et entrée de quai |
| Serveur (`ServerApp`) | bateaux répliqués | une entité par bateau (archétype réservé `kBoatArchetypeId` = 2 000 000, drapeau `kEntityStateBoatDocked`), dans la grille d'intérêt de sa carte, pose mise à jour à chaque tick |
| Protocole | `BoatBoardRequest` (108, client → shard, canal fiable) | embarquer (bateau à quai, joueur vivant à 45 m au plus du bateau) ou débarquer (bateau à quai) ; refus : message système |
| | `BoatAboard` (109, shard → client) | « vous êtes à bord » : bateau, position sur le pont dans le **repère du bateau**, nouvelle époque de mouvement ; renvoyé comme un ForcePosition ; un ForcePosition ultérieur = débarqué |
| Serveur (passagers) | marche sur le pont | à bord, les Input et MoveCorrection sont dans le repère du bateau (mêmes règles de mouvement, point ramené sur le pont : 5 × 22 m) ; la position monde suit la pose du bateau à chaque tick ; toute position imposée (réapparition, téléport) laisse à terre ; sauvegarde au ponton de l'escale (à quai : celle du quai ; en mer : celle d'arrivée), jamais en mer |
| Client | rendu et à bord | dromon rendu par le pipeline skinné (un os, matrice modèle par bateau, pose lissée) ; plaque « Navire à quai [E] Embarquer / Débarquer » ; touche E (après les interactibles) ; à bord : le personnage marche sur le pont (direction de la caméra ramenée dans le repère du bateau, course, sprint, pas de saut), suit la pose lissée du bateau, pas de sauvegarde de position au master |

**Bilan** : 691 cases listées, 749 jouables par les corridors, **795** avec les cases de mer. **Reste** : vitesse et
durée des traversées à juger en jeu ; collisions sur le pont (mât, rambardes) non modélisées (surface plate) ;
caméra qui ne tourne pas avec le bateau.

### 16.52 Cellules restantes ouvertes au jeu (v1.0.126)

**Décision du propriétaire (18/11/2026)** : avancer au maximum sur les cellules non générées, **sans perte de
fonctionnalité** (tout doit continuer de s'afficher), en une fois.

**Avant / après** (grille des Royaumes, 2 100 cases) :

| | Terre | Mer | Total jouable |
|---|---|---|---|
| v1.0.125 | 717 / 1 259 | 78 (corridors, trajets des bateaux) | 795 |
| **v1.0.126** | **1 259 / 1 259** | 78 | **1 337** |

**Ouvert** : les **542 cases de terre** encore fermées (plaines 123, montagnes 98 + chaînes 13 + neiges 4, côtes 87 + plages
13, forêts 77 + lisières 31 + forêts à rivière 8 ou à lac 4, déserts 67 + terres arides 5, volcans 8, plaines à rivière 3
ou à lac 1), dans 11 régions : Royaume des nains de l'est 112, Terres des Gigantomorphes 100, Royaumes des nains du sud
77, Via Magna 73, Terres de l'empereur 43, Baronnie de Moorks 35, Territoires orcques 34, Syzygie 23, Royaume Drach 20,
Forêt elfique 19, Royaume d'Hishtarland 6. `generated_cells` : 691 → **1 233** cases listées ; **1 291** avec les
corridors des villes de départ, **1 337** avec les cases de mer des bateaux (16.51).

**Restent fermées** : la haute mer et la mer peu profonde hors trajets des bateaux (763 cases : pas de terre où marcher ;
les lignes maritimes y mènent déjà là où il faut) ; la **couronne de montagnes des Enfers** (16 cases) : c'est le mur du
monde de la carte des Enfers (décision du 09/11/2026, région de départ 3 × 3), gardé tel quel.

**Villes** : la **Forteresse naine d'Heusgly** (S006_E004, seule ville du master hors du monde jouable) devient jouable,
reliée par sa route du lore 000155 (embranchement de Kholdvar – Frhozhol, S007_E006 → S006_E005 → S006_E004), désormais
entière. Le **Krak de Jhenner** (S006_E012) est une fiche du lore sans entrée au master (pas encore de ville en jeu) : sa
case est ouverte **sans lieu `[GD]`**, la place reste à la ville.

**Lieux `[GD]`** (529, lore `lieux` + POI du master, même identifiant `lieu_x` / `poi_x`, **à relire**) : un par case vide
(13 cases du lot ont déjà un lieu ou une ville : Heusgly, Krak de Jhenner, Mont des Neuf Pics, Arche, Volcan-cratère et
Grand Hall des nains, Passe de Syzygie, 7 grottes des premiers-nés — toujours secrètes, `entree_cachee`). Choisis par un
modèle selon le **terrain** (fermes, moulins, menhirs, relais en plaine ; gués et moulins à eau sur les rivières ;
bûcherons, charbonniers, clairières, chênes, ermitages en forêt ; cols, grottes, mines, refuges, belvédères en montagne ;
glaciers et grottes de glace sous la neige ; criques, phares, pêcheries, épaves, salines sur la côte ; oasis, ruines
ensablées, nomades, tombeaux dans le désert ; fumerolles, coulées, soufre aux volcans) et selon la **région** une fois sur
trois (bornes runiques, brasseries, tombeaux des rois nains chez les nains ; empreintes, trône, ossuaire, cercle des
géants chez les Gigantomorphes ; camps de guerre, totems, fosses aux combats chez les orcs ; postes et gibets drach ;
bornes milliaires, villas, camps de légion dans l'Empire ; péages et potences de la baronnie de Moorks ; relais et bornes
de la Via Magna ; commanderies de Syzygie ; cercles et ruines elfiques ; monastères du Hishtarland), **nommés d'après la
ville jouable la plus proche** (jamais une ville secrète). 114 modèles, 7 emplois au plus chacun. Répartition : camps 161,
monolithes 84, élevages 65, salles 52, ruines 52, sanctuaires 40, étangs 35, défilés 31, champs de bataille 5, forêts 4.
Niveaux : moyenne des lieux existants à 3 cases au plus, bornée par la région (repère `niveau_ref`) ; à défaut, bas de la
région (règle de 16.48). Liste : `lieux` du lore (notes « v1.0.126 ») et `pois` du master (`[GD v1.0.126`). Un nom
proposé reprenait un mot de PNJ existant (« cendre » : Nerra Cendre-Froide…, contrôle `validate_city_services`) :
« Autel des braises ».

**Cases sensibles** : comme en 16.48, les cases des 7 grottes des premiers-nés et de l'entrée ophidienne de la Faille des
mues (S011_E015) sont ouvertes : les grottes restent secrètes (POI `secret`, jamais sur la carte du jeu ni livrés au client,
`check_secrets.py`), sans route qui y mène, et leurs cases ne reçoivent pas de lieu `[GD]` en plus ; la Faille des mues
reste au lore seul (aucun POI) et sa case reçoit un lieu banal (« Carrière de Kholbrakh »), comme la Bouche des Roseaux
en 16.48.

**Cimetières** : les 542 cases sont dans `graveyards.village_only_cells` (252 → **794**) : seuls les villes et villages
du lore y ont un cimetière ; aucune case vide n'en reçoit, ni aucun hameau procédural. Recensement (`--graveyard-report`) : **667** cimetières, le seul de plus étant celui de la Forteresse d'Heusgly ; **1 hameau** de plus passe dans `without_graveyard` (131 → **132** : `cell_s003_e006_hameau_0`, choix glouton de 16.39). **Total vérifié** : génération complète, 666 cimetières.

**Générateur** : aucune modification (le lot est entièrement porté par le master et le lore). **Rendu** : rien ne change
côté client (mêmes formats, mêmes POI) : les nouvelles cellules s'affichent comme les autres une fois le monde régénéré.

**Tests** : `world_gen_tests` (`TestCellulesRestantesV1126` : les 1 259 cases de terre jouables, 1 233 listées, 1 291
avec les corridors, 1 337 avec les cases de mer des bateaux — 2 cases de côte comptées « terre » ne sont jouables que par
elles —, 529 lieux un par case, 794 cases villages seulement, Enfers à 9 cellules ; comptes mis à jour dans les tests des
routes v1.0.105, des lots v1.0.121 et des lignes maritimes ; tests devenus faux mis à jour : boîte des nains de l'Est
58 → 129 cases jouables (v1.0.89), S008_E020, S008_E021, S008_E022 et S012_E016 désormais ouvertes (v1.0.91, v1.0.104),
plus aucune route du lore vers une zone fermée (v1.0.106 c)). Le lieu « Îlot du lac de Feyhin Lokcthat » ne s'appelle pas
« Île » : les POI `poi_ile_*` sont réservés aux 11 temples de l'Île de la Trêve (test du relief v1.0.77) ; contrôles du lore (`validate_city_services`,
`check_secrets`, `check_references`, `sync_*.py --check`) ; génération complète.

### 16.53 Lhynn et Altenberg au bord de la mer (v1.0.127)

**Constat du propriétaire (18/11/2026, test en jeu)** : arrivé à Lhynn (`/tp`), ni mer ni côte visibles. Cause : la
ville était au centre de sa case N001_W010 (plaine) ; le rivage est dans la case voisine N001_W011, à environ 10 km,
bien au-delà des rayons de rendu (800 m) et de déchargement (1,8 km). Altenberg (N005_W012) avait le même défaut : mer
à environ 6 km, alors que les deux villes ont un port (`rule_ports_ouest`, ponton côté mer, à l'ouest) et que leur
`footprint_tiles` du lore désignait déjà la case côtière.

**Décision du propriétaire (18/11/2026)** : déplacer les deux villes dans la case côtière voisine à l'ouest, au bord de
l'eau ; leurs lieux suivent ; le relief ne change pas.

| Fiche | Avant | Après | Site `[GD]` (m depuis le centre de la case, X est, Z sud) |
|---|---|---|---|
| Lhynn (`ville_lhynn`) | N001_W010, site automatique (centre) | **N001_W011** | position −3700, −2600 : butte sèche plate (plateau à mer + 5 m) en tête des lagunes, pleine mer à environ 500 m à l'ouest |
| Altenberg (`ville_altenberg`) | N005_W012, centre (plateau des falaises de craie, §16.47) | **N005_W013** | position −2300, 3050 : promontoire des falaises de craie (plateau ≈ +82 m), mer à quelques centaines de mètres à l'ouest et au nord |
| Temple de Methraton (`lieu_temple_methraton_lhynn`) | N001_W010 | N001_W011 | position −3700, −3100 : 500 m au nord de Lhynn, terrain sec |
| Seuil de Lhynn (`lieu_seuil_lhynn`) | N001_W010 | N001_W011 | position −3350, −3150 : 650 m au nord-est de Lhynn (posé : sans position, il était repoussé dans la mer par le temple) |

Suivent aussi : `port.ponton_cell` et `anchor_tile` des deux villes ; le Comptoir de l'Ouest d'Azteca et des
nations tahokhanes (N005_W013) ; les 8 routes du lore qui partent des deux villes (000022, 000064, 000084, 000120 Via
Magna, 000121, 000122, 000138, 000200 : extrémité dans la nouvelle case ; les tracés de 000064 et 000120 commencent par
N001_W011 puis repassent par N001_W010). Les sites ont été choisis sur le relief du générateur (terrain sec et plat
dans un rayon de 240 m, eau reliée à la pleine mer à moins de 800 m). Les anciennes cases restent jouables, sans ville.

**Inchangé** : la grille, le relief (falaises de craie comprises), les régions de départ de Haeldorf et d'Orhendal
(3 × 3 cases), la Grotte des contrebandiers et la Borne milliaire impériale d'Altenberg (lieux déjà présents dans les
nouvelles cases, gardés). Les schémas de ville (services, PNJ) ne dépendent pas de la case.

**Tests** : `world_gen_tests` (`TestPlacementManuelV1095` mis à jour : villes posées, sites de Lhynn, d'Altenberg, du
temple et du Seuil ; position `null` de Lhynn = site automatique de N001_W011 ; départs : Orhendal, hameau de départ
des Chevaliers de la Lumière, est désormais à deux cases d'Altenberg, admis comme Syllaërin) ; contrôles du lore
(`sync_positions`, `sync_routes`, `sync_*.py --check`, `validate_city_services`, `check_secrets`,
`check_references`) ; génération complète : 666 cimetières ; avertissement attendu « position manuelle de ville_lhynn
dans l'eau » (le générateur prévient sous mer + 6 m ; le site est sec, à mer + 4 m, et le plateau de la ville est
relevé à mer + 5 m, comme un quai).

### 16.54 Carte du monde, lot 1 : données, villes portuaires au bord de la mer (v1.0.128)

**Contexte (19/11/2026)** : audit complet du lore et des deux masters (villes, lieux emblématiques, décor, routes, cases,
Enfers), puis décisions du propriétaire : le lore fait foi pour les tailles de villes, certaines villes sont mal placées
(Lhynn l'était avant la v1.0.127), la Tour Carrée est la Grande Arche, les deux palais de la Passe sont fusionnés, le Krak de
Jhenner est en ruine, Marn et la Citadelle reçoivent leur fiche, et la carte doit être mieux remplie (lots 2 à 5 : eau,
relief, routes, nouveaux types de lieux). Ce lot 1 ne touche que les **données** (lore et masters) et l'outillage.

**Fiches créées au lore** (le master avait l'entrée, pas le lore) :

| Fiche | Case | Rôle |
|---|---|---|
| `hameau_marn` (Hameau de Marn) | N003_W009 | hameau, services générés ; la route 000237 y arrive par son identifiant |
| `citadelle_legion` (Citadelle de la Légion) | Enfers N000_E000 (`carte`, `carte_cell`) | ville de départ des démons, taille forteresse |
| `lieu_oracle` (L'Oracle) | N000_E000 | POI `poi_oracle` |
| `lieu_mine_traverse_nord`, `lieu_mine_traverse_sud` | N001_W008, S001_W007 | les deux entrées de la Mine de la Traverse (routes 000212, 000213) |
| `lieu_elevages_imperiaux` | N002_W008 | POI `poi_elevages_imperiaux` |
| `lieu_port_brinehaven`, `lieu_port_truceholm`, `lieu_port_hayfen`, `lieu_port_orderfen` | Île de la Trêve, Haevrin, Ostrevan | ports du master ; type de lieu **`port_poi`** ajouté à `place_types` |

La table `EXTREMITES` de `tools/lore/sync_routes.py` est désormais **vide** : toutes les extrémités de route ont une fiche.

**Lieux et villes** :

- **Krak de Jhenner** (`city_krak_de_jhenner`, S006_E012) : ville du master `forteresse`, état **`ruine`**, sans service
  (taille `sans_service`) et **sans cimetière** (`graveyards.without_graveyard` : 666 gardés) ; route **000239** [GD]
  S006_E012 → S005_E013 → S004_E013, jonction sur la route 000148.
- **Hazol et Askhrof** reliés : 000145 (Tbarak → Dhunfal) s'arrête à Hazol ; **000240** Hazol → Askhrof et **000241**
  Askhrof → Dhunfal reprennent le même tracé (itinéraire de la horde, BD-T1 p.25).
- **Tour Carrée de la Lune Noire = Grande Arche** : le POI `poi_arche` (S004_E020) prend le nom de la Tour ; la fiche du lore
  a l'alias « Grande Arche » ; correspondance ajoutée à la table `EXPLICITES` de `sync_positions.py`.
- **Palais des Maîtres des Dragons** : le « Palais abandonné de la Passe » (`poi_palais_passe`, S003_W004) est ce palais
  (fusion) : nom repris, genre `cite` (bâti en jeu au lot 5).
- **Passe de Heniak** (S008_E009, `defile`) et **citadelle impériale** avant Tsaroth (S008_E011, `ruine`) placées au master.
- Fiche-lieu de Ghulvathan (`lieu_leviathan_jungle`) : case alignée sur la ville (N009_E011).
- Île de la Trêve : terrain des 7 cases du lore aligné sur la grille du jeu (forêt `T` + massifs, décision v1.0.77).

**Tailles : le lore fait foi** (master modifié) : Dys, Sauken Glude, Feyhin Lokcthat → `ville` ; Hishtarland → `grande_ville` ;
Ghulvathan, Farvhenn, Shaddrek → `village` ; Tbarak, Hazol → `ville` ; Fief de Garundel → `forteresse` (château bâti au lot 5).

**Villes portuaires au bord de la mer** (même défaut que Lhynn : le site automatique est au centre de la case, loin de
l'eau). Contrôle systématique des 13 villes à port ou escale maritime sur le relief généré (distance de l'auberge à la
pleine mer) : 10 étaient à plus d'un kilomètre de l'eau, Ekvhitorn n'avait aucune mer dans sa case. Sites `[GD]` choisis
comme en 16.53 : terrain sec (au moins mer + 6 m, pour que la ville ne soit pas « dans l'eau » pour le générateur) et plat dans un rayon de 240 m (120 à 200 m pour un hameau ou une petite île), pleine mer (eau reliée au bord de la
case) à moins de 800 m, le plus près possible de l'eau puis de l'ancien site.

| Ville | Avant | Après (position, m depuis le centre, X est, Z sud) | Mer |
|---|---|---|---|
| Hishtarland | S011_W006, centre (4,2 km de l'eau) | S011_W006, −2870, 3690 | ≈ 590 m |
| Askhvir (`town_0123`) | N010_E005, centre (3,4 km) | N010_E005, 680, −2910 | ≈ 300 m |
| Thrival (`town_truceholm`) | N019_W010, centre (3,5 km) | N019_W010, 140, 3300 | ≈ 190 m |
| Brokhendt (`town_0137`) | S008_W002, centre (1,7 km) | S008_W002, −2870, −3110 | ≈ 600 m |
| Dyprokh (`town_ile_ashwick`) | N012_E002, centre (1,8 km) | N012_E002, −3380, −1460 | ≈ 520 m |
| Brenhaval (`town_brinehaven`) | N017_W010, centre (1 km) | N017_W010, 2560, −1430 | ≈ 250 m |
| Zaltheim (`hamlet_0172`) | S008_W010 (3,2 km) | **S009_W010**, −80, −2730 | ≈ 590 m |
| Ostrevan (`hamlet_0189`) | N011_W008 (5,2 km) | **N012_W008**, 120, 2420 | ≈ 560 m |
| Ryvaldh (`town_riverfold`) | N006_E023 (4,6 km) | **N006_E024**, 1640, 2300 | ≈ 630 m |
| Ekvhitorn (`ville_equiton`) | S005_W004 (aucune mer, +130 m) | **S006_W004**, 4000, −2560 | ≈ 490 m |

Lhynn (290 m), Altenberg (330 m) et Haevrin (170 m) étaient déjà au bord de l'eau. Pour les 4 villes qui changent de case :
`anchor_tile`, `footprint_tiles`, ponton (`port.ponton_cell`, escale d'Ostrevan dans `sea_lines`), Comptoir de l'Est
(4 factions) et routes (extrémité dans la nouvelle case, ancienne case gardée en passage) suivent ; le port d'Ostrevan
(`poi_port_orderfen`) est posé au bord de l'eau, à côté du hameau.

**Noms** : accents rétablis au master (Cratère du volcan, Forêt de la Rencontre, Camp de l'Étang, Champ de la Première
Bataille, Défilé de Mordrek, Rériah, L'Atmosphère, Entrée des Abysses, Château de la Mort, Élevages impériaux, Village
fantôme ; aux Enfers : Citadelle de la Légion, Nef des Âmes, Plateaux suspendus des Légions).

**Cases jouables figées** : 58 cases de terre n'étaient jouables que par les **corridors** des villes de départ (calculés
sur le réseau routier du générateur) : l'Oracle, Moork, Garundel, Magistrya, la Via Magna orque… Le changement de taille
de quelques villes (réseau du générateur modifié) en faisait perdre 19. Ces 58 cases sont désormais **listées** dans
`generated_cells` (1 233 → **1 291**) : les cases jouables ne dépendent plus du réseau du générateur (ni des lots
suivants : relief, routes). Total inchangé : 1 291 avec les corridors, 1 337 avec les cases de mer des bateaux.

**Routes des départs au lore** : le générateur gardait 8 routes de son propre réseau pour relier les villes de départ
(Moork – Ghrunke Dash, Moork – Ghrimfeth, Syllaërin – Magistrya, Northind – Ghwenaëth, Ghwenaëth – Faernilh, Bhridrak –
Skhaldrach, Vharholdt – Faernilh, Orhendal – Iustarn) ; elles changeaient dès qu'une ville changeait de taille (la Borne des
Monts de Moork perdait sa route). Elles deviennent des **routes du lore** (**000242 à 000249**, tracé de cases inchangé) et
**`connect_start_cities`** passe à **false** : les cellules jouables (1 291) et les routes ne dépendent plus du réseau du
générateur (`AddStartCorridors` ne fait plus rien sans ce drapeau). Les trajets des bateaux partent des nouveaux pontons : **49** cases de mer (46 avant), **1 340** cellules jouables. La **Borne des Monts de Moork** est posée au bord de la
route 000242 (position −470, 4300 m). Haevrin (N011_W004, tout en marais) garde son site automatique (plateau relevé).

**Outillage** : option **`--preview-map <fichier.png>`** du générateur (`--preview-size`, défaut 4096) : couche macro
seule (relief, biomes, rivières, routes, villes), aperçu du continent en ≈ 30 s, sans générer de cellule (ROYAUMES §4).

**Conformes et volontaires (inchangés)** : Tsaroth (16.15), Thurvhal et le Gouffre des Revenus (secrets), Entrée des Abysses
en mer, Mine de Vharholdt (mine procédurale), Faille des mues et Bouche des Roseaux (lore seul), peuples lointains et plans
des Enfers (hors carte), Viaduc et Pentacle des Enfers (lore seul).

**Contrôles** : `validate_city_services` (124 villes), `generate_city_services --check`, `sync_*.py --check`,
`test_sync_routes`, `check_secrets`, `check_references --strict` ; `world_gen_tests` (Ryvaldh en N006_E024).

### 16.55 Carte du monde, lot 2 : rivières principales, ruisseaux et ponts (v1.0.129)

**Décision du propriétaire (19/11/2026)** : tracer en jeu les 8 rivières principales du lore, créer des rivières plus
petites pour remplir le monde, avec des ponts en bois ou en pierre. Constat sur l'aperçu du continent (`--preview-map`) :
seuls 3 cours étaient tracés à la main, en reliant les centres des cases en ligne droite ; les rivières automatiques
descendaient la plus grande pente d'une grille remplie, d'où des marches d'escalier à 45° et 90° (« la nature n'est pas
carrée ») ; les routes comblaient le lit des rivières (remblai sans pont).

**Les 8 rivières principales** (`river_courses` du master, champ `lore_id`) :

| Cours (master) | Rivière du lore | Cases | Largeur | Fin |
|---|---|---|---|---|
| `cours_liaison_lacs` | Rivière des deux lacs | N007_E006 → N008_E007 → N007_E007 | 24 m | lac de l'est (`to_sea: false`) |
| `cours_lac_sud` | Rivière du lac du sud | N005_E008 → N006_E007 → N007_E007 | 22 m | lac de l'est (`to_sea: false`) |
| `cours_ashwick` | Rivière d'Askhvir | N007_E005 → … → N011_E005 | 40 m | mer |
| `cours_cascade_northind` | Rivière de la cascade | N003_W005 (cascade) → … → N012_W004 | 38 m | mer |
| `cours_cascade_bras_est` | Rivière de la cascade (bras est) | N008_W004 → N009_W003 → N010_W002 | 22 m | mer |
| `cours_source_n008_w002` | Rivière de la source de N008_W002 | N008_W002 → N010_W002 | 20 m | mer |
| `cours_rivercross` | Rivière de Rhivkhar | N010_E019 → … → N006_E023 | 40 m | mer orientale |
| `cours_southport` | Rivière de Suthvarn | S013_E006 → S016_E006 | 34 m | mer du sud |

S'ajoutent les 3 cours déjà tracés (fleuve de Syzygie, deux bras de la rivière de Vaerdhun). Grille du jeu alignée sur le
lore (`has_river`) : N007_W005 forêt → **forêt avec rivière** (`R`), N011_W004 marais → **marais avec rivière** (`&`).
Le master accepte désormais un cours qui part d'une case quelconque (source : cascade en montagne) et traverse des cases
de lac ; `to_sea` (défaut vrai) arrête un cours dans son dernier lac.

**Tracés naturels** (`tools/world_gen/lib/Terrain.cpp`) :

- **Arbre d'écoulement** (`FlowTree`) : Dijkstra depuis la mer sur la grille de 250 m remplie, coût = longueur × bruit
  de vallée (0,45 à 1,55, longueur d'onde 2,6 km) × préférence pour les terres basses, + forte pénalité si l'eau remonte.
  Toute rivière automatique et toute fin de cours descend vers la mer par cet arbre : elle serpente dans les vallées.
- **Cours tracés à la main** : A* de vallée (`CourseAStar`, même coût) entre les cases du lore, dont les ancres
  intermédiaires sont décalées de 1,8 km au plus ; contournement des villes inchangé (île de Syzygie comprise).
- **Ruisseaux** (≈ 190) : sources sur un treillis décalé de 10 km, en terre (≥ mer + 30 m) hors déserts, terres arides,
  marais, volcans, côtes et îlots, à plus de 3 km d'un cours d'eau, 1,5 km d'une ville, 600 m d'un lieu ; ils suivent
  l'arbre d'écoulement jusqu'à la mer, un lac, ou une rivière qu'ils rejoignent (confluent exact) ; 5 km au moins ;
  largeur 4 à 11 m ; ils contournent villes (comme les grands cours) et lieux (150 m), jamais dans un gouffre.

**Ponts** (`BuildBridges`, `tools/world_gen/lib/Roads.cpp`) : la chaussée ne comble plus le lit d'une rivière (ni 1 m de
berge) ; à chaque traversée, un pont en décor (`scatter.bin`) :

| Route | Pont |
|---|---|
| route, voie impériale | **pierre** : tablier de dalles `Floor_Brick` (2 m, dessus marchable par `collision/building_pieces.json`), parapets de pierre (`Wall_UnevenBrick_Straight` réduit), **arches** `Wall_Arch` de l'eau au tablier sur les deux faces |
| sentier, chemin vers un lieu | **bois** : tablier de planches `Floor_WoodDark`, garde-corps `Prop_WoodenFence_Single` |

Le tablier suit le profil en long de la route, 1,6 m au-dessus de l'eau (0,9 m pour un sentier). Les chemins vers les lieux
procéduraux franchissent un ruisseau (coût élevé, berges raides admises) au lieu de rester bloqués.

**Contrôles** : `world_gen_tests` (`TestEauV1129` : 8 cours du lore au master, plus de 100 ruisseaux, aucun cours d'eau
rectiligne sur 3 km, aucun dans une ville, ponts à Syzygie avec tablier marchable) ; contrôles du lore.

### 16.56 Carte du monde, lot 3 : montagnes à l'échelle des Pyrénées, grandes collines (v1.0.130)

**Constat du propriétaire (19/11/2026)** : les montagnes ne semblent pas hautes ; une montagne doit faire au moins
1 400 m ; prendre exemple sur les Pyrénées (Aneto 3 404 m, Posets 3 375 m, Mont Perdu 3 355 m, Vignemale 3 298 m,
Balaïtous 3 144 m, Pique d'Estats 3 143 m, Pic du Midi de Bigorre 2 877 m, Canigou 2 784 m). Cause : l'échelle d'altitude
du master (`height_scale_m`) était de 1 200 m ; les chaînes culminaient vers 800-900 m.

**Échelle** : `height_scale_m` des Royaumes **1 200 → 3 600 m** (heightmap 16 bits : ≈ 5 cm de précision). Le client lit
l'échelle dans le `zone.json` de chaque cellule (`terrain.height_scale`) ; le serveur ne lit pas la heightmap. Les Enfers
gardent leur échelle et leurs profils (1 200 m).

**Profils d'altitude** (`Terrain.cpp`, `ProfileOf`, Royaumes seulement) et altitudes macro mesurées :

| Code | Base | Crêtes | Médiane | 90 % | Maximum |
|---|---|---|---|---|---|
| `^` montagne | 1 300 m | 1 000 m | ≈ 1 450 m | ≈ 1 730 m | ≈ 3 250 m |
| `M` chaîne | 1 750 m | 1 500 m | ≈ 1 510 m (cols compris) | ≈ 2 180 m | ≈ 2 850 m |
| `*` sommets enneigés | 2 250 m | 1 600 m | ≈ 2 230 m | ≈ 2 750 m | **≈ 3 420 m** |
| `V` volcanique | 520 m | 700 m | ≈ 670 m | ≈ 1 000 m | ≈ 1 730 m |

- **Crêtes continues** : bruit « ridged » à grande échelle (≈ 9 km) sur des coordonnées déformées, plus des reliefs
  secondaires (≈ 2,6 km) : des chaînes allongées au lieu de taches de bosses.
- **Grandes collines** : buttes de 150 à 400 m (longueur d'onde ≈ 6 km) dans la moitié des pays de plaine et de forêt,
  jamais près des côtes ni dans les marais (le rivage ne bouge pas).
- **Cols** : près d'une route du lore (2,5 km de part et d'autre de la corde entre deux cases), la montagne s'abaisse
  (base −30 %, crêtes −70 %) : cols de 1 000 à 1 800 m entre des crêtes de 2 000 à 3 000 m. Les 176 routes du lore restent
  tracées ; la route 000114 (Dhunfal – Kendrhir) passe par la **Faille de Kashogs** (N016_E012), comme sur la carte du T1.
- **Neige** au-dessus de ≈ 2 500 m (texture du sol et carte du monde), **forêts** jusqu'à ≈ 2 100 m, **conifères**
  au-dessus de 900 m.
- **Abords des reliefs posés** (gouffre de Thurvhal, crevasse, colline) : jusqu'à 2 km de leur emprise, le relief garde
  ses profils et son plafond historiques (1 200 m), raccordés au nouveau relief sur 1,5 km ; ces zones, et les abords
  fermés aux routes autour du gouffre (fosse, galerie, 520 m autour de l'entrée cachée), sont relevées au chargement du
  master : le monde est le même avec ou sans le relief hors de sa boîte. Aucun ruisseau n'y prend sa source ni ne les
  traverse ; un ruisseau qui mordrait sur une ville est abandonné.
- **Balises reposées** au bord des routes déplacées : Borne des Géants nord (3 330, −2 800 m, route 000143) et Borne des
  Monts de Moork (430, 4 250 m, route 000242).

**Contrôles** : `world_gen_tests` (`TestReliefV1130` : échelle 3 600 m, médiane des montagnes ≥ 1 400 m, crêtes des chaînes
≥ 2 000 m, plus haut sommet entre 3 200 et 3 550 m, grandes collines, aucune route du lore coupée).

### 16.57 Carte du monde, lot 4 : routes moins droites (v1.0.131)

**Demande du propriétaire (19/11/2026)** : « des routes moins droites (car oui, il y a beaucoup de choses beaucoup trop
droites) ; la nature n'est pas carrée ». Cause : chaque route du lore visait le centre de chaque case traversée et le
plus court chemin sur un terrain plat est la ligne droite ; les méandres (±110 m) restaient faibles à l'échelle de 10 km.

**Tracé** (`tools/world_gen/lib/Roads.cpp`, `Terrain.cpp`) :

- **Points de passage décalés** (`JitteredCellPoint`) : en pays ouvert (plaine, forêt, lisière, désert, terres arides), la
  route vise dans chaque case de passage un point tiré à ±3 km du centre (déterministe : graine, case) au lieu du centre ;
  cases d'eau et de montagne : le centre (estuaires, lacs, cases de passage imposées comme la Passe des Dragons).
- **Terrain aux préférences bruitées** : coût du terrain × 0,65 à 1,35 (longueur d'onde ≈ 3,5 km) : en plaine, le plus
  court chemin ondule.
- **Méandres plus amples** : ≈ ±240 m sur ≈ 3,4 km et ±50 m sur ≈ 900 m, nuls à moins de 900 m d'une ancre.
- **Cols sinueux** : le couloir des cols (lot 3) suit les mêmes points de passage et serpente (déformation de ±1,4 km,
  nulle à moins de 1,5 km d'une ancre) : plus de saignée droite dans les montagnes.

**Balises reposées** au bord des nouveaux tracés (point de route le plus proche + 25 m) : Borne des Monts de Moork
(000242), Stèle des Deux Fois Nés (000019), bornes des Géants nord (000143), ouest (000144) et sud (000238).

**Contrôles** : `world_gen_tests` (`TestRoutesV1131` : 176 routes du lore tracées, aucune portion tirée au cordeau — écart
de moins de 8 m à la corde — sur 3 km, les 5 balises à moins de 100 m de leur route).

### 16.58 Carte du monde, lot 5 : tours, châteaux, phares, cascades et ponts bâtis (v1.0.132)

**Décision du propriétaire (19/11/2026)** : de nouveaux types de lieux tour, château, phare, cascade et pont, avec **une
vraie forme générée** (pas un simple repère), « pas grave si plus gros chantier ».

**Genres du master** (`pois[].kind`) et formes générées (`tools/world_gen/lib/Landmarks.cpp`, `BuildLandmarks`, décor
`scatter.bin`, pièces modulaires de `meshes/props/` ; murs et sols par le catalogue de collision : murs = barrières,
dalles = dessus marchable, portes franchissables) :

| Genre | Forme | Lieux |
|---|---|---|
| `tour` | tour ronde de pierre, 3 à 5 étages (r 3 m), porte vers la route, fenêtres, dalles au sol, toit conique ; **Tour Carrée de la Lune Noire** : carrée (10 m), **24 étages (≈ 75 m)**, créneaux | 40 |
| `phare` | tour ronde de 6 étages, lanterne et **feu** (lumière ponctuelle de 45 m, `point_lights`) | 12 |
| `chateau` | enceinte circulaire (r 26 m × échelle) à créneaux et **porte en arche** vers la route, 4 tours d'angle, **donjon rond** couvert, **corps de logis** accolé au donjon, arbres dans la cour, **douves sèches** | 6 + Château de Garundel |
| `cascade` | **trois vasques en gradins** (lacs de 9 à 6,5 m, 4 m de chute chacune, terrasses), rochers aux chutes | 8 |
| `pont` | ravine creusée (6 m) et pont de pierre à arches (ou de bois : « Pont de bois », « Pont de corde »), dans l'axe de la route la plus proche | 7 |

- Clés nouvelles des POI : **`state`** (`ruine` : pans manquants — d'autant plus haut qu'on monte —, étages hauts
  effondrés, sans toit, éboulis ; pont au tablier coupé) et **`scale`** (0,5 à 2 ; Palais des Maîtres des Dragons 1,4,
  forteresses en ruine 0,8). Un POI déjà « ruine » ou dont le nom dit « ruine, effondré, éteint, abandonné, ensablé » est
  reclassé à l'état `ruine`.
- **Château de Garundel** (`poi_chateau_de_garundel`, fiche `lieu_chateau_de_garundel`) : château circulaire, douves,
  remparts, tour ronde, corps de logis collé à la tour, arbres dans la cour (décision du propriétaire), à côté du fief.
- **Palais des Maîtres des Dragons** (`poi_palais_passe`) : château, échelle 1,4.
- Plateau aplani plus large sous un château (40 m × échelle + 8 m).
- Lore : 5 types de lieux (`tower_poi`, `castle_poi`, `lighthouse_poi`, `waterfall_poi`, `bridge_poi`), 73 fiches
  suivies (type et note) ; client : libellés Tour, Château, Phare, Cascade, Pont ; affiche du portail : étiquettes des
  châteaux.
- Les ponts du lot 2 (`BuildBridges`) passent aussi par le catalogue de pièces (bit « pièce » du décor).

**Contrôles** : `world_gen_tests` (`TestLieuxBatisV1132` : genres au master ; Château de Garundel avec enceinte, 5 toits de
tour, logis, porte et dalles marchables ; Tour Carrée de plus de 60 m ; Cascade de Hazol à trois vasques) ;
`world_places_tests` (libellés) ; contrôles du lore.

### 16.59 Carte du monde, lot A : lacs, carte, remparts et bord du monde (v1.0.133)

**Retours du propriétaire (21/11/2026)** après le lot 5 : seuls les lacs ronds visibles en jeu, carrés bruns et trait
horizontal sur la carte, carte qui ne suit ni la fenêtre ni le joueur, blocage contre le rempart de Lhynn, morceau de
monde manquant (vide gris) à l'ouest de Lhynn.

- **Lacs** : les contours de lac loin de l'origine de rendu échouaient à la triangulation (aire calculée en `float`,
  ≈ 650 échecs par session dans les journaux). Triangulation en double, en coordonnées locales, points doublons et
  alignés retirés, sens forcé ; repli en éventail si l'oreille échoue. Tous les lacs de la carte sont dessinés en jeu
  (`WaterMeshBuilder.cpp`, tests `water_mesh_builder_tests`).
- **Carte (image du générateur)** : plus de contour de cellule (le « trait horizontal » était le bord d'une rangée de
  cellules) ; les villes sont des disques et non plus des carrés bruns (`Output.cpp`, `ContinentMapStyle`).
- **Fenêtre de carte (M)** : la zone de dessin suit la taille de la fenêtre ; la carte suit le joueur (la molette zoome
  sans couper le suivi, seul le glisser le coupe ; retour par « Centrer » ou dès que le joueur sort de la vue) ; voile de
  découverte au contour continu.
- **Remparts** : chaque pan est posé au point le plus bas du terrain sous lui et empilé sur 1 à 3 niveaux selon la pente
  (plus de mur flottant ni de jour sous le mur) ; pan sauté au-delà de 6 m de dénivelé.
- **Collisions** : arête interne entre deux pans de mur ignorée et sonde de sol symétrique quand le personnage est au
  sol (fin du blocage-oscillation contre le rempart de Lhynn) ; boîte de collision de la barrière de bois.
- **Bord du monde** : contrôle des 1 291 cellules du master : toutes générées ; les 245 cellules voisines non générées
  sont toutes en mer. Le client y pose une nappe de mer identique à celle des cellules générées (plus de vide gris) et le
  mur invisible couvre aussi une cellule dont le chargement a échoué (`CellSeaFallback`). Les chunks hérités ne sont
  plus demandés dans le monde en cellules (fin des centaines de « terrain.bin absent » dans le journal).

**Contrôles** : `world_gen_tests` (`TestRempartsV1133` : Heusgly, 259 colonnes de rempart, 21 empilées, aucune hors
règle) ; `water_mesh_builder_tests` (lac loin de l'origine dans les deux sens, points alignés) ; tests de collision du
gameplay ; `cell_sea_fallback_tests`.

**Restes** : le modèle `nains.glb` est absent du dépôt (avertissement au chargement de la race) ; fond marin non modélisé
sous la mer de repli.

### 16.60 Carte du monde : routes soudées, plus de doublon (v1.0.134)

**Signalement du propriétaire (21/11/2026)** : des routes en **double** — deux routes qui partent du même endroit et
arrivent au même endroit en parallèle, à 30-250 m l'une de l'autre (Orhendal – Ysselhaim, abords d'Altenberg, etc.) ;
aucune ne doit rester. Cause : chaque route du lore était tracée seule (A* puis méandres) ; deux routes qui partagent un
corridor (même paire de villes retracée après une coupe à une ville, tronc commun près d'une ville, sentier le long d'une
route) suivaient le même couloir mais leurs méandres divergeaient. Diagnostic : 197 paires de tronçons parallèles.

**Tracé** (`tools/world_gen/lib/Roads.cpp`) :

- **Ordre par importance** : voie impériale, grandes routes (deux grandes villes), routes, sentiers ; embranchements en
  dernier. Les routes importantes deviennent les routes hôtes.
- **Portion déjà reliée** (même paire de villes, détour ≤ 1,5 ×, cases du tracé desservies) : pas de second tracé.
- **Soudure** : quand le chemin d'une route longe une route déjà tracée (à moins de 300 m sur au moins 600 m), la route
  **emprunte** la chaussée existante : son tronçon s'arrête sur une **jonction exacte** de l'hôte et repart de la jonction
  de sortie, abordée franchement (départ du dernier point à 450 m des routes) ; profil en long raccordé à l'hôte.
- La route reste **présente** : son identifiant est ajouté aux tronçons empruntés (`Road::alsoLoreIds`) ; un sentier
  emprunté par une route est élargi en route (000212, 000224).
- **Méandres gardés** : un écart qui rapprocherait la route à moins de 400 m d'une autre route n'est pas appliqué.
- Même soudure pour les routes du générateur gardées et le réseau des Enfers.
- **Chemins locaux** des cellules : un point de route proche (≤ 1,3 × la distance) est préféré au centre d'une ville, et le
  chemin s'arrête dès qu'il atteint une chaussée.

Inchangés : données du lore, blocages du gouffre, ville secrète, cimetières. Résultat : 176 routes présentes en
188 tronçons, 138 corridors communs empruntés, 5 routes entièrement sur des tronçons existants (000067, 000124, 000200,
000244 et 000249 — Orhendal – Ysselhaim sur 000136) ; **0 paire parallèle** (contre 197).

**Contrôles** : `world_gen_tests` (`TestRoutesSansDoublonV1134` : aucune paire de tronçons à 0-250 m l'un de l'autre sur
500 m ou plus, hors villes et abords des jonctions ; toutes les routes du lore présentes ; `TestRoutesLoreV1105` et
`TestRoutesManquantesV1106` comptent les tronçons empruntés).

### 16.61 Carte du monde, remplissage des terres ouvertes (v1.0.135)

**Remarque du propriétaire (21/11/2026)** : « il y a encore beaucoup de zones vides » — plaines et collines nues jusqu'à
l'horizon, un arbre isolé çà et là. À traiter partout dans le monde, pas seulement aux Terres de l'Empereur.

**Constat** (cellules N005_W011 et N006_W011) : ≈ 30 arbres stockés au km² en plaine contre ≈ 16 000 en forêt ; la
modulation des plaines mettait buissons, herbes et rochers à zéro sur la moitié de la surface ; aucun couvre-sol 3D ;
décor coupé à 120 m.

**Corrections** (aucun octet de plus pour la prairie ; ≈ +0,5 Mo par cellule pour les rochers et les petits lieux) :

| Élément | Où | Effet |
|---|---|---|
| **Prairie** | `BuildForestMask` (`tools/world_gen/lib/Vegetation.cpp`) : valeur basse `kForestMaskMeadowValue` (10/255) de la carte `terrain_forest.frms` sur les terres ouvertes (plaines, collines, landes, prairies humides) ; les valeurs forestières restent ≥ 25/255 | le client y pose un **couvre-sol** dense (herbes hautes, herbes folles, trèfle, cailloux ; **taches de fleurs** d'≈ 30 m) dans 38 m autour du joueur, des buissons épars, **aucun arbre** |
| **Bosquets et haies** | même carte : bosquets organiques (bruit ≈ 260 m, bord fondu) et haies trouées à 7–10 m des routes | arbres du remplissage forestier dans les plaines |
| **Fond de plaine** | `BuildVegetation` : buissons, herbes et rochers ne tombent plus à zéro (fond 0,3 + touffes) ; rochers ×2 | moins de prairie « rasée » |
| **Petits lieux** | `BuildMicroLandmarks` (`Landmarks.cpp`), treillis global de 1,1 km, ≈ 4 cases sur 5 | **cercles de pierres levées**, **ruines** de ferme ou de chapelle, **campements abandonnés** (chariot, chaudron, caisses), **champs clôturés** ; à plus de 35 m des routes, 250 m des villes, hors de l'eau et des abords des reliefs posés ; décor seul (ni PNJ, ni cimetière : les 666 cimetières sont inchangés) |
| **Distance de vue** | `client_settings.scatter` du master : arbres et bâti 150 → 190 m, buissons et rochers 80 → 100 m | moins de vide à l'horizon ; la forêt de remplissage suit (rayon ≈ 182 m) |

- Client : `GenerateForestFiller` (`src/shared/world/instances/ForestMask.h`) gagne une troisième couche (couvre-sol, classe
  de décor « petit ») et les réglages `groundStepM`, `groundRadiusM`, `groundAccept`, `meadowUnderAccept`. Format de la
  carte inchangé (version 1) : une cellule non régénérée garde son ancien rendu.
- Aux Enfers : rien ne change (ni prairie, ni petits lieux).

**Contrôles** : `world_gen_tests` (`TestRemplissageV1135` : N005_W011 à plus de 40 % en prairie, plus de 15 % de forêts
et bosquets, aucune valeur forestière sous le seuil, au moins 20 petits lieux et un cercle de pierres levées) ;
`forest_mask_tests` (prairie : aucun arbre, couvre-sol dans son rayon, buissons épars ; déterminisme).
### 16.62 Camp de l'Oracle bâti selon le plan (v1.0.136)

**Constat du propriétaire** : en jeu, le Camp de l'Oracle était un village générique (une douzaine de maisons
européennes à toits de tuiles rouges, palissade ronde) sur une plaine de sable, loin de la BD et du « Plan de l'Oracle,
extérieur ». **Décision** : bâtir le camp selon ce plan.

**Master** : clé nouvelle `layout` des villes (vide = mise en page générique ; `"oracle"` pour `ville_oracle_camp`).
Le générateur (`tools/world_gen/lib/Oracle.cpp`, `BuildOracleCamp`, appelé par `BuildSettlements`) remplace alors le
village par :

| Repère du plan | Forme générée |
|---|---|
| 1 Rocher (tumulus, aérolithe) | Masse **octogonale à facettes** sculptée dans le terrain : ≈ 300 m de large (apothème 150 m ± 7 m par facette), parois de 62 m à ≈ 74° (infranchissables), couronne à huit facettes jusqu'à **≈ 90 m** ; blocs géants sur les arêtes, éboulis au pied. Plaine aride aplanie sur 650 m, raccord au relief jusqu'à 1 100 m. |
| 7 Huit escaliers, huit portes | Un par facette (N, NE, E, SE, S, SO, O, NO) : rampe de terrain (pente 1/2) sous 33 pièces `Stairs_Exterior_Straight` (échelle 2, 12 m de large), palier blanc à 22 m entaillé dans la paroi, façade de pierre 18 × 28 m (porte ronde, rosace, fenêtres), porte **fermée** (la roche est derrière : pas d'intérieur). La porte du SO, au bout du chemin des échoppes, est « la » porte de la BD (T2 p.48). |
| 5 Tentes pyramidales | Cinq au pied du rocher, entre les escaliers ; celle de la grande porte est le **temple** (autel, cierges). |
| 4 Océan de tentes | Six rangs en deux anneaux (≈ 245-345 m du centre), ≈ 600 tentes à deux pans (entrée tournée vers le rocher), fanions, feux et bagages ; allée entre les anneaux. |
| 6 Menhirs bleus | 22 dalles dressées de 6 à 10 m sur un cercle de 440-540 m, lueur bleue d'un menhir sur deux. |
| 3 Chemin du sud-ouest | Arrivée de la Passe des Dragons jusqu'à la grande porte, bordée de 8 **échoppes de faux devins** (étals, tables, cierges, grimoires) et de 2 petites tentes. |
| 9 Services | Auberge de Tormar Belrade (grand pavillon, aubergiste), étals de potions, d'armes et d'armures (marchands), temple, **cimetière** de Ralilde Sombremorne (hors des tentes), **5 écuries** (enclos aux sorties du camp). |

- **Routes** : les routes du lore (N, E, chemin du sud) s'arrêtent au **chemin de ronde** du pied du rocher (215 m) ;
  aucune chaussée sur le rocher.
- **Lieu neutre** : ni faune ni monstre dans le camp (rayon 650 m + 120 m) ; deux gardes font la ronde ; 20 pèlerins
  (domiciles : entrées des tentes), 11 marchands, l'aubergiste.
- **Aucun bâtiment** (`buildings.bin`) dans le camp ; toujours **un** cimetière pour le camp (666 gardés), même
  identifiant (`gy=ville_oracle_camp`) ; pas d'auberge de réapparition (règle des camps inchangée).
- **Tentes** : pas de mesh de tente ; panneaux `Overhang_Roof_Plaster` inclinés (deux pans à 52-58°, quatre pans à 60°
  pour les pyramides).
- **Couleur bleue — limite** : pas de matériau bleu ni de teinte par instance. Le rocher est peint en roche + « neige »
  (couche claire) du splat, les escaliers et paliers en blanc ; le bleu vient de **31 lumières ponctuelles** (portes,
  flancs, couronne, menhirs ; bleu froid, allumées jour et nuit). Un vrai cristal bleu demandera une couche de splat ou
  une teinte côté client (shader du terrain).
- Non fait : puits intérieur (8, invisible de l'extérieur), visage blanc, phases de lune et brume de la porte (pas de
  mesh ni de particules).
- **Mis à jour en v1.0.141** (16.67) : rocher de cristal, grandes portes, escaliers de 6 m, salles intérieures, menhirs de 3-5 m.

**Contrôles** : `world_gen_tests` (`TestOracleV1136` : aucune maison dans le camp, ≥ 40 tentes, 8 escaliers et 8 portes,
≥ 18 menhirs et leurs lueurs bleues, rocher ≥ 50 m au-dessus de la plaine à parois > 45°, aucune route sur le rocher,
8 échoppes le long du chemin du sud-ouest, aubergiste et marchands, un seul cimetière du camp, pas de faune).

### 16.63 Atelier décors : de la BD au jeu (v1.0.137)

**Demande du propriétaire** (21-22/11/2026) : lire les tomes page par page, en extraire les décors **génériques**
(arbres, végétation, habitat, mobilier, objets, extérieurs), les modéliser et les intégrer au jeu. Les éléments
**signature** (lieux, trônes, bannières, sceaux et symboles propres aux BD) sont **retirés** en attendant le retour
d'autorisation. Aucune image ni planche de BD n'entre dans le dépôt ; textures générées par script
(`tools/asset_pipeline/decor/decor_textures.py`).

**Production** (`tools/asset_pipeline/decor/`) : 182 objets inventoriés (tomes 1 à 5, plus les demandes du
propriétaire), ≈ 400 assets glTF à 3 niveaux de détail (`_LOD1`, `_LOD2`) et billboard (`_BB`) pour la végétation,
budgets arbre 6 000 / 2 000 / 600, prop 1 500 / 500 / 150, bâtiment 3 000 / 1 000 / 300 triangles. Un asset existant
remplacé garde son identifiant et sa boîte (pivot compris). Contrôle CI : `validate_decor.py` (fichiers, budgets,
cotes, alpha des feuillages).

**Lore** : collection **`decors`**, une fiche par objet (`decor_<n°>` : nom, tome, meshes, assets remplacés,
références des cases, placement prévu, `generated` = posé par le générateur, sinon catalogue de l'éditeur), recopiée
depuis `decor_objects.json` et `decor_specs.json` par `tools/lore/sync_decors.py` (contrôlé en CI). Règle
`regle_atelier_decors` (notes [DÉCISION]) et 11 entrées au registre.

**Décisions** :

| Sujet | Décision |
|---|---|
| Étalon | Un nain mesure 1,30 m. |
| Portes | Seules les portes des bâtiments à service du lore sont franchissables (2,30 m) ; ailleurs, portes décoratives (2,20 m). Règle inscrite ; le gabarit des portes du kit n'est pas encore modifié. |
| Saisons | Une seule saison partout (ni automne ni hiver locaux) ; cycle des saisons souhaité plus tard. |
| Champs | ×5 en largeur, ×10 en longueur ; blé, orge, maïs, tournesol, colza, vigne ; meules de foin. |
| Essences | Chênes, hêtres, peupliers, saules pleureurs ; séquoias rares ; roseaux des rives, nénuphars, lentilles d'eau des marais. |
| Statues | Sujets neutres (figures drapées, sans visage identifiable). |
| Enseignes | Pictogramme seul sur le panneau ; nom du service traduit (7 langues) au survol ou au clic. |
| Cimetières | Tombes anciennes : tas de cailloux moussus, croix de bois plus ou moins bien faites, vieilles stèles. |
| Arbitrages | Théière de l'Empire du Jade reportée à l'extension ; gibet gardé, sans pendu ; ponts refaits en modules ; chapeau de paille renvoyé aux tenues des PNJ ; poupée de chiffon en décor. |

**Générateur** (`tools/world_gen`) : maisons de planches, de pierre sèche, à ardoise et tourelle (villes de l'Empire),
de brique (grandes villes) ; marchés (étals, auvents, tentes frangées, marchandises), fontaine à vasque et braseros
des grandes places, statues et buis des capitales, kiosque de jardin ; enseignes devant les bâtiments de service
(`services` des villes recopiés du lore au master par `tools/lore/sync_services.py`) ; poteaux indicateurs aux
sorties des villes et aux carrefours ; gibet des capitales et forteresses ; portes de ville ferrées ; tombes et urnes
des cimetières ; huttes coniques, tambour et poupée des villages orques ; tour carrée des villages ; chariot blindé et
creuset des villes naines ; ruines (pans de brique, arc brisé, cheminée de pierre sèche) ; ponts de pierre à parapets,
en dos d'âne sur les ruisseaux, passerelles sur pilotis, ponts de cordes en montagne ; camps (tentes, feu à broche,
baquet, guérite, mâts-torches) et champs de bataille (engin de siège, chevaux de frise, baliste, ossements) ;
rochers moussus, rochers dans l'eau, galets des ruisseaux, troncs abattus, polypores, sol craquelé, crânes et
termitières du désert. Le reste (intérieurs de palais, cachots, kit gothique) est au catalogue de l'éditeur.

**Collisions** : `game/data/collision/building_pieces.json` reçoit les murs dérivés (planches, pierre sèche, brique),
les modules de pont, le pont en dos d'âne et le pont-levis (dessus marchable), la porte de grange (franchissable).

**Contrôles** : `validate_decor.py`, `world_gen_tests` (enseignes et tombes de Kendrhir, ponts de Syzygie),
`service_signs_tests` (client), `sync_services.py --check`, `sync_decors.py --check`.

### 16.64 Atelier décors : tomes 6 à 14 (v1.0.138)

**Demande du propriétaire** (22/11/2026) : poursuivre l'atelier décors (§16.63) sur les tomes 6 à 14, avec les mêmes
règles (décors génériques seulement, éléments signature retirés, aucune image de BD dans le dépôt, textures générées).
Les éléments de l'Empire du Jade (tome 7) sont réservés à l'extension.

**Nouveaux objets** (collection `decors`, `decor_195` à `decor_213`) :

| N° | Objet | Tome | Placement |
|---|---|---|---|
| 195 | Guirlande de fanions sur mâts | 6 | places de marché des villes |
| 196 | Grande bibliothèque murale | 6 | catalogue (bibliothèques, écoles de magie) |
| 197 | Pupitre de scribe incliné | 6 | catalogue |
| 198 | Piles de documents | 6 | champs de bataille (tente de commandement) ; catalogue |
| 199 | Tenture de velours drapée | 6 | catalogue |
| 200 | Bûcher à poteau | 6 | champs de bataille |
| 201 | Table de campagne à carte (carte imaginaire générée) | 6 | champs de bataille |
| 202 | Armoire peinte | 6 | catalogue |
| 203 | Obélisques de grès brisés | 7 | désert, très rares |
| 204 | Pieds d'un colosse brisé sur socle (sans visage) | 7 | désert, très rares |
| 205 | Petit mausolée de pierre | 7 | cimetières des capitales et grandes villes |
| 206 | Escalier de pierre en colimaçon | 7 | catalogue |
| 207 | Rosace de vitrail (motif géométrique, sans symbole) | 8 | catalogue |
| 208 | Paillasse de dortoir | 8 | camps ; catalogue |
| 209 | Levée de terre étayée de planches | 8 | champs de bataille |
| 210 | Grand engrenage sur chevalet | 9 | forges des villes naines |
| 211 | Grue de chantier en bois | 9 | chantiers de reconstruction |
| 212 | Sphère armillaire | 10 | catalogue |
| 213 | Bélier de siège couvert | 10 | champs de bataille |

Les tomes 11 à 14 ne montrent que des lieux signature (Altenberg, la Syzygie, palais de Lhynn et de Moork, enfers,
Négation, dragons) : ils complètent seulement les références d'objets déjà inventoriés. Textures ajoutées :
`Cloth_Green`, `Wood_Painted`, `Parchment_Map`, `Glass_Rose`, `Earth`.

**Contrôles** : `validate_decor.py` (416 assets), `world_gen_tests`, `sync_decors.py --check`.

### 16.65 Rendu lointain et océan de tentes de l'Oracle (v1.0.139)

**Retour du propriétaire** (23/11/2026, captures et journal client) : de loin, les arbres ne ressemblent pas à
des arbres, les champs sont des rectangles, le relief lointain forme des « rectangles blancs » ; au Camp de
l'Oracle, il n'y a pas assez de tentes autour du rocher.

| Constat | Cause | Correction |
|---|---|---|
| Feuillages et cultures en aplats gris | Réserve bindless du moteur limitée à 64 matériaux et 64 textures, saturée par les décors : matériau par défaut (blanc, sans découpe alpha) | Réserve portée à 2048 (bornée aux limites du GPU), une erreur explicite si elle est atteinte |
| Arbres sombres informes de loin | LOD1/LOD2 rangés à part (non lus), pas de billboard | LOD à côté du LOD0, billboards `_BB` générés (`build_tree_billboards.py`) |
| Champs en rectangles | Rangs de cartes verticales seuls | Couvert horizontal texturé (rangs, sillons, fleurs) sur les LOD1/LOD2 des parcelles |
| Relief lointain blanc la nuit | Teinte de la perspective aérienne calculée avec la lune comme soleil | Teinte calculée avec le soleil réel, comme le ciel |
| Camp de l'Oracle clairsemé | Six rangs de tentes en panneaux de toit | Quinze rangs (≈ 3 000 tentes) de tentes de pèlerins modélisées (`decor_214`), tentes longues de familles avec leur feu |

### 16.66 Lhynn en gradins et palais impérial (v1.0.140)

**Demande du propriétaire** (25/11/2026, capture en jeu) : Lhynn ne ressemble pas à la BD, le palais de l'empereur
est sur une montagne. Arbitrages : **Q1 a** (éperon côté mer, ville haute dessus, ville basse vers l'est), **Q2 a + b**
(palais en pièces modulaires et assets dédiés), **Q3 b** (escalier monumental direct), **Q4 a** (quêtes et raid
rattachés au palais). Références : `[BD-T3]` p.23 (vue de la ville au loin), p.24 (portes du palais), p.26 (la ville sous
la lune, la mer au fond) ; `[BD-T4]` p.6-7 (salles et jardin du palais), p.42 (salle du trône) ; `[BD-T1]` p.28 (salle du
trône) ; `[BD-T7]` p.3-4 (port) ; `[BD-T10]` p.37 (ville en gradins sous le palais) ; `[BD-T11]` p.12-13 (salle cachée
sous le trône). Époque du jeu : palais millénaire **intact** (il tombe au T10 et est détruit au T11).

| Élément | Avant | Après |
|---|---|---|
| Relief de Lhynn | plateau plat à mer + 5 m (§16.53) | relief `acropole_lhynn` du master : butte de **4 gradins de 20 m** (talus de 24 m, ≤ 40°, praticables ; replats de 48 m), plateforme du sommet de 56 m de rayon à **+80 m**, sommet décalé de 104 m vers l'ouest (vers la mer), **revers en falaise** (`back_factor` 2,2 : la butte reste sur la terre ferme) |
| Ville | rues rayonnantes et anneau sur un disque plat | mêmes règles, posées sur les gradins : grand-place sur le premier gradin sous le palais (+60 m), ville basse vers l'est ; rues et anneau coupés au pied de la plateforme ; **rues en arc sur chaque replat** (deux par replat de 48 m) bordées de maisons, lots plus serrés ; **faubourgs** hors les murs à la place des champs (quatre rues en anneau de R + 20 à R + 95 m, sauf côté mer), champs repoussés au-delà (retours du propriétaire, « c'est la capitale » : 121 → environ 600 bâtiments, 293 dans les murs et 306 dans les faubourgs) ; maisons sur les replats (contrôle de pente existant) ; routes du monde sans déblai sur la butte |
| Port | aucun (pas de ligne maritime : pas de ponton) | **port** (retour du propriétaire, « on ne voit pas le port ! ») sur le rivage le plus proche relié à la pleine mer (baie au sud-ouest) : esplanade à quai, quai de pierre de 110 m, quatre jetées de bois, cinq navires `Ship_Cog_1` (n° 218, générique) dont un au mouillage, deux grues, marchandises, entrepôts, chemin pavé jusqu'à la ville |
| Champs | 6 grands champs autour des murs | 18 grands champs, au-delà des faubourgs (« beaucoup de gens à nourrir ») |
| Escalier | — | **escalier monumental direct** (rampe de pente 0,6, 14 m de large) du bord de la plateforme à la grand-place ; 11 volées `Stairs_Monumental_1` (10 marches de 0,18 × 0,30 m) ; graphe des PNJ prolongé jusqu'au sommet ; étals et statues de la place écartés du pied |
| Palais | aucun lieu (quêtes ancrées sur la ville) | POI `poi_palais_imperial_lhynn` (genre **`palais`**, fiche `lieu_palais_imperial_lhynn`, type de lieu `palace_poi`) bâti par `Landmarks.cpp` (retour du propriétaire, « pas assez volumineux » : monuments à l'échelle 1,3) : façade dédiée (≈ 65 × 49 m), corps de 39 m (9 étages de murs, ≈ 28 m, porte face à la porte centrale), enceinte octogonale ouverte sur l'escalier entre deux tours, trois tours d'angle, **quatre flèches** (≈ 62 m), parvis (braseros allumés, cyprès en pots, statues), **salle du trône** (tapis rouge, trône, braseros), **jardin** (fontaine, haies, cyprès, statues) |

**Assets dédiés** (atelier décors, `decor_specs.json` n° 215 à 217, budget nouveau `monument` 12 000 / 4 000 / 1 200
triangles, additif) : `Palace_Imperial_Facade_1` (50 × 38 m : porte centrale ogivale traversante de 8 × 15,5 m,
portails latéraux clos, **quatre statues colossales de 15 m à sujet neutre** — encapuchonnées, sans visage, mains sur
une épée pointe en bas —, tours d'angle à flèche, rosace, pignon, soubassement peint à chevrons `Stone_Lozenge`,
bannières rouges unies), `Palace_Imperial_Spire_1` (8,4 × 48 m), `Stairs_Monumental_1` (9 × 3,6 m) ; 3 LOD,
billboard pour la façade et la flèche ; collision par boîtes orientées (`building_pieces.json` : murs pleins, porte
centrale libre, socles des statues). Juriste PI : monument **signature réinterprété**, sans reproduction fidèle ni
héraldique ; le propriétaire l'a demandé malgré le retrait des signatures en attente d'autorisation (§16.64).

**Quêtes** (Q4 a) : les étapes « palais de Lhynn » de 12 quêtes passent de `ville_id` `ville_lhynn` à `lieu_id`
`lieu_palais_imperial_lhynn` ; le raid `raid_assaut_palais_lhynn_t10` garde sa ville et reçoit une note.

**Inchangé** : position de Lhynn (−3700, −2600), sa case, ses services et PNJ, temple de Methraton et Seuil (à
500 m au nord, hors de la butte), routes du lore, Grotte des contrebandiers.

**Outils** : `sync_positions.py` admet la position manuelle d'une ville d'acropole (comme un gouffre).

**Contrôles** : `world_gen_tests` (`TestAcropoleLhynnV1140` : gradins, plateforme, rampe, palais bâti, collision du
catalogue) ; `world_places_tests` (libellé « Palais ») ; `validate_decor.py` ; contrôles du lore.

### 16.67 Camp de l'Oracle : salles intérieures, portes de cristal et camp extérieur (v1.0.141)

**Demande du propriétaire** (25/11/2026) : « le camp de l'Oracle, le visuel doit être encore amélioré » d'après
T1 p.3-5 (intérieur), T2 p.44 (camp), p.45 (escalier), p.46 (porte), T3 p.5 (camp de nuit), p.6-7 (intérieur) —
numéros de page des PDF fournis (T1 p.3-5 = album p.9-11 ; T2 p.46 = illustration finale, « T2 p.48 » en 16.62) ;
puis, pendant le chantier : ajuster aussi l'extérieur (tentes, eau, autres éléments) et agrandir les tentes, trop
petites par rapport au joueur. **Arbitrages** (validés par numéros) : salle creusée dans le relief et couverte d'une
voûte (pas d'instance) ; porte SO ouverte sur quête ; porte E vers une quête et un raid ; éclairage intérieur par zone
d'ambiance ; rocher de cristal (maillage de près, couche de cristal du terrain de loin) ; porte réinterprétée
(emblème abstrait, sans visage) ; brume figée lumineuse et émissif des décors ; échelles d'escalier et de menhirs
ramenées à la BD.

| Élément | Avant (16.62, 16.65) | v1.0.140 |
|---|---|---|
| Rocher | Roche pâle du splat, bleu des seules lumières | Canal A du splat rendu en **cristal bleu** sous la roche peinte (zone.json `render.terrain.crystal_layer`, `terrain.frag`) ; 56 dalles de cristal (`decor_219`) au pied des parois et sur la couronne |
| Portes | Façade de murs de brique, porte ronde | 8 **grandes portes** peintes 10 × 14,5 m (`decor_221` : phases de lune, rosace, glyphes inventés ; v1.0.156 : une phase de lune lumineuse propre à chaque porte, §16.82) sur **socle de brique** rouge sombre (`decor_222`) ; amas de cristaux de part et d'autre |
| Escaliers | 12 m de large (33 pièces) | **6 m** (15 rangs de 2 pièces de 3 m), palier entaillé de 10 m au lieu de 16 |
| Intérieur | Aucun (porte fermée sur la roche) | **Salle de l'Oracle** : cratère de 50 m de rayon au niveau des paliers, 16 parois sculptées à niches (`decor_224`), 16 colonnes (`decor_223`), dais gravé à gradins (`decor_225`), colonne de brume figée et de lumière (`decor_227`, sans figure), chaînes (`decor_228`), amas de cristaux (`decor_220`), voûte de cristal (`decor_226`) ; zone d'ambiance sombre, lumière froide |
| Raid | — | **Salle des Échos** sous la facette est (94 m du centre, rayon 28 m) : Gardien des Échos (créature 170, niveau 20) et 4 échos de cristal (171, niveau 18) |
| Accès | — | **Passages conditionnels** (`world/<monde>/passages.json`, généré ; shard `DoorPassages`) : porte SO → salle de l'Oracle si « L'Appel de l'Oracle » est acceptée ; porte E → salle des Échos si « L'Épreuve des Échos » est acceptée (sans condition de nombre depuis v1.0.147, 16.73) ; sorties sans condition ; refus signalé une fois par message système |
| PNJ de quête | — | Veilleur de la grande porte (pied de l'escalier SO, donne `oracle_appel`), prêtresse du dais (salle de l'Oracle, reçoit `oracle_appel`, donne et reçoit `oracle_echos`, hebdomadaire, crédit partagé) |
| Tentes | Faîte de 1,6 à 2,3 m | **Agrandies ×1,5** (×1,4 la tente longue) : 2,7 à 3,3 m au faîte ; toiles **rouge sombre** et **bleu-gris** (`Tent_Pilgrim_4`, `_5`) ; pavillon de l'auberge et tentes des échoppes agrandis |
| Plaine | — | Mâts à longs fanions jaunes (`decor_230`), feux de familles éclairés la nuit (au plus 90), **4 bassins des pèlerins** (eau, `water.bin`) à 618 m du centre avec abreuvoirs, abreuvoirs le long de l'allée |
| Menhirs | Dalles de 6 à 10 m | **Menhirs bleus de 3 à 5 m** (`decor_229`, T2 p.44) |

- **Émissif des décors** (client) : `emissiveFactor` du glTF (atelier décors : `Crystal_Glow` 0,55, `Mist_Frozen` 0,35)
  → bit `Emissive` du matériau → `GBufferC.a` (comme la lave) ; les cristaux et la brume brillent de jour comme de nuit.
- **Collision** : parois de salle par boîte de catalogue (`building_pieces.json`, `oracle_hall_wall`) ; salles fermées par le
  relief (parois d'au moins 30 m) : on n'y entre que par les passages du shard.
- **BD et jeu** : la règle « pas de combat à l'Oracle » vaut pour le camp et la salle de l'Oracle ; le combat est confiné à
  la salle des Échos (choix du propriétaire). La salle de l'Oracle reçoit plusieurs joueurs à la fois (la BD : « un être à la fois »).
- **Modèles provisoires** : Gardien et échos sur le modèle `nains` agrandi, en attendant un modèle de golem de cristal.
- **Économie** : `oracle_appel` 400 XP et 20 or (une fois) ; `oracle_echos` 2 500 XP et 150 or par semaine et par joueur
  du groupe (crédit partagé) ; aucun objet.

**Contrôles** : `world_gen_tests` (`TestOracleV1136` étendu : salles creusées et fermées, 32 parois, 2 voûtes, dais et
colonne de brume, dalles et couche de cristal, tentes de couleur et fanions, bassins et abreuvoirs, 4 passages et leurs
conditions, 2 PNJ, raid, zones d'ambiance) ; `door_passages_tests` (shard) ; `validate_decor.py`.

### 16.68 Kendrhir d'après le tome 1 (v1.0.142)

**Demande du propriétaire** (25/11/2026) : améliorer les éléments de décor de Kendrhir d'après les pages 23, 26, 32,
35, 37, 39 et 42 du tome 1 (pages du **PDF** : la p.39 du PDF porte le numéro imprimé 37). Critère : test visuel en jeu.

**Lecture** (pages du PDF) : p.23 c.1, « Kendrhir, cité des grands mages » sur un éperon rocheux, hautes maisons de bois
serrées à toits très pentus, édifice à flèche au sommet ; p.23 c.2 et p.26 c.1, hautes baies grillagées ; p.26 c.2,
portes de bois enfoncées ; p.26 c.5 à c.7, rue de maisons de planches à étages et galeries, toits de bardeaux en feu ;
p.32, cachot et paysage enneigé (sans élément de la ville identifiable) ; p.35 c.1, la ville sur sa colline et le camp
assiégeant ; p.37 c.1-2, enceinte très haute à contreforts obliques massifs, tours de siège adossées, enceinte en feu ;
p.39 c.2 et p.42 c.2, la ville sur sa falaise, tours carrées, édifice à flèche, l'armée dans la plaine.

**Décisions** :

| Sujet | Décision |
|---|---|
| Pages | Celles du PDF. Les références [T1-Pxxx] de l'atelier décors, prises sur un autre scan, sont réalignées : ancienne numérotation moins 6 (vérifié sur p.20, 31, 33, 36 et sur la dernière page, 52 → 46). Les « pp. » des notes du lore sur Kendrhir (citadelle pp.29-39, muraille pp.43-45) suivent encore l'ancienne numérotation. |
| Enceinte | Rempart de rondins de 20 m (la fiche le disait, le jeu posait une clôture basse) ; ville détruite puis en reconstruction : pans d'origine, pans reconstruits en bois neuf (échafaudages, grues), pans calcinés aux têtes rompues, trois brèches franchissables ; portes remises en état. |
| Tours | En bois (p.23) ; tours étêtées sur les pans calcinés. |
| Contreforts | Contreforts obliques (p.37) devant un pan sain sur cinq. |
| Point haut | Donjon à flèche, réinterprétation générique validée (aucune reproduction de la silhouette ni des baies de la citadelle) ; flèche en chantier. |
| Siège | Restes du siège hors les murs. |
| Neige | Ignorée (une seule saison, v1.0.137) ; à prévoir avec le cycle des saisons. |
| Grande baie grillagée | Déjà au catalogue (`Window_Great_1`, decor_069) : références p.23 c.2 et p.26 c.1 ajoutées. |
| Déclaration | Clé `apparence` de la fiche (lore), recopiée au master par `tools/lore/sync_apparence.py` : `{"enceinte": "rempart_bois", "donjon": "tour_fleche", "bati": "planches", "vestiges_siege": true}`. Aucune autre ville ne change. |

**Nouveaux objets** (collection `decors`) :

| N° | Objet | Assets | Placement |
|---|---|---|---|
| 231 | Rempart de rondins de 20 m (module de 4 m) | `Rampart_Wood_1` (bois grisé), `Rampart_Wood_New_1` (bois neuf) | enceinte, cercle R + 3 m |
| 232 | Pan incendié, brèche de souches calcinées | `Rampart_Wood_Burnt_1`, `Rampart_Wood_Breach_1` (sans collision) | pans calcinés, trois brèches |
| 233 | Tour carrée de rempart en bois à hourd (28 m) | `Tower_Rampart_Wood_1`, `Tower_Rampart_Wood_Ruined_1` | tous les ~44 m, de part et d'autre des portes |
| 234 | Porte de rempart (passage 8,4 × 6,6 m, vantaux ouverts, bretèche) | `Gate_Rampart_Wood_1` (sans collision) | une porte par route qui arrive |
| 235 | Contrefort oblique en caisson de rondins (13 m) | `Rampart_Buttress_Wood_1` | côté extérieur |
| 236 | Donjon à flèche (socle de moellons, pans de bois, galerie en encorbellement, 38 m) | `Keep_Timber_Spire_1`, `Keep_Timber_Spire_Site_1` | au nord, entre la rue circulaire et le rempart |
| 237 | Restes de siège | `SiegeTower_Wreck_1`, `Catapult_Burnt_1` (avec mantelets, échelles, pieux et roues existants) | 30 à 110 m hors les murs, à plus de 12 m des routes |

Textures générées ajoutées : `Wood_Charred` (brun-gris chaud, jamais noir), `Wood_Fresh`. Maisons ajoutées au catalogue
paramétrique : `maison_haute_planches_6x8` (3 niveaux) et `ruine_planches_6x8`. Collisions : boîtes des pièces
d'enceinte, des tours, des contreforts et du donjon dans `game/data/collision/building_pieces.json`.

**Mesures** (cellule N015_E012, avant → après) : bâtiments de Kendrhir 109 → 113 ; maisons de planches 18 sur 54
maisons habitées → 36 sur 59 ; enceinte : clôture basse → 130 modules de rempart (52 d'origine, 40 neufs, 38 calcinés),
9 modules de brèche, 15 tours (2 étêtées), 2 portes, 16 contreforts ; échafaudages 12 → 26, grues 5 → 14 ; donjon 1 ;
restes du siège 18 objets. Champs : 2 grandes parcelles (328 cultures) → 4 parcelles plus petites et plus variées
(120 cultures, blé, orge, colza, maïs) : le tirage des champs dépend du relief de la colline et de la suite
aléatoire de la ville, que changent les nouveaux bâtiments. Ville témoin (Tbarak, N018_E010) : sorties identiques
octet pour octet. Toujours un seul cimetière à Kendrhir (total de 666 inchangé).

**Contrôles** : `validate_decor.py` (432 assets), `world_gen_tests` (Kendrhir : enceinte, tours, portes, contreforts
dehors, donjon en chantier au nord, maisons de planches, restes du siège ; clé `apparence` validée et refusée si
inconnue), `sync_apparence.py --check`, `sync_decors.py --check`, contrôles habituels du lore.
### 16.69 Magistrya, ville-tour (v1.0.143)

**Demande du propriétaire** (26/11/2026, atelier : « Améliore Magistrya », Tome 2 joint) : la ville doit suivre la BD —
ville tout en hauteur au milieu du lac, ponton, intérieur de la ville (ponts, bâtiments en hauteur, escaliers, tours
d'angle et toits), porte du palais au sommet, prison, salle du trône, laboratoire du Magister. Arbitrages : **Q1 b**
(250 m, porté à 600 m après le test visuel), **Q2 a** (un seul long ponton), **Q3 a** (geôles au socle), **Q4 c** (le Magister n'est pas mort dans la
continuité du jeu), **Q5 b** (colonne torsadée modélisée, le reste en assets existants), **Q6 a** (service prison),
**Q7 b** (tout sur le pic, pas de ville basse), **Q8 c** (Magister présent, rôle dans les quêtes à écrire). Références :
`[BD-T2]` p.19 (la ville-tour au milieu du lac, le ponton, gibets et panneau « Feyhin Lokcthat »), p.20 (rues encaissées
et ponts, escalier sur arc rampant, tours d'angle et toits, portail du palais), p.22 (geôles), p.23 (salle du trône en
longueur et vue du trône, laboratoire), p.25 (hauteur de la ville, porte du laboratoire), p.27 (la ville au loin).
Époque du jeu : ville **intacte** (v1.0.54) ; l'incendie de la p.27 n'est pas repris.

**Retour du test visuel** (27/11/2026) : la rampe en spirale d'une première version (250 m, Q1 b, jamais livrée) rappelait la tour de Babel (tableau)
ou Minas Tirith ; « Magistrya est plus droite et plus haute ; il n'y a pas de palier circulaire ; on doit voir les
séparations entre les bâtiments, il y a des escaliers entre chaque ». Arbitrages : hauteur **600 m** ; accès **à pied
partout jusqu'au sommet** ; silhouette en **cône étroit** ; **Q1 b** (graphe des PNJ en 3D, shard et client compris) ;
**Q2 a** (budget de pièces accepté, mesuré avant envoi) ; **Q3 a** (bâtiments = volumes non visitables, portes
décoratives). La spirale est remplacée ; le tableau ci-dessous décrit l'état livré.

| Élément | Avant | Après |
|---|---|---|
| Relief | aucun : ville générique plate (rues rayonnantes, anneau) ; lac de la case repoussé hors de la ville | relief `pic_magistrya` du master (type **`pic`**, mise en page de la ville **`ville_tour`**) : **aiguille rocheuse de 600 m** sculptée dans la cellule (hors du relief macro) ; enveloppe des façades en **cône étroit** (rayon 120 m au ras du socle, 30 m au sommet), rocher 18 m en retrait (caché par les bâtiments, visible au fond des cages) ; socle de 150 m de rayon (quai à 1,6 m au-dessus du lac) ; ni rampe ni palier circulaire |
| Lac | lac de la case (180-420 m) poussé à l'écart de la ville | **lac centré sur le pic**, 650 m de rayon, île centrale = socle (pas d'eau, lit non creusé) ; le lac de la case est remplacé |
| Accès | routes du lore au centre de la ville | **un seul ponton** de bois de 6 m (≈ 470 m) du socle à la rive, tourné vers Feyhin Lokcthat (−27°), garde-corps, poteaux à torche ; levée de terre sur la rive ; **gibets** et **poteau indicateur** à la tête du ponton ; chemin pavé jusqu'à l'ancre des routes (260 m au-delà de la rive) : les cinq routes du lore y aboutissent (`CityRoadAnchor`) |
| Bâtiments | — | **48 niveaux de 12,5 m** (deux étages de murs chacun) ; entre deux cages, une colonne de **bâtiments distincts empilés** (un à trois niveaux chacun, tirés au hasard) : façade à l'enveloppe de son sommet (retrait vers le haut), murs de pierre, d'enduit, de brique ou de pierre sèche à fenêtres en plein cintre, **toit d'ardoise** sur chaque retrait, **tourelles d'angle** ; portes décoratives au rez du socle ; bâtiments **non visitables** (Q3 a) ; ≈ 13 000 murs de façade et de flanc, ≈ 2 100 toits |
| Escaliers | — | **cages d'escalier** de 4 m entre les colonnes : 24 sous 300 m, 12 au-dessus (une cage basse sur deux continue ; les autres s'arrêtent sous la coupure, plafond de dalles) ; dans chaque cage, **volées en zigzag** (`Stair_Interior_Rails`, un tiers de niveau chacune, deux voies côte à côte) et **paliers** de dalles à chaque tiers de niveau ; parapets côté vide, **portes décoratives** de logis et torches sur les paliers côté lac ; flancs des bâtiments voisins sur 16 m ; onze cages débouchent sur la plateforme du palais (la douzième s'arrête sous le laboratoire) ; ≈ 2 550 volées, rocher toujours sous les paliers (contrôlé) |
| Maisons | 1 auberge, lots autour de la place | les logis sont les bâtiments de la tour (≈ 1 300 portes sur les paliers) ; auberge et étals du marché sur le socle, près de la place, au pied de la cage 0 (face au ponton) |
| Geôles | — | salle de 24 × 12 m sur le socle, au pied de la tour entre deux cages : cinq **cellules voûtées** grillagées (`Dungeon_Vault_1`), piliers massifs, plafond de dalles, soupiraux, banquettes, chaînes, torches ; **service prison** et son geôlier (Q6 a) |
| Palais | aucun lieu | POI `poi_palais_magister_magistrya` (genre `palais`, fiche `lieu_palais_magister_magistrya`) bâti par `Landmarks.cpp` (`BuildMagisterPalace`) sur le **dallage du sommet** (600 m, posé à plat : le rocher est en retrait), portail tourné vers la cage 0 : parapet de la plateforme, quatre tours rondes ; **salle du trône** en longueur (31 × 16 m, murs de 6 étages, sol de dalles), **portail gothique à rosace** (sans pentagramme), deux rangées de quatre **colonnes torsadées colossales**, tapis, braseros, trône sur estrade, fauteuil sculpté ; **laboratoire** au fond (porte de bois en plein cintre, charpente, table de pierre, étagères d'apothicaire, alambic, chaudron, chaînes à crochet) |

**Couleur** (retour du propriétaire du 27/11/2026 : « Magistrya n'est pas blanche mais plutôt orange », vérifié dans
la BD : T2 p.19, 20, 25, 27) : toute la ville est de pierre **ocre orangé** sous des toits d'ardoise bleue ; bâtiments
en grès ocre clair (≈ 60 %), brique ocre (≈ 30 %) et brique rouge (≈ 10 %), teintes claires (« l'ensemble doit être plus clair »), tourelles de pierre ocre, murs du palais en grès ;
ni enduit blanc ni pierre grise (contrôlé par le test). Assets n° 239 (`Wall_Sandstone_*`, texture `Stone_Sandstone`),
n° 240 (`Wall_OchreBrick_*`, texture `Brick_Ochre`), dérivés du kit (même géométrie, collision du catalogue), et
n° 241 (`Turret_Corner_Ochre_1`, variante de la tourelle n° 92).

**Asset** (atelier décors, `decor_specs.json` n° 238, budget `building`) : `Column_Twisted_Giant_1` (3,7 × 15,8 m :
socle mouluré, fût de quatre brins torsadés renflé au milieu, chapiteau ; 1 508 / 700 / 248 triangles), texture
procédurale `Stone_Serpentine` (vert sourd veiné, pas de vert saturé) ; collision par trois boîtes
(`building_pieces.json`). Juriste PI : **générique** (colonne torsadée), aucune reproduction des signatures de la BD
(pentagramme marqué « H », machine d'extraction du Magister).

**Lore** : ville (features, dimensions 600 m, aiguille et cages d'escalier, ponton unique, prompt corrigé), service prison (`grille.ajustements`) et
geôlier ; Magister vivant (`alive`, note [DÉCISION]) ; mort du T2 annotée hors continuité ; étapes de
`quest_t2_audience_magister` ancrées (arrivée et geôles sur la ville — la première pointait par erreur sur le Mont des
Neuf Pics —, audience et laboratoire sur le palais) ; 5 entrées au registre des décisions.

**PNJ à altitude réelle** (Q1 b) : le graphe des PNJ de la ville-tour est en 3D (altitude de chaque nœud : socle, deux nœuds par volée, paliers, plateforme) ; les habitants partent des portes des paliers et parcourent les cages ; `spawners.json` reçoit, dans la routine, `realHeight: true` et `pathY` (une altitude par point du chemin, champs additifs) ; le shard interpole l'altitude le long du segment et fait rentrer le PNJ en refaisant son chemin à l'envers (`AmbientRoutine`) ; l'entité porte le drapeau répliqué `kEntityStateRealHeight` et le client la pose sur la surface marchable sous son altitude (`WalkableSurfaceProbe`) au lieu de la heightmap ; pas d'agenda de métier pour ces PNJ (ses trajets directs traverseraient les étages).

**Inchangé** : case N003_W003, services existants et leurs PNJ, routes du lore, région.

**Outils** : `sync_positions.py` admet la position manuelle d'une ville-tour (le pic et son lac la suivent).

**Contrôles** : `world_gen_tests` (`TestVilleTourMagistryaV1142` : silhouette, volées continues et paliers, rocher sous
les cages, cages dans l'enveloppe, lac et île, socle, sommet, quatre matériaux, toits, tourelles, portes, aucune pièce
dans le vide d'une cage, ponton, geôles, palais posé à plat, routes arrêtées sur la rive, graphe 3D connexe du socle
au palais, habitants à altitude réelle, collision) ; `ambient_routine_tests`, `spawner_routine_format_tests`
(aller-retour du format), `walkable_surface_probe_tests` ; `validate_decor.py` ; contrôles du lore.

### 16.70 Feyhin Lokcthat d'après le Tome 2 (v1.0.144)

**Demande du propriétaire** (26/11/2026, prompt « Atelier LCDLLN », niveau 2) : améliorer les décors de Feyhin Lokcthat
d'après le Tome 2 — p.7 (la ville au loin sur la montagne, la rivière, le pont, beaucoup de maisons sur la montagne et
en bas), p.8, p.10 bas et p.12 haut (intérieur de la ville), p.10 haut (l'arène), p.12 bas (la prison). Pages du PDF =
pages imprimées. Arbitrages : **Q1 a** (éperon en gradins, revers en falaise sur la rivière), **Q2 a** (ville posée au
bord de la rivière, le relief suit), **Q3 a** (long pont de pierre à arches), **Q4 a** (arène dans la ville basse, près
du pont), **Q5 b** (geôles en vrai sous-sol ; méthode « creuser et couvrir » retenue ensuite : le serveur ne contrôle pas
la hauteur du sol, le masque de trous n'est pas branché sur les cellules), **Q6 a** (cathédrale au sommet, service
temple), **Q7 a** (Porte 2 au pied de la falaise, à l'opposé de la ville haute), **Q8 a** (bannières unies, sans
blason), **Q9 b** (chaînes et anneaux, pas de croix de contention), **Q10 a** (gargouilles génériques), **Q11 a**
(partir de main, conflits des branches ouvertes signalés).

| Élément | Avant | Après |
|---|---|---|
| Relief | ville sur un replat à 105 m, dans une cuvette (le relief monte à 150-350 m autour) | relief `acropole_feyhin` : **3 gradins de 30 m** (talus de 36 m praticables), sommet à **+90 m** au-dessus de la ville basse, plateforme de 40 m, revers en falaise au nord (`back_factor` 3) |
| Position | site choisi par le générateur, à 1,2 km de la rivière | ville posée à la main (−495, −320) dans la boucle de la Rivière des deux lacs : la rivière entoure l'éperon et passe au pied du revers |
| Ville | 137 bâtiments sur un disque de 100 m | ville haute de **150 m de rayon** sur la butte (`city_radius_m`), rues en arc sur les replats, faubourgs ; **ville basse** au pied du revers (`back_town` : trois rues en arc entre la falaise et l'eau) ; environ 565 bâtiments ; escalier de rue de la grand-place au sommet (`stair_style` = `rue`, volées `Stairs_Street_1`) ; place à colonnade (arcs `Arch_Stone_1`, n° 93) et fontaine |
| Rivière et pont | rivière de 24 m en gorge, aucun pont près de la ville | lit élargi à **60 m sur 140 m** sous le pont d'arrivée (`widenings`), **plaine basse** autour (terrain de la cellule et profil des routes, pas le relief macro) ; **long pont** de 60 m : six travées, arches à l'échelle de la travée, piles à avant-becs `Bridge_Stone_Pier_1` |
| Arène | enseigne « arène » sur une maison | POI `poi_arene_feyhin_lokcthat` (genre `arene`, fiche `lieu_arene_feyhin_lokcthat`, type `arena_poi`) dans la ville basse, entrée face à la route du pont : piste de terre battue de 44 m, palissade de planches, 11 poteaux à braseros, 23 modules de gradins `Arena_Stands_1` (neuf rangs, mur à arcades de 12,5 m), entrée `Arena_Gate_1` (piliers de gros blocs), enseigne et braseros devant l'entrée |
| Geôles | — | fosse creusée à **4,6 m** sous la piste, sous les gradins du côté le plus éloigné de l'eau : galerie de trois travées voûtées `Dungeon_Vault_1` (n° 97, désormais posé par le générateur), cachot du fond, portes à barreaux, torches, chaînes ; descente à ciel ouvert (rampe à 0,5, murs de soutènement) ; dalles marchables au niveau du sol sur le reste de la fosse ; fondations `Arena_Foundation_1` ; zone d'ambiance sombre |
| Sommet | — | POI `poi_cathedrale_feyhin_lokcthat` (genre `cathedrale`, type `cathedral_poi`) : nef `Church_Nave_1` (30 × 14 m), clocher-porche à flèche `Spire_Church_1` (52 m), 4 gargouilles `Gargoyle_1`, parvis, enseigne du temple |
| Porte 2 des enfers | centre de la case | cercle de pierres au pied de la falaise, côté de la rivière (−600, −560), emprise réservée (aucune maison) |

**Assets** (atelier décors, n° 242 à 248, `decor_specs.json`, procéduraux, 3 LOD, ORM) : `Arena_Stands_1`,
`Arena_Foundation_1`, `Arena_Gate_1`, `Arena_Post_Brazier_1`, `Bridge_Stone_Pier_1`, `Church_Nave_1`, `Spire_Church_1`,
`Gargoyle_1` ; collisions dans `building_pieces.json` (rangs de gradins marchables, passage de l'entrée libre, pile,
murs de la nef et du clocher, murs latéraux des voûtes de cachot). Juriste PI : éléments **génériques** (arène,
cathédrale, pont, gargouille) ; blasons des bannières de la p.8 non reproduits ; pas de croix de contention.

**Quêtes** : l'étape « recevoir 500 couronnes » de `quest_t2_arene_feyhin` et l'étape « calmer Goum » de
`quest_t2_liberation_goum` sont rattachées à `lieu_arene_feyhin_lokcthat`.

**Inchangé** : case, services, PNJ de service (non instanciés en jeu), routes du lore, Hameau de Marn (ancienne zone de
test « feyhin »), les autres villes (Lhynn garde son escalier monumental et ses règles).

**Contrôles** : `world_gen_tests` (`TestFeyhinLokcthatV1144` ; `TestAcropoleLhynnV1140` et le test des positions
manuelles mis à jour) ; `world_places_tests` (libellés « Arène », « Cathédrale ») ; `validate_decor.py` ; contrôles du
lore.

### 16.71 Lhynn et l'Oracle d'après les planches, rendu lointain (v1.0.145)

**Demande du propriétaire** (27/11/2026, atelier « Correction », cinq captures en jeu, tomes 1 à 3 joints ; visuels
attendus par Mediatoon) : (1) des plantes sans couleur ; (2) la salle du trône de l'Empereur n'a pas la bonne longueur,
la porte ne ressemble pas du tout à cela, le trône est en hauteur (`[BD-T1]` p.22 du PDF = planche 20, cases 1 et 2 ;
`[BD-T3]` p.24 case 7) ; (3) la distance de vue ne permet pas de voir Lhynn en entier (`[BD-T3]` p.26 case 1) et la
ville n'est pas assez grande ; (4) le camp de l'Oracle ne ressemble pas à cela (forme du caillou central, menhirs posés
sur le rocher ; `[BD-T2]` p.44 case 1) ; (5) des taches blanches. Arbitrages : **Q1 b** (une seule PR), **Q2 b**
(silhouettes lointaines du bâti), **Q3 a** (taille de Lhynn jugée après le correctif d'affichage), **Q4 b** (plateforme
élargie), **Q5 b** (porte plus fidèle, soumise à Mediatoon), **Q6 b** (forme BD stricte, abords compris), **Q7 a**
(plantes low-poly retirées).

**Lecture des planches.** T1 pl.20 : porte de bois monumentale à deux vantaux couverts de caissons sculptés à
médaillons dorés (case 1) ; longue nef bordée de grandes figures encapuchonnées, rosace au fond, trône au sommet d'une
pyramide à degrés couverte du tapis rouge (cases 2, 6, 8). T3 p.24 case 7 : façade du palais — très haute baie
centrale rectangulaire et sombre, deux portails gothiques à vantaux rouges, statues colossales, soubassement à chevrons,
bannières rouges, tapis rouge. T3 p.26 case 1 : la ville dense couvre toute la butte jusqu'à la mer. T2 p.44 case 1 :
bloc bleu arrondi et irrégulier, plus long que haut, au centre d'une plaine ocre craquelée ; tentes pyramidales à
fanion au pied ; menhirs bleus isolés dans la plaine, à des distances variées ; chemin droit vers le rocher.

| Élément | Avant | Après |
|---|---|---|
| Salle du trône (Lhynn) | intérieur du corps carré de 39 m, à ciel ouvert, trône posé au sol | **nef couverte de 72 × 26 m** (murs de 9 étages ≈ 28 m, hautes baies, toiture d'ardoise à voûte brisée `Palace_Hall_Roof_1`), porte **`Door_Throne_Imperial_1`** (8 × 16 m, vantaux sculptés en caissons à médaillons dorés, ouverts vers l'intérieur), deux rangées de **`Statue_Hall_Hooded_1`** (12 m, sujet neutre), rosace ×2,6 au-dessus du trône, **`Throne_Dais_Imperial_1`** (pyramide de 14 degrés de 0,28 m, 3,92 m, tapis rouge à bordure dorée), trône à +3,92 m, braseros et lumières |
| Plateforme du palais | rayon 56 m, pied de l'escalier à 92 m | **rayon 70 m** (relief `acropole_lhynn` du master), pied de l'escalier à 104 m (grand-place au centre de la ville) ; pied de la butte à 358 m |
| Façade du palais | porte centrale ogivale de 8 × 15,5 m | **haute baie rectangulaire de 6,8 × 19 m** (8,8 × 24,7 m à l'échelle 1,3), ébrasement à deux ressauts, linteau droit ; portails latéraux à **vantaux rouges** (`Wood_Red`) ; rosace remontée |
| Lhynn vue de loin | bâti coupé à `cull_large_m` × facteur (≈ 150 m en Moyenne), brouillard total à 280 m | **silhouettes lointaines du bâti** (client) : un bloc et un toit par maison, un bloc, un toit ou une flèche par pièce de rempart ou de tour, les monuments à billboard prolongés ; dessinées au-delà du culling du bâti jusqu'au plan lointain ; plans lointains 500 / 900 / 1 400 / 2 200 m ; brouillard total jusqu'à `world.fog.horizon_m` (1 100 m × facteur) |
| Rocher de l'Oracle | octogone à parois planes (62 m) et couronne à facettes (90 m), 8 escaliers et 8 portes, dalles de cristal sur la couronne et au pied | **bloc arrondi** (≈ 300 m, grand axe SE-NO, 100 à 114 m, plus haut côté SE, flancs raides), **2 escaliers et 2 portes** (SO : grande porte ; E : salle des Échos), **rien sur le rocher** ; cristal d'un bleu plus franc, sans quadrillage |
| Abords de l'Oracle | 5 tentes pyramidales de 6-7 m, 22 menhirs sur un cercle de 440-540 m | les deux tentes pyramidales qui encadrent la grande porte font **≈ 17-21 m** avec un fanion ; **menhirs épars** (430-860 m) ; **plaine craquelée** (plaques de sol fendu) |
| Plantes | `Plant_7_Big`, `Flower_4_Single`, `Petal_1-5` sans couleur (blanc) ; fleurs jaunes, trèfles et plantes low-poly posés | couleurs rendues ; **plantes low-poly retirées du générateur** (Q7 a) au profit des plantes peintes ; contrôle `validate_decor.py` de tout matériau sans couleur |
| Taches blanches | couche de nuages en altitude absolue (base 320 m) traversant plateaux et collines | base tenue à `render.clouds.min_ground_clearance_m` (250 m) au-dessus du sol sous la caméra (lissé) ; densité fondue à moins de 120 m de la caméra |

**Juriste PI** : façade et porte de la salle du trône rendues plus fidèlement **à la demande du propriétaire** (Q5 b),
pour présentation à Mediatoon ; aucune planche ni image de la BD dans le dépôt (géométrie et textures procédurales) ;
statues à sujet neutre, bannières unies, aucune héraldique. Rocher de l'Oracle : forme générique (bloc rocheux).

**Quêtes et raid** : inchangés — la grande porte du SO (quête « L'Appel de l'Oracle ») et la porte de l'E (salle des
Échos, quête et raid) sont celles qui restent ; `passages.json` est régénéré à l'identique pour ces deux portes.

**Lore** : v1.0.144 → v1.0.145 ; fiches `lieu_palais_imperial_lhynn` (features,
dimensions, 2 notes), `ville_oracle_camp` (features, note), `lieu_oracle` (note), `regle_atelier_decors` (note) ; 4
entrées au registre des décisions ; décors `decor_250` à `decor_253` (`decor_219`, dalles de cristal, n'est plus posé
par le générateur).

**Contrôles** : `world_gen_tests` (`TestAcropoleLhynnV1140` : plateforme de 70 m, nef, porte, estrade, statues,
toiture, trône en hauteur ; `TestOracleV1136` : 2 escaliers et 4 portes, menhirs épars, rocher nu et bloc arrondi
allongé), `far_proxy_rules_tests` (nouveau), `view_distance_preset_tests`, `building_collision_catalog_tests` ;
`validate_decor.py` ; `build_far_proxies.py --check` ; contrôles du lore.

### 16.72 Arbres, Oracle et cartes instanciées (v1.0.146)

**Demande du propriétaire** (02/12/2026, atelier « Correction », six captures en jeu, `[BD-T2]` p.44-46 et `[BD-T3]`
p.6-7 joints) : (1) la forme d'un arbre change selon la distance du personnage (hêtre `Tree_Beech_1`, captures 1 à 3) ;
(2) l'extérieur et l'intérieur de l'Oracle sont à améliorer ; (3) pouvoir envoyer les joueurs d'une quête ou d'un raid
vers une autre carte, une par groupe. Arbitrages : **Q1** forme « plus ou moins identique » d'un niveau de détail à
l'autre (planche avant / après validée), **Q4** une vingtaine de menhirs d'environ 40 m mêlés aux tentes, **Q5 b**
forme extérieure inchangée, la salle descend par les escaliers, **Q7 b** une seule PR ; cartes instanciées : **I1 a**
(clé = groupe), **I2 b** (démarrage au premier joueur, fin 15 s après succès ou échec ; échec par contre-quête, minuterie
ou action interdite du boss ; vide 10 min puis détruite, retour de zéro), **I3 a** (reconnexion dans l'exemplaire s'il
vit), **I4 a** (capacité par carte), **I5 a** (aucun verrou), **I6 b** (shard dédié aux exemplaires), option **a**
(carte « Intérieurs » au lore et master écrit à la main).

| Élément | Avant | Après |
|---|---|---|
| Arbres | niveaux de détail tirés au hasard indépendamment : la couronne change de forme en s'approchant | niveaux réduits et billboard **reprennent la structure du niveau le plus fin** (moins de cartes de feuillage, plus grandes, recentrées dans la boîte du LOD0) ; billboard face + profil ; contrôle CI `check_lod_silhouettes.py` (recouvrement des silhouettes sur 8 angles et boîte englobante) |
| Rocher de l'Oracle | 2 escaliers et 2 portes | forme extérieure **inchangée** ; **8 escaliers et 8 portes**, seules SO (grande porte) et E (salle des Échos) s'ouvrent |
| Abords | menhirs épars de 6-9 m (430-860 m) ; pans de toile et marches en lévitation | **21 menhirs géants** (`Oracle_Menhir_Giant_1/2`, 34 à 42 m) entre 235 et 405 m, mêlés aux tentes ; pans de toile et marches posés au sol |
| Salle de l'Oracle | salle de 70 m au niveau des portes, « puits » central | couloir de cristal de 14 m depuis la grande porte, palier, **grand escalier** de 8 rangées descendant de 12 m, **salle de 200 m** sous une voûte de cristal (32 panneaux), **bassin de 100 m** (6 m de profondeur), dais et colonne de lumière ; prêtresse au bord du bassin ; reste dans le monde ouvert |
| Salle des Échos | creusée dans le rocher, sous la porte E, partagée par tous | **carte instanciée** : la porte E (quêtes « L'Appel de l'Oracle » et « L'Épreuve des Échos », seul ou en groupe depuis v1.0.147) envoie le groupe dans **son exemplaire** de la salle, sur la carte « Intérieurs » (`world/interieurs/world_master.json`, cellule N000_E000, salle creusée dans une masse de roche à 300 m) ; 10 joueurs au plus ; succès : Gardien des Échos (170) vaincu ; échec : 30 min ; retour devant la porte E 15 s après l'issue |

**Cartes instanciées (règle `regle_cartes_instanciees`).** Un modèle (`world/instances/instance_templates.json`, shard
seul) porte la capacité, l'événement de succès (`kill:<archétype>`) et les conditions d'échec (`timer`,
`rival_success`, `boss_event`) ; son arrivée est générée (`world/<carte>/instance_entries.json`). Un passage
`to_instance` de `passages.json` fait entrer le groupe ; le passage `instance_exit` de la carte du modèle le fait
sortir. Le shard joue chaque exemplaire dans une zone serveur à part (grille d'intérêt propre : deux groupes ne se
voient jamais), recopie les spawners du modèle sans réapparition, et sauvegarde toujours le personnage devant la porte.
La carte « Intérieurs » n'a ni départ, ni portail, ni lieu procédural, ni végétation, ni faune, ni ruisseau.
**Shard d'instances (I6 b).** Un shard annoncé avec le rôle « instances » (service compose `shard-instances`,
identifiant 1001, jamais listé aux joueurs) joue les exemplaires : la porte demande le transfert au master, qui
prévient le client (il refait son entrée en jeu sur ce shard) puis le renvoie devant la porte à la fin ; un joueur
déconnecté dans un exemplaire y revient à sa reconnexion tant qu'il vit. Sans shard d'instances, le shard du monde
joue l'exemplaire lui-même. Protocole 22 (lock-step master, shards, client).

**Juriste PI** : formes génériques (bloc de cristal, menhirs, salle circulaire) ; aucune planche ni image de la BD dans
le dépôt ; textures procédurales.

**Lore** : v1.0.145 → v1.0.146 ; fiches `ville_oracle_camp` (features, note), `lieu_oracle` (note),
`raid_salle_des_echos` (description, note), `regle_atelier_decors` (note) ; nouvelles fiches `lieu_salle_des_echos`
(carte `interieurs`) et `regle_cartes_instanciees` ; 5 entrées au registre des décisions.

**Contrôles** : `world_gen_tests` (`TestOracleV1136` : 8 escaliers, 8 portes dont 2 ouvertes, menhirs géants posés au
sol, salle de 200 m, bassin, couloir, grand escalier, 3 passages ; `TestInterieursV1146` : salle des Échos générée,
Gardien et 4 échos, aucun habitant, arrivée et sortie), `instance_directory_tests`, `door_passages_tests`,
`world_cells_tests` ; `check_lod_silhouettes.py` ; contrôles du lore.

### 16.73 Accès sans condition de nombre (v1.0.147)

**Règle du propriétaire** (05/12/2026, test en jeu seul à la porte de l'est) : l'accès à une quête ou à un passage
dépend (1) d'avoir la quête, (2) d'en remplir les conditions d'accès (quêtes préalables, objets possédés), mais
**en aucun cas du nombre de joueurs**. La porte E de l'Oracle s'ouvre donc à un joueur seul qui a « L'Appel de
l'Oracle » et « L'Épreuve des Échos » ; il entre dans l'exemplaire de son groupe (le sien s'il est seul).

**Mise en œuvre** : `DoorPassages::ConditionsMet` ne regarde plus que les quêtes (le champ `min_group` de
`passages.json` reste lu pour compatibilité mais n'est jamais bloquant) ; le générateur pose `min_group: 0` sur
la porte E ; texte de la quête et dialogue de la prêtresse mis à jour.

**Lore** : v1.0.146 → v1.0.147 ; note `lieu_oracle` ; 1 entrée au registre des décisions.

### 16.74 Magistrya : lac, ponton, commerces dans les étages et plongeoir (v1.0.148)

**Demande du propriétaire** (06/12/2026, capture en jeu depuis le ponton) : le lac autour de la tour est beaucoup
trop grand ; les rambardes du ponton ne bloquent pas les joueurs, on tombe facilement à l'eau ; des commerces ont
été posés autour de Magistrya sur l'île alors que tous les commerces doivent être dans Magistrya, à différents
étages ; créer un exploit pour les joueurs qui osent sauter de tout en haut et arrivent dans l'eau.

**Arbitrages** :

| Q | Décision |
|---|---|
| Q1 b | Lac ramené de 650 à **320 m** de rayon : ponton d'environ 170 m (500 m auparavant). |
| Q2 | **Auberge au milieu de la tour** (vers 300 m) ; la décision prime sur la BD (« au pied », T2). |
| Q3 a | **Écurie sur la rive**, à la tête du ponton (les chevaux ne montent pas dans l'aiguille). |
| Q4 a | Garde-corps du ponton **solides** (on ne tombe plus en marchant) mais **franchissables en sautant**. |
| Q5 a | **Plongeoir** de pierre en saillie au sommet, derrière le laboratoire, côté lac. |
| Q6 a | Exploit **caché** jusqu'au déblocage. |
| Q7 b | Nom de l'exploit : **« Six Cents Mètres de Foi »** (`exploit_six_cents_metres_de_foi`) ; renommé **« Quatre Cents Mètres de Foi »** le 21/12/2026 (tour de 400 m, 16.87). |
| Q8 b | **Dégâts de chute** seulement quand le joueur touche la terre : l'eau amortit toutes les chutes. |
| Q9 a | Trois bandes de commerces : bas (marché, herboriste), milieu (armes, armures, forge, infirmerie, auberge), haut sous le palais (banque, guilde, temple, école de magie). |

**Mise en œuvre** :

- **Lac** : `lake_radius_m` 650 → 320 du relief `pic_magistrya` (master) ; le ponton suit la rive.
- **Garde-corps** : `Prop_WoodenFence_Single` posés en pièce solide (boîte de 0,82 m du catalogue
  `building_pieces.json`) tous les 2 m des deux côtés. Un joueur qui marche bute (marche franchissable 0,3 m) ;
  un saut (0,6 m) plus la montée de marche admise en l'air (0,3 m) passe par-dessus (test
  `character_controller_stepup_tests`).
- **Commerces** : plus d'auberge ni d'étal au socle. Chaque service du lore (hors prison, cimetière, écurie) a
  une **échoppe** sur un palier côté lac dont le flanc porte une porte de logis : enseigne à pictogramme,
  marchandise devant la porte (râtelier d'armes, présentoir d'armure, enclume, étagère de fioles…), torche et
  lumière visibles du ponton, marchand en poste à l'altitude réelle du palier. Une cage par échoppe autant que
  possible : on explore la tour en montant. L'aubergiste et le point de réapparition de l'auberge sont sur le
  palier du milieu de la tour. Prison (geôles du socle) et cimetière (rive) inchangés.
- **Plongeoir** : ouverture du parapet du palais et dalles de pierre en saillie de 8 m à l'opposé du portail,
  deux braseros à sa racine. Un saut en courant (13 m/s) passe devant les façades de l'aiguille et finit dans
  le lac ; en marchant, on s'écrase sur les toits.
- **Exploit** : `world/royaumes/jump_challenges.json` (généré, réservé au serveur) donne au shard le bout du
  plongeoir, le sommet, le lac et le socle. Le shard (`src/shardd/world/FallTracker.h`) suit les chutes par
  l'état d'animation rapporté par le client (saut, chute, nage) : une chute partie du plongeoir et finie à la
  nage dans le lac débloque l'exploit (migration `0125`, caché jusqu'au déblocage).
- **Dégâts de chute** : sur la terre, au-delà de 10 m, 6 % de la vie maximale par mètre (mortel vers 27 m) ;
  aucun dans l'eau ; MJ invincible, en vol ou à bord d'un bateau : aucun. Vitesse limite de chute du client
  fixée à 55 m/s (sous la chute bornée du shard, 60 m/s).

**Limite connue** : le shard ne connaît pas l'eau ; un client modifié peut annoncer « nage » pour éviter des
dégâts de chute (même limite que la remontée à la nage).

**Lore** : v1.0.147 → v1.0.148 ; notes `sauken_glude_of_magistrya`, exploit `exploit_six_cents_metres_de_foi`,
règle `game_design.special_movement.chutes` ; 5 entrées au registre des décisions.

### 16.75 Portails et carte de la Lune (v1.0.149)

**Atelier du propriétaire** (06/12/2026, décisions 1c à 14a). Les moyens de changer de lieu sont mis au clair dans
[`PORTAILS.md`](PORTAILS.md) (portails entre cartes, passages d'une même carte, portes d'instance, téléport MJ), et la
Tour Carrée mène désormais à la Lune.

| Question | Décision |
|---|---|
| Q1 Périmètre | c : portail **et** capitale complète sur la Lune |
| Q2 Nature | a : quatrième carte persistante « lune » (comme les Enfers) |
| Q3 Taille | b : 3 × 3 cases (région de départ de la Lune Noire) |
| Q4 Accès | c : la Lune Noire passe librement, les autres avec la quête « L'incursion de la Lune » |
| Q5 Emplacement | c : arche au cœur de la Tour Carrée (rez-de-chaussée) |
| Q6 Hauteur | a : 24 étages en jeu (≈ 75 m) ; le T6 en compte trente |
| Q7 Vortex | a : vortex vert pour l'arche Tour Carrée ↔ Lune seulement |
| Q8 Transition | b : fondu court à chaque changement de carte |
| Q9 Hébergement | a : shard du monde |
| Q10 Nom | a : pas de nom de ville, la base s'appelle « Palais de la Lune Noire », quartiers en français |
| Q11 Non-membres | b : la Lune leur est hostile, la quête mène à une incursion |
| Q12 Arche | a : tour de 10 m gardée, arche de ≈ 4 m, déclencheur de 2,5 m |
| Q13 Vortex | a : réalisation après la fusion du vortex (#1211) |
| Q14 Créatures | a : grand ver, ver des cratères, ver-mère |

**Carte de la Lune** (`game/data/world/lune/world_master.json`, généré par `lcdlln_world_gen --world lune`) : codes
propres (`C` champ de cratères, `D` mer de poussière, `H` hauts plateaux de bord), relief de cratères sur trois
échelles, cité au fond d'une cuvette au rebord de ≈ 45 m, ni eau ni végétation (rochers seulement), sol de régolithe
(gris ocre, poussière claire), ciel bleu nuit étoilé (jamais noir), soleil net, Terre bleue à la place de la lune.
Niveaux 1 à 10 pour la Lune Noire, 25 à 35 pour les autres factions.

**Lieux** (`tools/world_gen/lib/Lune.cpp`, pièces du kit) : Palais de la Lune Noire (capitale, services complets,
80-100 PNJ), Donjon du Trône (salle du trône et Haazheel Thorn, cœur des prières, grande bibliothèque et archives
interdites cachées, réfectoire), Terrasse des Vers (arche, anneau de piliers d'ocre, aire de pose des grands vers,
vivres venus de la Terre), Serres de la Voûte, Quartier des Légions, Obélisques de la Prière, Cercle des Veilleurs,
Mine de cristal de la Mer Grise, deux avant-postes, Nid de la Ver-mère ; secrets : Citernes de glace, Belvédère de la
Terre, Serre abandonnée ; petits lieux lunaires tous les ≈ 300 m. Signatures non reproduites (blason, trône).

**Jeu** : faction `lune_noire` née sur la Lune ; quêtes `lune_accueil`, `lune_vers`, `lune_mere` (Lune Noire) et
`lune_incursion` (Orveth à Dhuzvelt, les autres factions) ; créatures 180 (grand ver lunaire, ambiance), 181 (ver
des cratères), 182 (ver-mère), 260 à 262 (serviteur, garde lunaire hostile aux non-membres, marchand) ; portail
conditionnel côté shard (`PortalNetwork::UpdateWithConditions`) ; `kProtocolVersion` 22 → 23.

**Lore** : v1.0.148 → v1.0.149 ; règle `regle_portails_cartes`, région `region_lune`, 13 lieux de la Lune (3 secrets),
3 créatures, 4 quêtes, départ de `faction_black_moon` sur la carte « lune » ; notes `lieu_palais_lune_noire_lunaire`
et `lieu_black_moon_square_tower` ; 6 entrées au registre des décisions.

### 16.76 Quêtes, donjons, raids et opérations multifactions (v1.0.150)

**Document de conception du propriétaire** (« Système de quêtes, donjons, raids et opérations multifactielles ») et
**atelier du 07/12/2026**. Le document est inscrit au lore (`regle_quetes_donjons_operations`) ; le recensement et le
mode d'emploi sont dans [`QUETES_DONJONS.md`](QUETES_DONJONS.md). Données seules : rien ne change en jeu.

| Question | Décision |
|---|---|
| Q1 Donjon de l'Oracle | a : c'est la salle des Échos |
| Q2 Boîte à outils | a : la refonte attend la fusion des leviers, trappes et coffres |
| Q3 Minuterie | b : elle ne part qu'à l'entrée de l'arène |
| Q4 Livraison | a : une PR par lot (lore, salle des Échos, moteur de quêtes, opérations, difficultés) |
| Q5 Salle des Échos | un vrai donjon de plusieurs minutes, avec des salles et des couloirs |
| Q6 Raids à plusieurs équipes | a : cartes instanciées à grande capacité |
| Q7 Palais de Lhynn | a : raid du palais, scénario d'époque à écrire |
| Q8 Batailles antérieures à l'époque du jeu | a : rejouées comme échos montrés par l'Oracle, en carte instanciée |
| Q9 Contre-donjon dans la salle des Échos | a : non |
| Q10 Gardien des Échos | a : golem de cristal créé dans Blender |
| Q11 Ancien système de donjon | b : retiré par le chantier de la boîte à outils |
| Q12 Quêtes du lore sans équivalent jouable | a : hors de cette demande |
| Q13 Compagnons et mythique+ | a : reportés |

**Règle** : le besoin d'un donjon dépend du lieu et du scénario d'une quête, jamais de sa catégorie ; un donjon
accueille plusieurs quêtes, plusieurs factions et plusieurs opérations ; une opération réunit les missions de plusieurs
factions, évaluées séparément ; objet disputé unique ; durée maximale ; refaire une quête seulement sur invitation
d'un groupe.

**Champs nouveaux** (`quests`, `raids`) : `environnement` (`monde_ouvert`, `lieu_existant`, `donjon`, `raid`, vide = non
précisé) et `lieu_hote_id` (lieu ou ville). Renseignés : 49 quêtes (19 en donjon, 12 dans un lieu existant, 18 en monde
ouvert par contre-quête) et 31 raids (8 en donjon, 13 en raid, 10 en monde ouvert). Les autres restent vides : monde
ouvert par défaut, ou contenu hors de l'époque du jeu. Éditables dans les formulaires Quêtes et Raids ; `lieu_hote_id`
contrôlé par `check_references.py`.

**Recensement** : 17 lieux hôtes de donjon ou de raid (11 portent un raid du lore, 6 sont de petits lieux clos de
quête) ; un seul contre-donjon (Tertre des Rois Noyés, quêtes `quest_ile_gd_ames_des_noyes` et
`quest_ile_gd_repos_des_noyes`) ; les 10 autres paires de contre-quêtes se jouent en monde ouvert ou dans un lieu
existant.

**Correction** : le texte de « L'Épreuve des Échos » et du raid ne demande plus trois joueurs (règle v1.0.147) ; trois
à cinq compagnons restent conseillés.

**Lore** : v1.0.149 → v1.0.150 ; règle `regle_quetes_donjons_operations` ; notes sur `raid_salle_des_echos`,
`quest_oracle_echos`, 4 raids à plusieurs équipes, 3 raids du palais de Lhynn, 6 batailles passées,
`raid_ile_hishtarland` ; 7 entrées au registre des décisions.

### 16.77 La salle des Échos devient un donjon (v1.0.151)

**Lot 2 de l'atelier du 07/12/2026** (§16.76). Détail : [`SALLE_DES_ECHOS.md`](SALLE_DES_ECHOS.md).

| Réponse du propriétaire | Décision |
|---|---|
| Objets à deux états | faits dans ce lot (révise Q2 a) |
| Modèle du Gardien | provisoire ; le golem de cristal viendra dans une PR à part (révise Q10 a pour ce lot) |
| Capacité | 5 joueurs (au lieu de 10) |

**Le donjon** : il descend de 48 m sur 650 m, du Seuil à l'arène. Seuil (arrivée, balcon sur le Puits) ; salle du
Chœur fêlé (trois Voix liées) ; Palier (répit) ; Puits des Questions (rampe en hélice) ; Archives (Archiviste des
Échos, énigme de quatre leviers à abaisser dans l'ordre des lueurs) ; Antichambre (répit, raccourci vers le Seuil) ;
arène (Gardien des Échos). Trois secrets : alcôve de la galerie, fond du Puits, niche des Archives.

**Le Gardien** : trois temps. À 60 % de sa vie, quatre échos de cristal le protègent ; à 25 %, il entonne un chant
de 25 secondes que seule la mort de trois échos résonants interrompt. La minuterie de dix minutes ne part qu'à
l'entrée dans l'arène (Q3 b).

**Créatures nouvelles** (archétypes 172 à 177) : Écho errant, Écho résonant, Archiviste des Échos, Porteur de
mémoire, Voix du Chœur fêlé, Sentinelle de cristal. Aucune n'est tirée des albums : ce sont des échos gardés par
l'Oracle, dans l'esprit de la salle décidée en v1.0.141.

**Systèmes livrés avec le donjon** : objets à deux états (levier, herse, trappe, coffre, zone ;
[`BOITE_A_OUTILS.md`](BOITE_A_OUTILS.md) §8) et moteur de rencontre (boss à phases, groupe lié).

**Lore** : v1.0.150 → v1.0.151 ; description et note de `raid_salle_des_echos`, traits et note de
`lieu_salle_des_echos`, étape et note de `quest_oracle_echos` ; 3 entrées au registre des décisions ; fiches de décor
resynchronisées (`sync_decors.py` reconnaît les objets posés par la boîte à outils).

### 16.78 Moteur de quêtes et Champ des épreuves (v1.0.152)

**Lot 3 de l'atelier du 07/12/2026** (§16.76). Détail : [`QUETES.md`](QUETES.md).

| Question du 08/12/2026 | Réponse du propriétaire |
|---|---|
| Récompense de celui qui aide sur une quête déjà finie | 25 % de l'expérience, une fois par jour et par quête |
| Quête échouée | échec définitif |
| Conditions non remplies | quête grisée chez le PNJ, avec la raison |
| Quêtes d'essai | chaîne nouvelle au camp de l'Oracle, gardée comme contenu |
| Escorte et infiltration | lot 3 bis, juste après ce lot |

Exception validée le même jour : une quête périodique échouée revient à sa remise à zéro, sans quoi un seul échec
la supprimerait pour toujours.

**Le jeu sait désormais** : type de quête ; conditions de faction, de classe et de niveau ; échec par délai, par la
mort ou par une défense perdue ; abandon ; historique de participation ; objectifs interagir, explorer, remettre,
fabriquer, enquêter, sauver, survivre, défendre, et course (explorer dans un délai).

**Le Champ des épreuves** : sur la plaine du camp de l'Oracle, au-delà des tentes, le Maître des épreuves éprouve
ceux qui attendent l'appel. Neuf quêtes : Le tour du champ, Ce que la plaine raconte, La réserve du veilleur, Le mot
du veilleur, Le fanion avant la cendre, Quarante battements, Tenir l'autel, Le serment de l'ombre, Le serment de la
lumière. Le camp reste un lieu neutre : la fosse aux scorpions et l'autel de pierre, où l'on se bat, sont sur un
pré hors du camp. Le Maître des épreuves et ses quêtes ne viennent pas des albums : contenu de jeu, noté [GD].

**Lore** : v1.0.151 → v1.0.152 ; 9 fiches de quête `quest_epreuve_*` ; notes de `lieu_oracle` et de
`regle_quetes_donjons_operations` ; 11 entrées au registre des décisions ; fiches de décor resynchronisées. Éditeur :
champ contre-quête rétabli dans le formulaire de quête. `tools/lore/sync_quests.py` recopie le type des quêtes du
lore vers les quêtes jouables.

**Point laissé au propriétaire** : `lune_accueil`, `lune_vers` et `lune_mere` sont réservées à la Lune Noire dans
leur fiche mais ouvertes à tous en jeu ; la restriction n'a pas été appliquée.

### 16.79 Portes et portails de l'Oracle (v1.0.153)

**Retours du propriétaire du 09/12/2026**, sur trois captures en jeu.

| Capture | Retour | Décision |
|---|---|---|
| Entrée de la salle de l'Oracle (porte SO) | « pourquoi il y a le portail ? il faut juste la porte, mais la mettre ouverte, car ce n'est pas une quête ni un raid » | porte ouverte à tous, franchie à pied ; plus de portail ni de téléportation |
| Même capture | « le cercle au sol doit être retiré » | le cercle n'avait aucun rôle de jeu : retiré de tous les portails |
| Entrée de la salle des Échos (porte E) | « c'est bien, juste le positionnement : il devrait être sur la porte » | portail posé dans le plan de la porte |
| Dans la salle des Échos | « pourquoi il y a 2 portails ? » | le second est le raccourci vers l'Antichambre : il n'apparaît plus qu'une fois son levier abaissé |
| Même capture | « masquer les informations de quête de l'affichage principal, les afficher de manière différente » | décompte du donjon dans la colonne de droite, sous le suivi de quêtes, repliable |

Cette décision remplace « porte SO ouverte seulement via une quête » (25/11/2026, §16.67) : la salle de l'Oracle
fait partie de la carte du monde et se visite librement. « L'Appel de l'Oracle » reste une quête (le veilleur
envoie l'appelé à la prêtresse) et reste exigée, avec « L'Épreuve des Échos », par la porte de l'est.

**En jeu** : modèle `Oracle_Gate_Grand_Open` (décor n° 221, variante ouverte : même encadrement que la porte fermée, vantaux peints
rabattus vers l'intérieur) ; la paroi du fond ne ferme plus que le dessus du linteau, deux piédroits ferment les
côtés du passage jusqu'au couloir de cristal ; la porte intérieure du couloir est retirée. Le suivi de quêtes
affiche le texte des étapes (il montrait l'identifiant de la cible). Règles d'affichage des portails :
[`PORTAILS.md`](PORTAILS.md) §2.

**Lore** : v1.0.152 → v1.0.153 ; notes de `lieu_oracle`, de `ville_oracle_camp` et de `quest_oracle_appel` ;
3 entrées au registre des décisions.

### 16.80 Escorte et infiltration (v1.0.154)

**Lot 3 bis** de l'atelier « quêtes, donjons, raids » ; réponses du propriétaire du 09/12/2026.

| Sujet | Décision |
|---|---|
| Personnage escorté | il peut mourir, sa mort fait échouer l'escorte ; il suit seul un trajet fixe et s'arrête si aucun joueur n'est à moins de 25 m |
| Échec | une escorte ou une infiltration ratée se retente après dix minutes ; les autres échecs restent définitifs (§16.78) |
| Vue des gardes | cône de 120° devant le garde ; à mi-portée seulement si le joueur est accroupi |
| Être vu | jauge d'alerte : pleine au bout de trois secondes, le garde attaque et le joueur peut se défendre |
| Alerte | « tant qu'il n'y a pas une alerte générale, ce n'est pas perdu » : l'échec ne vient que si ce garde est encore debout huit secondes plus tard, ou si un second garde repère quelqu'un |
| Chariot | voulu par le propriétaire ; le moteur le prévoit, son affichage est reporté à un lot dédié |

**Épreuves** ajoutées au Champ des épreuves du camp de l'Oracle, au-delà du pré : « Le pas du pèlerin » (escorte,
trois pillards en embuscade) et « L'ombre de l'enclos » (infiltration, quatre gardes). Pèlerin, pillards et gardes
n'apparaissent que le temps de l'épreuve : le camp reste un lieu neutre.

**En jeu** : [`QUETES.md`](QUETES.md) §13.

**Lore** : v1.0.153 → v1.0.154 ; fiches `quest_epreuve_escorte` et `quest_epreuve_ombre` ; notes de `lieu_oracle` et de
`regle_quetes_donjons_operations` ; 4 entrées au registre des décisions.

### 16.81 Opérations multifactions, difficultés de donjon, chariot (v1.0.155)

**Lots 4 et 5** de l'atelier « quêtes, donjons, raids », chariot du lot 3 bis, quêtes de la Lune.

Demande du propriétaire du 10/12/2026 : « termine tout en une seule livraison », en autonomie. **Les arbitrages de
cette section sont ceux de l'atelier, pris sur cette délégation** ; ils restent à confirmer en jeu. Seule la ligne
« chariot » applique une décision déjà donnée (Q8 b du 09/12/2026).

| Sujet | Arbitrage |
|---|---|
| Mission d'opération | une mission est une quête réservée à des factions ; accepter la quête, c'est accepter la mission ; ne pas la prendre n'est pas un échec |
| Buts | livrer l'objet dans sa zone ; le garder en main un temps cumulé ; empêcher toute livraison jusqu'à la fin |
| Objet disputé | unique, suivi par le serveur ; il échappe à qui le porte trop longtemps et ne se reprend qu'après un délai : cette règle tient lieu d'affrontement entre joueurs |
| Durée | maximale, puis un repos avant la tenue suivante |
| Exemplaire partagé | un même exemplaire de donjon peut accueillir des groupes de factions différentes (moteur prêt, pas encore de carte) |
| Première opération | « Le reliquaire disputé », sur une lice au-delà du pré des épreuves du camp de l'Oracle : cairn de l'Aube (Lumière, Justice, Chevaliers-Dragons), cairn du Crépuscule (Lune Noire, Légion, Serpent, Dzorak), la Veille (Empire, Elfes, Nains : soixante secondes en main) |
| Difficultés | normale, héroïque, mythique, sans changer de lieu ; le premier joueur entré fixe celle de l'exemplaire de son groupe ; créatures plus fortes, minuteries plus courtes, butin et expérience accrus, un exploit par difficulté |
| Salle des Échos | premier donjon à trois difficultés : héroïque au niveau 22, mythique au niveau 25 |
| Chariot | décision Q8 b : le pèlerin mène son chariot bâché, sans attelage ni roues animées |
| Quêtes de la Lune | L'Accueil du Palais, Les Vers du Jardin et La Ver-mère réservées en jeu à la Lune Noire, comme leurs fiches le disaient |

Le reliquaire et le chariot n'apparaissent que le temps de l'opération ou de l'escorte : le camp de l'Oracle reste un
lieu neutre, et la lice est hors de son périmètre (plus de 700 m du rocher).

**En jeu** : [`OPERATIONS.md`](OPERATIONS.md) ; [`BOITE_A_OUTILS.md`](BOITE_A_OUTILS.md) §11 (objets mobiles) ;
[`QUETES.md`](QUETES.md) §13 et §14.

**Lore** : v1.0.154 → v1.0.155 ; fiches `quest_epreuve_reliquaire_aube`, `quest_epreuve_reliquaire_crepuscule`,
`quest_epreuve_reliquaire_veille`, `exploit_salle_echos_heroique`, `exploit_salle_echos_mythique` ; notes de
`quest_epreuve_escorte`, des trois quêtes de la Lune, de `raid_salle_des_echos` et de
`regle_quetes_donjons_operations` et de `lieu_oracle` ; 10 entrées au registre des décisions.

### 16.82 Cycle lunaire des huit portes de l'Oracle (v1.0.156)

**Demande du propriétaire du 12/12/2026**, sur captures en jeu : les huit grandes portes portaient toutes le même
croissant lumineux ; elles doivent représenter ensemble un cycle lunaire complet.

| Porte | Phase (index du médaillon) | Remarque |
|---|---|---|
| N | Nouvelle lune (0) | disque entièrement noir, sans halo lumineux (précision du propriétaire) |
| NE | Premier croissant (1) | |
| E | Premier quartier (2) | porte de la salle des Échos |
| SE | Gibbeuse croissante (3) | |
| S | Pleine lune (4) | |
| SO | Gibbeuse décroissante (5) | porte ouverte : la phase est sur les deux vantaux rabattus |
| O | Dernier quartier (6) | |
| NO | Dernier croissant (7) | |

La lune croît par l'est (côté de son lever) et décroît par l'ouest ; une phase croissante est éclairée à droite pour
celui qui regarde la porte. Les huit phases sont les huit phases astronomiques du cycle lunaire du moteur
(`src/shared/world/LunarCalendar.h`, 16 étapes).

**En jeu** : le croissant en relief, identique partout, est retiré, et le croissant peint du cœur de la rosace devient un
disque noir (texture `Door_Oracle`). Chaque phase est un modèle de porte complet, **fermé** (`Oracle_Door_Grand_Phase_<p>`)
et **ouvert** (`Oracle_Gate_Grand_Open_Phase_<p>`) : seize modèles (décor n° 221), réutilisables pour l'entrée de chaque
raid (demande du propriétaire). La phase est un médaillon de 2,72 m au cœur de la rosace (relief émissif `Crystal_Glow` sur
fond noir) ; sur une porte ouverte, il est sur la face peinte de chaque vantail rabattu. `tools/world_gen/lib/Oracle.cpp`
(`OracleMoonPhase`, `OracleDoorMesh`) pose la bonne variante sur chaque facette ; chaque variante a ses boîtes de collision
(`game/data/collision/building_pieces.json`). Les modèles neutres `Oracle_Door_Grand` et `Oracle_Gate_Grand_Open` restent
au catalogue.

**Suite décidée (chantier séparé)** : « conditions lunaires » — la porte de la phase du moment brille davantage, et
une quête, un passage ou un raid pourra exiger une phase (le shard calcule la phase avec `LunarCalendar`, déjà
partagé). Intention du propriétaire : un grand raid, caché ou fermé dans le découpage de la carte, dont les portes
s'activent au rythme de ce cycle et de l'Oracle (non réalisé ici).

**Lore** : v1.0.155 → v1.0.156 ; note de `ville_oracle_camp` ; fiche `decor_221` (meshes) ; 1 entrée au registre
des décisions.

### 16.83 Conditions lunaires (v1.0.157)

**Demande du propriétaire du 12/12/2026** (suite du §16.82, réalisée d'une traite) : la phase de la lune du jeu doit
compter, pour ouvrir des quêtes ou des raids à des moments précis.

| Élément | Règle |
|---|---|
| Phases | cycle des portes 0..7 (0 nouvelle lune, 1 premier croissant, 2 premier quartier, 3 gibbeuse croissante, 4 pleine lune, 5 gibbeuse décroissante, 6 dernier quartier, 7 dernier croissant), chacune couvrant deux des 16 phases du moteur (`LunarCalendar::ToCyclePhase`) |
| Durée | un cycle = 16 jours de jeu (16 h réelles au rythme par défaut) ; une phase = 2 jours de jeu |
| Porte de l'Oracle | la porte dont la phase est celle du moment s'éclaire d'une lumière de lune (devant le médaillon, portée 18 m), fondu d'une minute au changement de phase ; les autres gardent la lueur de leur médaillon |
| Quête | clé `lunarPhases` : acceptable à ces phases seulement, grisée sinon chez le PNJ (« pas a cette phase de la lune ») ; une quête acceptée n'est jamais retirée |
| Passage, entrée de raid | clé `lunar_phases` : porte close hors de ces phases (« La porte reste close : elle ne s'ouvre qu'à la pleine lune. ») ; le vortex qui la marque reste terne |
| Autorité | le shard calcule la phase comme le master (horloge monde, `game.worldclock.*`) ; `/sky moon` du MJ ne change que l'affichage local |

Aucun contenu existant n'est restreint par cette livraison : la mécanique est prête pour le grand raid à venir, caché
ou fermé dans le découpage de la carte, dont les portes s'activeront au rythme de ce cycle et de l'Oracle
(intention du propriétaire). Détail des clés : [`QUETES.md`](QUETES.md) §2 et [`PORTAILS.md`](PORTAILS.md) §2.

**Lore** : v1.0.156 → v1.0.157 ; note de `ville_oracle_camp` ; 1 entrée au registre des décisions.

### 16.84 Playtest du camp de l'Oracle : bannières sur mât, étoffes au vent (v1.0.158)

**Carnet de playtest du 12/12/2026** (ORA-01 à ORA-06, `docs/correctifs/FIX.25_playtest_camp_oracle.md`) et
**arbitrages du propriétaire** du même jour.

- **Bannières** : les bannières murales (potence et étoffe prévues contre une façade) étaient posées en plein air,
  sans support. Elles deviennent des **bannières sur mât** plantées au sol (décor n° 396, `Banner_Standing_1/2`).
- **Bannières de service** (choix du propriétaire, Q4 b) : le **pictogramme du service est peint sur l'étoffe**, sans
  texte ; le nom du service s'affiche au survol, comme pour les enseignes (décor n° 397, `Banner_Service_<service>`).
  Une bannière par service du camp : auberge, potions, armes, armures, temple ; **une par enclos d'écurie** (Q5 a).
- **Étoffes au vent** (demande du propriétaire : « trop fixes ») : les étoffes des décors flottent, plus fort sous la
  pluie et la tempête.
- **Menhirs géants** : texture à l'échelle sur tout le tour (elle était étirée), contour lissé.
- **Rocher de cristal** : facettes plus fines et lueur propre très discrète, pour qu'il se détache du sable la nuit.
- **Caméra** : rotation au clavier sur d'autres touches que les flèches (Q1 b) — Suppr et Page suivante par défaut,
  remappables ; vitesse réglable.

**Lore** : v1.0.157 → v1.0.158 ; note de `ville_oracle_camp` ; 1 entrée au registre des décisions.

### 16.85 Playtest du camp de l'Oracle : dais percé et petite fumée (v1.0.159)

**Carnet de playtest du 13/12/2026** (ORA-17, `docs/correctifs/FIX.26_dais_oracle.md`) et **demande du propriétaire**
du même jour, avec les planches du tome 1 : p.3 case 1 (la salle dans son ensemble), p.4 cases 1 à 4 (l'Oracle monte à la
surface), p.5 case 1 (l'Oracle sorti).

- **Dais** : 100 m de diamètre (rayon de 50 m, choix du propriétaire), presque au ras du dallage (0,25 m : une petite
  marche que l'on franchit sans sauter). Couronne de deux rangs de grandes dalles sombres ; disque clair et lumineux, gravé
  d'anneaux, de rayons et de glyphes inventés (aucune lettre réelle ni figure) ; margelle sombre autour du trou.
- **Trou central** : 20 m de diamètre (le « grand trou » de la BD), puits sombre de 6 m. Un garde-fou invisible, au bord,
  empêche d'y tomber.
- **Fumée** : du trou monte seulement une **petite fumée**. La grande colonne bleue de la BD est **l'Oracle lui-même** qui
  sort (précision du propriétaire), pas un décor permanent : la « colonne de brume figée et de lumière » est retirée.
- **Téléportation** (outil des maîtres de jeu) : `/tp oracle` arrive sur le dallage de la salle, entre le dais et le pied
  du grand escalier (axe de la porte sud-ouest), et non plus au centre de la salle, devenu le trou.

**Lore** : v1.0.158 → v1.0.159 ; note de `ville_oracle_camp` ; 1 entrée au registre des décisions ; décors n° 225 et 227
renommés.

### 16.86 Playtest et atelier du 18/12/2026 : Orhendal, butin, horloge, techniques (v1.0.160)

**Session de jeu du 18/12/2026 au soir** (personnage Claude18122026v2, carnet `claude/playtest.md` du Project) et
**réponses du propriétaire** à l'atelier qui a suivi.

- **Capitaine du guet d'Orhendal** : nom propre **Ysmar Hautvent** (choix du propriétaire, question 8). Il confie les
  quêtes « Les loups de l'ouest » et « Le camp du sud » ; les textes de quête ne citent plus le capitaine Rendal, qui
  reste celui de l'ancien hameau importé.
- **Loups gris** (quête « Les loups de l'ouest ») : à l'ouest d'Orhendal, entre 300 et 600 m du hameau (question 5) ;
  ils n'existaient qu'autour du hameau importé, à 28 km.
- **Revente du butin selon le métier de la boutique** (question 3) : peau de loup à l'armurerie et cuirs et au comptoir
  des artisans ; défense de sanglier, soie d'araignée et bois de cerf au comptoir des artisans ; bourse volée et patte de
  lapin au marchand général (la patte aussi à l'herboristerie). Prix fixés dans `config/vendors.json` (clé `buys`).
- **Durée d'une journée du monde** : 2 heures réelles (question 6), au lieu d'1 heure.
- **Typographie des techniques** : une seule majuscule (« Frappe précise »), sauf les noms propres (la Lune Noire,
  Haazheel) ; le palier est séparé par un tiret cadratin (« Frappe précise — Implacable »).

**Lore** : v1.0.159 → v1.0.160 ; noms et descriptions des techniques des 24 classes ; 1 note de version.

### 16.87 Playtest du 21/12/2026 : Feyhin Lokcthat, Magistrya, Mont des Neuf Pics (v1.0.161)

**Session de jeu du 21/12/2026** (Hubert en vol, cases de la BD fournies) et **réponses du propriétaire** (19:09-19:20).
Éléments génériques réinterprétés, sans reproduction de case.

- **Feyhin Lokcthat** (FEY-08, FEY-09) : **grande ville** (taille `grande_ville` : services et PNJ de service complétés
  par `generate_city_services.py`) ; **le colisée au sommet de la butte** (choix « colisée au sommet ») et **la cathédrale
  à côté** (plateforme élargie à 72 m, « s'il faut agrandir la ville en largeur, fais-le ») ; la ville **descend tout
  autour** de la butte (revers rond, plus de ville basse au pied d'une falaise), rayon de ville 330 m ; la rivière des deux
  lacs garde sa boucle au pied (`river_clearance_m` 550 m) et **s'étale en lac** (120 m sur 360 m) sous le long pont,
  avec un **îlot rocheux** en aval (vue d'arrivée de la BD, choix « oui, maintenant »).
- **Magistrya** (MAG-06) : aiguille de **400 m** (au lieu de 600 ; rayon 95 m au pied) ; **tour dans le marais** (choix
  « tour dans le marais ») : plus de quai circulaire, les maisons du bas plongent dans un **marais peu profond** (îlots de
  vase, roseaux, saules des marais) ramené à **240 m** de rayon ; galerie de bois sur pilotis au pied des façades,
  débarcadère devant la cage 0, geôles sur un soubassement de pierre ; fosse d'eau profonde sous le plongeoir ; **pas
  d'auberge sur pilotis** (« juste celle au milieu de la tour ») ; l'exploit du plongeoir devient **« Quatre Cents Mètres
  de Foi »** (code inchangé, migration 0156).
- **Mont des Neuf Pics** (NPK-01) : nouveau relief `neuf_pics` : **île hérissée de neuf pics noirs** boisés à leur pied
  au milieu d'un lac (330 m de rayon), **monolithe des Grands Vents** et cercle de pierres dans la clairière centrale,
  **pont de pierre à arches** depuis la rive (choix « pont à arches »), rochers dans l'eau ; la rivière d'Askhvir prend
  sa source au bord du lac.

**Lore** : v1.0.160 → v1.0.161 ; taille et services de Feyhin, positions de l'arène et du Mont des Neuf Pics ; 1 note de version.

### 16.88 Playtest du 22/12/2026 : Feyhin sur son plateau, autel des Neuf Pics, marais de Magistrya

**Retours du propriétaire du 22/12/2026** (18:16-18:19 : captures, dessin en coupe de Feyhin). Données du monde
seulement (`world_master.json`), lore inchangé (v1.0.161).

- **Feyhin Lokcthat** (FEY-12, FEY-13, FEY-15) : d'après le dessin « ce que je dois voir », **toute la ville au même
  niveau** sur un plateau plat (nouveau mode `plateau` des acropoles, rayon de ville 220 m, plateau surélevé de 20 m),
  **pente raide seulement sur les bords** ; plus de gradins ni d'escalier ; **colisée et cathédrale** sur le plateau,
  écartés de 140 m, **des maisons entre eux** ; **maisons mitoyennes** qui forment des rues (« collées les unes aux
  autres ») ; l'eau revient sous le long pont ; **un seul pont**.
- **Mont des Neuf Pics** (NPK-02, NPK-03) : pics du cercle extérieur plus massifs et **noirs** (basalte) ; **pic central**
  plus grand, l'**autel au sommet** avec le monolithe des Grands Vents et le cercle de pierres, **escalier** taillé jusqu'en haut.
- **Magistrya** (MAG-07 à MAG-09) : arrivée sur le débarcadère ; plus de liseré de roche au pied de la tour ; eau de marais
  sombre, îlots herbeux, roseaux visibles.

### 16.89 Playtest du 25/12/2026 : Feyhin d'ardoise, Les Marches, camp de l'Oracle, quêtes d'Orhendal

**Réponses du propriétaire du 25/12/2026** (comparaison du jeu avec les cases de la BD).

- **Feyhin Lokcthat** (FEY-21, FEY-22) `[DÉCISION]` : pierre grise et **toits d'ardoise bleue**, pour cette ville
  seulement (`apparence.bati` = `ardoise`) ; maisons hautes au bord du plateau, couronne et pente sans arbres : la
  cité se voit depuis la rivière.
- **Les Marches** (MAP-10) `[DÉCISION]` : le rectangle N005-N016 / E003-E012 du master (identifiant `foret_elfique`),
  qui contient Feyhin et Kendrhir, s'affiche « Les Marches ». Identifiant et niveaux inchangés. La région du lore
  « Forêt elfique » garde son nom.
- **Camp de l'Oracle** (ORA-62, ORA-65, ORA-66) : tentes serrées jusqu'au pied du rocher, pèlerins autour des feux ;
  dais au plus près de la BD, sans être trop clair `[DÉCISION]`.
- **Orhendal** (QST-16, MOB-03) `[GD]` : six quêtes de niveau 1 données par Marn et Ysmar Hautvent ; chaque harde de
  sangliers est menée par un **vieux mâle** `[DÉCISION]`, qui compte parmi les sangliers à abattre.

**Lore** : v1.0.161 → v1.0.162 ; apparence de Feyhin, notes de Feyhin, d'Orhendal, de la Forêt elfique et du sanglier ;
1 note de version.

## 17. Questions ouvertes

- **Liste consolidée (v1.0.108)** de tous les points encore ouverts ou à valider, branche carte comprise : [`CHANGELOG_CARTE_v1.0.72-v1.0.108.md`](CHANGELOG_CARTE_v1.0.72-v1.0.108.md) §4.
- Albums hors série (v1.0.56) : points ouverts listés en 10.5.
- Enfers et dragons (v1.0.81) : genre de Xygga, noms des dragons, combat contre Xygga endormi, instances des plans (16.10).
- Peuples lointains et Ophidiens (v1.0.82) : noms [GD] à valider, directions, instances de la Cité-Nid, butin ophidien, lignes maritimes des comptoirs (16.11).
- Balisage et ancrages (v1.0.85) : noms [GD] des balises, accès à la poche 1-15 de Whispers Hill, ~~4 raids et 52 quêtes sans case~~ (ancrés en v1.0.116, 16.43) (16.14).
- Moork, Tsaroth, Oracle (v1.0.86) : noms [GD] des 36 lieux et 14 quêtes, repères de niveau proposés (Tsaroth 20-40, Oracle 10-25), factions des quêtes de la baronnie (contre-quêtes en v1.0.117, 16.44), ~~Krak de Jhenner sans case~~ (placé en v1.0.117, 16.44) (16.15).
- Gigantomorphes, Via Magna, Marche de l'Est (v1.0.87) : noms [GD] des 11 lieux et 10 quêtes, repères proposés (lisière des Gigantomorphes 28-36, Via Magna détaillée, Marche de l'Est 15-28), Marche de l'Est sans case jouable (16.16 ; ouverte en v1.0.88).
- Ouverture de la Marche de l'Est (v1.0.88) : noms [GD] des 40 lieux et 2 quêtes, gradient 15-28, marge et trous intérieurs, forêt du nord et confins du sud-est fermés, routes coupées vers Rhivkhar, Ryvaldh, Grhavelt et Dhuzvelt (ouvertes en v1.0.91), Via Magna non tracée par le générateur entre Shezhold, Horkher et Nykhfeld (16.17 ; tracée en v1.0.105, 16.34).
- Royaume des nains de l'est (v1.0.89) : aucune case jouable vide, 5 quêtes [GD] de départ, gradient proposé (1-10 détaillé, 10-20 et 18-30 au-delà), ouverture de la région à décider (16.18 ; route Ysenkhal – Vozmarkh ouverte en v1.0.91).
- Ouverture d'Ysenkhal – Vozmarkh et des routes de la Marche (v1.0.91) : noms [GD] des 52 lieux et 3 quêtes, repère 24-30 de la côte orientale, marge et trous intérieurs, routes encore coupées vers Mhordaal, Shaddrek, Ghrondak, Hilvakh et Farvhenn (16.20).
- Sud-centre (v1.0.90) : noms et repères des régions Forêt des Lutins, Val de Suthvarn, Désert des Sels et Confins du Midi ; régions irrégulières dans le master (16.19).
- Renommage des 88 villes (v1.0.93) : « jungle de Leviathan » gardée (16.22) ; noms « à vérifier » et description du master de `horker` tranchés en v1.0.94 (16.23).
- Harrodh (`horker`, v1.0.94) : faction du master `empire_hynn`, sans doute reprise de Horkher comme l'ancienne description, à confirmer (16.23).
- Placement manuel (v1.0.95) : export de l'éditeur corrigé en v1.0.96 (16.25) ; routes qui suivent une ville déplacée et tracé à la souris en v1.0.97 (16.26) ; usage des routes du lore par le générateur tranché en v1.0.105 (16.34 : le générateur suit les routes du lore) ; sauvegarde complète vérifiée en v1.0.98 (16.27) : ~~références orphelines laissées par les suppressions~~ (0 en v1.0.115, 16.42) et noms vides de 159 fiches à traiter.
- Fiches complètes (v1.0.100) : niveaux par faction à définir (`niveau_par_faction` vide), niveaux des 8 régions et 33 raids sans repère, étapes situées des 71 quêtes non pré-remplies (16.29).
- Magistrya (v1.0.143) : rôle du Magister dans les quêtes (donneur de quêtes ou adversaire, Q8) ; intérieurs des bâtiments de la tour non construits (Q3 a : portes décoratives) ; ponts entre bâtiments (p.20) non posés : les cages d'escalier assurent la montée ; salles du palais autres que la salle du trône et le laboratoire non construites ; geôles bâties sur le socle (pas de souterrain) ; vue lointaine de la p.27 (la tour vue de la plaine) à vérifier en jeu (chargement des cellules, HLOD) (16.69) ; v1.0.148 : PNJ de service nommés du lore pas encore posés en jeu (marchands génériques aux échoppes), boutiques non visitables (comptoir sur le palier) (16.74).
- Palais impérial de Lhynn (v1.0.140, v1.0.145) : intérieur limité à la salle du trône (nef couverte depuis v1.0.145) ; salles du conseil, appartements, atelier de Shamballeau et salle cachée sous le trône (T11 p.12-13) non construits ; monument signature, portes rendues plus fidèlement (Q5 b) pour présentation à Mediatoon (16.66, 16.71).
- Lune (v1.0.149) : modèles des vers (créatures 180 à 182 sur un modèle provisoire), piliers d'ocre en pièces de grès
  (pas d'asset dédié), toit du donjon non praticable (le belvédère est sur un rebord de cratère), noms [GD] des
  quartiers et des PNJ (Vaeltharn, Morgwen, Orveth) à valider, Archimages toujours sans départ (16.75).
- Playtest du 21/12/2026 (v1.0.161) : la vue d'arrivée de Feyhin montre la ville à droite de la rivière depuis la route
  du nord-est seulement (la boucle de la rivière impose le côté) ; Porte 2 des enfers toujours en cercle de pierres
  (grotte demandée, à trancher) ; aiguilles des Neuf Pics grises (pas de variante noire de Rock_Spire) ; aucun chemin
  ne mène encore au pont des Neuf Pics (aucune route dans la case) (16.87).
- Feyhin Lokcthat (v1.0.144) : intérieurs de la cathédrale non construits ; rue marchande en balcon, galeries et escaliers de bois des façades (p.8) non posés (les modèles de maisons sont paramétriques) ; tranchée de la route d'arrivée au-delà de la plaine basse ; noms [GD] de l'arène et de la cathédrale à valider (16.70).

- ~~Départ des Démons~~ : traité par la seconde carte des Enfers (voir [`ENFERS.md`](ENFERS.md)).
- ~~Lhynn : presqu'île dans un grand lac (BD-T3) ou côte~~ : **close** (v1.0.54) — océan / mer
  de l'ouest, décision du propriétaire ; le « lac » est la baie en fjord.
- ~~Pilou~~ : **close** (v1.0.54) — surnom de Pile-ou-Face ; `char_pilou` fusionné.
- Identité de « l'amant » vengé par la succube (pl.31) : non nommé.
- Sort de Feidreiva après les « brumes du temps » : à suivre dans les tomes suivants.
- ~~Race `race_half_dark_elf`~~ : **close** (v1.0.113) — elfe noir (16.40).
- ~~Escaliers de l'Oracle~~ : **tranché** (v1.0.113, 16.40) — rampe et escalier de briques (BD-T2) contre huit escaliers
  blancs (lore, BD-T3) ; s'y ajoutent les « lacs du destin » au cœur de l'Empire (T11),
  une colline à sanctuaire (T12) et un antre souterrain où il est enchaîné (T14).
- ~~Palais du Maître des Dragons~~ : **tranché** (v1.0.113, 16.40) — « au-delà des sept régions » (p.29) mais visible depuis le
  pont de la Passe (p.42) : hyperbole ou second palais.
- ~~Ghulvathan~~ : **close** (v1.0.113, 16.40 : N009_E011) — N009_E011 dans le monde jouable (cellules générées) contre N012_E012 dans
  le lore (v1.0.40). Ce n'est plus une ville de départ (v1.0.61, section 14) ; le hameau
  dzorak Grakhul (N008_E012) est placé à côté de la position jouable.
- ~~Krak de Jhenner : sans cellule.~~ S006_E012 en v1.0.117 (16.44).
- ~~Sysigie (N009_W011) : grand fleuve autour de la cellule~~ : **close** (v1.0.55) — fleuve
  `riv_fleuve_sysigie` à deux bras autour de l'île (section 8.2).
- ~~Placements sans cellule (T7-T14)~~ : **close** (v1.0.55) — section 8.1.
- Nom de la fille de Wismerhill (il a plusieurs enfants, T12) : « Elle s'appelle Hellaynnea,
  n'est-ce pas ? » (T12 p.7) — reste à préciser.
- ~~Retour de Parsifal au T12~~ : **close** (v1.0.55) — caché dans une cité, plus montré.
- ~~Kruikna, « Cruik », dragon bleu de Pilou~~ : **close** (v1.0.55) — trois dragons différents.
- ~~Greldinard appelé « Baron » (T10-T13)~~ : **close** (v1.0.55) — appellation de la BD, sans fief.
- Noms des fleuves, rivières et lacs : à donner par le propriétaire. Le fleuve et le lac de Syzygie sont nommés
  (v1.0.78, §16.7).
- Forteresse naine d'Heusgly (S006_E004) : la zone `zone_forteresse_naine_abandonnee_t9` la disait
  « proche de Moork » (S002_E015), sans appui BD.
- Niveaux et orphelines (v1.0.103) : niveaux [GD] des régions et des raids, règle des niveaux par faction, faction d'Harrodh, ~~59 quêtes et 6 raids sans case~~ (ancrés en v1.0.116 sauf l'Empire du Jade, 16.43), ~~89 références orphelines~~ (0 en v1.0.115, 16.42).
- Routes de Vozmarkh et de Rhivkhar (v1.0.104) : noms et niveaux [GD] des 48 lieux et des 3 quêtes, niveaux 12-15 au nord de Farvhenn, routes Farvhenn – Vestmhor et Shaddrek – Klehrwath encore coupées (16.33).
- Routes du jeu d'après le lore (v1.0.105) : routes maritimes et pontons non tracés (16.34) ; 000017, cellules et villes sans route, balises et passages hors zone traités en v1.0.106 (16.35).
- Routes manquantes (v1.0.106) : tracés [GD] des 11 routes créées, noms et niveaux des 64 lieux, baie de l'Île de la Trêve sans route, Piste des Morts en double de 000074 (16.35).
- Gouffre de Deathtrap Canyon (v1.0.107) : noms [GD] (Gouffre des Revenus, Thurvhal, Ghaurdes, PNJ, quêtes), lumières des torches et fond sombre à rendre côté client, mécanisme de lieu découvert, part de S008_E011 renvoyée au gouffre (16.36).
- Lieux secrets (v1.0.110) : mécanisme de « lieu découvert » (révéler au joueur un secret qu'il a trouvé) à concevoir côté client et serveur ; Entrée des Abysses (`entree_cachee`) laissée publique (16.37).
- Kendrhir sous la neige (v1.0.142) : les p.35 à 42 du tome 1 montrent la ville en hiver ; à rendre avec le cycle des saisons (16.68).
- Kendrhir (v1.0.142) : maisons à étages en encorbellement (p.26) non rendues, le kit modulaire des maisons ne sait pas faire déborder un étage ; « pp. » des notes du lore du tome 1 encore dans l'ancienne numérotation (16.68).
