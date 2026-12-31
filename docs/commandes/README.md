# Référence des commandes de jeu

Générée depuis `game/data/config/slash_commands.json` (source unique, lue par le master).
En jeu : `/help` (15 commandes par page), `/help <commande>` pour la fiche complète, `/search <mot>`.

Rôles : joueur < modérateur < MJ (maître de jeu) < admin. Les commandes « prévues » ne sont pas encore disponibles.

Chantier : [ADM.0](ADM.0_socle_commandes.md) (socle), [ADM.1](ADM.1_deplacement.md), [ADM.2](ADM.2_informations.md), [ADM.3](ADM.3_personnage.md), [ADM.4](ADM.4_objets_argent.md), [ADM.5](ADM.5_monture_apparence.md), [ADM.6](ADM.6_monde.md), [ADM.7](ADM.7_quetes_evenements.md), [ADM.8](ADM.8_moderation.md), [ADM.9](ADM.9_serveur.md)

## Aide et outils

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/help` | `/commands` `/aide` `/?` | joueur | `/help [page] \| /help <commande> \| /help <catégorie> [page]` | Liste paginée des commandes accessibles à votre rôle (15 par page). |
| `/search` | `/apropos` | joueur | `/search <mot>` | Cherche une commande par mot-clé (nom, alias, description). |
| `/gmaudit` |  | admin | `/gmaudit [nombre] [login\|cible]` | Journal des dernières commandes réservées (audit). |
| `/shardinfo` |  | MJ | `/shardinfo` | État du shard de votre personnage (joueurs, mobs, charge). |

## Déplacement

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/tp` | `/teleport` | MJ | `/tp <x> <z> \| /tp <x> <y> <z> \| /tp <lieu> \| /tp @<joueur>` | Téléportation : coordonnées, lieu ou joueur. |
| `/goto` | `/appear` | MJ | `/goto <joueur>` | Rejoindre un joueur connecté. |
| `/summon` |  | MJ | `/summon <joueur>` | Faire venir un joueur devant soi. |
| `/recall` |  | MJ | `/recall <joueur>` | Renvoyer un joueur à sa position d'avant /summon. |
| `/back` |  | MJ | `/back` | Revenir à la position d'avant le dernier déplacement MJ. |
| `/places` |  | MJ | `/places [filtre] [page]` | Liste des lieux connus (villes, lieux remarquables, régions). |
| `/mark` | `/bookmark` | MJ | `/mark <nom>` | Mémoriser la position actuelle sous un nom. |
| `/marks` | `/bookmarks` | MJ | `/marks` | Lister ses favoris de position. |
| `/gomark` |  | MJ | `/gomark <nom>` | Aller à un favori de position. |
| `/unmark` |  | MJ | `/unmark <nom>` | Supprimer un favori de position. |
| `/forward` | `/fwd` | MJ | `/forward <mètres>` | Avancer tout droit d'une distance donnée. |
| `/up` |  | MJ | `/up <mètres>` | Monter d'une hauteur donnée. |
| `/down` |  | MJ | `/down <mètres>` | Descendre d'une hauteur donnée. |
| `/ground` |  | MJ | `/ground` | Se recaler au sol. |
| `/spawn` |  | MJ | `/spawn` | Revenir au point d'entrée en monde. |
| `/speed` |  | MJ | `/speed <0.1 à 10> [joueur] \| /speed reset [joueur]` | Multiplier sa vitesse de déplacement (0,1 à 10). |
| `/fly` |  | MJ | `/fly [on\|off] [joueur]` | Vol libre (sans gravité). |
| `/freeze` |  | MJ | `/freeze <joueur>` | Geler un joueur sur place. |
| `/unfreeze` |  | MJ | `/unfreeze <joueur>` | Dégeler un joueur. |

## Informations

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/pos` | `/gps` `/coords` | joueur | `/pos \| /pos <joueur>` | Votre position (coordonnées, orientation, cellule, région). |
| `/where` |  | joueur | `/where` | Lieu connu le plus proche et sa direction. |
| `/online` | `/players` | joueur | `/online [page]` | Liste des personnages en jeu. |
| `/ping` |  | joueur | `/ping` | Vérifie que le serveur reçoit vos commandes. |
| `/serverstats` | `/stats` | modérateur | `/serverstats` | Connexions, joueurs par rôle et état des shards. |
| `/info` | `/pinfo` | MJ | `/info <joueur>` | Fiche d'un joueur connecté (compte, niveau, vie, position…). |
| `/target` |  | MJ | `/target` | Fiche de votre dernière cible (mob ou joueur). |
| `/zone` |  | MJ | `/zone` | Résumé de votre zone (joueurs, mobs, spawners). |
| `/nearby` |  | MJ | `/nearby [rayon]` | Entités proches (joueurs, mobs, sacs de butin). |

## Personnage

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/level` | `/setlevel` | MJ | `/level <niveau> [joueur]` | Fixer le niveau d'un personnage. |
| `/xp` | `/addxp` | MJ | `/xp <points> [joueur]` | Donner de l'expérience (passages de niveau compris). |
| `/heal` |  | MJ | `/heal [joueur]` | Soigner complètement (vie et ressource). |
| `/revive` | `/resurrect` | MJ | `/revive [joueur]` | Ressusciter sur place. |
| `/kill` |  | MJ | `/kill [joueur]` | Tuer sa cible ou un joueur. |
| `/hp` |  | MJ | `/hp <points> [joueur]` | Fixer les points de vie actuels. |
| `/mana` | `/resource` | MJ | `/mana <points> [joueur]` | Fixer la ressource actuelle (mana, rage, énergie…). |
| `/invincible` | `/god` | MJ | `/invincible [on\|off] [joueur]` | Ne plus subir aucun dégât. |
| `/invisible` | `/invis` | MJ | `/invisible [on\|off] [joueur]` | Devenir invisible pour les autres joueurs et les mobs. |
| `/nocost` |  | MJ | `/nocost [on\|off] [joueur]` | Sorts sans coût ni temps de recharge. |
| `/cooldown` | `/cd` | MJ | `/cooldown [joueur]` | Remettre à zéro les temps de recharge. |
| `/learn` |  | MJ | `/learn <compétence> [joueur] \| /learn all [joueur]` | Apprendre une compétence de classe (ou toutes). |
| `/unlearn` |  | MJ | `/unlearn <compétence> [joueur]` | Retirer une compétence de classe. |
| `/resetskills` |  | MJ | `/resetskills [joueur]` | Réinitialiser toutes les compétences de classe. |
| `/profession` | `/setprofession` | MJ | `/profession <métier> <niveau 1-300> [joueur]` | Fixer le niveau d'un métier (récolte, artisanat). |
| `/setrep` |  | MJ | `/setrep <joueur\|login> <faction> <valeur>` | Fixer la réputation d'un compte auprès d'une faction. |

## Objets et argent

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/additem` | `/give` | MJ | `/additem <objet\|n°> [quantité] [joueur]` | Donner un objet (par numéro ou par nom). |
| `/removeitem` |  | MJ | `/removeitem <objet\|n°> [quantité] [joueur]` | Retirer un objet du sac. |
| `/money` | `/gold` | MJ | `/money <+/-montant> [gold\|honor\|badges\|premium] [joueur]` | Ajouter ou retirer de l'argent (or, honneur, insignes, premium). |
| `/inventory` | `/inv` | MJ | `/inventory [joueur]` | Contenu du sac et de la bourse d'un joueur. |
| `/equipment` | `/equip` | MJ | `/equipment [joueur]` | Objets portés par un joueur. |
| `/clearbag` |  | MJ | `/clearbag [joueur] confirm` | Vider le sac (l'équipement porté est conservé). |
| `/itemsearch` | `/lookupitem` `/finditem` | MJ | `/itemsearch <mot\|n°>` | Chercher un objet du catalogue (numéro et nom). |

## Monture et apparence

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/mount` |  | MJ | `/mount [on\|off\|<vitesse 1 à 3>] [joueur]` | Monter (ou descendre) d'une monture : vitesse ×1,6. |
| `/dismount` |  | MJ | `/dismount [joueur]` | Mettre pied à terre. |
| `/scale` |  | MJ | `/scale <0.5 à 3> [joueur]` | *(prévue)* Changer la taille d'un personnage (prévue). |
| `/morph` | `/demorph` | MJ | `/morph <archétype> [joueur] \| /demorph [joueur]` | *(prévue)* Prendre l'apparence d'une créature (prévue). |

## Monde, PNJ et météo

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/npc` | `/creature` | MJ | `/npc add <archétype\|n°> [nombre 1-25] \| /npc delete \| /npc move \| /npc info` | Faire apparaître, supprimer ou déplacer un mob. |
| `/npcsearch` | `/lookupnpc` | MJ | `/npcsearch <mot\|n°>` | Chercher un archétype de créature (numéro, nom, niveau). |
| `/cleanup` |  | MJ | `/cleanup [rayon]` | Retirer les mobs apparus par un maître de jeu. |
| `/respawn` |  | MJ | `/respawn [rayon]` | Faire réapparaître tout de suite les mobs des spawners proches. |
| `/revealmap` |  | MJ | `/revealmap [all] [joueur]` | Révéler la carte à découvrir (cellule courante ou monde entier). |
| `/setweather` |  | MJ | `/setweather [clair\|pluie\|orage\|neige\|brouillard\|sable\|auto] [intensité 5-100] [minutes 1-240]` | Changer la météo de la région où vous êtes. |
| `/setseason` |  | MJ | `/setseason [neutre\|printemps\|ete\|automne\|hiver\|cycle]` | Changer la saison du monde (ce shard). |
| `/object` |  | MJ | `/object add\|delete\|move\|activate` | *(prévue)* Ajouter, supprimer ou déplacer un objet du monde (prévue). |

## Quêtes et événements

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/gmquest` | `/questadmin` | MJ | `/gmquest add\|complete\|ready\|remove\|reset\|status <quête> [joueur] \| /gmquest list [joueur]` | Gérer les quêtes d'un joueur (ajouter, terminer, retirer…). |
| `/questsearch` | `/lookupquest` | MJ | `/questsearch [mot]` | Chercher une quête (identifiant, PNJ). |
| `/event` | `/gmevent` | MJ | `/event list \| /event start\|stop\|complete <événement>` | Événements dynamiques : liste, démarrage, arrêt. |
| `/instance` |  | MJ | `/instance list \| /instance reset [joueur]` | *(prévue)* Gérer les instances (prévue). |

## Modération

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/unmute` |  | modérateur | `/unmute <joueur\|login>` | Lever la sanction de chat d'un joueur. |
| `/mutes` |  | modérateur | `/mutes` | Sanctions de chat en cours. |
| `/unban` |  | admin | `/unban <login>` | Réactiver un compte banni. |
| `/bans` |  | modérateur | `/bans [mot]` | Comptes bannis ou verrouillés. |
| `/warn` |  | modérateur | `/warn <joueur> <message>` | Avertissement officiel à un joueur. |
| `/history` |  | modérateur | `/history <joueur\|login> [nombre]` | Historique de modération d'un joueur. |
| `/notify` |  | MJ | `/notify <message>` | Annonce système à tous les joueurs connectés. |
| `/gmw` | `/gmwhisper` | modérateur | `/gmw <joueur> <message>` | Message direct de l'équipe à un joueur. |
| `/csr` |  | admin | `/csr <joueur> <commande> [arguments]` | Exécuter une commande du shard pour le compte d'un joueur. |
| `/kick <player>` |  | modérateur | `/kick <player>` | Force-disconnect a player from the server. |
| `/ban <player> <reason>` |  | MJ | `/ban <player> <reason>` | Ban a player account from the server. |
| `/mute <player> <duration>` |  | modérateur | `/mute <player> <duration>` | Mute a player in chat for a duration. |
| `/announce <message>` |  | MJ | `/announce <message>` | Broadcast a message to all players on the shard. |
| `/uptime` |  | modérateur | `/uptime` | Temps de fonctionnement du serveur master (jours/heures/minutes/secondes). |
| `/snapshots` |  | MJ | `/snapshots` | Liste les 10 derniers instantanés d'un personnage (copies datées prises à chaque déconnexion). |
| `/restore` |  | MJ | `/restore` | Restaure un personnage depuis un instantané (/restore <personnage> <id>) : appliqué par le shard à sa prochaine connexion. |

## Serveur

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/serverinfo` |  | modérateur | `/serverinfo` | Démarrage, durée de fonctionnement, accès et message du jour. |
| `/motd` |  | joueur | `/motd` | Afficher le message du jour. |
| `/setmotd` |  | admin | `/setmotd <texte> \| /setmotd clear` | Changer le message du jour. |
| `/closed` |  | admin | `/closed [on\|off] [motif]` | Fermer ou rouvrir le serveur aux joueurs (maintenance). |
| `/saveall` |  | admin | `/saveall` | Sauvegarder tout de suite tous les joueurs du shard. |
| `/reload` |  | admin | `/reload config\|items\|quests\|zones` | *(prévue)* Recharger une partie de la configuration (prévue). |
| `/restart` |  | admin | `/restart <secondes> [motif]` | *(prévue)* Redémarrer le cluster après un compte à rebours (prévue). |

## Fenêtres

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/mail` |  | joueur | `/mail` | Toggle the Mail panel (read inbox, compose, attach items). |
| `/quest` | `/quests` | joueur | `/quest` | Toggle the Quest log panel. |
| `/rep` | `/reputation` | joueur | `/rep` | Toggle the Reputation panel (factions standing). |
| `/skills` | `/skill` | joueur | `/skills` | Toggle the Skill book panel (cooking, herbalism, etc.). |
| `/lfg` |  | joueur | `/lfg` | Toggle the Looking For Group panel. |
| `/arena` |  | joueur | `/arena` | Toggle the Arena panel (team list, queue, match results). |
| `/bg` |  | joueur | `/bg` | Toggle the BattleGround panel (queue, scoreboard). |
| `/pvp` |  | joueur | `/pvp` | Toggle the OutdoorPvP panel (zones, objectives, captures). |
| `/weather` |  | joueur | `/weather` | Toggle the Weather panel (zones, current state). |
| `/events` |  | joueur | `/events` | Toggle the Game Events panel (seasonal events, lunar gates). |
| `/guild` | `/guilds` | joueur | `/guild` | Toggle the Guild panel (members, ranks, bank). |
| `/ah` | `/auction` | joueur | `/ah` | Toggle the Auction House panel (browse, bid, post). |
| `/time` |  | joueur | `/time` | Affiche la date et l'heure du serveur (UTC). |

## Social

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/ticket` | `/gmticket` | joueur | `/ticket` | Toggle the GM Ticket panel (submit support ticket, read replies). |
| `/ignore <account_id>` |  | joueur | `/ignore <account_id>` | Add a player to the ignore list (or refresh list when no arg). |
| `/unignore <account_id>` |  | joueur | `/unignore <account_id>` | Remove a player from the ignore list. |
| `/who` |  | joueur | `/who` | List online players matching a filter. |
| `/report <player>` |  | joueur | `/report <player>` | Report a player for misconduct (creates GM ticket). |
| `/friend <player>` |  | joueur | `/friend <player>` | Add a player to friends list. |

## Jeu

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/trade` |  | joueur | `/trade` | Toggle the Trade window with the targeted player. |
| `/invite <player>` |  | joueur | `/invite <player>` | Invite a player to your party. |
| `/leave` |  | joueur | `/leave` | Leave the current party. |
| `/pkick <player>` |  | joueur | `/pkick <player>` | Kick a player from your party (party leader only). |

## Débogage

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/loot` |  | admin | `/loot` | Toggle the Loot Roll panel + Simulate button (debug). |
| `/sky info` | `/sky` | joueur | `/sky info` | Print current sky state (timeOfDay, sunDir, moonPhase, illumination) to client log. |
| `/sky time <hours>` |  | admin | `/sky time <hours>` | Override local time of day (debug preview, master state inchange). |
| `/sky moon <phase 0..15>` |  | admin | `/sky moon <phase 0..15>` | Override local lunar phase (debug preview, master state inchange). |
| `/packetlog status` |  | admin | `/packetlog status` | Affiche l'etat du PacketLog (active/desactive, capacite, taille courante). |
| `/packetlog dump <connId> <n>` |  | admin | `/packetlog dump <connId> <n>` | Dump on-demand des n derniers paquets RX/TX d'une connexion donnee (defaut 20). |
| `/packetlog dump_all <n>` |  | admin | `/packetlog dump_all <n>` | Dump on-demand des n derniers paquets RX/TX toutes connexions confondues (defaut 20). |

## Administration

| Commande | Alias | Rôle | Syntaxe | Description |
|---|---|---|---|---|
| `/shutdown <seconds|cancel> [reason]` |  | admin | `/shutdown <seconds\|cancel> [reason]` | Ordered cluster shutdown: announce, block new logins, ask every shard to save and stop, then stop the master. /shutdown cancel aborts the countdown. |
| `/promote <account_id> <role>` |  | admin | `/promote <account_id> <role>` | Promote/demote a target account to a given role. |
| `/settime <HH:MM>` |  | admin | `/settime <HH:MM>` | Fixe l'heure du jour (horloge monde serveur, broadcast a tous les clients). |
| `/pausetime <on|off>` |  | admin | `/pausetime <on\|off>` | Gele ou reprend l'horloge monde serveur. |
| `/settimescale <minutes reelles par jour>` |  | admin | `/settimescale <minutes reelles par jour>` | Vitesse du cycle jour/nuit (1..1440 ; 60 = 1 jour de jeu par heure reelle). |
