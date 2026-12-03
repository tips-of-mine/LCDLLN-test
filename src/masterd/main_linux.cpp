/// Minimal Linux TCP server entry point (M19.4). Uses NetServer (epoll); no game/DB logic.
/// M20.5: Auth/Register handlers wired via AuthRegisterHandler.
/// M33.2: PasswordResetHandler wired for password reset + email verification opcodes.

#include "src/masterd/migrations/MigrationRunner.h"
#include "src/shared/db/ConnectionPool.h"
#include "src/shared/db/DbHelpers.h"
#include "src/shared/metric/HealthEndpoint.h"
#include "src/shared/metric/PrometheusMetrics.h"
#include "src/shared/network/NetServer.h"
#include "src/shared/network/PacketLog.h"
#include "src/masterd/shards/ServerRegistry.h"
#include "src/masterd/handlers/shard/ShardRegisterHandler.h"
#include "src/masterd/shards/ShardRegistry.h"
#include "src/masterd/shards/ShardPlayerPresenceCache.h"
#include "src/masterd/world/ZoneNameRegistry.h"
#include "src/masterd/handlers/shard/ShardTicketHandler.h"
#include "src/masterd/handlers/shard/InstanceTransferHandler.h"
#include "src/masterd/handlers/group/GroupHandler.h"
#include "src/masterd/shards/ShardTransferRegistry.h"
#include "src/masterd/handlers/shard/ServerListHandler.h"
#include "src/shared/network/ProtocolV1Constants.h"
#include "src/shared/network/ShardPayloads.h"
#include "src/shared/core/StallGuard.h"
#include "src/masterd/ops/ClusterShutdown.h"
#include "src/masterd/mail/MailTransferService.h"
#include "src/masterd/handlers/auth/AuthRegisterHandler.h"
#include "src/masterd/account/AccountStore.h"
#include "src/masterd/account/InMemoryAccountStore.h"
#include "src/masterd/account/MysqlAccountStore.h"
#include "src/masterd/session/SessionManager.h"
#include "src/shared/security/RateLimitAndBan.h"
#include "src/shared/security/SecurityAuditLog.h"
#include "src/shared/security/SharedSecretPolicy.h"
#include "src/masterd/session/ConnectionSessionMap.h"
#include "src/masterd/handlers/password/PasswordResetStore.h"
#include "src/masterd/handlers/password/PasswordResetHandler.h"
#include "src/masterd/email/SmtpMailer.h"
#include "src/masterd/email/LocalizedEmail.h"
#include "src/masterd/handlers/terms/TermsRepository.h"
#include "src/masterd/handlers/terms/TermsHandler.h"
#include "src/masterd/handlers/character/CharacterCreateHandler.h"
#include "src/masterd/handlers/character/CharacterListHandler.h"
#include "src/masterd/handlers/character/CharacterDeleteHandler.h"
#include "src/masterd/handlers/character/CharacterSavePositionHandler.h"
#include "src/masterd/handlers/character/CharacterEnterWorldHandler.h"
#include "src/masterd/characters/CharacterOwnershipStore.h"
#include "src/masterd/characters/CharacterSnapshotStore.h"
#include <cstdlib>
#include "src/masterd/anniversary/AnniversaryService.h"
#include "src/masterd/anniversary/BirthdayEmailJob.h"
#include "src/masterd/jobs/MasterJobScheduler.h" // Roadmap-4 (2026-07-19)
#include "src/masterd/exploits/MysqlExploitStore.h"
#include "src/masterd/handlers/exploits/ExploitHandler.h"
#include "src/masterd/handlers/mapdiscovery/MapDiscoveryHandler.h"
#include "src/masterd/mapdiscovery/MysqlMapDiscoveryStore.h"
#include "src/masterd/handlers/dungeon/EnterDungeonHandler.h"
#include "src/masterd/handlers/chat/ChatRelayHandler.h"
#include "src/masterd/handlers/mail/MailHandler.h"
#include "src/masterd/mail/InMemoryMailStore.h"
#include "src/masterd/mail/MailManager.h"
#include "src/masterd/mail/MysqlMailStore.h"
#include "src/masterd/handlers/reputation/ReputationHandler.h"
#include "src/masterd/handlers/lunar/LunarHandler.h"
#include "src/masterd/handlers/worldclock/WorldClockHandler.h"
#include "src/masterd/handlers/admin/AdminCommandHandler.h"
#include "src/masterd/handlers/retired/RetiredGameplayHandler.h"
#include "src/masterd/admin/SlashCommandRegistry.h"
#include "src/masterd/admin/GmShardRelay.h"     // ADM.0
#include "src/masterd/admin/MasterGmCommands.h" // ADM.0
#include "src/shared/network/ChatPayloads.h" // Console /help /time /uptime (2026-07-18)
#include "src/shared/net/ChatSystem.h"
#include "src/masterd/account/AccountRoleService.h"
#include "src/masterd/handlers/cinematics/CinematicHandler.h"
#include "src/masterd/cinematics/InMemoryCinematicStore.h"
#include "src/masterd/cinematics/MysqlCinematicStore.h"
#include "src/masterd/reputation/MysqlReputationStore.h"
#include "src/masterd/reputation/ReputationManager.h"
#include "src/masterd/handlers/social/IgnoreListHandler.h"
#include "src/masterd/social/IgnoreList.h"
#include "src/masterd/social/MysqlIgnoreStore.h"
#include "src/masterd/handlers/gmtickets/GmTicketHandler.h"
#include "src/masterd/gmtickets/GmTicketSystem.h"
#include "src/masterd/gmtickets/MysqlGmTicketStore.h"
#include "src/masterd/session/SessionCharacterMap.h"

// Wave 5 Persistence phase 1 : stores DB pour Auction / Arena / GameEvents /
// Skills / OutdoorPvp.
// Wave 5 Persistence phase 2 : stores DB pour Guild / BattleGround / Loot.

#include "src/shared/core/Config.h"
#include "src/shared/core/Log.h"
#include "src/shared/core/LogConfig.h"

#include <csignal>
#include <chrono>
#include <ctime> // Console /time (2026-07-18)
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <mutex>
#include <vector>

namespace
{
	volatile sig_atomic_t g_quit = 0;
	bool g_net_stats = false;

	/// ETAPE5.3 — nombre de SIGINT/SIGTERM reçus et mode « arrêt ordonné sur signal »
	/// (master.shutdown.sigterm_delay_sec > 0) : le premier signal lance le compte à
	/// rebours (boucle principale), le second arrête immédiatement.
	volatile sig_atomic_t g_signalCount = 0;
	volatile sig_atomic_t g_orderedOnSignal = 0;

	void OnSignal(int)
	{
		if (g_signalCount < 100)
			g_signalCount = g_signalCount + 1;
		if (g_orderedOnSignal == 0 || g_signalCount >= 2)
			g_quit = 1;
	}

	constexpr std::string_view kServerVersion = "0.1.0";

	void PrintStartupBanner()
	{
		std::printf(
			"\n###############################################################\n"
			"#\n"
			"# Serveur\n"
			"# Les Chroniques De La Lune Noire\n"
			"# Version %.*s\n"
			"#\n"
			"###############################################################\n"
			"# Serveur ready\n"
			"###############################################################\n\n",
			static_cast<int>(kServerVersion.size()), kServerVersion.data());
		std::fflush(stdout);
		LOG_INFO(Server, "###############################################################");
		LOG_INFO(Server, "# Serveur — Les Chroniques De La Lune Noire — Version {}", kServerVersion);
		LOG_INFO(Server, "# Serveur ready");
		LOG_INFO(Server, "###############################################################");
	}

	/// Returns true if \a argv contains --net.stats (or -net.stats).
	bool ParseNetStatsFlag(int argc, char** argv)
	{
		for (int i = 1; i < argc; ++i)
			if (argv[i] != nullptr && (std::strcmp(argv[i], "--net.stats") == 0 || std::strcmp(argv[i], "-net.stats") == 0))
				return true;
		return false;
	}

	/// Logs a single line with network stats (throttled; do not call per packet).
	void LogNetworkStats(const engine::server::NetServerStats& s)
	{
		LOG_INFO(Net, "[NetServer] stats: conn_active={} conn_total={} handshake_ok={} handshake_fail={} bytes_in={} bytes_out={} pkt_in={} pkt_out={} pkt_dropped={}",
			s.connectionsActive, s.connectionsTotal, s.handshakeSuccess, s.handshakeFail,
			s.bytesIn, s.bytesOut, s.packetsIn, s.packetsOut, s.packetsDropped);
	}
}

int main(int argc, char** argv)
{
	LOG_DEBUG(Server, "[MAIN_SRV] boot start");
	LOG_DEBUG(Server, "[MAIN_SRV] avant config load");
	engine::core::Config config = engine::core::Config::Load("config.json", argc, argv);

	g_net_stats = ParseNetStatsFlag(argc, argv);

	// M45 — Construction centralisée des LogSettings (filtres bitmask, fichiers spécialisés
	// GM/Char/DBError/Packet/Custom, couleurs console, seuil fichier distinct).
	engine::core::LogSettings logSettings = engine::core::BuildLogSettingsFromConfig(config, "engine.log");
	engine::core::Log::Init(logSettings);

	// Config serveur dédiée (db/accounts/chat) : jamais livrée au client. Montée en
	// Docker sur master ET shard (un seul fichier source → plus de duplication du bloc db).
	if (!engine::core::Config::LoadServerConfig(config, "config"))
	{
		LOG_WARN(Server, "[master] config/server.config.json absent : repli sur clés inline éventuelles");
	}

	// Audit F6 : refus au boot si le secret HMAC partagé (utilisé pour signer les
	// tickets shard) est vide ou une valeur de dev connue committée dans le repo.
	// Placé tôt, avant toute ouverture de port réseau (server.Init plus bas).
	{
		const std::string shardSecret = config.GetString("shard.ticket_hmac_secret", "");
		if (engine::security::IsWeakSharedSecret(shardSecret) && !engine::security::DevSecretOverrideEnabled())
		{
			LOG_ERROR(Core, "[Boot] shard.ticket_hmac_secret vide ou par défaut : refus de démarrer. "
				"Définir un vrai secret, ou poser LCDLLN_ALLOW_DEV_SECRET=1 en développement.");
			engine::core::Log::Shutdown();
			return 1;
		}
	}

	LOG_INFO(Net, "[ServerMain] Linux TCP server starting...");

	if (!engine::server::MigrationRunnerRun(config))
	{
		LOG_ERROR(Core, "[ServerMain] Migrations failed, exiting");
		engine::core::Log::Shutdown();
		return 1;
	}

	engine::server::db::ConnectionPool dbPool;
	dbPool.Init(config);

	// M23.2 — DB query latency histogram for Prometheus. Observer set before any DB use.
	engine::server::DbLatencyHistogram dbLatencyHistogram;
	engine::server::db::SetDbLatencyObserver([&dbLatencyHistogram](int ms) { dbLatencyHistogram.Observe(ms); });

	LOG_DEBUG(Server, "[MAIN_SRV] avant ShardRegistry setup");
	engine::server::ShardRegistry shardRegistry;
	engine::server::ShardRegisterHandler shardRegisterHandler;
	shardRegisterHandler.SetShardRegistry(&shardRegistry);
	// Présence enrichie (web-portal) : cache alimenté par le tableau joueurs des
	// heartbeats v9, purgé quand un shard tombe (cf. SetShardDownCallback).
	engine::server::ShardPlayerPresenceCache playerPresenceCache;
	shardRegisterHandler.SetPlayerPresenceCache(&playerPresenceCache);
	// Présence enrichie : noms de région lus depuis les manifestes de zone (game/data).
	// Vide si les champs zone_numeric_id/display_name ne sont pas (encore) renseignés —
	// le portail retombe alors sur « Zone N ». Aucun nom inventé.
	engine::server::ZoneNameRegistry zoneNames;
	zoneNames.Load(config.GetString("paths.content", "game/data") + std::string("/zones"));
	LOG_INFO(Server, "[MAIN_SRV] ShardRegistry setup OK");

	engine::server::NetServer server;
	std::signal(SIGINT, OnSignal);
	std::signal(SIGTERM, OnSignal);

	engine::server::NetServerConfig netConfig;
	netConfig.maxConnections = static_cast<uint32_t>(config.GetInt("server.tcp.max_connections", 1000));
	netConfig.maxQueuedTxBytesPerConnection = static_cast<size_t>(config.GetInt("server.tcp.max_queued_tx_bytes", 262144));
	netConfig.workerThreadCount = static_cast<uint32_t>(config.GetInt("server.tcp.worker_threads", 4));
	netConfig.tlsCertPath = config.GetString("server.tls.cert", "");
	netConfig.tlsKeyPath = config.GetString("server.tls.key", "");
	netConfig.packetRatePerSec = static_cast<double>(config.GetInt("server.tcp.packet_rate_per_sec", 200));
	netConfig.packetBurst = static_cast<double>(config.GetInt("server.tcp.packet_burst", 400));
	double capKBps = config.GetDouble("server.bandwidth.max_bandwidth_per_player", -1.0);
	if (capKBps <= 0.0)
		capKBps = config.GetDouble("server.max_bandwidth_per_player", -1.0);
	if (capKBps <= 0.0)
	{
		// Default derived from current packet-rate limit: worst-case bytes/sec.
		const double derivedKBps = netConfig.packetRatePerSec
			* static_cast<double>(engine::network::kProtocolV1MaxPacketSize) / 1024.0;
		capKBps = std::max(derivedKBps, 1.0);
		// FIX.6 — INFO : le repli dérivé (packet_rate × taille max) est un défaut voulu ;
		// la clé est désormais renseignée dans les configs Docker.
		LOG_INFO(Net,
			"[ServerMain] server.bandwidth.max_bandwidth_per_player absent -> defaut derive {} KB/s",
			capKBps);
	}
	netConfig.maxBandwidthPerPlayerBytesPerSec = capKBps * 1024.0;
	LOG_INFO(Net,
		"[ServerMain] TX bandwidth cap per player (bytes/sec={})",
		static_cast<uint64_t>(netConfig.maxBandwidthPerPlayerBytesPerSec));
	netConfig.decodeFailureThreshold = static_cast<uint32_t>(config.GetInt("server.tcp.decode_failure_threshold", 5));
	netConfig.handshakeTimeoutSec = static_cast<uint32_t>(config.GetInt("server.tcp.handshake_timeout_sec", 10));
	netConfig.maxConnectionsPerIp = static_cast<uint32_t>(config.GetInt("server.tcp.max_connections_per_ip", 20));
	netConfig.maxAcceptsPerSec = config.GetDouble("server.tcp.accept_throttle_max_accepts_per_sec", 200.0);
	netConfig.handshakeFailuresBeforeDeny = static_cast<uint32_t>(config.GetInt("server.tcp.handshake_failures_before_deny", 5));
	netConfig.handshakeDenyDurationSec = static_cast<uint32_t>(config.GetInt("server.tcp.handshake_deny_duration_sec", 60));
	LOG_INFO(Net,
		"[ServerMain] DDoS connection throttle cfg (maxConnectionsPerIp={} maxAcceptsPerSec={} handshakeFailuresBeforeDeny={} handshakeDenyDurationSec={})",
		netConfig.maxConnectionsPerIp, netConfig.maxAcceptsPerSec,
		netConfig.handshakeFailuresBeforeDeny, netConfig.handshakeDenyDurationSec);

	uint16_t port = static_cast<uint16_t>(config.GetInt("server.tcp.port", 3840));
	LOG_INFO(Server, "[MAIN_SRV] config OK port={}", static_cast<unsigned>(port));
	LOG_INFO(Server, "[MAIN_SRV] avant NetServer::Init port={}", static_cast<unsigned>(port));
	bool initOk = server.Init(port, netConfig);
	LOG_INFO(Server, "[MAIN_SRV] NetServer::Init r={}", (int)initOk);
	if (!initOk)
	{
		LOG_ERROR(Net, "[ServerMain] NetServer Init failed");
		engine::core::Log::Shutdown();
		return 1;
	}

	// Wave 14 — PacketLog opt-in (debug RX/TX trace). Desactive par defaut.
	// Quand `server.debug.packetlog.enabled` = true, on instancie un ring
	// buffer de capacite `server.debug.packetlog.capacity` (defaut 512) qui
	// capture chaque paquet RX parse + chaque paquet TX enqueue. L'unique
	// pointeur garde la duree de vie via le NetServer (qui shutdown avant
	// la destruction de packetLogOpt en sortie de main).
	std::unique_ptr<engine::server::netdebug::PacketLog> packetLogOpt;
	const bool packetLogEnabled = config.GetBool("server.debug.packetlog.enabled", false);
	if (packetLogEnabled)
	{
		const int capacityCfg = static_cast<int>(config.GetInt("server.debug.packetlog.capacity", 512));
		const size_t capacity = capacityCfg > 0 ? static_cast<size_t>(capacityCfg) : 512u;
		packetLogOpt = std::make_unique<engine::server::netdebug::PacketLog>(capacity);
		server.SetPacketLog(packetLogOpt.get());
		LOG_INFO(Net, "[PacketLog] enabled (capacity={})", capacity);
	}

	engine::server::SessionManager sessionManager;
	sessionManager.SetConfig(engine::server::SessionManager::LoadConfig(config));
	LOG_INFO(Net, "[ServerMain] SessionManager configured");

	engine::server::RateLimitAndBan rateLimit;
	rateLimit.SetConfig(engine::server::RateLimitAndBan::LoadConfig(config));
	LOG_INFO(Net, "[ServerMain] RateLimitAndBan configured");

	engine::server::SecurityAuditLog auditLog;
	// FIX.4 — défaut sous logs/ : en Docker c'est le volume ./data/logs/master, le journal
	// de sécurité survit donc à la recréation du conteneur (avant : /app/security_audit.log,
	// perdu à chaque `docker compose up`). spdlog crée le dossier s'il manque.
	std::string auditPath = config.GetString("security.audit_log_path", "logs/security_audit.log");
	size_t rotationMb = static_cast<size_t>(std::max(static_cast<int64_t>(0), config.GetInt("log.rotation_size_mb", 10)));
	int retentionDays = static_cast<int>(config.GetInt("log.retention_days", 7));
	if (auditLog.Init(auditPath, rotationMb, retentionDays))
		LOG_INFO(Net, "[ServerMain] SecurityAuditLog opened: {}", auditPath);
	else
		LOG_WARN(Net, "[ServerMain] SecurityAuditLog Init failed (path={})", auditPath);

	// M33.2: SMTP config + password reset / email verification stores.
	engine::server::SmtpConfig smtpConfig = engine::server::SmtpConfig::Load(config, "config.json");
	// Répertoire des templates email HTML (depuis paths.content dans config.json)
	{
		const std::string contentPath = config.GetString("paths.content", "game/data");
		engine::server::SetEmailTemplateDir(contentPath);
		LOG_INFO(Net, "[ServerMain] email template dir: {}", contentPath);
	}
	{
		const bool smtpReady = !smtpConfig.host.empty() && smtpConfig.port != 0;
		const std::string smtpDedicatedLog = config.GetString("log.subsystem_files.Smtp", "");
		if (smtpReady)
		{
			LOG_WARN(Server,
				"[SMTP] Courrier activé : {}:{} (STARTTLS={}, AUTH={}). Traces détaillées : sous-système « Smtp » "
				"(log.level=Info ou Debug) ; fichier dédié : {}",
				smtpConfig.host,
				static_cast<unsigned>(smtpConfig.port),
				smtpConfig.use_starttls ? "oui" : "non",
				smtpConfig.user.empty() ? "non" : "oui",
				smtpDedicatedLog.empty() ? std::string("(désactivé — tout dans le log principal)") : smtpDedicatedLog);
		}
		else
		{
			LOG_WARN(Server,
				"[SMTP] Courrier désactivé (hôte/port absents ou fichier secrets illisible) — pas d’envoi reset / vérification e-mail / CGU.");
		}
	}
	engine::server::PasswordResetStore passwordResetStore;
	engine::server::PasswordResetHandler passwordResetHandler;

	engine::server::InMemoryAccountStore accountStoreMem;
	engine::server::MysqlAccountStore accountStoreMysql(&dbPool);
	engine::server::AccountStore* accountStore = nullptr;
	if (dbPool.IsInitialized())
	{
		accountStore = &accountStoreMysql;
		LOG_INFO(Auth, "[ServerMain] AccountStore: MySQL (accounts persistés)");
	}
	else
	{
		accountStore = &accountStoreMem;
		LOG_WARN(Auth, "[ServerMain] AccountStore: mémoire uniquement (pool MySQL indisponible — comptes non persistés)");
	}
	engine::server::AuthRegisterHandler authHandler;
	authHandler.SetServer(&server);
	authHandler.SetAccountStore(accountStore);
	authHandler.SetSessionManager(&sessionManager);
	authHandler.SetRateLimitAndBan(&rateLimit);
	authHandler.SetSecurityAuditLog(&auditLog);
	authHandler.SetPasswordResetStore(&passwordResetStore);
	authHandler.SetSmtpConfig(&smtpConfig);
	engine::server::ConnectionSessionMap connSessionMap;
	authHandler.SetConnectionSessionMap(&connSessionMap);

	engine::server::TermsRepository termsRepository;
	termsRepository.Init(config, &dbPool);
	engine::server::TermsHandler termsHandler;
	termsHandler.SetServer(&server);
	termsHandler.SetSessionManager(&sessionManager);
	termsHandler.SetConnectionSessionMap(&connSessionMap);
	termsHandler.SetAccountStore(accountStore);
	termsHandler.SetTermsRepository(&termsRepository);
	termsHandler.SetSmtpConfig(&smtpConfig);

	engine::server::CharacterCreateHandler characterCreateHandler;
	characterCreateHandler.SetServer(&server);
	characterCreateHandler.SetSessionManager(&sessionManager);
	characterCreateHandler.SetConnectionSessionMap(&connSessionMap);
	characterCreateHandler.SetConnectionPool(&dbPool);
	characterCreateHandler.SetConfig(&config);

	engine::server::CharacterListHandler characterListHandler;
	characterListHandler.SetServer(&server);
	characterListHandler.SetSessionManager(&sessionManager);
	characterListHandler.SetConnectionSessionMap(&connSessionMap);
	characterListHandler.SetConnectionPool(&dbPool);

	engine::server::CharacterDeleteHandler characterDeleteHandler;
	characterDeleteHandler.SetServer(&server);
	characterDeleteHandler.SetSessionManager(&sessionManager);
	characterDeleteHandler.SetConnectionSessionMap(&connSessionMap);
	characterDeleteHandler.SetConnectionPool(&dbPool);

	engine::server::CharacterSavePositionHandler characterSavePositionHandler;
	characterSavePositionHandler.SetServer(&server);
	characterSavePositionHandler.SetSessionManager(&sessionManager);
	characterSavePositionHandler.SetConnectionSessionMap(&connSessionMap);
	characterSavePositionHandler.SetConnectionPool(&dbPool);

	// Phase 4 chat — mapping connId → (character_id, character_name) pour sender display + whisper target.
	engine::server::SessionCharacterMap sessionCharMap;
	// Lot 3.4 — groupes tenus par le master (déclaré ici : les fermetures de session
	// ci-dessous marquent les membres hors ligne).
	engine::server::GroupHandler groupHandler;
	// Marque hors ligne le personnage de \p connId (avant son retrait de sessionCharMap).
	auto markGroupOffline = [&sessionCharMap, &groupHandler](uint32_t connId) {
		if (const auto info = sessionCharMap.GetByConnId(connId))
			groupHandler.OnOffline(info->characterId);
	};

	// ETAPE5.3 (chantier 5.4) — arrêt ordonné du cluster (/shutdown, ou SIGTERM si
	// master.shutdown.sigterm_delay_sec > 0). Tant qu'il est en cours, tickets de shard et
	// entrées en jeu sont refusés ; la boucle principale exécute annonces, arrêt des shards
	// et sortie (ClusterShutdown::Tick).
	engine::server::ClusterShutdown clusterShutdown(config.GetDouble("master.shutdown.drain_sec", 15.0));
	const int64_t sigtermShutdownDelaySec = std::clamp<int64_t>(config.GetInt("master.shutdown.sigterm_delay_sec", 0), 0, 3600);
	g_orderedOnSignal = sigtermShutdownDelaySec > 0 ? 1 : 0;

	// Fix duplicate-login : quand SessionManager::Close fire (notamment via la policy
	// KickExisting), on cascade la fermeture : trouver le connId du client kicke,
	// fermer sa TCP master + nettoyer ConnectionSessionMap + SessionCharacterMap.
	// Sans ce hook, le client garde sa connexion master + shard alive et peut jouer
	// le meme personnage en parallele du nouveau client (cf. bug observe avec deux
	// IP differentes sur account_id=1).
	// FIX.5 — connexions TCP déjà fermées qui portent encore une session (la session survit
	// à la fermeture : fenêtre de reconnexion). Sert à nommer correctement le remplacement
	// d'une session par une nouvelle auth du même compte (ReplacedByReauth, pas un kick).
	// Alimenté par le ConnectionClosedHandler plus bas ; une entrée disparaît quand la
	// session de cette connexion est fermée (cascade ci-dessous).
	std::mutex closedSessionConnsMutex;
	std::unordered_set<uint32_t> closedSessionConns;
	sessionManager.SetSessionConnectionOpenHook(
		[&connSessionMap, &closedSessionConns, &closedSessionConnsMutex](uint64_t existingSessionId) -> bool
		{
			auto connId = connSessionMap.FindConnIdForSession(existingSessionId);
			if (!connId)
				return false;
			std::lock_guard<std::mutex> lock(closedSessionConnsMutex);
			return closedSessionConns.count(*connId) == 0;
		});

	sessionManager.SetOnSessionClosed(
		[&server, &connSessionMap, &sessionCharMap, &closedSessionConns, &closedSessionConnsMutex, &markGroupOffline](uint64_t sessionId, uint64_t accountId,
			engine::server::SessionCloseReason reason)
		{
			(void)accountId;
			auto oldConn = connSessionMap.FindConnIdForSession(sessionId);
			if (!oldConn)
				return;
			bool alreadyClosed = false;
			{
				std::lock_guard<std::mutex> lock(closedSessionConnsMutex);
				alreadyClosed = closedSessionConns.erase(*oldConn) != 0;
			}
			if (reason == engine::server::SessionCloseReason::ReplacedByReauth || alreadyClosed)
			{
				// FIX.5 — connexion déjà fermée : simple nettoyage, rien à couper.
				LOG_DEBUG(Net, "[SessionManager] session remplacee (connId={} deja fermee, sessionId={}, reason={})",
					*oldConn, sessionId, engine::server::SessionCloseReasonToString(reason));
			}
			else
			{
				LOG_INFO(Net,
					"[SessionManager] cascading close : connId={} sessionId={} reason={}",
					*oldConn, sessionId, engine::server::SessionCloseReasonToString(reason));
				server.CloseConnection(*oldConn,
					engine::server::DisconnectReason::KickedByDuplicateLogin);
			}
			connSessionMap.Remove(*oldConn);
			markGroupOffline(*oldConn);
			sessionCharMap.Remove(*oldConn);
		});

	// Compteur /status fluide : NetServer ne notifie pas l'application des
	// deconnexions. Sans ce hook, un joueur restait compte dans SessionCharacterMap
	// jusqu'a l'expiration de sa session (~120s via HeartbeatTimeout) alors que sa
	// TCP etait deja tombee. On retire son binding character des la fermeture de la
	// connexion ; la session elle-meme garde son cycle de vie normal (fenetre de
	// reconnexion + watchdog connSessionMap.CollectExpired inchanges). sessionCharMap
	// .Remove est idempotent : un retrait ulterieur par le watchdog ou le hook
	// SetOnSessionClosed est sans effet.
	server.SetConnectionClosedHandler(
		[&sessionCharMap, &connSessionMap, &closedSessionConns, &closedSessionConnsMutex, &markGroupOffline](uint32_t connId,
			engine::server::DisconnectReason /*reason*/)
		{
			markGroupOffline(connId);
			sessionCharMap.Remove(connId);
			// FIX.5 — mémorise la fermeture si la connexion porte encore une session.
			if (connSessionMap.GetSessionId(connId).has_value())
			{
				std::lock_guard<std::mutex> lock(closedSessionConnsMutex);
				closedSessionConns.insert(connId);
			}
		});

	// Protection in-world contre le double-login : si un compte est deja en jeu
	// (EnterWorld valide), une seconde authentification du meme compte est refusee
	// au lieu de kicker le joueur en place. CreateSession interroge ce hook sur
	// detection de duplicate-login. Chaine de resolution :
	//   existingSessionId -> connId (ConnectionSessionMap::FindConnIdForSession)
	//                     -> SessionCharacterMap::GetByConnId : present == en jeu.
	// Si la session existante n'est PAS en jeu (auth pre-monde transitoire, ex. le
	// double-auth du flux de connexion client), le hook renvoie false et la policy
	// KickExisting habituelle s'applique : le flux client n'est pas casse.
	sessionManager.SetSessionInWorldHook(
		[&connSessionMap, &sessionCharMap](uint64_t existingSessionId) -> bool
		{
			auto connId = connSessionMap.FindConnIdForSession(existingSessionId);
			if (!connId)
				return false;
			return sessionCharMap.GetByConnId(*connId).has_value();
		});

	engine::server::CharacterEnterWorldHandler characterEnterWorldHandler;
	characterEnterWorldHandler.SetServer(&server);
	characterEnterWorldHandler.SetSessionManager(&sessionManager);
	characterEnterWorldHandler.SetConnectionSessionMap(&connSessionMap);
	characterEnterWorldHandler.SetSessionCharacterMap(&sessionCharMap);
	characterEnterWorldHandler.SetConnectionPool(&dbPool);
	// TA.3 — pousse l'admission (account_id, character_id) au shard a chaque EnterWorld
	// reussi, via la connexion TCP long-vivante etablie par ShardToMasterClient et la
	// connId memorisee par ShardRegisterHandler::SetShardConnection.
	characterEnterWorldHandler.SetShardRegistry(&shardRegistry);
	// v1.0.146 — transferts entre shards (cartes instanciées sur le shard d'instances).
	engine::server::ShardTransferRegistry shardTransfers;
	characterEnterWorldHandler.SetTransferRegistry(&shardTransfers);
	engine::server::InstanceTransferHandler instanceTransferHandler;
	instanceTransferHandler.SetServer(&server);
	instanceTransferHandler.SetShardRegistry(&shardRegistry);
	instanceTransferHandler.SetSessionCharacterMap(&sessionCharMap);
	instanceTransferHandler.SetTransferRegistry(&shardTransfers);
	// Lot 3.4 — groupes tenus par le master (visibles d'un shard à l'autre).
	groupHandler.SetServer(&server);
	groupHandler.SetShardRegistry(&shardRegistry);
	characterEnterWorldHandler.SetPresenceCallback(
		[&groupHandler](uint64_t characterId, uint64_t accountId, const std::string& name, uint32_t shardId) {
			groupHandler.OnPresence(characterId, accountId, name, shardId);
		});

	// M100.44 — handler des portails de donjon (Phase 11). Câble les
	// opcodes 197/198 réservés par M100.43 : INSERT dans dungeon_instances
	// (migration 0063) + renvoi de l'instanceId créé.
	engine::server::EnterDungeonHandler enterDungeonHandler;
	enterDungeonHandler.SetServer(&server);
	enterDungeonHandler.SetSessionManager(&sessionManager);
	enterDungeonHandler.SetConnectionSessionMap(&connSessionMap);
	enterDungeonHandler.SetConnectionPool(&dbPool);

	// Chat MVP — handler de relais des messages chat (broadcast à toutes les sessions actives).
	engine::server::ChatRelayHandler chatRelayHandler;
	chatRelayHandler.SetServer(&server);
	chatRelayHandler.SetSessionManager(&sessionManager);
	chatRelayHandler.SetConnectionSessionMap(&connSessionMap);
	chatRelayHandler.SetSessionCharacterMap(&sessionCharMap);
	chatRelayHandler.SetAccountStore(accountStore);
	// Phase 5.1 — pool DB pour le routage guild (SQL guild_members).
	chatRelayHandler.SetConnectionPool(&dbPool);
	// Phase 2 CMANGOS.01 — sanitizer + gate (chat hardening).
	{
		engine::server::chat::ChatSanitizerConfig sanCfg;
		sanCfg.maxMessageBytes = static_cast<size_t>(std::max<int64_t>(
			16, config.GetInt("chat.sanitizer.max_message_bytes", 255)));
		sanCfg.stripZeroWidth = config.GetBool("chat.sanitizer.strip_zero_width", true);
		chatRelayHandler.SetSanitizerConfig(sanCfg);

		engine::server::chat::ChatGateConfig gateCfg;
		gateCfg.floodWindowMs = static_cast<uint64_t>(std::max<int64_t>(
			0, config.GetInt("chat.gate.flood_window_ms", 5000)));
		gateCfg.floodMaxMessages = static_cast<size_t>(std::max<int64_t>(
			1, config.GetInt("chat.gate.flood_max_messages", 5)));
		gateCfg.maxTrackedAccounts = static_cast<size_t>(std::max<int64_t>(
			0, config.GetInt("chat.gate.max_tracked_accounts", 4096)));
		chatRelayHandler.Gate().Reconfigure(gateCfg);
		chatRelayHandler.Gate().WireProduction(&dbPool, accountStore);
		LOG_INFO(Net, "[ServerMain] ChatGate configured (window={}ms max={}/win) (CMANGOS.01)",
			gateCfg.floodWindowMs, gateCfg.floodMaxMessages);
	}

	// CMANGOS.18 (Phase 3.18 step 3) — Mail wire server.
	// Wave 10 : on instancie les deux stores (Mysql + InMemory) et on
	// branche le MailManager sur celui qui est disponible. En production
	// (DB pool initialise) c'est MysqlMailStore et les mails persistent ;
	// en mode no-DB (dev local, tests integration sans MySQL) on retombe
	// sur InMemoryMailStore — la mailbox reste fonctionnelle pour la
	// session courante mais ne survit pas a un reboot.
	engine::server::mail::MysqlMailStore mailStoreDb(&dbPool);
	// ETAPE5.6 — transferts d'or des courriers (deux phases master / shard).
	engine::server::MailTransferService mailTransfers(&dbPool);
	engine::server::mail::InMemoryMailStore mailStoreMem;
	engine::server::mail::IMailStore* mailStoreActive = nullptr;
	if (mailStoreDb.IsAvailable())
	{
		mailStoreActive = &mailStoreDb;
		LOG_INFO(Net, "[ServerMain] MailStore : MySQL-backed (Wave 10)");
	}
	else
	{
		mailStoreActive = &mailStoreMem;
		LOG_WARN(Net, "[ServerMain] MailStore : in-memory fallback (DB unavailable, mails will not persist)");
	}
	engine::server::mail::MailManager mailManager(mailStoreActive);
	engine::server::MailHandler mailHandler;
	mailHandler.SetMailManager(&mailManager);
	mailHandler.SetServer(&server);

	// Anniversaires (spec 2026-07-18) — exploits fidélité/naissance + courrier
	// cadeau le jour J. Branché sur l'EnterWorld (déclaré plus haut) une fois
	// le store mail résolu (MySQL ou in-memory). En mode no-DB, le store
	// d'exploits est indisponible et le service devient un no-op silencieux.
	engine::server::MysqlExploitStore exploitStore(&dbPool);
	engine::server::AnniversaryService anniversaryService;
	anniversaryService.SetDependencies(&dbPool, &exploitStore, mailStoreActive);
	characterEnterWorldHandler.SetAnniversaryService(&anniversaryService);
	// ETAPE5.3 — pas de nouvelle entrée en jeu pendant un arrêt ordonné.
	characterEnterWorldHandler.SetAdmissionBlockedProvider([&clusterShutdown]() { return clusterShutdown.AdmissionsBlocked(); });

	// SP2 — handler de lecture « liste de mes exploits » (opcode 206) pour
	// l'onglet Exploits de la fenêtre F1 (et tout futur écran d'exploits).
	engine::server::ExploitHandler exploitHandler;
	exploitHandler.SetServer(&server);
	exploitHandler.SetSessionManager(&sessionManager);
	exploitHandler.SetConnectionSessionMap(&connSessionMap);
	exploitHandler.SetStore(&exploitStore);
	exploitHandler.SetSessionCharacterMap(&sessionCharMap); // lore v1.0.114 — portée personnage

	// Carte à découvrir (opcodes 208/209 lecture paginée, 210 fusion) : cases
	// révélées par personnage, table character_map_discovery (migration 0076).
	engine::server::MysqlMapDiscoveryStore mapDiscoveryStore(&dbPool);
	engine::server::MapDiscoveryHandler mapDiscoveryHandler;
	mapDiscoveryHandler.SetServer(&server);
	mapDiscoveryHandler.SetSessionManager(&sessionManager);
	mapDiscoveryHandler.SetConnectionSessionMap(&connSessionMap);
	mapDiscoveryHandler.SetSessionCharacterMap(&sessionCharMap);
	mapDiscoveryHandler.SetStore(&mapDiscoveryStore);
	LOG_INFO(Net, "[ServerMain] AnniversaryService branché (exploits DB {})",
		exploitStore.IsAvailable() ? "OK" : "INDISPONIBLE — no-op");

	// Anniversaires (extension e-mail) — vœux SMTP personnalisés le jour J,
	// SANS connexion du joueur (ré-invitation). Tick périodique dans la
	// boucle principale ; garde annuelle kind='birthday_email' (0074).
	engine::server::BirthdayEmailJob birthdayEmailJob;
	birthdayEmailJob.SetDependencies(&dbPool, &exploitStore, &smtpConfig);

	// Roadmap-4 (2026-07-19) — registre des jobs périodiques du master.
	// Chaque futur job (relances, résumés…) s'enregistre ici au lieu
	// d'ajouter un bloc « if (now - last >= interval) » à la boucle.
	engine::server::MasterJobScheduler jobScheduler;
	// E-mail d'anniversaire : réévalue l'heure LOCALE des comptes fêtés
	// (envoi dès 7 h chez le joueur) ; interne 1x/jour par compte (garde).
	jobScheduler.Register("birthday_email", std::chrono::minutes(10),
		[&birthdayEmailJob] { birthdayEmailJob.Tick(); });
	// Purge des courriers expirés et supprimés (pièces jointes comprises —
	// l'expiration vaut disparition). No-op propre en mode no-DB.
	// ETAPE5.6 — l'or en dépôt des courriers expirés est d'abord rendu à l'expéditeur
	// (character_mailbox, idempotent), puis les courriers sont purgés.
	jobScheduler.Register("mail_purge", std::chrono::hours(1),
		[&mailStoreDb, &mailTransfers]
		{
			const uint64_t nowMs = static_cast<uint64_t>(
				std::chrono::duration_cast<std::chrono::milliseconds>(
					std::chrono::system_clock::now().time_since_epoch()).count());
			const size_t refunded = mailTransfers.RefundExpiredMails(nowMs);
			if (refunded > 0)
				LOG_INFO(Net, "[ServerMain] ETAPE5.6 or rendu pour {} courrier(s) expiré(s)", refunded);
			(void)mailStoreDb.PurgeExpired(nowMs);
		});
	jobScheduler.LogRegistered();
	mailHandler.SetSessionManager(&sessionManager);
	mailHandler.SetConnectionSessionMap(&connSessionMap);
	// ETAPE5.6 — or joint à un courrier en deux phases (mail_transfers, migration 0082).
	mailHandler.SetGoldTransfer(&mailTransfers, &sessionCharMap, &shardRegistry);
	LOG_INFO(Net, "[ServerMain] MailHandler configured (CMANGOS.18 step 3)");

	// Système A (master status-machine Quest, opcodes 59-67) retiré — Cleanup
	// 2026-07-02. Remplacé par le système B (shard, data-driven). Voir
	// docs/superpowers/specs/2026-07-02-quest-cleanup-systeme-a-design.md

	// CMANGOS.25 (Phase 3.25 step 3+4) — IgnoreList wire server.
	// Le store DB est instancie seulement si dbPool est dispo (sinon mode no-DB :
	// le manager prend un store nul -> opErr toujours NotIgnored, ce qui est
	// coherent avec le ticket : feature desactivee silencieusement en mode degrade).
	// Le manager est aussi cable sur ChatRelayHandler pour le filter whisper/chat.
	engine::server::social::MysqlIgnoreStore ignoreStore(&dbPool);
	engine::server::social::IgnoreListManager ignoreManager(&ignoreStore);
	engine::server::IgnoreListHandler ignoreListHandler;
	if (dbPool.IsInitialized())
	{
		ignoreListHandler.SetManager(&ignoreManager);
		ignoreListHandler.SetServer(&server);
		ignoreListHandler.SetSessionManager(&sessionManager);
		ignoreListHandler.SetConnectionSessionMap(&connSessionMap);
		// Cable le manager sur ChatRelayHandler pour le filter ignore lors des whispers.
		chatRelayHandler.SetIgnoreManager(&ignoreManager);
		LOG_INFO(Net, "[ServerMain] IgnoreListHandler configured + ChatRelayHandler ignore filter armed (CMANGOS.25 step 3+4)");
	}
	else
	{
		LOG_WARN(Net, "[ServerMain] IgnoreListHandler skipped (DB pool unavailable)");
	}

	// CMANGOS.32 (Phase 5.32 step 3+4) — GmTickets wire server.
	// Le system in-memory est l'autorite runtime des tickets ouverts. Le store
	// MySQL sert de persistance audit (et future reload au login). En mode
	// no-DB on garde le system mais on saute le store : la perte au reboot
	// est acceptable pour cette MVP (le client redemandera la liste).
	engine::server::gmtickets::GmTicketSystem gmTicketSystem;
	engine::server::gmtickets::MysqlGmTicketStore gmTicketStore(&dbPool);
	engine::server::GmTicketHandler gmTicketHandler;
	gmTicketHandler.SetSystem(&gmTicketSystem);
	gmTicketHandler.SetServer(&server);
	gmTicketHandler.SetSessionManager(&sessionManager);
	gmTicketHandler.SetConnectionSessionMap(&connSessionMap);
	if (dbPool.IsInitialized())
	{
		gmTicketHandler.SetStore(&gmTicketStore);
		LOG_INFO(Net, "[ServerMain] GmTicketHandler configured with DB store (CMANGOS.32 step 3+4)");
	}
	else
	{
		LOG_WARN(Net, "[ServerMain] GmTicketHandler running in no-DB mode (no persistence)");
	}

	// CMANGOS.24 (Phase 3.24 step 3+4) — Reputation wire server.
	// Le manager in-memory est l'autorite runtime des reputations + spillover.
	// Le store MySQL sert de persistance (et de source de verite pour la
	// REPUTATION_LIST_REQUEST en V1, cf. ReputationHandler::HandleListRequest).
	// En mode no-DB, la liste retournee au client est vide (le manager n'expose
	// pas d'iteration directe sur les factions d'un account en V1).
	engine::server::reputation::ReputationManager reputationManager;
	engine::server::reputation::MysqlReputationStore reputationStore(&dbPool);
	engine::server::ReputationHandler reputationHandler;
	reputationHandler.SetManager(&reputationManager);
	reputationHandler.SetServer(&server);
	reputationHandler.SetSessionManager(&sessionManager);
	reputationHandler.SetConnectionSessionMap(&connSessionMap);
	if (dbPool.IsInitialized())
	{
		reputationHandler.SetStore(&reputationStore);
		LOG_INFO(Net, "[ServerMain] ReputationHandler configured with DB store (CMANGOS.24 step 3+4)");
	}
	else
	{
		LOG_WARN(Net, "[ServerMain] ReputationHandler running in no-DB mode (List will return empty)");
	}

	// CMANGOS.30 (Phase 5.30 step 3+4) — CinematicHandler. Le master pousse une
	// cinematic au client (intro, fin de quete, etc.) via PushCinematic. Les
	// opcodes 109 (Ack) et 111 (Skip) sont dispatches au handler ; les
	// responses 110/112 sont emises par le handler. La push notification 108
	// est emise par d'autres handlers (Quest reward, etc.) via
	// CinematicHandler::PushCinematic. V1 : pas de tracking server-side.
	engine::server::CinematicHandler cinematicHandler;
	cinematicHandler.SetServer(&server);
	cinematicHandler.SetSessionManager(&sessionManager);
	cinematicHandler.SetConnectionSessionMap(&connSessionMap);
	LOG_INFO(Net, "[ServerMain] CinematicHandler configured (CMANGOS.30 step 3+4, push-only)");

	// Wave 11 — CinematicStore : DB-backed si pool dispo, fallback in-memory sinon.
	// Permet de tracker quelles cutscenes un account a deja vues (futur :
	// skip intro a la 2e session). Le store survit au handler car les deux
	// objets sont locaux a main et detruits dans le meme scope.
	engine::server::cinematics::MysqlCinematicStore cinematicStoreDb(&dbPool);
	engine::server::cinematics::InMemoryCinematicStore cinematicStoreInMem;
	engine::server::cinematics::ICinematicStore* cinematicStore = nullptr;
	if (cinematicStoreDb.IsAvailable())
	{
		cinematicStore = &cinematicStoreDb;
		LOG_INFO(Net, "[CinematicStore] MySQL-backed (Wave 11)");
	}
	else
	{
		cinematicStore = &cinematicStoreInMem;
		LOG_WARN(Net, "[CinematicStore] in-memory fallback - cinematic 'seen' state will not persist this session");
	}
	cinematicHandler.SetCinematicStore(cinematicStore);

	// Phase 5 step 3+4 Lunar — LunarHandler : etat lunaire authoritative
	// (16 phases, cycle 14 jours reels, deterministe depuis epoch). Tick
	// periodique (5 min) detecte changement de phase et push broadcast.
	// Pas de Subscribe : la lune est globale.
	engine::server::LunarHandler lunarHandler;
	lunarHandler.SetServer(&server);
	lunarHandler.SetSessionManager(&sessionManager);
	lunarHandler.SetConnectionSessionMap(&connSessionMap);

	// Wave 4 polish (Phase 5 Lunar) -- externalisation des parametres du
	// cycle dans config.json (cles world.lunar.*). Defaults identiques
	// aux constantes hardcodees existantes (cycle_start = 2026-01-01 UTC,
	// duration = 14 jours reels). Lecture en int64_t depuis Config (cf.
	// src/shared/core/Config.h) puis cast en uint64_t (les valeurs sont
	// toujours positives). Doit etre appele AVANT le boot Tick pour que
	// le premier broadcast utilise les bons parametres.
	{
		const int64_t kDefaultCycleStartMs = 1767225600000ll;
		const int64_t kDefaultCycleDurMs   = 1209600000ll;
		const int64_t cfgStartMs = config.GetInt(
			"world.lunar.cycle_start_unix_ms", kDefaultCycleStartMs);
		const int64_t cfgDurMs   = config.GetInt(
			"world.lunar.cycle_duration_ms", kDefaultCycleDurMs);
		const uint64_t cycleStartMs = (cfgStartMs > 0)
			? static_cast<uint64_t>(cfgStartMs)
			: static_cast<uint64_t>(kDefaultCycleStartMs);
		const uint64_t cycleDurMs   = (cfgDurMs   > 0)
			? static_cast<uint64_t>(cfgDurMs)
			: static_cast<uint64_t>(kDefaultCycleDurMs);
		lunarHandler.SetCycleParams(cycleStartMs, cycleDurMs);
		LOG_INFO(Net, "[ServerMain] Lunar cycle config : start={}ms duration={}ms",
			static_cast<unsigned long long>(cycleStartMs),
			static_cast<unsigned long long>(cycleDurMs));
	}

	// FIX.5 — la durée ci-dessus ne sert que si l'horloge monde n'est PAS branchée
	// (repli temps réel). Une fois branchée (plus bas), la période vient de
	// game.worldclock.lunar_period_game_days (16 jours de jeu par défaut) : l'ancien
	// message « cycle 14j » laissait croire à une incohérence avec la réponse client.
	LOG_INFO(Net, "[ServerMain] LunarHandler configured (Phase 5 Lunar, 16 phases ; periode = horloge monde une fois branchee)");


	// Phase 3 step 1 WorldClock — WorldClockHandler : etat horloge monde
	// authoritative master (epoch, time scale, offset, pause). Etat MUTABLE
	// (contrairement a la lune stateless) modifiable au runtime via commandes
	// admin (/settime, /pausetime, /timescale) ; chaque mutation broadcast 205.
	// Pas de Subscribe : l'horloge est globale.
	engine::server::WorldClockHandler worldClockHandler;
	worldClockHandler.SetServer(&server);
	worldClockHandler.SetSessionManager(&sessionManager);
	worldClockHandler.SetConnectionSessionMap(&connSessionMap);

	// Parametres boot lus depuis config.json (cles game.worldclock.*). Defaults
	// identiques aux defaults WorldClockParams (epoch 2026-01-01 UTC, 60 min
	// reelles/jour de jeu, periode lunaire 16 jours de jeu). Doit etre appele
	// AVANT le premier HandlePacket.
	{
		engine::world::WorldClockParams wcParams;
		wcParams.epochRefUnixMs = static_cast<uint64_t>(
			config.GetInt("game.worldclock.epoch_ms", 1767225600000ll));
		wcParams.timeScaleRealMinPerDay = static_cast<float>(
			config.GetDouble("game.worldclock.timescale_real_min_per_day", 60.0));
		wcParams.lunarPeriodGameSec =
			config.GetDouble("game.worldclock.lunar_period_game_days", 16.0) * 86400.0;
		worldClockHandler.Configure(wcParams);
		LOG_INFO(Net, "[ServerMain] WorldClock config : epoch={}ms timeScale={:.2f}min/jour lunarPeriod={:.0f}s",
			static_cast<unsigned long long>(wcParams.epochRefUnixMs),
			wcParams.timeScaleRealMinPerDay, wcParams.lunarPeriodGameSec);
	}
	LOG_INFO(Net, "[ServerMain] WorldClockHandler configured (Phase 3 WorldClock, opcodes 203-205)");

	// Unification lunaire <-> horloge monde : branche l'horloge sur le LunarHandler
	// pour que la phase lunaire derive du temps de JEU (GameSeconds + periode
	// lunaire en secondes de jeu) au lieu du temps reel. Doit etre fait apres
	// l'instanciation des deux handlers (lunarHandler ci-dessus, worldClockHandler
	// juste au-dessus). Si non branche, le LunarHandler retombe sur le temps reel.
	lunarHandler.SetWorldClock(&worldClockHandler);
	LOG_INFO(Net, "[ServerMain] LunarHandler branched to WorldClockHandler (lunar phase derives from game time)");

	// Premier Tick au boot : etablit la phase courante (m_lastBroadcastPhase
	// passe de 0xFF a la valeur reelle, broadcast initial aux clients
	// connectes — V1 il n'y en a pas encore puisque le serveur vient de
	// demarrer, mais c'est defensif et coherent).
	// FIX.5 — fait APRES le branchement de l'horloge monde : avant, la phase de boot
	// était calculée en temps réel (ex. phase 7, pleine lune) puis, au tick suivant,
	// en temps de jeu (phase 1) => faux « changement de phase » diffusé ~5 min après
	// le démarrage (logs du 28/10/2026).
	{
		const uint64_t bootNowMs = static_cast<uint64_t>(
			std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::system_clock::now().time_since_epoch()).count());
		lunarHandler.Tick(bootNowMs);
	}

	// Piggyback horloge monde dans la reponse liste perso (opcode 40) : le
	// CharacterListHandler (instancie/configure plus haut) embarque l'etat
	// horloge a la selection de personnage. Cable ICI, apres Configure() du
	// worldClockHandler, pour que BuildStateResponse() renvoie les params boot.
	characterListHandler.SetWorldClockHandler(&worldClockHandler);
	LOG_INFO(Net, "[ServerMain] CharacterListHandler branched to WorldClockHandler (piggyback horloge opcode 40)");

	// AdminCommand RBAC — registre des slash commands (charge depuis
	// game/data/config/slash_commands.json) + handler central qui valide
	// le role + log audit pour TOUTES les slash commands. Pattern central
	// (cf. docs/slash_commands_rbac.md).
	engine::server::SlashCommandRegistry slashCommandRegistry;
	{
		const std::string slashCommandsPath = config.GetString(
			"server.slash_commands_path", "game/data/config/slash_commands.json");
		if (!slashCommandRegistry.LoadFromFile(slashCommandsPath))
		{
			LOG_WARN(Net, "[ServerMain] SlashCommandRegistry load FAILED ({}): AdminCommands will reject ALL",
				slashCommandsPath);
		}
		else
		{
			LOG_INFO(Net, "[ServerMain] SlashCommandRegistry loaded ({} commands)",
				static_cast<unsigned long long>(slashCommandRegistry.Size()));
		}
	}

	// AccountRoleService : facade au-dessus d'AccountStore qui expose
	// GetRole/RequireMinRole. Utilise par AdminCommandHandler pour la
	// verification du minRole. Lecture seule cote AdminCommand.
	engine::server::AccountRoleService accountRoleService(*accountStore, &auditLog);

	// ── Console 2026-07-18 : /help (+ /commands /aide), /time, /uptime ──
	// Enregistrées sur le ChatCommandRouter du relay (dispatch serveur, RBAC
	// vérifié par le router, réponses en notices « system »). /help liste les
	// commandes VISIBLES PAR LE RÔLE de l'appelant depuis le registre
	// slash_commands.json (source unique) ; /help <cmd> donne le détail.
	{
		const auto masterStartTime = std::chrono::steady_clock::now();

		// Répond à l'appelant (accountId → session → connId) par une notice
		// « system » sur le canal Server. No-op si le compte n'a plus de
		// connexion (déconnexion entre l'envoi et le dispatch).
		auto replyToAccount = [&server, &connSessionMap, &sessionManager](
			uint64_t accountId, const std::string& text)
		{
			for (const auto& [connId, sessionId] : connSessionMap.Snapshot())
			{
				const auto acc = sessionManager.GetAccountId(sessionId);
				if (!acc || *acc != accountId) continue;
				const uint64_t nowMs = static_cast<uint64_t>(
					std::chrono::duration_cast<std::chrono::milliseconds>(
						std::chrono::system_clock::now().time_since_epoch()).count());
				auto notice = engine::network::BuildChatRelayPacket(nowMs,
					static_cast<uint8_t>(engine::net::ChatChannel::Server),
					"system", text, sessionId);
				if (!notice.empty())
					server.Send(connId, notice);
				return;
			}
		};

		// ADM.0 — /help, /commands, /aide, /search, /gmaudit et les relais vers les
		// shards sont enregistrés par MasterGmCommands (src/masterd/admin/), plus bas.

		// /time — date et heure serveur (UTC).
		chatRelayHandler.CommandRouter().Register("/time", engine::server::AccountRole::Player,
			[replyToAccount](uint64_t accountId, std::string_view)
			{
				const std::time_t now = std::time(nullptr);
				std::tm tmv{};
				gmtime_r(&now, &tmv);
				char buf[64];
				std::snprintf(buf, sizeof(buf),
					"Heure serveur : %04d-%02d-%02d %02d:%02d:%02d UTC",
					tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
					tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
				replyToAccount(accountId, buf);
			});

		// /uptime — temps de fonctionnement du master (modérateur et plus).
		chatRelayHandler.CommandRouter().Register("/uptime", engine::server::AccountRole::Moderator,
			[replyToAccount, masterStartTime](uint64_t accountId, std::string_view)
			{
				const auto up = std::chrono::duration_cast<std::chrono::seconds>(
					std::chrono::steady_clock::now() - masterStartTime).count();
				const long long d = up / 86400ll, h = (up / 3600ll) % 24ll,
					m = (up / 60ll) % 60ll, s = up % 60ll;
				char buf[96];
				std::snprintf(buf, sizeof(buf),
					"Uptime master : %lldj %lldh %lldmin %llds", d, h, m, s);
				replyToAccount(accountId, buf);
			});

		// ETAPE2.6 — /snapshots <personnage> : les 10 derniers instantanés (MJ).
		chatRelayHandler.CommandRouter().Register("/snapshots", engine::server::AccountRole::GameMaster,
			[replyToAccount, &dbPool](uint64_t accountId, std::string_view args)
			{
				const std::string name(args.substr(0, args.find(' ')));
				if (name.empty())
				{
					replyToAccount(accountId, "Usage : /snapshots <personnage>");
					return;
				}
				const auto characterId = engine::server::FindActiveCharacterIdByName(dbPool, name);
				if (!characterId)
				{
					replyToAccount(accountId, "Personnage introuvable : " + name);
					return;
				}
				std::vector<engine::server::CharacterSnapshotInfo> snapshots;
				if (!engine::server::ListCharacterSnapshots(dbPool, *characterId, 10u, snapshots))
				{
					replyToAccount(accountId, "Base indisponible.");
					return;
				}
				if (snapshots.empty())
				{
					replyToAccount(accountId, "Aucun instantané pour " + name + ".");
					return;
				}
				replyToAccount(accountId, "Instantanés de " + name + " (du plus récent) :");
				for (const auto& snap : snapshots)
				{
					replyToAccount(accountId, "  #" + std::to_string(snap.id) + "  " + snap.createdAtUtc
						+ " UTC  " + snap.reason + "  (shard " + std::to_string(snap.shardId) + ")");
				}
				LOG_INFO(Net, "[ServerMain] /snapshots (gm_account_id={}, character_id={}, count={})",
					accountId, *characterId, snapshots.size());
			});

		// ETAPE2.6 — /restore <personnage> <id> : demande de restauration (MJ). Le
		// shard propriétaire l'applique à la prochaine connexion du personnage.
		chatRelayHandler.CommandRouter().Register("/restore", engine::server::AccountRole::GameMaster,
			[replyToAccount, &dbPool](uint64_t accountId, std::string_view args)
			{
				const size_t space = args.find(' ');
				const std::string name(args.substr(0, space));
				const std::string idText = space == std::string_view::npos ? std::string() : std::string(args.substr(space + 1));
				char* end = nullptr;
				const unsigned long long snapshotId = idText.empty() ? 0ull : std::strtoull(idText.c_str(), &end, 10);
				if (name.empty() || snapshotId == 0ull || (end != nullptr && *end != '\0'))
				{
					replyToAccount(accountId, "Usage : /restore <personnage> <id d'instantané> (voir /snapshots)");
					return;
				}
				const auto characterId = engine::server::FindActiveCharacterIdByName(dbPool, name);
				if (!characterId)
				{
					replyToAccount(accountId, "Personnage introuvable : " + name);
					return;
				}
				switch (engine::server::RequestCharacterRestore(dbPool, *characterId, snapshotId, accountId))
				{
				case engine::server::CharacterRestoreRequestResult::Requested:
					replyToAccount(accountId, "Restauration de " + name + " vers l'instantané #" + idText
						+ " demandée : appliquée à sa prochaine connexion (le déconnecter s'il est en jeu).");
					break;
				case engine::server::CharacterRestoreRequestResult::SnapshotNotFound:
					replyToAccount(accountId, "Instantané #" + idText + " introuvable pour " + name + ".");
					break;
				case engine::server::CharacterRestoreRequestResult::CharacterNotFound:
					replyToAccount(accountId, "Personnage introuvable : " + name);
					break;
				case engine::server::CharacterRestoreRequestResult::Failed:
					replyToAccount(accountId, "Base indisponible.");
					break;
				}
			});
		LOG_INFO(Net, "[ServerMain] Console : /time /uptime /snapshots /restore enregistrées");
	}

	// ADM.0 — commandes de jeu : aide paginée (/help), recherche (/search), audit
	// (/gmaudit, table gm_command_audit) et relais des commandes "shard_command" de
	// slash_commands.json vers le shard du personnage de l'appelant (opcodes 216/217).
	engine::server::GmShardRelay gmShardRelay(config.GetDouble("master.gm_commands.shard_timeout_sec", 8.0));
	engine::server::MasterGmServices gmServices;
	gmServices.router = &chatRelayHandler.CommandRouter();
	gmServices.registry = &slashCommandRegistry;
	gmServices.accounts = accountStore;
	gmServices.server = &server;
	gmServices.connMap = &connSessionMap;
	gmServices.sessions = &sessionManager;
	gmServices.charMap = &sessionCharMap;
	gmServices.shards = &shardRegistry;
	gmServices.db = dbPool.IsInitialized() ? &dbPool : nullptr;
	gmServices.relay = &gmShardRelay;
	gmServices.reputation = &reputationManager;                                    // ADM.3
	gmServices.reputationStore = dbPool.IsInitialized() ? &reputationStore : nullptr; // ADM.3
	gmServices.nowSeconds = []() {
		return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
	};
	engine::server::MasterGmCommands masterGmCommands(gmServices);
	masterGmCommands.SetMotd(config.GetString("master.motd", "")); // ADM.9
	masterGmCommands.RegisterAll();
	// ADM.9 — « /closed on » : entrée en jeu refusée aux joueurs ; message du jour à l'entrée.
	characterEnterWorldHandler.SetAccountAdmissionGate([&masterGmCommands](uint64_t accountId) {
		return masterGmCommands.IsAdmissionRefused(accountId);
	});
	characterEnterWorldHandler.SetEnteredWorldCallback([&masterGmCommands, &instanceTransferHandler, &sessionCharMap](uint32_t connId, uint64_t accountId) {
		masterGmCommands.OnEnteredWorld(connId, accountId);
		// v1.0.146 (I3 a) — reconnexion d'un joueur sorti d'un exemplaire distant par
		// déconnexion : retour vers le shard d'instances si l'exemplaire vit encore.
		if (const auto info = sessionCharMap.GetByConnId(connId))
			instanceTransferHandler.MaybeRejoinAfterEnterWorld(connId, accountId, info->characterId);
	});

	engine::server::AdminCommandHandler adminCommandHandler;
	adminCommandHandler.SetServer(&server);
	adminCommandHandler.SetSessionManager(&sessionManager);
	adminCommandHandler.SetConnectionSessionMap(&connSessionMap);
	adminCommandHandler.SetAccountRoleService(&accountRoleService);
	adminCommandHandler.SetSlashCommandRegistry(&slashCommandRegistry);
	// Wave 2 moderation tools : /who, /report, /kick, /mute, /ban, /announce
	// necessitent l'AccountStore (lookup login -> account_id), le
	// GmTicketSystem (creation ticket via /report), et le pool MySQL
	// (INSERT chat_mutes via /mute).
	adminCommandHandler.SetAccountStore(accountStore);
	adminCommandHandler.SetGmTicketSystem(&gmTicketSystem);
	adminCommandHandler.SetConnectionPool(&dbPool);
	// Wave 16 : branche le PacketLog pour /packetlog status/dump/dump_all.
	// Si packetLogOpt est nullptr (server.debug.packetlog.enabled=false),
	// le handler bascule naturellement sur le chemin "PacketLog disabled".
	adminCommandHandler.SetPacketLog(packetLogOpt.get());
	// WorldClock : branche l'horloge monde pour /settime, /pausetime, /settimescale
	// (mutateurs authoritative master + broadcast 205 a tous les clients).
	adminCommandHandler.SetWorldClockHandler(&worldClockHandler);
	// ETAPE5.3 — /shutdown <secondes> [motif] | /shutdown cancel.
	adminCommandHandler.SetClusterShutdown(&clusterShutdown);
	LOG_INFO(Net, "[ServerMain] AdminCommandHandler configured (RBAC + audit log + Wave 2 moderation + Wave 16 packetlog + worldclock wiring)");

	// Wire PasswordResetHandler dependencies.
	passwordResetHandler.SetServer(&server);
	passwordResetHandler.SetAccountStore(accountStore);
	passwordResetHandler.SetPasswordResetStore(&passwordResetStore);
	passwordResetHandler.SetSmtpConfig(&smtpConfig);
	passwordResetHandler.SetRateLimitAndBan(&rateLimit);
	passwordResetHandler.SetSecurityAuditLog(&auditLog);
	LOG_INFO(Auth, "[ServerMain] PasswordResetHandler configured (M33.2)");
	shardRegisterHandler.SetServer(&server);
	// Sécurité (audit F3) : authentifie SHARD_REGISTER/SHARD_HEARTBEAT par tag HMAC préfixe
	// (même secret que ShardTicketHandler ci-dessous, config `shard.ticket_hmac_secret`).
	shardRegisterHandler.SetSecret(config.GetString("shard.ticket_hmac_secret", ""));
	engine::server::ShardTicketHandler shardTicketHandler;
	shardTicketHandler.SetServer(&server);
	shardTicketHandler.SetShardRegistry(&shardRegistry);
	shardTicketHandler.SetSessionManager(&sessionManager);
	shardTicketHandler.SetConnectionSessionMap(&connSessionMap);
	shardTicketHandler.SetAccountStore(accountStore);
	shardTicketHandler.SetTermsRepository(&termsRepository);
	shardTicketHandler.SetSessionCharacterMap(&sessionCharMap); shardTicketHandler.SetSecret(config.GetString("shard.ticket_hmac_secret", ""));
	shardTicketHandler.SetValiditySec(static_cast<int>(config.GetInt("shard.ticket_validity_sec", 60)));
	shardTicketHandler.SetAdmissionBlockedProvider([&clusterShutdown]() { return clusterShutdown.AdmissionsBlocked(); });
	shardTicketHandler.SetAccountAdmissionGate([&masterGmCommands](uint64_t accountId) { // ADM.9 — /closed
		return masterGmCommands.IsAdmissionRefused(accountId);
	});
	engine::server::ServerListHandler serverListHandler;
	serverListHandler.SetServer(&server);
	serverListHandler.SetShardRegistry(&shardRegistry);
	// Single-shard online → on assigne le total master-side au shard unique. Sinon le
	// wire SERVER_LIST renvoie current_load (heartbeat) qui reste a 0 (le shard binaire
	// ne voit que les TCP transitoires post-handshake) et le client affiche 0/500 alors
	// que /status JSON montre players=1. Meme logique que statusProvider plus bas.
	serverListHandler.SetMasterSessionCountHook(
		[&sessionCharMap]() { return static_cast<uint32_t>(sessionCharMap.Count()); });

	engine::server::ServerRegistry serverRegistry;
	// Le master ne s'auto-enregistre dans game_servers que si server.self_register=true.
	// Défaut false : en déploiement master/shard séparé, l'entrée master pollue la liste
	// des shards renvoyée par SERVER_LIST (port 3840 = auth, pas gameplay).
	const bool selfRegister = config.GetBool("server.self_register", false);
	if (selfRegister)
	{
		serverRegistry.RegisterSelf(config);
		serverListHandler.SetServerRegistry(&serverRegistry);
	}
	else
	{
		LOG_INFO(Server, "[MAIN_SRV] server.self_register=false : master non listé dans game_servers (SERVER_LIST ne renvoie que les shards)");
	}
	PrintStartupBanner();

	// ETAPE1.1 — masterd est un relais pur : les opcodes des anciennes fonctions de
	// gameplay simulées ici (échange, enchères, guildes V1, arène, champs de bataille,
	// JcJ extérieur, météo, événements, loot, compétences, recherche de groupe,
	// objets interactifs) reçoivent une erreur explicite. Leur logique vit dans shardd.
	engine::server::RetiredGameplayHandler retiredGameplayHandler;
	retiredGameplayHandler.SetServer(&server);

	LOG_DEBUG(Server, "[MAIN_SRV] avant SetPacketHandler");
	server.SetPacketHandler([&authHandler, &shardRegisterHandler, &shardTicketHandler, &serverListHandler, &passwordResetHandler, &termsHandler, &characterCreateHandler, &characterListHandler, &characterDeleteHandler, &characterSavePositionHandler, &chatRelayHandler, &characterEnterWorldHandler, &enterDungeonHandler, &mailHandler, &ignoreListHandler, &gmTicketHandler, &reputationHandler, &exploitHandler, &mapDiscoveryHandler, &cinematicHandler, &lunarHandler, &worldClockHandler, &adminCommandHandler, &retiredGameplayHandler, &masterGmCommands, &instanceTransferHandler, &groupHandler](uint32_t connId, uint16_t opcode, uint32_t requestId, uint64_t sessionIdHeader,
		const uint8_t* payload, size_t payloadSize) {
		using namespace engine::network;
		if (opcode == kOpcodeShardRegister || opcode == kOpcodeShardHeartbeat)
			shardRegisterHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeShardToMasterMailDebitResult)
			mailHandler.HandleShardDebitResult(connId, payload, payloadSize); // ETAPE5.6
		else if (opcode == kOpcodeShardToMasterGmCommandResult)
			masterGmCommands.OnShardResultPacket(connId, payload, payloadSize); // ADM.0
		else if (opcode == kOpcodeShardToMasterInstanceTransfer)
			instanceTransferHandler.HandleShardPacket(connId, payload, payloadSize); // v1.0.146
		else if (opcode == kOpcodeShardToMasterGroupCommand)
			groupHandler.HandleCommand(connId, payload, payloadSize); // Lot 3.4
		else if (opcode == kOpcodeShardToMasterGroupStats)
			groupHandler.HandleStats(connId, payload, payloadSize); // Lot 3.4
		else if (opcode == kOpcodeRequestShardTicket)
			shardTicketHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeServerListRequest)
			serverListHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeForgotPasswordRequest
		      || opcode == kOpcodeResetPasswordRequest
		      || opcode == kOpcodeVerifyEmailRequest
		      || opcode == kOpcodeResendVerificationRequest)
			passwordResetHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeTermsStatusRequest || opcode == kOpcodeTermsContentRequest || opcode == kOpcodeTermsAcceptRequest)
			termsHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeCharacterCreateRequest)
			characterCreateHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeCharacterListRequest)
			characterListHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeCharacterDeleteRequest)
			characterDeleteHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeCharacterSavePositionRequest)
			characterSavePositionHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeChatSendRequest)
			chatRelayHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeCharacterEnterWorldRequest)
			characterEnterWorldHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeEnterDungeonRequest)
			enterDungeonHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeMailSendRequest
		      || opcode == kOpcodeMailListInboxRequest
		      || opcode == kOpcodeMailReadRequest
		      || opcode == kOpcodeMailTakeAttachmentsRequest
		      || opcode == kOpcodeMailDeleteRequest)
			mailHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeIgnoreAddRequest
		      || opcode == kOpcodeIgnoreRemoveRequest
		      || opcode == kOpcodeIgnoreListRequest)
			ignoreListHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeGmTicketOpenRequest
		      || opcode == kOpcodeGmTicketListMineRequest
		      || opcode == kOpcodeGmTicketCancelRequest)
			gmTicketHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeReputationListRequest)
			reputationHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		// Exploits (spec 2026-07-18, SP2) — liste « mes exploits » (206).
		else if (opcode == kOpcodeExploitListRequest)
			exploitHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		// Carte à découvrir — lecture paginée (208) et fusion des cases (210).
		else if (opcode == kOpcodeMapDiscoveryRequest || opcode == kOpcodeMapDiscoveryUpdate)
			mapDiscoveryHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeCinematicAckRequest
		      || opcode == kOpcodeCinematicSkipRequest)
			cinematicHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeLunarStateRequest)
			lunarHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeWorldClockStateRequest)
			worldClockHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else if (opcode == kOpcodeAdminCommandRequest)
			adminCommandHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		// ETAPE1.1 — fonctions de gameplay retirées du master (relais pur) :
		// réponse ERROR explicite au lieu d'un silence (le client n'attend pas un timeout).
		else if (engine::server::IsRetiredGameplayOpcode(opcode))
			retiredGameplayHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
		else
			authHandler.HandlePacket(connId, opcode, requestId, sessionIdHeader, payload, payloadSize);
	});

	// M23.1 + M23.2 — Health/readiness and Prometheus /metrics on same port.
	engine::server::HealthEndpoint healthEndpoint;
	uint16_t healthPort = static_cast<uint16_t>(config.GetInt("server.health.port", 3842));
	std::string healthBind = config.GetString("server.health.bind", "127.0.0.1");
	auto readyCheck = [&dbPool]() {
		auto guard = dbPool.Acquire();
		return guard.get() != nullptr;
	};
	auto metricsProvider = [&server, &sessionManager, &shardRegistry, &authHandler, &dbLatencyHistogram]() {
		engine::server::NetServerStats netStats;
		server.GetNetworkStats(netStats);
		uint64_t sessionsActive = sessionManager.GetActiveCount();
		auto shards = shardRegistry.ListShards();
		uint64_t shardsOnline = 0;
		for (const auto& s : shards)
		{
			if (s.state == engine::server::ShardState::Online || s.state == engine::server::ShardState::Degraded)
				++shardsOnline;
		}
		return engine::server::BuildPrometheusText(netStats, sessionsActive, shardsOnline,
			authHandler.GetAuthSuccessTotal(), authHandler.GetAuthFailTotal(), &dbLatencyHistogram);
	};
	auto statusProvider = [&]() -> std::string {
		const bool dbOk = readyCheck();
		const auto shards = shardRegistry.ListShards();

		auto escapeJson = [](std::string_view s) -> std::string {
			std::string out;
			out.reserve(s.size() + 8);
			for (unsigned char c : s)
			{
				switch (c)
				{
				case '"': out += "\\\""; break;
				case '\\': out += "\\\\"; break;
				case '\n': out += "\\n"; break;
				case '\r': out += "\\r"; break;
				case '\t': out += "\\t"; break;
				default:
					if (c < 0x20u)
					{
						out += "\\u00";
						const char hex[] = "0123456789ABCDEF";
						out += hex[(c >> 4) & 0xF];
						out += hex[c & 0xF];
					}
					else
					{
						out.push_back(static_cast<char>(c));
					}
					break;
				}
			}
			return out;
		};

		// Source de verite pour le compteur joueurs : SessionCharacterMap (cote master)
		// qui contient les connId post-EnterWorld. Avant : on utilisait le current_load
		// du heartbeat shard, mais le shard binaire ne voyait que les connexions TCP
		// transitoires (handshake ticket -> close), ce qui donnait toujours 0.
		// Pour le dev avec un seul shard, on assigne tout le compte EnterWorld au shard
		// online unique. A generaliser quand multi-shard arrivera (mapping char->shard).
		const uint64_t playersFromMaster = static_cast<uint64_t>(sessionCharMap.Count());
		uint32_t shardsOnline = 0;
		for (const auto& s : shards)
		{
			const bool ok = (s.state == engine::server::ShardState::Online || s.state == engine::server::ShardState::Degraded);
			if (ok)
				++shardsOnline;
		}
		const uint64_t totalPlayers = playersFromMaster;

		const bool authOk = dbOk;
		const bool masterOk = dbOk && shardsOnline > 0;

		// Ventilation des joueurs en jeu par rôle de compte (sous-compteurs API).
		// La source est la même que totalPlayers (SessionCharacterMap), donc la
		// somme des 4 champs vaut playersFromMaster.
		const engine::server::SessionCharacterMap::RoleCounts roleCounts = sessionCharMap.CountByRole();

		// Sérialise un objet players_by_role {player,moderator,game_master,administrator}.
		auto roleCountsJson = [](const engine::server::SessionCharacterMap::RoleCounts& rc) -> std::string {
			return std::string("{\"player\":") + std::to_string(rc.player)
				+ ",\"moderator\":" + std::to_string(rc.moderator)
				+ ",\"game_master\":" + std::to_string(rc.game_master)
				+ ",\"administrator\":" + std::to_string(rc.administrator)
				+ "}";
		};

		std::string serversJson;
		serversJson.reserve(shards.size() * 96u + 32u);

		auto appendServer = [&](std::string_view name, bool ok, uint32_t players,
			std::string_view endpoint, std::string_view region, uint32_t maxCapacity, engine::server::ShardState state,
			const engine::server::SessionCharacterMap::RoleCounts& byRole,
			std::string_view displayName, engine::network::ShardGameMode gameMode, engine::network::ShardRuleset ruleset) {
			if (!serversJson.empty())
				serversJson += ",";
			serversJson += "{";
			serversJson += "\"name\":\"";
			serversJson += escapeJson(name);
			serversJson += "\",";
			serversJson += "\"display_name\":\"";
			serversJson += escapeJson(displayName.empty() ? name : displayName);
			serversJson += "\",";
			serversJson += "\"game_mode\":\"";
			serversJson += engine::network::GameModeToken(gameMode);
			serversJson += "\",";
			serversJson += "\"ruleset\":\"";
			serversJson += engine::network::RulesetToken(ruleset);
			serversJson += "\",";
			serversJson += "\"ok\":";
			serversJson += (ok ? "true" : "false");
			serversJson += ",";
			serversJson += "\"players\":";
			serversJson += std::to_string(players);
			serversJson += ",";
			serversJson += "\"players_by_role\":";
			serversJson += roleCountsJson(byRole);
			serversJson += ",";
			serversJson += "\"max_capacity\":";
			serversJson += std::to_string(maxCapacity);
			serversJson += ",";
			serversJson += "\"endpoint\":\"";
			serversJson += escapeJson(endpoint);
			serversJson += "\",";
			serversJson += "\"region\":\"";
			serversJson += escapeJson(region);
			serversJson += "\",";
			serversJson += "\"state\":";
			serversJson += std::to_string(static_cast<int>(state));
			serversJson += "}";
		};

		// Ventilation par rôle vide : utilisée pour les serveurs dont le compte de
		// joueurs vient du heartbeat shard (current_load), sans détail par rôle.
		const engine::server::SessionCharacterMap::RoleCounts kNoRoleBreakdown{};

		if (shards.empty())
		{
			appendServer("NO_SHARD", false, 0u, "", "", 0u, engine::server::ShardState::Offline, kNoRoleBreakdown,
				"NO_SHARD", engine::network::ShardGameMode::PvE, engine::network::ShardRuleset::Cooperative);
		}
		else
		{
			// Si un seul shard online, on lui assigne 100% des EnterWorld actifs
			// (et la ventilation par rôle correspondante). Sinon, on retombe sur
			// s.current_load (heartbeat) -- pas exact mais au moins distribue --
			// sans ventilation par rôle disponible.
			const bool singleShardOnline = (shardsOnline == 1u);
			for (const auto& s : shards)
			{
				const bool ok = (s.state == engine::server::ShardState::Online || s.state == engine::server::ShardState::Degraded);
				const bool useMasterCount = (ok && singleShardOnline);
				const uint32_t players = useMasterCount
					? static_cast<uint32_t>(playersFromMaster)
					: s.current_load;
				appendServer(s.name, ok, players, s.endpoint, s.region, s.max_capacity, s.state,
					useMasterCount ? roleCounts : kNoRoleBreakdown,
					s.display_name.empty() ? s.name : s.display_name, s.game_mode, s.ruleset);
			}
		}

		return std::string("{")
			+ "\"auth\":{"
			+ "\"ok\":" + (authOk ? "true" : "false")
			+ "},"
			+ "\"master\":{"
			+ "\"ok\":" + (masterOk ? "true" : "false")
			+ "},"
			+ "\"totalPlayers\":" + std::to_string(totalPlayers) + ","
			+ "\"totalPlayersByRole\":" + roleCountsJson(roleCounts) + ","
			+ "\"game_servers\":["
			+ serversJson
			+ "]}";
	};

	auto webPortalStatusHtmlProvider = [&]() -> std::string {
		const bool dbOk = readyCheck();
		const auto shards = shardRegistry.ListShards();

		// Cf. statusProvider plus haut : SessionCharacterMap.Count() est la source
		// de verite (post-EnterWorld) plutot que s.current_load (heartbeat shard).
		const uint64_t totalPlayers = static_cast<uint64_t>(sessionCharMap.Count());
		uint32_t onlineServers = 0;
		for (const auto& s : shards)
		{
			const bool ok = (s.state == engine::server::ShardState::Online || s.state == engine::server::ShardState::Degraded);
			if (ok)
				++onlineServers;
		}

		const bool authOk = dbOk;
		const bool masterOk = dbOk && onlineServers > 0;

		const char* statusColorAuth = authOk ? "#35c759" : "#ff3b30";
		const char* statusColorMaster = masterOk ? "#35c759" : "#ff3b30";

		// Page publique: pas de tokens, pas d'IP, pas d'identifiants ni de logs.
		std::string html;
		html.reserve(1024);
		html += "<!doctype html><html><head><meta charset=\"utf-8\"/>";
		html += "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"/>";
		html += "<title>LCDLLN - Status</title>";
		html += "<style>body{font-family:system-ui,Segoe UI,Roboto,Arial,sans-serif;margin:24px}h1{font-size:20px}"
			".card{padding:16px;border:1px solid #ddd;border-radius:12px;margin-top:12px;max-width:520px}"
			".row{display:flex;gap:12px;align-items:baseline;justify-content:space-between;margin:6px 0}"
			".badge{font-weight:700;padding:2px 10px;border-radius:999px;color:#fff}"
			"</style></head><body>";
		html += "<h1>LCDLLN - Statut des services</h1>";
		html += "<div class=\"card\">";

		html += "<div class=\"row\"><span>Auth</span><span class=\"badge\" style=\"background-color:";
		html += statusColorAuth;
		html += ";\">";
		html += (authOk ? "OK" : "KO");
		html += "</span></div>";

		html += "<div class=\"row\"><span>Master</span><span class=\"badge\" style=\"background-color:";
		html += statusColorMaster;
		html += ";\">";
		html += (masterOk ? "OK" : "KO");
		html += "</span></div>";

		html += "<div class=\"row\"><span>Serveurs en ligne</span><span>";
		html += std::to_string(onlineServers);
		html += "</span></div>";

		html += "<div class=\"row\"><span>Joueurs (estimation)</span><span>";
		html += std::to_string(totalPlayers);
		html += "</span></div>";

		html += "</div>";
		html += "<p style=\"color:#666;margin-top:18px\">Données agrégées uniquement (aucune IP / token).</p>";
		html += "</body></html>";
		return html;
	};

	// Présence "en ligne" exposée au web-portal (pastille admin). Deux listes :
	//  - authenticated : comptes avec une session master active (login jeu réussi,
	//    éventuellement encore au menu de sélection de personnage).
	//  - inWorld        : comptes ayant validé EnterWorld (réellement en jeu).
	// Source 100% en mémoire master, aucune persistance DB. Le portail interroge
	// cette route en server-side et dégrade gracieusement si le master est injoignable.
	auto onlineAccountsProvider = [&sessionManager, &sessionCharMap, &playerPresenceCache, &dbPool, &zoneNames]() -> std::string {
		auto appendJsonArray = [](std::string& out, const std::vector<uint64_t>& ids) {
			out += "[";
			for (size_t i = 0; i < ids.size(); ++i)
			{
				if (i != 0)
					out += ",";
				out += std::to_string(ids[i]);
			}
			out += "]";
		};
		// Échappement JSON minimal pour login / nom de personnage (peuvent contenir " \ etc.).
		auto escapeJson = [](const std::string& s) -> std::string {
			std::string out;
			out.reserve(s.size() + 4);
			for (unsigned char c : s)
			{
				switch (c)
				{
				case '"': out += "\\\""; break;
				case '\\': out += "\\\\"; break;
				case '\n': out += "\\n"; break;
				case '\r': out += "\\r"; break;
				case '\t': out += "\\t"; break;
				default:
					if (c < 0x20u)
					{
						const char hex[] = "0123456789ABCDEF";
						out += "\\u00";
						out += hex[(c >> 4) & 0xF];
						out += hex[c & 0xF];
					}
					else
					{
						out.push_back(static_cast<char>(c));
					}
					break;
				}
			}
			return out;
		};

		const std::vector<uint64_t> authenticated = sessionManager.ListActiveAccountIds();
		const std::vector<uint64_t> inWorld = sessionCharMap.ListInWorldAccountIds();
		const std::unordered_map<uint64_t, std::string> nameByAccount = sessionCharMap.SnapshotAccountIdToCharacterName();

		// Présence enrichie (level/zoneId) indexée par accountId.
		std::unordered_map<uint64_t, engine::server::ShardPlayerPresenceCache::Entry> presenceByAccount;
		for (const auto& e : playerPresenceCache.Snapshot())
			presenceByAccount[e.accountId] = e;

		// Ensemble dédupliqué de tous les comptes à exposer (authentifiés ∪ en jeu).
		std::unordered_set<uint64_t> inWorldSet(inWorld.begin(), inWorld.end());
		std::unordered_set<uint64_t> allAccounts(authenticated.begin(), authenticated.end());
		for (uint64_t id : inWorld)
			allAccounts.insert(id);

		// Login par compte : un lookup préparé par compte (N petit ; le cache Reset() le stmt
		// à chaque Acquire, donc la réutilisation en boucle est sûre). DB absente -> login vide.
		std::unordered_map<uint64_t, std::string> loginByAccount;
		if (dbPool.IsInitialized() && !allAccounts.empty())
		{
			auto guard = dbPool.Acquire();
			MYSQL* mysql = guard.get();
			auto* cache = guard.cache();
			if (mysql != nullptr && cache != nullptr)
			{
				for (uint64_t id : allAccounts)
				{
					auto* stmt = cache->Acquire(mysql, "SELECT login FROM accounts WHERE id = ? LIMIT 1");
					if (stmt && stmt->Bind(0, id) && stmt->Execute() && stmt->FetchRow())
						loginByAccount[id] = stmt->GetString(0);
				}
			}
		}

		std::string body;
		body.reserve(64 + allAccounts.size() * 96);
		body += "{\"authenticated\":";
		appendJsonArray(body, authenticated);
		body += ",\"inWorld\":";
		appendJsonArray(body, inWorld);
		body += ",\"players\":[";
		bool first = true;
		for (uint64_t id : allAccounts)
		{
			if (!first)
				body += ",";
			first = false;
			const bool inW = inWorldSet.count(id) > 0;
			body += "{\"accountId\":";
			body += std::to_string(id);
			body += ",\"login\":\"";
			auto lit = loginByAccount.find(id);
			body += escapeJson(lit != loginByAccount.end() ? lit->second : std::string());
			body += "\",\"inWorld\":";
			body += (inW ? "true" : "false");
			// Champs liés au personnage : seulement si en jeu (sinon null).
			if (inW)
			{
				body += ",\"character\":";
				auto nit = nameByAccount.find(id);
				if (nit != nameByAccount.end())
				{
					body += "\"";
					body += escapeJson(nit->second);
					body += "\"";
				}
				else
				{
					body += "null";
				}
				auto pit = presenceByAccount.find(id);
				if (pit != presenceByAccount.end())
				{
					body += ",\"level\":";
					body += std::to_string(pit->second.level);
					body += ",\"zoneId\":";
					body += std::to_string(pit->second.zoneId);
					// region : nom lisible si le manifeste de zone le fournit, sinon
					// chaîne vide (le portail retombe sur « Zone N »).
					body += ",\"region\":\"";
					body += escapeJson(zoneNames.NameFor(pit->second.zoneId));
					body += "\"";
				}
				else
				{
					body += ",\"level\":null,\"zoneId\":null,\"region\":null";
				}
			}
			else
			{
				body += ",\"character\":null,\"level\":null,\"zoneId\":null";
			}
			body += "}";
		}
		body += "]}";
		return body;
	};

	if (healthEndpoint.Init(healthPort, healthBind, readyCheck, metricsProvider, statusProvider, webPortalStatusHtmlProvider, onlineAccountsProvider))
		LOG_INFO(Net, "[ServerMain] Health endpoint listening on {}:{} (/healthz, /readyz, /metrics)", healthBind, healthPort);
	else
		LOG_WARN(Net, "[ServerMain] Health endpoint Init failed (port {}), continuing without health endpoint", healthPort);

	LOG_INFO(Server, "[MAIN_SRV] SetPacketHandler OK");
	int shardHeartbeatTimeoutSec = static_cast<int>(config.GetInt("shard.heartbeat_timeout_sec", 90));
	shardRegistry.SetShardDownCallback([&playerPresenceCache, &dbPool, &sessionCharMap, &server, &shardRegistry, &groupHandler](uint32_t shard_id) {
		LOG_INFO(Net, "[ServerMain] Shard down event: shard_id={}", shard_id);
		// Présence enrichie : un shard tombé ne rapporte plus ses joueurs -> purge.
		playerPresenceCache.Clear(shard_id);
		// ETAPE1.2 — libère les verrous de propriété de ce shard : s'il revient, ses
		// sauvegardes sont refusées (il n'est plus propriétaire de ses anciens personnages).
		const auto released = engine::server::ReleaseShardOwnership(dbPool, shard_id);
		// ETAPE5.1 — ses personnages ne sont plus « en jeu » (présence, chat, /status) et
		// chaque client concerné est prévenu : il revient à l'écran de connexion, d'où
		// il peut rejouer aussitôt (verrou libéré) sur un shard vivant.
		const auto bindings = sessionCharMap.TakeByShard(shard_id);
		const auto packet = engine::network::BuildShardLostNotificationPacket(shard_id,
			engine::network::ShardLostReason::HeartbeatTimeout);
		size_t notified = 0;
		for (const auto& b : bindings)
		{
			groupHandler.OnOffline(b.characterId); // Lot 3.4 : reste dans son groupe, hors ligne
			if (!packet.empty() && server.Send(b.connId, packet))
				++notified;
		}
		// ETAPE5.4 — coupe le lien TCP d'un shard muet : s'il vit encore (lien à moitié
		// mort, tampon bloqué), il se reconnecte et se réenregistre proprement
		// (ShardToMasterClient, reconnexion avec attente croissante) au lieu de rester sur
		// une connexion qui n'achemine plus rien.
		if (auto shardConn = shardRegistry.GetShardConnection(shard_id))
			server.CloseConnection(*shardConn, engine::server::DisconnectReason::HeartbeatTimeout);
		LOG_WARN(Net, "[ServerMain] ETAPE5.1 shard {} mort : verrous_liberes={} personnages_hors_ligne={} clients_prevenus={}",
			shard_id, released ? static_cast<long long>(*released) : -1LL, bindings.size(), notified);
	});
	double degradedLoadThreshold = config.GetDouble("shard.degraded_load_threshold", 0.90);
	shardRegistry.SetDegradedLoadThreshold(degradedLoadThreshold);
	shardRegistry.SetShardDegradedCallback([](uint32_t shard_id) {
		LOG_INFO(Net, "[ServerMain] Shard degraded event: shard_id={}", shard_id);
	});
	LOG_INFO(Net, "[ServerMain] Handlers set: Auth/Register(1,3,7) Shard(10,13,14) ServerList(19) PasswordReset(21,23,25) Terms(27,29,31)");

	LOG_INFO(Net, "[ServerMain] NetServer running on port {} (Ctrl+C to stop)", port);

	LOG_DEBUG(Server, "[MAIN_SRV] entering main loop");
	auto lastStatsDump = std::chrono::steady_clock::now();
	constexpr auto kStatsInterval = std::chrono::seconds(10);

	auto lastWatchdog = std::chrono::steady_clock::now();
	constexpr auto kWatchdogInterval = std::chrono::seconds(10);

	// M23.3 — Logs résumés état cluster (throttled 60s).
	auto lastSummaryLog = std::chrono::steady_clock::now();
	constexpr auto kSummaryInterval = std::chrono::seconds(60);

	// Phase 5 Lunar — Tick periodique (5 min) pour detecter changement de phase
	// et push broadcast aux clients connectes. Le calcul est deterministe via
	// LunarCalendar : la phase courante est purement fonction du timestamp
	// realNowMs + cycleStart + cycleDuration. Le Tick compare avec la derniere
	// phase broadcastee (m_lastBroadcastPhase) et n'emet un push que si
	// different.
	auto lastLunarTickTime = std::chrono::steady_clock::now();
	auto lastMailTransferSweep = std::chrono::steady_clock::now(); // ETAPE5.6
	constexpr auto kLunarTickInterval = std::chrono::seconds(300);

	// Roadmap-4 (2026-07-19) — les jobs périodiques (e-mail d'anniversaire,
	// purge des courriers…) sont désormais cadencés par jobScheduler.Tick()
	// dans la boucle ci-dessous.

	// ETAPE5.2 (chantier 1.5) — après un GEL DU PROCESSUS (pause de la VM, SIGSTOP, swap),
	// les heartbeats des shards et des clients attendent dans les sockets : les contrôles
	// d'expiration (shards, sessions) sont suspendus 30 s (au plus 120 s sur une série de
	// gels) pour ne pas déclarer morts des pairs vivants. Les heartbeats sont horodatés par
	// les threads réseau : seul le gel de TOUT le processus compte, d'où la mesure de la
	// seule attente (Resync avant sleep_for) et non du travail de la boucle.
	engine::core::StallGuardConfig stallCfg{};
	stallCfg.enabled = config.GetBool("master.stall_guard.enabled", true);
	stallCfg.stallSeconds = config.GetDouble("master.stall_guard.stall_sec", 3.0);
	stallCfg.graceSeconds = config.GetDouble("master.stall_guard.grace_sec", 30.0);
	stallCfg.maxSuspendSeconds = config.GetDouble("master.stall_guard.max_suspend_sec", 120.0);
	engine::core::StallGuard stallGuard(stallCfg);
	LOG_INFO(Server, "[ServerMain] ETAPE5.2 stall guard enabled={} stall_sec={:.1f} grace_sec={:.1f} max_suspend_sec={:.0f}",
		stallGuard.Config().enabled, stallGuard.Config().stallSeconds, stallGuard.Config().graceSeconds,
		stallGuard.Config().maxSuspendSeconds);
	bool stallSkipLogged = false;
	bool stallCapLogged = false;
	bool signalShutdownStarted = false; ///< ETAPE5.3 — compte à rebours déjà lancé par signal

	while (server.IsRunning() && g_quit == 0)
	{
		stallGuard.Resync(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
		std::this_thread::sleep_for(std::chrono::milliseconds(100));

		auto now = std::chrono::steady_clock::now();
		const double nowSec = std::chrono::duration<double>(now.time_since_epoch()).count();
		if (stallGuard.OnLoop(nowSec))
		{
			LOG_WARN(Server, "[ServerMain] ETAPE5.2 gel du processus ({:.1f} s, total={}) : expirations suspendues {:.0f} s",
				stallGuard.LastStallSeconds(), stallGuard.StallCount(), stallGuard.Config().graceSeconds);
			stallSkipLogged = false;
			stallCapLogged = false;
		}

		// ETAPE5.3 — arrêt ordonné : premier signal (mode ordonné) → compte à rebours.
		// Le signal est traité une seule fois, quelle que soit la phase : pendant un compte à
		// rebours MJ plus long que sigterm_delay_sec, il le RACCOURCIT (sinon systemd/Docker
		// tuerait le master avant l'ordre d'arrêt aux shards) ; pendant le vidage, rien à faire.
		if (g_orderedOnSignal != 0 && g_signalCount == 1 && !signalShutdownStarted)
		{
			signalShutdownStarted = true;
			const auto phase = clusterShutdown.Phase();
			const uint32_t sigDelay = static_cast<uint32_t>(sigtermShutdownDelaySec);
			if (phase == engine::server::ClusterShutdownPhase::Idle
				|| (phase == engine::server::ClusterShutdownPhase::Countdown && clusterShutdown.RemainingSeconds(nowSec) > sigDelay))
			{
				const std::string reason = phase == engine::server::ClusterShutdownPhase::Idle
					? std::string("arrêt du service") : clusterShutdown.Reason();
				(void)clusterShutdown.Start(nowSec, sigDelay, reason);
				LOG_WARN(Server, "[ServerMain] ETAPE5.3 signal d'arrêt reçu : arrêt ordonné dans {} s (second signal = arrêt immédiat)",
					sigtermShutdownDelaySec);
			}
			else
			{
				LOG_WARN(Server, "[ServerMain] ETAPE5.3 signal d'arrêt reçu : arrêt ordonné déjà en cours (second signal = arrêt immédiat)");
			}
		}
		// ADM.0 — commandes relayées aux shards restées sans réponse : l'appelant est prévenu.
		masterGmCommands.Tick();
		for (const auto& action : clusterShutdown.Tick(nowSec))
		{
			using Kind = engine::server::ClusterShutdownAction::Kind;
			if (action.kind == Kind::Announce)
			{
				const std::string text = engine::server::FormatShutdownAnnouncement(action.remainingSeconds, clusterShutdown.Reason());
				const uint64_t ts = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
					std::chrono::system_clock::now().time_since_epoch()).count());
				const uint8_t channel = static_cast<uint8_t>(engine::net::ChatChannel::Server);
				size_t delivered = 0;
				for (const auto& [connId, sessId] : connSessionMap.Snapshot())
				{
					auto pkt = engine::network::BuildChatRelayPacket(ts, channel, "[Serveur]", text, sessId);
					if (!pkt.empty() && server.Send(connId, pkt))
						++delivered;
				}
				LOG_WARN(Server, "[ServerMain] ETAPE5.3 annonce '{}' (destinataires={})", text, delivered);
			}
			else if (action.kind == Kind::StopShards)
			{
				// Chaque shard sauvegarde ses joueurs, vide sa file SQL et s'arrête ; ses
				// clients en jeu reviennent à l'écran de connexion avec le motif « arrêt ».
				const auto stopPkt = engine::network::BuildMasterToShardShutdownPacket(clusterShutdown.Reason());
				size_t shardsOrdered = 0;
				size_t clientsNotified = 0;
				for (const auto& shard : shardRegistry.ListShards())
				{
					if (shard.state == engine::server::ShardState::Offline)
						continue;
					if (auto shardConn = shardRegistry.GetShardConnection(shard.shard_id))
					{
						if (!stopPkt.empty() && server.Send(*shardConn, stopPkt))
							++shardsOrdered;
					}
					const auto lostPkt = engine::network::BuildShardLostNotificationPacket(shard.shard_id,
						engine::network::ShardLostReason::Shutdown);
					for (const auto& b : sessionCharMap.TakeByShard(shard.shard_id))
					{
						if (!lostPkt.empty() && server.Send(b.connId, lostPkt))
							++clientsNotified;
					}
				}
				LOG_WARN(Server, "[ServerMain] ETAPE5.3 arrêt des shards : shards_ordonnes={} clients_renvoyes={} (sortie du master dans {:.0f} s)",
					shardsOrdered, clientsNotified, config.GetDouble("master.shutdown.drain_sec", 15.0));
			}
			else if (action.kind == Kind::Exit)
			{
				LOG_WARN(Server, "[ServerMain] ETAPE5.3 vidage terminé : arrêt du master");
				g_quit = 1;
			}
		}
		// Roadmap-4 (2026-07-19) — jobs périodiques (intervalles internes).
		jobScheduler.Tick();
		if (now - lastSummaryLog >= kSummaryInterval)
		{
			lastSummaryLog = now;
			engine::server::NetServerStats sumStats;
			server.GetNetworkStats(sumStats);
			uint64_t sumSessions = sessionManager.GetActiveCount();
			auto sumShards = shardRegistry.ListShards();
			uint64_t sumShardsOnline = 0;
			for (const auto& s : sumShards)
			{
				if (s.state == engine::server::ShardState::Online || s.state == engine::server::ShardState::Degraded)
					++sumShardsOnline;
			}
			bool dbOk = readyCheck();
			const char* shardHint = (sumShardsOnline == 0)
				? " | shards: aucun shard jeu connecté (attendu tant qu’aucun serveur de monde ne s’enregistre)"
				: "";
			LOG_INFO(Net, "[ServerMain] cluster summary: conn_active={} sessions_active={} shards_online={} auth_success={} auth_fail={} db_ok={}{}",
				sumStats.connectionsActive, sumSessions, sumShardsOnline,
				authHandler.GetAuthSuccessTotal(), authHandler.GetAuthFailTotal(), dbOk ? 1 : 0, shardHint);
		}

		if (now - lastWatchdog >= kWatchdogInterval && !stallGuard.ChecksAllowed(nowSec))
		{
			// ETAPE5.2 — contrôle reporté : on le retente au prochain intervalle.
			lastWatchdog = now;
			if (!stallSkipLogged)
			{
				LOG_INFO(Server, "[ServerMain] ETAPE5.2 expirations (heartbeats shards, sessions) reportées apres calage");
				stallSkipLogged = true;
			}
		}
		if (now - lastWatchdog >= kWatchdogInterval && stallGuard.SuspensionCapped(nowSec) && !stallCapLogged)
		{
			LOG_WARN(Server, "[ServerMain] ETAPE5.2 gels répétés : suspension plafonnée a {:.0f} s, expirations reprises",
				stallGuard.Config().maxSuspendSeconds);
			stallCapLogged = true;
		}
		if (now - lastWatchdog >= kWatchdogInterval)
		{
			lastWatchdog = now;
			sessionManager.EvictExpired();
			LOG_DEBUG(Server, "[MAIN_SRV] EvictStaleHeartbeats timeout={}", shardHeartbeatTimeoutSec);
			shardRegistry.EvictStaleHeartbeats(shardHeartbeatTimeoutSec);
			auto expired = connSessionMap.CollectExpired(sessionManager);
			for (const auto& [connId, sessionId] : expired)
			{
				server.CloseConnection(connId, engine::server::DisconnectReason::HeartbeatTimeout);
				sessionManager.Close(sessionId, engine::server::SessionCloseReason::HeartbeatTimeout);
				// Phase 4 chat — purge le binding character actif pour ne pas leak
				// dans le whisper directory.
				markGroupOffline(connId);
				sessionCharMap.Remove(connId);
				{
					// FIX.5 — la connexion ne porte plus de session : oubli de sa fermeture.
					std::lock_guard<std::mutex> lock(closedSessionConnsMutex);
					closedSessionConns.erase(connId);
				}
				LOG_INFO(Net, "[ServerMain] Session expired (connId={}, session_id={}), connection closed", connId, sessionId);
			}
		}

		if (g_net_stats)
		{
			auto now = std::chrono::steady_clock::now();
			if (now - lastStatsDump >= kStatsInterval)
			{
				engine::server::NetServerStats stats;
				server.GetNetworkStats(stats);
				LogNetworkStats(stats);
				lastStatsDump = now;
			}
		}

		// ETAPE5.6 — prélèvements d'or non confirmés dans le délai : annulés (5 s).
		if (now - lastMailTransferSweep >= std::chrono::seconds(5))
		{
			lastMailTransferSweep = now;
			mailHandler.SweepExpiredTransfers(static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::system_clock::now().time_since_epoch()).count()));
		}

		// Phase 5 Lunar — Tick periodique (5 min) detection changement de phase.
		// Le Tick compare avec la derniere phase broadcastee et push 194 si different.
		if (now - lastLunarTickTime >= kLunarTickInterval)
		{
			const uint64_t realNowMs = static_cast<uint64_t>(
				std::chrono::duration_cast<std::chrono::milliseconds>(
					std::chrono::system_clock::now().time_since_epoch()).count());
			lunarHandler.Tick(realNowMs);
			lastLunarTickTime = now;
		}
	}

	serverRegistry.SetOffline();
	LOG_DEBUG(Server, "[MAIN_SRV] main loop exited, avant Shutdow");
	if (g_net_stats)
	{
		engine::server::NetServerStats stats;
		server.GetNetworkStats(stats);
		LOG_INFO(Net, "[ServerMain] Final network stats:");
		LogNetworkStats(stats);
		uint64_t totalDisconnects = 0;
		for (size_t i = 0; i < static_cast<size_t>(engine::server::DisconnectReason::Count); ++i)
			totalDisconnects += stats.disconnectByReason[i];
		if (totalDisconnects > 0)
			LOG_INFO(Net, "[ServerMain] Disconnect histogram: peer_closed={} EPOLLERR={} EPOLLHUP={} invalid_pkt={} decode_fail={} rate_limit={} handshake_timeout={} tls_fail={} ssl_r={} ssl_w={} recv={} send={} tx_cap={} heartbeat_timeout={}",
				stats.disconnectByReason[0], stats.disconnectByReason[1], stats.disconnectByReason[2], stats.disconnectByReason[3], stats.disconnectByReason[4],
				stats.disconnectByReason[5], stats.disconnectByReason[6], stats.disconnectByReason[7], stats.disconnectByReason[8], stats.disconnectByReason[9],
				stats.disconnectByReason[10], stats.disconnectByReason[11], stats.disconnectByReason[12], stats.disconnectByReason[13]);
	}

	server.Shutdown();
	LOG_INFO(Server, "[MAIN_SRV] NetServer::Shutdown OK");
	healthEndpoint.Shutdown();
	dbPool.Shutdown();
	LOG_INFO(Net, "[ServerMain] Shutdown complete");
	LOG_INFO(Server, "[MAIN_SRV] shutdown complete");
	engine::core::Log::Shutdown();
	return 0;
}
