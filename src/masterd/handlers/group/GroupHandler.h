#pragma once
// Lot 3.4 — groupes tenus par le master : commandes des shards (221), statistiques
// des membres (224), présence (entrée en jeu, fermeture de session) et poussée de
// l'état des groupes (222) et des avis (223) aux shards concernés.

#include "src/masterd/Groups/GroupDirectory.h"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string_view>
#include <vector>

namespace engine::server
{
	class NetServer;
	class ShardRegistry;

	class GroupHandler
	{
	public:
		void SetServer(NetServer* server) { m_server = server; }
		void SetShardRegistry(ShardRegistry* registry) { m_registry = registry; }

		/// Commande de groupe reçue d'un shard (\p connId doit être celle d'un shard).
		void HandleCommand(uint32_t connId, const uint8_t* payload, size_t payloadSize);
		/// Vie et mana des membres présents sur un shard.
		void HandleStats(uint32_t connId, const uint8_t* payload, size_t payloadSize);

		/// Entrée en jeu (ou transfert) de \p characterId sur \p shardId : son groupe est
		/// repoussé (au nouveau shard compris).
		void OnPresence(uint64_t characterId, uint64_t accountId, std::string_view name, uint32_t shardId);
		/// Session fermée : membre hors ligne, groupe repoussé.
		void OnOffline(uint64_t characterId);


	private:
		/// Pousse l'état de \p groupId à chaque shard qui héberge un membre, avec les
		/// retraits \p removed (aussi poussés au shard de chaque personnage retiré).
		void PushGroup(uint32_t groupId, const std::vector<uint64_t>& removed);
		/// Avis à \p characterId (via son shard), ignoré s'il est hors ligne.
		void Notify(uint64_t characterId, bool inviteFrom, std::string_view text);
		void SendToShard(uint32_t shardId, const std::vector<uint8_t>& packet);

		NetServer* m_server = nullptr;
		ShardRegistry* m_registry = nullptr;
		std::mutex m_mutex; ///< appels depuis le thread réseau et la boucle principale
		groups::GroupDirectory m_directory;
	};
}
