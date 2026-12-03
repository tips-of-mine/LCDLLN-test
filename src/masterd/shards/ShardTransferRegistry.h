#pragma once
// v1.0.146 — transferts de personnages entre shards en attente (cartes instanciées).
//
// Le master enregistre un transfert quand un shard le demande (porte d'une carte
// instanciée, sortie d'un exemplaire) ; le client, prévenu, refait son EnterWorld
// avec le shard visé. Cet EnterWorld ciblé n'est accepté que s'il consomme un
// transfert en attente pour ce personnage, ce compte et ce shard, avant expiration :
// un client ne peut donc pas choisir seul de rejoindre le shard d'instances.
//
// Pur (pas de réseau ni de base), thread-safe (verrou interne).

#include "src/shared/network/ShardPayloads.h"

#include <cstdint>
#include <mutex>
#include <optional>
#include <unordered_map>

namespace engine::server
{
	class ShardTransferRegistry
	{
	public:
		/// Durée de validité d'un transfert annoncé (ms).
		static constexpr uint64_t kTransferTtlMs = 60'000u;

		/// Enregistre (ou remplace) le transfert de \p characterId vers \p targetShardId.
		void Add(uint64_t characterId, uint64_t accountId, uint32_t targetShardId, uint64_t nowMs)
		{
			std::lock_guard lock(m_mutex);
			m_pending[characterId] = Pending{ accountId, targetShardId, nowMs + kTransferTtlMs };
		}

		/// Consomme le transfert de \p characterId s'il vise \p targetShardId pour
		/// \p accountId et n'a pas expiré. \return vrai si accepté (retiré dans tous les cas
		/// où il a expiré).
		bool Consume(uint64_t characterId, uint64_t accountId, uint32_t targetShardId, uint64_t nowMs)
		{
			std::lock_guard lock(m_mutex);
			const auto it = m_pending.find(characterId);
			if (it == m_pending.end())
				return false;
			if (nowMs > it->second.expiresAtMs)
			{
				m_pending.erase(it);
				return false;
			}
			if (it->second.accountId != accountId || it->second.targetShardId != targetShardId)
				return false;
			m_pending.erase(it);
			return true;
		}

		/// Durée (ms) pendant laquelle un joueur entré dans un exemplaire distant y est
		/// renvoyé à sa reconnexion (au-delà, l'exemplaire vide est mort : 10 min).
		static constexpr uint64_t kStickyTtlMs = 15u * 60u * 1000u;

		/// Joueur entré dans un exemplaire du shard d'instances : contexte d'arrivée gardé
		/// pour l'y renvoyer s'il se reconnecte (décision I3 a). Rafraîchi à chaque entrée.
		void SetSticky(const engine::network::InstanceTransferPayload& arrival, uint64_t nowMs)
		{
			std::lock_guard lock(m_mutex);
			m_sticky[arrival.characterId] = Sticky{ arrival, nowMs + kStickyTtlMs };
		}

		/// Retour devant la porte : plus de renvoi à la reconnexion.
		void ClearSticky(uint64_t characterId)
		{
			std::lock_guard lock(m_mutex);
			m_sticky.erase(characterId);
		}

		/// Contexte d'arrivée gardé pour \p characterId (nullopt si aucun ou expiré).
		std::optional<engine::network::InstanceTransferPayload> FindSticky(uint64_t characterId, uint64_t nowMs)
		{
			std::lock_guard lock(m_mutex);
			const auto it = m_sticky.find(characterId);
			if (it == m_sticky.end())
				return std::nullopt;
			if (nowMs > it->second.expiresAtMs)
			{
				m_sticky.erase(it);
				return std::nullopt;
			}
			return it->second.arrival;
		}

		/// Nombre de transferts en attente (expirés compris tant qu'ils n'ont pas été vus).
		size_t Count() const
		{
			std::lock_guard lock(m_mutex);
			return m_pending.size();
		}

	private:
		struct Pending
		{
			uint64_t accountId = 0;
			uint32_t targetShardId = 0;
			uint64_t expiresAtMs = 0;
		};
		struct Sticky
		{
			engine::network::InstanceTransferPayload arrival;
			uint64_t expiresAtMs = 0;
		};
		mutable std::mutex m_mutex;
		std::unordered_map<uint64_t, Pending> m_pending;
		std::unordered_map<uint64_t, Sticky> m_sticky;
	};
}
