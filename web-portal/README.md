# LCDLLN — Portail web (joueurs & administration)

Application **séparée** du moteur (`/engine`, `/game`). Elle fournit :

- **Public** : présentation, roadmap, contact, support, signalement de bugs.
- **Public** : présentation, roadmap, contact, support, signalement de bugs, récupération web du mot de passe.
- **Joueur** (après auth) : profil, serveurs, personnages, amis/guilde en ligne, CGU (historique, relire, accepter les nouvelles).
- **Admin** : gestion des CGU en base, **lecture seule** des profils, suivi des acceptations CGU.

Règles de confidentialité : un joueur **ne doit jamais** voir les données d’un autre compte ; toutes les API doivent filtrer sur `account_id` issu du JWT.

## Stack

- **Next.js 14** (App Router), build **standalone** pour Docker.
- Auth / API métier : **à implémenter** (JWT, MySQL `lcdlln_master`, alignement avec le master).
- Récupération mot de passe : pages `password-recovery`, profil d'identité enrichi, questions secrètes, e-mail avec lien 10 minutes.

## Scripts

```bash
cd web-portal
npm install
npm run dev
```

Build production : `npm run build` puis `npm start` ou image Docker.

## Variables d'environnement

- `DATABASE_URL` — connexion MySQL `lcdlln_master` (obligatoire).
- `SMTP_*` — configuration e-mail (récupération mot de passe, vérification, CGU).
- `MASTER_STATUS_URL` *(optionnelle)* — URL de base du HealthEndpoint du master
  (ex. `http://127.0.0.1:3842`). Sert à afficher la pastille « en ligne » dans
  **Admin → Gestion des joueurs** (route `GET /online-accounts`). Si absente ou
  master injoignable : dégradation gracieuse, aucune pastille (page fonctionnelle).
  Sert aussi à `GET /api/server-status` (statut public du launcher : `online` si
  `/readyz` du master répond, `offline` sinon).
- `LCDLLN_MAINTENANCE` *(optionnelle)* — `1` ou `true` pendant une maintenance :
  `GET /api/server-status` renvoie `maintenance` (pastille orange du launcher).
  Préférer les plages planifiées de `/admin/maintenance` (table `maintenance_windows`,
  migration `0116`) : sans redémarrage du portail, annoncées à l'avance dans le
  launcher, en bandeau sur toutes les pages du portail et, au choix, en actualité.
  `GET /api/server-status` renvoie alors aussi `window` (plage en cours ou prochaine,
  14 jours) : `{"start","end","active","message"}`, dates en UTC.
- `RELEASE_REPO` *(optionnelle, défaut `tips-of-mine/LCDLLN-test`)* — dépôt GitHub
  dont la release `journal` alimente « Dernières mises à jour » (accueil) et le
  « Journal de … » (`/roadmap`), et dont la release `channel-live` fournit le lien
  « Télécharger le jeu » (`docs/LAUNCHER.md`).

## Base de données

- CGU : `terms_editions`, `terms_localizations`, `account_terms_acceptances` (migration `0007`).
- Exploits unifiés : `exploits`, `account_exploit_unlocks`, `character_exploit_unlocks` (migration `0008`).
- Bugs : `bug_reports` ; la progression alimente les exploits dont `metric_source = 'bug_reports'` (seuils en base).
- Nettoyage ancienne 0008 : migration `0009` (`DROP` de `account_bug_exploit_stats` si elle existait).
- Récupération mot de passe : `account_recovery_profiles`, `account_recovery_secret_questions`, `account_password_reset_tokens` (migration `0010`).
- Images des actualités : `news_images` (migration `0114`), fichiers dans le volume Docker nommé `lcdlln-news-images` monté sur `/data/news-images` (`NEWS_IMAGES_DIR`) — 4 par actualité, PNG ou JPEG, 2 Mo et 4096 × 4096 au plus ; servies par `GET /api/news/images/<fichier>` (actualités publiées ; brouillons pour game_master+). Le volume survit à une réinstallation : l'inclure dans les sauvegardes (`docker run --rm -v lcdlln-news-images:/d -v "$PWD":/b alpine tar czf /b/news-images.tgz -C /d .`).
- Actualités : `news_items` (migration `0112`) — `/admin/news` (game_master+), `/actualites`, accueil, `GET /api/news` (JSON ou `?format=tsv` pour le launcher). Un lien `/…` est rendu absolu avec `PORTAL_URL` pour le launcher.
- Roadmap publique : `roadmap_items` (migration `0026` — création + 14 items initiaux ; migration `0034` — ajout de 6 items reflétant les features livrées : chat, audio, personnages, reconnexion auto, guildes/amis, boutique).

## Docker & Traefik

L’image écoute le port **3000**. Dans `deploy/docker/docker-compose.yml`, le service `web-portal` expose ce port et inclut des **labels Traefik** d’exemple (à adapter : host, entrypoints, TLS).

Traefik est supposé **externe** au repo : il suffit que le réseau Docker soit attaché au même réseau que Traefik ou d’utiliser `traefik.docker.network`.

## NGINX

Fichier d’exemple : `nginx/default.conf` (reverse proxy vers Next). Inutile si Traefik termine déjà le trafic vers le conteneur.
