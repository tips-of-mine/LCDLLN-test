#pragma once
// v1.0.146 — transferts de personnages entre shards pour les cartes instanciées
// (décision I6 b du 02/12/2026 : un shard dédié porte les exemplaires).
//
// kOpcodeShardToMasterInstanceTransfer (218), reçu d'un shard enregistré :
//   - ToInstance : le shard du monde envoie un joueur vers le shard d'instances le
//     moins chargé ; Return : le shard d'instances le renvoie au shard d'origine ;
//   - le master enregistre le transfert (ShardTransferRegistry), relaie le contexte au
//     shard d'arrivée (kOpcodeMasterToShardInstanceArrival, 219) et prévient le client
//     (kOpcodeShardTransferNotification, 220) qui refait son EnterWorld ciblé ;
//   - aucun shard d'arrivée possible (aucun shard d'instances en ligne, shard d'origine
//     tombé) ou joueur absent de la session : le contexte est renvoyé au shard
//     demandeur (cible = lui-même), qui garde le joueur et joue l'exemplaire en local.

#include <cstddef>
#include <cstdint>

namespace engine::server
{
	class NetServer;
	class ShardRegistry;
	class SessionCharacterMap;
	class ShardTransferRegistry;

	class InstanceTransferHandler
	{
	public:
		void SetServer(NetServer* server) { m_server = server; }
		void SetShardRegistry(ShardRegistry* registry) { m_registry = registry; }
		void SetSessionCharacterMap(SessionCharacterMap* map) { m_charMap = map; }
		void SetTransferRegistry(ShardTransferRegistry* transfers) { m_transfers = transfers; }

		/// Traite un paquet 218 reçu sur \p connId (ignoré hors connexion de shard).
		void HandleShardPacket(uint32_t connId, const uint8_t* payload, size_t payloadSize);

		/// Après un EnterWorld ordinaire réussi (\p clientConn) : le personnage avait quitté un
		/// exemplaire distant par déconnexion → transfert « Rejoin » vers le shard d'instances,
		/// qui le replace dans l'exemplaire s'il vit encore, sinon le renvoie devant la porte.
		void MaybeRejoinAfterEnterWorld(uint32_t clientConn, uint64_t accountId, uint64_t characterId);

	private:
		NetServer* m_server = nullptr;
		ShardRegistry* m_registry = nullptr;
		SessionCharacterMap* m_charMap = nullptr;
		ShardTransferRegistry* m_transfers = nullptr;
	};
}
