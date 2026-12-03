# LCDLLN — stack Docker (MySQL + Master + Shard + portail)

## Démarrage rapide (artefact CI Linux)

1. Téléchargez le fichier **`lcdlln-docker-linux-*.zip`** généré par le build Linux.
2. Décompressez-le : vous obtenez un dossier `deploy/docker/` avec notamment :
   - `bin/` — `lcdlln_server`, `lcdlln_shard`
   - `lib/` — **client MySQL** (`libmysqlclient.so.21` et liens) copiés depuis l’hôte de build CI ; utilisés par l’image Docker du master et optionnellement pour un lancement **hors** Docker
   - `sql/schema.sql` — initialisation MySQL
   - `sql/migrations/` — scripts SQL pour le **MigrationRunner** du master (copiés dans l’image Docker)
   - `config/` — `master.config.json`, `shard.config.json`
   - `game/data/` — contenu client requis par les serveurs
   - `web-portal/` — sources Next.js (build au premier `docker compose up -d` si l’image manque)
   - `traefik-web-portal.labels.reference.yml` — copie des labels Traefik du portail (publication / doc)
   - `traefik-master.labels.reference.yml` — master HTTP (3842) + TCP jeu (3840)
   - `docker-compose.yml`, `Dockerfile.master`, `Dockerfile.shard`
3. Dans un terminal :

```bash
cd deploy/docker
cp -n .env.example .env   # optionnel : éditer .env (mots de passe, ports)
docker compose up -d      # premier run : mysql + master + shard + web-portal (build images si besoin)
```

**CI / CD** : le workflow Linux exécute `scripts/pack-linux-docker-bundle.sh`, qui enchaîne `sync-db-to-docker-deploy.sh`, **`sync-web-portal-to-docker-deploy.sh`**, puis binaires / `lib/` / `game/data/`. Le ZIP contient **`deploy/docker/`** en entier (y compris **`web-portal/`**).

**Depuis un clone Git en local** : le pack refait les synchros ; pour ne mettre à jour que le portail : `./scripts/sync-web-portal-to-docker-deploy.sh`. Le dossier `deploy/docker/sql/` versionné sert de repli pour un `docker compose build` sans pack complet.

Ports par défaut : **3840** (master TCP jeu), **3843** (shard TCP jeu), **3844** (shard HTTP santé), **27015/udp** (shard gameplay — replication joueurs), **3000** (portail sur 127.0.0.1), MySQL sur **127.0.0.1:3306**. Le shard s’enregistre sur le master (`master:3840`) et annonce une adresse **joignable par les clients** dans `shard.register.endpoint` (fichier `config/shard.config.json` ou variable d’environnement **`SHARD_REGISTER_ENDPOINT`** passée au conteneur, ex. `10.0.0.5:3843` pour un client sur le LAN).

**Port UDP gameplay (27015/udp)** : nouveau depuis la replication joueurs. Doit être ouvert au firewall hôte **et** au pare-feu cloud (SG/UFW/iptables) ; renseigner `SHARD_PUBLIC_HOST` (`.env`) avec l'IP joignable par les clients (ex. `10.0.4.133`) : les endpoints TCP et UDP annoncés en sont dérivés (surcharge possible par `SHARD_REGISTER_ENDPOINT` / `SHARD_REGISTER_UDP_ENDPOINT`). Procédure complète + dépannage : [docs/deployment_udp.md](../../docs/deployment_udp.md).

**Shard d'instances (v1.0.146, service `shard-instances`)** : même image que `shard`, rôle « instances » (`--server.role=instances`, `--shard.id=1001`). Il n'apparaît pas dans la liste des serveurs : le master y envoie les groupes qui franchissent une porte de carte instanciée (salle des Échos) puis les renvoie devant la porte. Ports **3845** (TCP) et **27016/udp** (gameplay, à ouvrir comme 27015/udp ; surcharge par `SHARD_INSTANCES_PORT` / `SHARD_INSTANCES_UDP_PORT` dans `.env`). Conteneur arrêté : les exemplaires sont joués par le shard du monde. Supervision : ajouter le job Prometheus `lcdlln-shard-instances` (`lcdlln-shard-instances:3844`).

Arrêt : `docker compose down`. Les données sont sur l’hôte : **`./data/mysql`** (InnoDB), journaux **`./data/logs/master`** et **`./data/logs/shard`**. Pour repartir d’une base neuve : `docker compose down`, puis `rm -rf data/mysql`, puis `up` (les scripts `docker-entrypoint-initdb.d` ne s’exécutent que si le datadir est vide au premier démarrage).

**Erreur OCI / bind mount (config)** : le compose monte **`./config/master.config.json`** sur le master et **`./config/shard.config.json`** sur le service shard. Si un chemin monté **n’existait pas** au premier `up`, Docker peut avoir créé un **répertoire** à la place du fichier.

1. `ls -la config/master.config.json` (et `shard.config.json` si vous lancez le shard) — si c’est un dossier : `rm -rf` puis recopiez le JSON (dépôt ou zip CI).
2. Relancez : `docker compose up -d` (rebuild des images seulement si vous modifiez les Dockerfiles).

**Erreur `Checksum mismatch for version 1`** : le répertoire **`./data/mysql`** a été initialisé avec un ancien `schema.sql` qui insérait le checksum factice `0000…001` dans `schema_version`, alors que le master compare au SHA-256 réel de `sql/migrations/0001_init.sql`.

À partir de **M24.6**, le **master** corrige automatiquement ce seul cas au démarrage (`UPDATE schema_version` pour la v1). Reconstruisez / redéployez le binaire `lcdlln_server` puis `docker compose up --build`.

- **Sans rebuild** (depuis `deploy/docker`, conteneur `mysql` en marche) :
  ```bash
  chmod +x repair-schema-checksum.sh
  ./repair-schema-checksum.sh
  docker compose restart master
  ```
- **Ou** en SQL manuel (même effet) :
  ```sql
  UPDATE schema_version SET checksum = 'e740eec07991bad0e5b8e13577ad7d0cf61ab5c652e2a9ef84b1565680cf45ae' WHERE version = 1;
  ```
- **Ou** recréer la base : `docker compose down`, `rm -rf data/mysql`, puis `up` (**toutes les données MySQL perdues**).

Les nouveaux déploiements avec ce dépôt montent aussi `sql/02_fix_schema_v1_checksum.sql` en init : sur un **nouveau** datadir vide (`data/mysql`), si l’étape 01 avait encore le mauvais checksum, l’étape 02 le corrige (idempotent).

(Recalculer le checksum si vous modifiez `sql/migrations/0001_init.sql` : `tools/migration_checksum` ou `sha256sum`.)

**Message `pull access denied for lcdlln-master`** : normal si l’image est uniquement construite en local ; le compose utilise `pull_policy: build`. Si une vieille version de Compose refuse `pull_policy`, retirez ces lignes dans `docker-compose.yml` ou mettez à jour Docker / Compose Plugin.

**Erreur migration 0004** (`fk_characters_server_id`, colonnes dupliquées, `server_id` en BIGINT, ou erreur SQL du type `near IF NOT EXISTS active_session`) : le script `0004_auth_mvp_m33_1.sql` est **idempotent** via `information_schema` et `PREPARE` (sans `ADD COLUMN IF NOT EXISTS`, refusé sur certains moteurs / parseurs malgré un affichage « 8.0.x »). Il normalise `server_id` en `INT UNSIGNED` après avoir retiré les FK si présentes. Après mise à jour des fichiers `sql/migrations`, **rebuild** du master (`docker compose build master`). En **dev**, si la base est trop incohérente, supprimez **`data/mysql`** puis relancez `up`.

**Checksum mismatch sur la version 4** : si vous avez modifié le fichier `0004_*.sql` alors que `schema_version` indique déjà la v4 appliquée, le master refusera de démarrer. Mettez à jour `schema_version.checksum` pour la ligne `version = 4` (hash SHA-256 du fichier actuel via `tools/migration_checksum` ou `sha256sum`), ou repartez avec un **`data/mysql`** neuf en dev.

**Migrations 0006, 0008, 0010, 0011 et nouvelle 0015** : ces scripts ont été rendus idempotents ou renommés ; le **checksum** en base des versions déjà appliquées ne correspond plus au fichier actuel → mettre à jour `schema_version.checksum` pour chaque version concernée, ou effacer **`data/mysql`** en dev. **Correction historique** : deux fichiers `0010_*.sql` partageaient le même numéro de version ; un seul était exécuté. La partie « exploits / vues / is_secret » est maintenant **`0015_exploits_visibility_stats.sql`**. Après déploiement, vérifiez que les tables du portail (`account_recovery_*`, etc.) **et** la colonne `exploits.is_secret` sont bien présentes ; en cas d’écart, exécutez à la main le script manquant puis alignez les checksums.

## Master sans Docker (optionnel)

Les binaires du zip CI exigent **glibc ≥ 2.38** et une **libstdc++** récente (build type Ubuntu 24.04). Sur un serveur **Debian 12 / Ubuntu 22.04** ou plus ancien, `run-lcdlln-server-host.sh` **refuse de lancer** et affiche un message explicite : utilisez **`docker compose up -d`** pour le master, ou recompilez l’engine sur une cible alignée avec votre hôte.

Sur une machine **Ubuntu 24.04+** (ou équivalent glibc 2.38+) :

```bash
cd deploy/docker
chmod +x run-lcdlln-server-host.sh
./run-lcdlln-server-host.sh -log -console
```

Ou : `export LD_LIBRARY_PATH="$(pwd)/lib:$LD_LIBRARY_PATH"` puis `bin/lcdlln_server`. L’image **master** Docker reste la méthode recommandée dès que l’hôte diverge du toolchain CI.

## Prérequis

- Docker Engine + plugin Compose v2
- ~2 Go de RAM libre recommandé pour MySQL + services
- Image **mysql:8.0** recommandée ; les migrations idempotentes s’appuient sur `information_schema` + `PREPARE` (pas de prérequis strict 8.0.29 pour `IF NOT EXISTS` sur colonnes)

## Portail web (Next.js)

Le service **`web-portal`** est démarré avec **`docker compose up -d`** (plus de profil Compose).

Le **ZIP CI** inclut **`deploy/docker/web-portal/`**. En clone Git sans pack : `./scripts/sync-web-portal-to-docker-deploy.sh`.

**Traefik** : le compose crée le réseau Docker nommé **`traefik_front_network`** (`name:` explicite dans le YAML, pour qu’il corresponde au label `traefik.docker.network`). Sans ce nom fixe, Compose utilise `<projet>_traefik_front_network` et Traefik ne joint pas le bon réseau. Rattachez votre conteneur Traefik : `docker network connect traefik_front_network <conteneur_traefik>`. Copies des labels : **`traefik-web-portal.labels.reference.yml`**, **`traefik-master.labels.reference.yml`**.

**Master — accès par IP (défaut actuel)** : le service `master` publie **3840** (jeu) et **3842** (HTTP embarqué : `/status`, etc.) sur **`MASTER_PUBLISH_ADDR`** (défaut `0.0.0.0`), joignable depuis le LAN (ex. `http://10.0.4.133:3842/status`). **`traefik.enable=false`** sur le master : pas de route Traefik tant que vous n’avez pas de DNS / reverse proxy devant. Côté client, adaptez **`config/server.ini`** (copié à côté de l’exe) si l’IP du serveur change.

> **IP master côté client — source unique** : l’IP/host effectif vient de `config/server.ini` (`client.status_api_url`, `client.master_tcp_host`, …), chargé **à côté de l’exe** par `Config.cpp`. Les valeurs par défaut (régénération si le fichier est absent) sont la table unique `ServerEndpointDefs()` (`src/shared/core/ServerEndpoints.cpp`). Depuis la CI, l’artefact Windows **package** ce fichier (étape « Collect artifacts » de `build-windows.yml`) → **pour changer l’IP, éditer `config/server.ini` suffit** (aucune recompilation ; le fichier est recréé avec les défauts s’il manque).


**Master derrière Traefik (plus tard)** : copier les labels depuis **`traefik-master.labels.reference.yml`** (HTTP vers 3842, TCP jeu vers 3840, TLS passthrough). Il faut alors des **entrypoints** Traefik adaptés et `traefik.enable=true` sur le master ; voir aussi [doc Traefik TCP](https://doc.traefik.io/traefik/routing/routers/#tcp).

**Dépannage** : si le routeur ne répond pas, vérifiez que Traefik apparaît dans `docker network inspect traefik_front_network` et que le DNS pointe vers Traefik pour l’host des labels (`lcdlln-portal.tips-of-mine.com` par défaut).

**HTTPS** : le label `tls.certresolver` doit porter le **même nom** que `certificatesResolvers` dans la config Traefik (variable `TRAEFIK_CERT_RESOLVER` dans `.env`, défaut `letsencrypt`). Sans resolver valide, le routeur TLS ne sert pas de certificat adapté au nom d’hôte. Les entrypoints des labels (`http` / `https` par défaut) doivent correspondre à ceux définis dans Traefik (souvent `web` / `websecure` : définir `TRAEFIK_ENTRYPOINT_HTTP` et `TRAEFIK_ENTRYPOINT_HTTPS` dans `.env`). Si vous utilisez uniquement des certificats fichiers sans ACME, retirez la ligne `tls.certresolver` des labels et configurez les certificats côté Traefik (stores / fichiers dynamiques).

Si un réseau du **même nom** existait déjà (ancienne config `external`) et que Compose refuse de démarrer : arrêtez les services, supprimez le réseau orphelin ou repassez ce réseau en **`external: true`** dans `docker-compose.yml` comme avant (voir commentaire dans le fichier).

Accès local : [http://127.0.0.1:3000](http://127.0.0.1:3000) (`WEB_PORTAL_PORT` dans `.env`). Host Traefik par défaut dans les labels : `lcdlln-portal.tips-of-mine.com`. `DATABASE_URL` du portail suit `MYSQL_USER` / `MYSQL_PASSWORD` / `MYSQL_DATABASE`.

## Développement local (copier les binaires à la main)

Après `cmake --build --preset linux-x64-release` :

```bash
BUILD_DIR=build/linux-x64-release ./scripts/pack-linux-docker-bundle.sh
cd deploy/docker && docker compose up --build -d
```

## Supervision Prometheus / Grafana (MON.1)

Le master (`:3842`), le shard (`:3844`) et `lcdlln-mysql-exporter` (`:9104`) exposent
`/metrics`. Prometheus les lit par nom de conteneur s'il est sur `traefik_front_network`.

1. **Compte MySQL de l'exporter** (une fois, depuis `deploy/docker`) :
   `bash scripts/create-mysql-exporter-user.sh` — génère `MYSQL_EXPORTER_PASSWORD` dans `.env`
   s'il manque, crée le compte `exporter` (lecture seule), n'affiche aucun secret.
2. **Démarrer l'exporter** : `docker compose up -d mysqld-exporter`.
3. **Jobs Prometheus** (`prometheus.yml`) :
   ```yaml
   - job_name: lcdlln-master
     static_configs: [{ targets: ['lcdlln-master:3842'] }]
   - job_name: lcdlln-shard
     static_configs: [{ targets: ['lcdlln-shard:3844'] }]
   - job_name: lcdlln-shard-instances   # v1.0.146 : shard des cartes instanciées
     static_configs: [{ targets: ['lcdlln-shard-instances:3844'] }]
   - job_name: lcdlln-mysql
     static_configs: [{ targets: ['lcdlln-mysql-exporter:9104'] }]
   ```
4. **Tableaux Grafana** (Dashboards → New → Import) : `grafana/lcdlln-servers-dashboard.json`
   (master + shard) et `grafana/lcdlln-mysql-dashboard.json` (MySQL ; CPU et mémoire du
   conteneur via cAdvisor).
