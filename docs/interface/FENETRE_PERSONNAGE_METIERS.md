# Fenêtre Personnage, atelier et métiers

Livré le 17/12/2026. Remplace l'ancienne fenêtre Personnage (onglets peu visibles, Compétences
vide) et le panneau « Artisanat ».

## Touches

| Touche | Fenêtre | Clé de config (`controls.keybind.*`) |
|---|---|---|
| F1 (I aussi) | Personnage | `charactersheet` |
| F2 | Journal de quêtes, fermé à l'entrée en jeu | `journal` |
| F3 (K aussi) | Atelier | `workshop` |
| F4 (M aussi) | Carte du monde | `worldmap` |

Modifiables dans Options > Contrôles (`keybinds.json`). La touche L ne sert plus qu'à l'hôtel des ventes.

## Fichiers

| Rôle | Fichier |
|---|---|
| Palette, polices et composants communs (cartes, cases, boutons, onglets, médailles) | `src/client/render/LnParchment.{h,cpp}` |
| Cadre, onglets, Équipement | `src/client/render/CharacterWindowImGuiRenderer.{h,cpp}` |
| Métiers et atelier (même rendu) | `src/client/render/ProfessionsImGuiRenderer.{h,cpp}` |
| Techniques | `src/client/render/GrimoireImGuiRenderer.{h,cpp}` |
| Arbre | `src/client/render/ClassSkillTreeImGuiRenderer.{h,cpp}` |
| Exploits | `src/client/render/ExploitsImGuiRenderer.{h,cpp}` |
| Règles d'affichage, testées sous Linux | `src/client/ui_common/CharacterWindowLogic.{h,cpp}` |
| Catalogue des métiers, commun client et shard | `src/shared/crafting/ProfessionCatalog.{h,cpp}` |

Polices : Cinzel (titres) et EB Garamond (texte), chargées à part dans `ImGuiOverlay.cpp`
(clés `render.parchment_ui.title_font_path` et `render.parchment_ui.body_font_path`). Les autres
écrans gardent leur police.

## Métiers : déroulé

1. Le joueur parle à un maître (forgeron 270, armurier 271, apothicaire 273, marchands). Sa
   boutique affiche « Leçons de métier ».
2. « Apprendre » envoie `LearnProfessionRequest` (kind 69, déjà au protocole).
3. Le shard vérifie que le métier existe et qu'un maître est à moins de 12 m, puis répond par
   `ProfessionUpdate`. Deux métiers au plus par personnage.
4. Le joueur achète ses ingrédients (Maj + clic : lot de 5) et fabrique dans l'atelier.
   `CraftingSystem` reste seul juge des ingrédients, du niveau et du résultat.

`ProfessionUpdate` est aussi envoyé à l'entrée en jeu : les métiers appris survivent à la
reconnexion côté affichage.

## Données

| Fichier | Contenu |
|---|---|
| `game/data/crafting/professions.json` | nom, description, emblème, maîtres, boutiques |
| `game/data/crafting/recipes.json` | 19 recettes (8 forge, 4 alchimie, 7 cuir) |
| `game/data/config/vendors.json` | boutiques 1 à 5 |
| `game/data/items/items.json` | ingrédients 2010 à 2030 et 7001 à 7003, objets 7101 à 7110, potions 7201 et 7202 |

Ajouter un métier : une entrée dans `professions.json`, ses recettes, et sa boutique dans
`vendors.json`. Le test `profession_catalog_tests` refuse une recette dont un objet manque, un
maître dont la boutique n'enseigne pas le métier et un trou de plus de 74 niveaux entre recettes.

## Barre d'action

Le shard accepte désormais les techniques de classe apprises (`knownSkillIds`) dans
`SetActionBarLayout` ; il n'acceptait que celles du profil de départ. Apprendre une technique ne
retire plus celles de départ.

## Images

Icônes d'objets et emblèmes : voir `game/data/ui/metiers/CREDITS.md`.
