# FIX.21 — Chat : panneau plus large et heure optionnelle

Origine : retour du propriétaire du 01/12/2026 après FIX.20 (interligne des polices).
Les lignes d'aide du serveur se coupaient en deux dans le chat, et l'heure devant chaque
message encombrait l'affichage.

| Élément | Avant | Après |
|---|---|---|
| Largeur du chat (`render.chat_imgui.width_px`) | 640 px | **960 px** par défaut, bornée à la largeur de la vue moins les marges |
| Heure devant chaque message | toujours affichée | seulement si **Options > Interface > « Afficher l'heure dans le chat »** est cochée ; **désactivée par défaut** |
| Format canal « Dire » | `HH:MM - auteur: texte` | `auteur: texte` (heure masquée) ou `HH:MM - auteur: texte` |
| Autres canaux | `HH:MM [TAG] auteur: texte` | `[TAG] auteur: texte` ou `HH:MM [TAG] auteur: texte` |

Référence de largeur : « 21:24 [SRV] SYSTEM: /forward — Avancer tout droit d'une distance
donnée. » mesure environ 850 px en Windlass 13 px (estimation à partir des métriques de la
police) et tient sur une seule ligne à 960 px.

## Réglage

- Clé : `render.chat_imgui.show_timestamps` (booléen, `false` par défaut).
- Persistance : fichier dédié `chat_settings.json` écrit à l'application des options et
  fusionné dans la configuration au démarrage, sur le modèle de `minimap_settings.json` et
  `ui_theme.json` (un échec d'écriture ne peut jamais altérer `user_settings.json`).
- Libellés : `options.interface.chat_timestamps` et `options.interface.chat_timestamps_hint`
  dans les 7 langues.

## Fichiers

- `src/client/render/ChatImGuiRenderer.cpp` : largeur, préfixe horaire conditionnel.
- `src/client/auth/AuthUi.h`, `AuthUiPresenterCore.cpp`, `AuthUiPresenterSettings.cpp` :
  état, miroir ImGui et commande d'application (`GameSettingsCommand::showChatTimestamps`).
- `src/client/render/AuthImGuiRenderer.{h,cpp}`, `auth/screens/AuthImGuiOptions.cpp` : case à cocher.
- `src/client/app/Engine.cpp` : lecture de `chat_settings.json` au démarrage, application et écriture.
- `game/data/localization/*/*.json` : libellés.

Hors périmètre : l'écran de création de personnage dépasse le bas de l'écran depuis FIX.20 ;
traité lors de la refonte prévue de cet écran.
