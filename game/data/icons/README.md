# assets/icons/

🇫🇷 FRANÇAIS
## Pourquoi ce dossier existe
Ce dossier regroupe toutes les icônes utilisées par l’application, séparées des images UI
afin de faciliter leur remplacement et leur cohérence visuelle.

## Ce qu’il doit contenir
- `app/` : icônes de l’application (exécutable, fenêtre, barre des tâches).
- `ui/` : petites icônes utilisées dans l’interface (boutons, états, alertes).
- À la racine de `icons/` : icônes **Windows (.ico)** liées à la compilation des exécutables :
  - `lcdlln_client.ico` + `lcdlln_client.rc` → **lcdlln.exe** (client jeu).
  - `lcdlln_launcher.ico` + `lcdlln_launcher.rc` → **lcdlln_launcher.exe**.
  - `lcdlln_world_editor.ico` + `lcdlln_world_editor.rc` → **lcdlln_world_editor.exe**.
  - `sources/` : visuels 1024 px d'origine des icônes du jeu et du launcher ; provenance,
    licence et paramètres de génération dans `CREDITS.md`.
  - Régénération de l'icône de l'éditeur seulement : `powershell -File tools/gen_exe_icons.ps1`
    (multi-résolution 16–256 px). Le script ne touche plus aux icônes du jeu et du launcher.

---

🇬🇧 ENGLISH
## Why this folder exists
This folder groups all icons used by the application, separated from UI images
to simplify replacement and maintain visual consistency.

## What it must contain
- `app/` : application-level icons (executable, window, taskbar).
- `ui/` : small icons used in the UI (buttons, status, alerts).
- At `icons/` root: **Windows (.ico)** sources for embedded executable icons:
  - `lcdlln_client.ico` + `lcdlln_client.rc` → **lcdlln.exe**.
  - `lcdlln_launcher.ico` + `lcdlln_launcher.rc` → **lcdlln_launcher.exe**.
  - `lcdlln_world_editor.ico` + `lcdlln_world_editor.rc` → **lcdlln_world_editor.exe**.
  - `sources/`: original 1024 px artwork of the game and launcher icons; origin, licence
    and generation settings in `CREDITS.md`.
  - Regenerate the editor icon only: `powershell -File tools/gen_exe_icons.ps1` (16–256 px).
    The script no longer touches the game and launcher icons.
