# FIX.27 — Playtest du 18/12/2026 au soir (atelier)

Origine : session de jeu du 18/12/2026, 20:01–20:31 (personnage Claude18122026v2, build main
`e4318fc8`), carnet `claude/playtest.md` du Project, journal client fourni par le propriétaire.
L'atelier qui a suivi a été validé par le propriétaire : une seule PR, maquette F1 telle quelle,
réponses Q1 à Q10 et B1 à B4 (voir la PR).

## 1. Texte et localisation

| Constat | Correction |
|---|---|
| HUD-06 — clés brutes `options.keybind.*` dans Options › Contrôles | Clés ajoutées dans les 7 langues ; repli sur le libellé quand la traduction manque (`tr` de `AuthImGuiOptions.cpp`) ; colonne élargie |
| TXT-03/04/09 — accents manquants, description inversée | `fr.json` accentué ; « Désert de l'Oracle », « Forêt elfique »… (`world_master.json`, à la main : pas de script pour les noms de régions) ; « Se déconnecter » |
| TXT-05 — « Master », « [Sky] », « [SRV] » | Expéditeurs techniques affichés « Système », plus d'étiquette `[SRV]` |
| TXT-06 — point décimal | Virgule dans les messages MJ (`FormatFixed`), la carte, la fiche, l'atelier (`NumberFormat.h`) |
| TXT-07, CMB-05 — journal de combat | Français, « Vous subissez » pour la chute ; panneau J : noms des créatures (résolveur du catalogue), « Fin du combat » après 8 s sans dégâts |
| TXT-08 — casse anglaise des techniques | 24 classes + lore : une majuscule, « — » avant le palier (`class_skills/*.json`) ; accents des sorts de départ |
| QST-04 — « 40 or » / « 40 br » | po / pa / pb partout (`FormatCoinsText`), valeur inchangée |
| QST-05 — « capitaine Rendal » à Orhendal | Capitaine du guet nommé **Ysmar Hautvent** (Q8) |
| QST-07 — « 0/1 » dans la liste, « 0/6 » dans le détail | Quête à une étape : même compteur dans la liste |
| QST-08 — « ! » au lieu de la rune | Texte du journal corrigé |

## 2. Interface

| Constat | Correction |
|---|---|
| HUD-05 — Butin impossible à fermer | Identifiant propre, Échap la ferme avant la pause, fermeture seule 10 s après le dernier butin (sauf survol) |
| CTL-02 — chiffre du dialogue lance la technique | Barre d'action ignorée pendant un dialogue |
| PNJ-03 — dialogue fermé quand le PNJ s'éloigne | Le dialogue suit le joueur (point d'engagement, portée 2,6 m) |
| HUD-07 — plaques superposées, rune sur le texte | Étiquettes des PNJ fixes et runes empilées, plaques répliquées qui les évitent |
| HUD-08 — PV max du HUD au niveau 2 | Le passage de niveau refait le calcul complet (équipement, auras) côté shard |
| HUD-09 — fenêtres empilées, K absent des Options | La fenêtre ouverte passe devant ; touches fixes listées dans les Options |
| HUD-10 — fenêtres hors style | Combat avancé, Butin, écran de mort et menu Pause au parchemin |
| HUD-11 — Options | Annuler annule et ferme ; Appliquer visible ; ceinture masquée sous les menus ; 3440×1440, 5120×1440, 5760×1080 |
| HUD-12/13/14/15 | « Maj+N » en petit ; icône peinte de repli pour les techniques de départ ; décompte au tiers haut ; fond sombre du journal de combat |
| MAP-02, PRF-01 | Noms des villes sur la carte ; sommets à moins de 1,5 px sautés et chemins masqués au-delà de 60 km (vue d'ensemble) ; pied de carte agrandi |
| CHT-03/04 | Molette du chat ; invite d'assise à l'écran |
| Mini-carte figée | Interaction dans l'espace d'ImGui (même espace que le rendu), clic maintenu sur la glissière |
| 11 479 avertissements « Minimap zone missing metadata » | Une fois par zone |
| F1 (maquette) | Médaillon du niveau, nom, « Classe · Race · Faction », « F1 fermer · Ctrl+Tab », Ctrl+Tab, « Se vend chez » et prix de revente |
| Journal (F2) | Déjà masqué à l'entrée en jeu ; une ancienne configuration « L » est lue comme F2 |

## 3. Gameplay et serveur

| Constat | Correction |
|---|---|
| QST-03 — Marn ne répond pas | Portée minimale de 3 m pour un PNJ fixe (et rupture du dialogue alignée) ; journal `[Interact]` si E ne trouve rien (diagnostic) |
| QST-06 — aucun loup | `tools/world_gen` : loups gris (mob:101) à l'ouest des villes de départ humaines, 300 à 600 m (Q5), repris par `quest_poi.json` |
| ECO-07 — butin invendable | Clé `buys` de `config/vendors.json` (Q3 b), `VendorCatalog::FindSellBackPrice` |
| LHY-02 — `/tp lhynn` dans une maison | Point d'arrivée occupé déplacé vers le sol libre le plus proche (`places.json`) |
| TRV-18 — journée d'1 h | 2 h réelles (Q6) : `game.worldclock.timescale_real_min_per_day` = 120 par défaut (master, shard, client) |
| ECO-08 — potion bue à PV pleins | Potions de soin 2002/2003 refusées à PV pleins (message) ; infobulle « ne s'équipe pas » retirée |

## 4. Monde et rendu

| Constat | Correction |
|---|---|
| RND-01 — personnage noir la nuit | Lumière d'appoint froide au-dessus du joueur la nuit et en zone sombre (`lighting.player_fill.*`) |
| ORA-40/ORA-14 — bûchers sans feu | Lumières `fire` (générateur) : flamme dessinée la nuit (`vortex.frag` mode 3) |
| Eau invisible dans les fontaines | Clarté plafonnée à 60 %, teinte d'eau, reflet minimal |
| MAP-03 — lieux vides | Camps (décor des petits camps) et sanctuaires (autel, cierges, pierres) |

## 5. Non traité dans cette livraison

- **Lune (LUN-01)** et **son de la mer** : en attente (assets Blender, enregistrement CC0 à télécharger).
- **FEY-06 (pente)**, **CTL-03 (Q/D)**, **CMB-06 (Tab)** : ils changeraient la navigation ou les
  contrôles de tout le jeu ; à arbitrer.
- **AVA-02 (arme en main)** : aucun modèle d'arme ni point d'attache dans le squelette.
- **ALT-01/02** (sable, intérieurs en herbe), joints clairs d'Altenberg, **ORA-46** (pyramide),
  **ORA-47** (cristaux) : à revoir en jeu pour identifier le décor ou le matériau en cause.
