# Quêtes, donjons, raids et opérations multifactions

Lore v1.0.150, mis à jour en v1.0.155 (document de conception et atelier du propriétaire du 07/12/2026, LORE_BD §16.76 ;
lots 4 et 5 livrés le 10/12/2026, §16.81). Ce document dit
**où se joue** chaque quête et chaque raid du lore, quels donjons le monde doit offrir, et comment le système de
quêtes est mis en jeu, lot par lot. Règle du lore : `regle_quetes_donjons_operations`.

Les lignes marquées « secret » décrivent des lieux cachés aux joueurs : ne pas les recopier dans un document public.

## 1. La règle

**Le besoin d'un donjon dépend du lieu et du scénario d'une quête, jamais de sa catégorie.**

- Une quête peut se dérouler sans donjon ; un donjon peut exister sans quête.
- Un donjon ou un raid est un environnement de jeu : il accueille plusieurs quêtes, plusieurs factions, plusieurs
  opérations. On ne crée pas un donjon par mission.
- Un même donjon se décline en difficultés (normal, héroïque, mythique) sans changer de lieu.
- Une **opération** réunit, autour d'un même événement, les **missions** de plusieurs factions. Chaque faction informée
  accepte ou refuse (le refus n'est pas un échec). Chaque mission a ses propres conditions de réussite et d'échec :
  plusieurs peuvent réussir. Un objet disputé est unique et suivi par le serveur. Une opération a une durée maximale.
- Un personnage qui a terminé une quête ou une contre-quête ne la refait que sur invitation d'un groupe, sans seconde
  récompense de première réussite.
- Les quêtes narratives personnelles restent protégées des mécanismes antagonistes.
- L'accès à une quête, un passage ou un donjon ne dépend jamais du nombre de joueurs (règle v1.0.147).

## 2. Les deux champs du lore

Chaque fiche des collections `quests` et `raids` porte deux champs, éditables dans l'éditeur (formulaires Quêtes et Raids) :

| Champ | Valeurs | Sens |
|---|---|---|
| `environnement` | `monde_ouvert`, `lieu_existant`, `donjon`, `raid`, ou vide | Où le contenu se joue. Vide : non précisé, monde ouvert par défaut. `donjon` : carte dédiée pour 1 à 2 équipes. `raid` : carte dédiée pour plusieurs équipes. `lieu_existant` : un lieu déjà bâti du monde suffit. |
| `lieu_hote_id` | identifiant d'un lieu ou d'une ville, ou vide | Le lieu qui accueille la quête ou le raid. Contrôlé par `tools/lore/check_references.py`. |

État en v1.0.150 : 208 quêtes (19 en donjon, 12 dans un lieu existant, 18 en monde ouvert par contre-quête, 159 non précisées) ; 39 raids (8 en donjon, 13 en raid, 10 en monde ouvert, 8 non précisés).

Ces champs sont des données de conception : aucun code du jeu ne les lit encore.

## 3. Les donjons et raids à carte dédiée

Un donjon ou un raid à carte dédiée est une case de la carte « Intérieurs » (voir [`PORTAILS.md`](PORTAILS.md) §4), jouée
en un exemplaire par groupe. Seule la salle des Échos existe aujourd'hui.

| Lieu hôte | Nom | Case | Type | Niveau | Raids du lore | Quêtes du lore |
|---|---|---|---|---|---|---|
| `ville_village_fantome` | Le Village Fantôme du Marais | S003_E006 | donjon | 17-22 | `raid_succube_marais`, `raid_demons_village_fantome` | `quest_village_fantome`, `quest_feidreiva_brumes`, `quest_village_fantome_feidreiva_t3` |
| `lieu_der_hem_shelbem` | Der Hem Shelbem | S010_E010 | donjon | 50-55 | `raid_bataille_der_hem_shelbem_t8` | `quest_der_hem_shelbem_t8`, `quest_prince_hors_vivant_t8`, `quest_rituel_puissance_t8`, `quest_tresor_necropole_t8` |
| `lieu_palais_imperial_lhynn` | Palais impérial de Lhynn | N001_W011 | raid | 50-65 | `raid_assaut_palais_lhynn_t10`, `raid_bataille_finale_lhynn_t11`, `raid_t13_bataille_finale_moork` | `quest_bris_tables_loi_t11` |
| `lieu_abysses_baie` | Entrée des Abysses (cachée) | secret | raid | 35-45 | `raid_abysses_temple_englouti`, `raid_abysses_antre` | — |
| `lieu_volcan_cratere` | Cratère du volcan | S008_E014 | raid | 61-66 | `raid_coeur_du_volcan` | — |
| `lieu_mine_de_la_traverse` | Mine de la Traverse | N000_W008 | donjon | 10-15 | `raid_mine_de_la_traverse` | — |
| `lieu_tertre_des_rois_noyes` | Tertre des Rois Noyés | N019_W013 | donjon | 45-50 | `raid_tertre_des_rois_noyes` | `quest_ile_gd_ames_des_noyes`, `quest_ile_gd_repos_des_noyes`, `quest_ile_gd_fil_des_ancetres` |
| `lieu_grottes_des_naufrageurs` | Grottes des Naufrageurs | N018_W014 | donjon | 50-55 | `raid_grottes_des_naufrageurs` | `quest_ile_gd_terrasses_affamees` |
| `lieu_taniere_du_jarl` | Tanière du Jarl de Givre | N022_W012 | donjon | 55-60 | `raid_taniere_du_jarl` | — |
| `lieu_gouffre_de_la_baie` | Gouffre de la Baie | N020_W011 | raid | 60 | `raid_devoreur_des_brumes` | — |
| `lieu_salle_des_echos` | Salle des Échos | interieurs:N000_E000 | donjon | 18-25 | `raid_salle_des_echos` | `quest_oracle_echos` |
| `lieu_fortin_imperial_ruine` | Fortin impérial en ruine | S003_E016 | donjon | — | — | `quest_moork_gd_fortin_des_pilleurs` |
| `lieu_mine_de_soufre_abandonnee` | Mine de soufre abandonnée | S008_E009 | donjon | — | — | `quest_tsaroth_gd_soufre` |
| `lieu_galerie_naine_abandonnee` | Galerie naine abandonnée | S006_E015 | donjon | — | — | `quest_tsaroth_gd_galerie_des_coulees` |
| `lieu_taniere_des_trolls` | Tanière des trolls | N012_E009 | donjon | — | — | `quest_gigantomorphes_gd_taniere_des_trolls` |
| `lieu_puits_des_apprentis` | Puits des Apprentis | S006_E017 | donjon | — | — | `quest_nains_est_gd_premiere_descente` |
| `lieu_galeries_effondrees_vieille_veine` | Galeries effondrées de la Vieille Veine | S006_E018 | donjon | — | — | `quest_nains_est_gd_vieille_veine` |

Décisions du 07/12/2026 :

- **Salle des Échos** : refonte en vrai donjon de plusieurs minutes, fait de salles et de couloirs ; la salle actuelle
  devient l'arène finale ; la minuterie d'échec ne part qu'à l'entrée de l'arène ; pas de contre-donjon ; le Gardien
  reçoit un modèle de golem de cristal. Réalisation au lot 2, après la boîte à outils.
- **Raids à plusieurs équipes** (Dévoreur des Brumes, Abysses, Cœur du volcan) : cartes instanciées à grande capacité.
- **Palais de Lhynn** : il accueillera un raid ; ses événements du lore sont postérieurs à l'époque du jeu, un scénario
  d'époque reste à écrire.
- **Tertre des Rois Noyés** : seul contre-donjon du lore (deux quêtes rivales dans le même lieu). Il demande qu'un même
  exemplaire accueille deux groupes de factions différentes : le moteur le permet depuis le lot 4 (clé `shared` d'un
  modèle d'instance, [`OPERATIONS.md`](OPERATIONS.md) §6) ; la carte du Tertre reste à créer.

### Batailles passées, rejouées en échos

Ces batailles ont eu lieu avant l'époque du jeu (Kendrhir est déjà détruite). Décision du 07/12/2026 : elles sont
rejouées comme des **échos montrés par l'Oracle**, en carte instanciée. Les cartes restent à créer.

| Raid | Nom |
|---|---|
| `raid_pillage_marches_t1` | La Campagne des Marches |
| `raid_sac_kendrhir_t1` | Le Sac de Kendrhir — Cité des Grands Mages |
| `raid_grande_bataille_kendrhir_t1` | La Grande Bataille — L'Aube des Ténèbres |
| `raid_t00_armee_ghorghor` | Le Passage de l'Armée de Ghorghor Bey |
| `raid_t01_gd_defense_kendrhir` | Défense de Kendrhir — Les Grands Mages |
| `raid_t01_gd_contre_grande_bataille` | L'Aube des Ténèbres — Croisade de la Lumière |

## 4. Les quêtes qui se jouent dans un lieu existant

Aucun donjon à créer : le lieu est déjà bâti, ou il fait partie du monde ouvert.

| Quête | Lieu hôte | Nom du lieu |
|---|---|---|
| `quest_consultation_oracle_t3` | `lieu_oracle` | L'Oracle |
| `quest_t2_liberation_goum` | `lieu_arene_feyhin_lokcthat` | Arène de Feyhin Lokcthat |
| `quest_t2_audience_magister` | `lieu_palais_magister_magistrya` | Palais du Magister |
| `quest_audience_oracle_hs` | `lieu_oracle` | L'Oracle |
| `quest_t00_gd_vents_murmures` | `lieu_ruines_wismerhill` | Ruines de Wismerhill |
| `quest_t00_gd_tombe_princesse` | `lieu_ruines_wismerhill` | Ruines de Wismerhill |
| `quest_t01_gd_consulter_oracle` | `lieu_oracle` | L'Oracle |
| `quest_marche_est_gd_registre_du_fortin` | `lieu_ruines_fortin_des_marches` | Ruines du fortin des Marches |
| `quest_gd_ce_que_garde_le_gouffre` | `lieu_deathtrap_canyon` | Deathtrap Canyon |
| `quest_marche_est_gd_terres_des_capitaines` | `lieu_ruines_fortin_des_marches` | Ruines du fortin des Marches |
| `quest_oracle_appel` | `lieu_oracle` | L'Oracle |
| `quest_lune_mere` | `lieu_lune_nid_de_la_ver_mere` | Nid de la Ver-mère |

## 5. Les contre-quêtes du lore

11 paires. Toutes se jouent en monde ouvert ou dans un lieu existant, sauf celle du Tertre des Rois Noyés.

| Quête | Contre-quête | Région | Environnement |
|---|---|---|---|
| `quest_t00_gd_traque_origines` | `quest_t00_gd_etouffer_origines` | region_terres_nord_t00 | monde ouvert |
| `quest_t00_gd_pillage_village` | `quest_t00_gd_defense_survivants` | region_terres_nord_t00 | monde ouvert |
| `quest_t01_gd_escorte_horde` | `quest_t01_gd_defendre_cite_marches` | region_marches | monde ouvert |
| `quest_t01_gd_tenir_les_rangs` | `quest_t01_gd_assaut_sacre` | region_marches | monde ouvert |
| `quest_ile_gd_bois_de_marine` | `quest_ile_gd_coupes_noires` | region_ile_de_la_treve | monde ouvert |
| `quest_ile_gd_ambre_des_geants` | `quest_ile_gd_ambre_elfique` | region_ile_de_la_treve | monde ouvert |
| `quest_ile_gd_ames_des_noyes` | `quest_ile_gd_repos_des_noyes` | region_ile_de_la_treve | donjon (contre-donjon) |
| `quest_marche_est_gd_laine_d_horkher` | `quest_marche_est_gd_droit_de_laine` | region_marche_est | monde ouvert |
| `quest_marche_est_gd_registre_du_fortin` | `quest_marche_est_gd_terres_des_capitaines` | region_marche_est | lieu existant |
| `quest_marche_est_gd_peage_de_la_via_magna` | `quest_marche_est_gd_silence_du_peage` | region_marche_est | monde ouvert |
| `quest_orcs_gd_convoi_de_khurden` | `quest_orcs_gd_le_convoi_doit_passer` | territoires_orcques | monde ouvert |

Contre-raids : `raid_t01_gd_defense_kendrhir` (miroir de `raid_sac_kendrhir_t1`) et `raid_t01_gd_contre_grande_bataille`
(miroir de `raid_grande_bataille_kendrhir_t1`), tous rejoués en échos.

## 6. Raids en monde ouvert et raids non précisés

Batailles de l'époque du jeu, en monde ouvert : `raid_bataille_oracle`, `raid_garundel`, `raid_bataille_dis_t4`, `raid_bataille_tsaroth_t5`, `raid_assaut_horkher_t6`, `raid_grande_marche_lune_noire_t9`, `raid_plaine_altenberg_t4`, `raid_campagne_vassaux_t4`, `raid_siege_northind_t8`, `raid_grande_bataille_plaine_t10`.

Non précisés (8) : `raid_invocation_methraton_t7`, `raid_bataille_necropolis_jade_t7`, `raid_dzoraks_marais_maudits_t11`, `raid_t12_01_porte_des_enfers`, `raid_mordrek_t14`, `raid_marches_est_t14`, `raid_orques_greldinard_t14`, `raid_ile_hishtarland`. Ce sont les raids postérieurs à l'époque du jeu
(tomes 11 à 14), ceux de l'Empire du Jade (extension) et `raid_ile_hishtarland`, dont le lieu exact reste à arbitrer.

## 7. Ce que le jeu sait faire aujourd'hui, et ce qui manque

| Besoin du document de conception | Dans le jeu aujourd'hui | Lot |
|---|---|---|
| Étapes de quête | tuer, collecter, parler, entrer, interagir, explorer, remettre, fabriquer, enquêter, sauver, survivre, défendre, course ([`QUETES.md`](QUETES.md) §3), escorte, infiltration (§13), mission d'opération (§14) | — |
| Quêtes journalières, hebdomadaires, à délai | oui | — |
| Quêtes exclusives l'une de l'autre | oui | — |
| Crédit partagé dans le groupe | oui | — |
| Type de quête, conditions de faction, de classe et de niveau | oui ([`QUETES.md`](QUETES.md) §2) ; quête grisée avec la raison | — |
| Échec (délai, mort, défense perdue), abandon, historique de participation | oui ([`QUETES.md`](QUETES.md) §4) ; l'échec d'une quête unique est définitif | — |
| Aider un groupe sur une quête déjà terminée | oui : 25 % de l'expérience, une fois par jour et par quête, sans seconde récompense de réussite | — |
| Carte instanciée par groupe, capacité, objectifs comptés, exploit | oui (`src/shardd/world/InstanceDirectory.h`) | — |
| Échec par minuterie, par succès d'un rival, par action du boss | oui ; la minuterie peut partir d'un événement (`after_event`) ; le chant du Gardien des Échos est la première action de boss | — |
| Boss à phases, renforts, bouclier, incantation à interrompre, groupe lié | oui, par données (`game/data/encounters/encounters.json`, `src/shardd/gameplay/encounter/EncounterRuntime.h`) | — |
| Leviers, herses, trappes, coffres à butin, zones de déclenchement | oui ([`BOITE_A_OUTILS.md`](BOITE_A_OUTILS.md) §8) | — |
| Difficultés d'un même donjon | oui : normale, héroïque, mythique par modèle d'instance ; la salle des Échos est le premier donjon concerné ([`OPERATIONS.md`](OPERATIONS.md) §7) | — |
| Opération, missions par faction, participants, objet unique, zones de livraison | oui ([`OPERATIONS.md`](OPERATIONS.md)) ; première opération : « Le reliquaire disputé », au camp de l'Oracle | — |
| Deux factions dans le même exemplaire (contre-donjon) | moteur prêt (clé `shared`) ; aucune carte ne l'emploie encore | carte du Tertre à créer |
| Lien entre les quêtes du lore et les quêtes jouables | `tools/lore/sync_quests.py` recopie le type ; 36 quêtes jouables, dont 15 liées à une fiche, pour 217 au lore | — |

## 8. Les lots

| Lot | Contenu | État |
|---|---|---|
| 1 | Règle au lore, champs `environnement` et `lieu_hote_id`, éditeur, ce document | livré (v1.0.150) |
| 2 | Salle des Échos en vrai donjon (six sections, deux rencontres pivots, Gardien en trois phases, trois secrets, un raccourci), moteur de rencontre, objets à deux états | livré (v1.0.151) : [`SALLE_DES_ECHOS.md`](SALLE_DES_ECHOS.md) |
| 3 | Moteur de quêtes : types, conditions de faction, nouveaux objectifs, historique de participation, chaîne d'essai du Champ des épreuves | livré (v1.0.152) : [`QUETES.md`](QUETES.md) |
| 3 bis | Escorte (PNJ qui suit un trajet) et infiltration (détection par les gardes) | livré (v1.0.154) : [`QUETES.md`](QUETES.md) §13 ; chariot du pèlerin en v1.0.155 |
| 4 | Opérations multifactions : missions, participants, objet unique, exemplaire partagé | livré (v1.0.155) : [`OPERATIONS.md`](OPERATIONS.md) |
| 5 | Difficultés de donjon | livré (v1.0.155) : [`OPERATIONS.md`](OPERATIONS.md) §7 |

## 9. Ajouter ou classer une quête, un raid, un donjon

1. Dans l'éditeur du lore, formulaire Quêtes ou Raids : choisir l'**Environnement** et le **Lieu hôte**.
2. Si le lieu hôte n'existe pas, créer d'abord sa fiche dans Lieux (type `open_dungeon_poi`, `mine_poi`…). Un lieu
   secret garde sa case « Secret » cochée.
3. Avant de créer un donjon, chercher dans le tableau du §3 un donjon qui peut accueillir la quête.
4. Enregistrer les deux copies du lore, puis lancer `python tools/lore/check_references.py --strict`.
5. La construction d'un donjon dans le générateur passe par la boîte à outils : [`BOITE_A_OUTILS.md`](BOITE_A_OUTILS.md).

## 10. Points ouverts

- Anomalies des fiches de raid, non corrigées faute de valeur sûre : difficulté écrite tantôt en chiffre, tantôt en mot
  (« Légendaire », « Mythique »), tantôt vide ; 17 raids à « 2 équipes × 1 joueur » (valeur par défaut de l'éditeur) ;
  4 raids sans lieu ; `raid_t13_bataille_finale_moork` porte le nom « Bataille finale de Lhynn ».
- ~~Trois quêtes jouables de la Lune (`lune_accueil`, `lune_vers`, `lune_mere`) réservées à la Lune Noire dans leur
  fiche du lore mais ouvertes à tous en jeu~~ : restriction appliquée en v1.0.155 (délégation du 10/12/2026, à
  confirmer). Un personnage d'une autre faction qui avait déjà la quête la termine.
- Lots 4 et 5 : réglages chiffrés (durées de l'opération, répartition des factions entre les trois missions,
  coefficients et niveaux des difficultés) choisis par l'atelier sur délégation ; à confirmer en jeu.
- Le Tertre des Rois Noyés (contre-donjon) n'a pas de carte : l'exemplaire partagé n'est employé par aucun lieu.
- Reportés par le propriétaire (07/12/2026) : donjon avec compagnons, mythique+, décalques de donjon, quêtes du lore
  sans équivalent jouable.
- Aucun raid des Enfers à l'époque du jeu, alors que des quêtes et des raids y sont voulus pour les non-démons.
