#pragma once

#include "src/shared/network/ServerMeta.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine::server
{
	/// Shard state machine: registering → online → degraded → offline (Master is source of truth).
	enum class ShardState : uint8_t
	{
		Registering = 0,
		Online = 1,
		Degraded = 2,
		Offline = 3
	};

	/// Immutable snapshot of a shard entry (capacity, load, last_heartbeat, endpoint/region).
	struct ShardInfo
	{
		uint32_t shard_id = 0;
		std::string name;          ///< Identifiant technique unique (clé interne).
		std::string endpoint;
		std::string udp_endpoint;  ///< TB.1: endpoint UDP gameplay annoncé (relayé au client via SERVER_LIST).
		std::string region;
		uint32_t max_capacity = 0;
		uint32_t current_load = 0;
		std::chrono::steady_clock::time_point last_heartbeat{};
		ShardState state = ShardState::Registering;
		bool saturated = false;    ///< ETAPE5.4 : contre-pression annoncée au dernier heartbeat.
		std::string display_name;  ///< Nom public affiché (repli sur name si vide à l'enregistrement).
		engine::network::ShardGameMode game_mode = engine::network::ShardGameMode::PvE;
		engine::network::ShardRuleset ruleset = engine::network::ShardRuleset::Cooperative;
		/// v1.0.146 — rôle annoncé (World : royaume listé ; Instances : cartes instanciées,
		/// jamais listé ni choisi par SelectShard).
		engine::network::ShardRole role = engine::network::ShardRole::World;
	};

	/// v1.0.146 — premier identifiant (exclu) des shards d'instances.
	inline constexpr uint32_t kInstanceShardIdBase = 1000u;

	/// In-memory shard registry (Master source of truth). Optional persistence by caller (e.g. to shards table).
	/// Thread-safe. Timeout heartbeat => offline via EvictStaleHeartbeats.
	class ShardRegistry
	{
	public:
		ShardRegistry() = default;
		~ShardRegistry() = default;
		ShardRegistry(const ShardRegistry&) = delete;
		ShardRegistry& operator=(const ShardRegistry&) = delete;

		/// Registers a new shard (state Registering). Returns shard_id or nullopt if name duplicate.
		/// \param display_name nom public affiché ; si vide, on retombe sur \p name.
		/// \param game_mode mode de jeu annoncé (PvE/PvP).
		/// \param ruleset règle annoncée (liste fermée).
		std::optional<uint32_t> RegisterShard(std::string name, std::string endpoint, std::string udp_endpoint, uint32_t max_capacity,
			std::string region = {}, std::string display_name = {},
			engine::network::ShardGameMode game_mode = engine::network::ShardGameMode::PvE,
			engine::network::ShardRuleset ruleset = engine::network::ShardRuleset::Cooperative, engine::network::ShardRole role = engine::network::ShardRole::World);

		/// FIX.3 — Met à jour ce qu'un shard déjà connu annonce lors d'un réenregistrement
		/// (même nom) : endpoints TCP/UDP, capacité, région, présentation publique.
		/// Sans cet appel, l'entrée gardait les valeurs du tout premier enregistrement :
		/// un shard relancé avec un nouvel endpoint UDP restait annoncé avec l'ancien (vide)
		/// dans SERVER_LIST tant que le master n'était pas redémarré (incident 28/10/2026).
		/// \param display_name nom public ; vide = repli sur le nom technique.
		/// \return true si le shard existe ; false sinon (aucun effet).
		/// Thread-safe (verrou interne). Journalise chaque champ qui change (INFO).
		bool UpdateShardAnnouncement(uint32_t shard_id, std::string endpoint, std::string udp_endpoint, uint32_t max_capacity,
			std::string region, std::string display_name,
			engine::network::ShardGameMode game_mode, engine::network::ShardRuleset ruleset);

		/// Updates last_heartbeat (and optionally current_load). If state was Registering, transitions to Online.
		/// Returns true if shard exists and was updated.
		/// \param saturated ETAPE5.4 : contre-pression annoncée par le shard (délestage, file de
		///        sauvegarde pleine). Un shard saturé passe Degraded (plus de nouveaux joueurs)
		///        tant qu'il l'annonce, quel que soit son taux de remplissage.
		///        nullopt (réenregistrement) : la valeur précédente est conservée.
		bool UpdateHeartbeat(uint32_t shard_id, uint32_t current_load = 0, std::optional<bool> saturated = std::nullopt);

		/// Marks the shard as Offline.
		/// Returns true if shard existed.
		bool MarkDown(uint32_t shard_id);

		/// Marks any shard as Offline when last_heartbeat is older than \a timeout_sec.
		/// Optional \a as_of for tests; when nullopt, uses steady_clock::now().
		void EvictStaleHeartbeats(int timeout_sec, std::optional<std::chrono::steady_clock::time_point> as_of = std::nullopt);

		/// Callback invoked when a shard is marked offline by the watchdog (M22.3 "event interne shard_down").
		void SetShardDownCallback(std::function<void(uint32_t shard_id)> cb);

		/// Load ratio (current_load / max_capacity) above which a shard transitions to Degraded. Default 0.90.
		void SetDegradedLoadThreshold(double threshold);

		/// Callback invoked when a shard transitions to Degraded (STAB.10).
		void SetShardDegradedCallback(std::function<void(uint32_t shard_id)> cb);

		/// Returns a copy of the shard entry, or nullopt if not found.
		std::optional<ShardInfo> GetShard(uint32_t shard_id) const;

		/// Returns all shards (copy). Order unspecified.
		std::vector<ShardInfo> ListShards() const;

		/// M22.5: returns Online shard with lowest load ratio (current_load/max_capacity). Excludes Offline and Degraded.
		/// v1.0.146 : ne choisit que les shards du monde (rôle World).
		std::optional<ShardInfo> SelectShard() const;

		/// v1.0.146 — shard d'instances en ligne le moins chargé (nullopt si aucun).
		std::optional<ShardInfo> SelectInstanceShard() const;

		/// v1.0.146 — fixe le rôle annoncé par le shard (enregistrement). No-op si inconnu.
		void SetShardRole(uint32_t shard_id, engine::network::ShardRole role);

		/// v1.0.146 — shard dont la connexion TCP vers le master est \p connId (nullopt sinon).
		std::optional<uint32_t> FindShardByConnection(uint32_t connId) const;

		/// TA.3 — Mémorise (ou rafraîchit) la `connId` TCP sur laquelle le shard est connecté
		/// au master. Permet au master d'émettre une commande push (ex.
		/// `kOpcodeMasterToShardAdmitCharacter`) via `NetServer::Send(connId, ...)` en
		/// réutilisant la connexion long-vivante initiée par `ShardToMasterClient`. Appelé
		/// par `ShardRegisterHandler` à chaque (re-)register. No-op si shard_id inconnu.
		void SetShardConnection(uint32_t shard_id, uint32_t connId);

		/// TA.3 — Récupère la connId TCP du shard. `nullopt` si aucune connexion mémorisée.
		std::optional<uint32_t> GetShardConnection(uint32_t shard_id) const;

	private:
		struct Entry
		{
			uint32_t shard_id = 0;
			std::string name;
			std::string endpoint;
			std::string udp_endpoint;
			std::string region;
			uint32_t max_capacity = 0;
			uint32_t current_load = 0;
			std::chrono::steady_clock::time_point last_heartbeat{};
			ShardState state = ShardState::Registering;
			bool saturated = false;
			std::string display_name;
			engine::network::ShardGameMode game_mode = engine::network::ShardGameMode::PvE;
			engine::network::ShardRuleset ruleset = engine::network::ShardRuleset::Cooperative;
			engine::network::ShardRole role = engine::network::ShardRole::World;
		};
		/// Sélection du shard en ligne le moins chargé ayant le rôle \p role (verrou tenu).
		std::optional<ShardInfo> SelectByRoleLocked(engine::network::ShardRole role) const;
		mutable std::mutex m_mutex;
		std::unordered_map<uint32_t, Entry> m_shards;
		std::unordered_map<std::string, uint32_t> m_name_to_id;
		/// TA.3 — Mapping shard_id → connId TCP. Tenu synchronisé par `ShardRegisterHandler`
		/// à chaque (re-)register du shard. Permet au master d'émettre des push vers le shard
		/// via `NetServer::Send(connId, ...)`.
		std::unordered_map<uint32_t, uint32_t> m_shard_connections;
		uint32_t m_next_id = 1;
		/// v1.0.146 — identifiants des shards d'instances (plage distincte des royaumes).
		uint32_t m_next_instance_id = kInstanceShardIdBase + 1u;
		std::function<void(uint32_t)> m_shard_down_callback;
		double m_degraded_load_threshold = 0.90;
		std::function<void(uint32_t)> m_shard_degraded_callback;
	};
}
