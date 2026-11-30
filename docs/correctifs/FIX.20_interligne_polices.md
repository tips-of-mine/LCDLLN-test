# FIX.20 — Lignes de texte qui se chevauchent et accents minuscules

Origine : captures et logs client du 30/11/2026 (CGU, choix du serveur, création et
sélection de personnage, chat en jeu). Les lignes d'un même texte renvoyé à la ligne se
chevauchaient ; les lettres accentuées étaient deux fois trop petites (« Gₑnₑrales »).

## Cause

`game/data/fonts/Windlass.ttf` déclare une boîte verticale fausse dans sa table `hhea` :
ascent 699, descent **+75** (positif), alors que les lettres montent jusqu'à 889 unités.
stb_truetype et ImGui dimensionnent une police par `taille / (ascent − descent)` et
avancent d'une ligne de `taille` pixels : à 13 px, les capitales mesuraient 16,8 px pour
une ligne de 13 px. Le passage de `ItemSpacing.y` à 8 px (chat, panneaux) n'aérait
qu'entre deux éléments, pas entre les lignes d'un même texte renvoyé à la ligne.

Windlass ne contient aucune lettre accentuée ; elles venaient d'Arial, fusionnée à 13 px
(capitales de 8 px contre 17 px pour Windlass).

## Correctif

| Élément | Avant | Après |
|---|---|---|
| Métriques Windlass | hhea 699 / +75 | corrigées **en mémoire** (`FontVMetrics`) : 889 / −119 ; le fichier de police n'est pas modifié |
| Taille visuelle des glyphes | 16,8 px (capitales) | inchangée |
| Interligne (UI ImGui, `font_pixel_height` = 13) | 13 px | 21 px = 1,25 × hauteur de capitale (décision du propriétaire) |
| Interligne AuthGlyphPass (28 px) | 30 px | 45 px |
| Lettres accentuées | Arial 13 px | **Morpheus** (`render.auth_ui.value_font_path`) fusionnée à hauteur de capitale égale (décision du propriétaire) |
| Ponctuation de repli (« » — …) | Arial 13 px | Arial à hauteur de capitale égale |
| Police mot de passe (24 px) | — | non corrigée volontairement (champ d'une seule ligne) |

Les polices dont la boîte est déjà correcte (Morpheus, Arial) ne sont jamais modifiées.

## Conséquences à vérifier

`ImGui::GetFontSize()` vaut désormais l'interligne (21 px au lieu de 13). Tout gabarit
dérivé de `GetFontSize()` (hauteurs de boutons et de champs, largeurs de retour à la ligne
comme `WorldMapImGuiRenderer`) s'agrandit d'environ 60 %. Les panneaux à hauteur fixe sont
à vérifier écran par écran (auth, chat, quêtes, dialogue, courrier, guilde, carte).

## Fichiers

- `src/client/render/FontVMetrics.{h,cpp}` : analyse et correction des métriques.
- `src/client/render/ImGuiOverlay.cpp` : chargement Windlass corrigé, fusion Morpheus et Arial.
- `src/client/render/FontAtlasTtf.cpp` : même correction pour AuthGlyphPass.
- `src/client/render/tests/FontVMetricsTests.cpp` : test `font_vmetrics_tests` (CTest).

Hors périmètre, tickets séparés : Markdown affiché brut dans les CGU, boutons tronqués
dans le choix du serveur.
