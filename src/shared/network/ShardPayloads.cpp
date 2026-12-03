#include "src/shared/network/ShardPayloads.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include "src/shared/network/ByteReader.h"
#include "src/shared/network/ByteWriter.h"
#include "src/shared/network/PacketBuilder.h"

#include <vector>

namespace engine::network
{
	std::optional<ShardRegisterPayload> ParseShardRegisterPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		ShardRegisterPayload out;
		if (!r.ReadString(out.name) || !r.ReadString(out.endpoint) || !r.ReadString(out.udp_endpoint))
			return std::nullopt;
		if (!r.ReadU32(out.max_capacity) || !r.ReadU32(out.current_load))
			return std::nullopt;
		if (!r.ReadString(out.build_version))
			return std::nullopt;
		// Présentation publique (M-server-meta). display_name + 2 octets enum.
		if (!r.ReadString(out.display_name))
			return std::nullopt;
		uint8_t modeByte = 0;
		uint8_t rulesetByte = 0;
		if (!r.ReadBytes(&modeByte, 1) || !r.ReadBytes(&rulesetByte, 1))
			return std::nullopt;
		out.game_mode = ClampGameMode(modeByte);
		out.ruleset = ClampRuleset(rulesetByte);
		if (!r.ReadString(out.region))
			return std::nullopt;
		// v1.0.146 — rôle (octet en queue, absent chez un shard antérieur = World).
		uint8_t roleByte = 0;
		if (r.Remaining() > 0u && r.ReadBytes(&roleByte, 1))
			out.role = roleByte == static_cast<uint8_t>(ShardRole::Instances) ? ShardRole::Instances : ShardRole::World;
		return out;
	}

	std::vector<uint8_t> BuildShardRegisterPayload(std::string_view name, std::string_view endpoint,
		std::string_view udp_endpoint, uint32_t max_capacity, uint32_t current_load, std::string_view build_version,
		std::string_view display_name, ShardGameMode game_mode, ShardRuleset ruleset, std::string_view region, ShardRole role)
	{
		std::vector<uint8_t> buf(kProtocolV1MaxPacketSize, 0u);
		ByteWriter w(buf.data(), buf.size());
		if (!w.WriteString(name) || !w.WriteString(endpoint) || !w.WriteString(udp_endpoint) || !w.WriteU32(max_capacity) || !w.WriteU32(current_load) || !w.WriteString(build_version))
			return {};
		const uint8_t modeByte = static_cast<uint8_t>(game_mode);
		const uint8_t rulesetByte = static_cast<uint8_t>(ruleset);
		if (!w.WriteString(display_name) || !w.WriteBytes(&modeByte, 1) || !w.WriteBytes(&rulesetByte, 1))
			return {};
		if (!w.WriteString(region))
			return {};
		const uint8_t roleByte = static_cast<uint8_t>(role);
		if (!w.WriteBytes(&roleByte, 1))
			return {};
		buf.resize(w.Offset());
		return buf;
	}

	std::optional<ShardRegisterOkPayload> ParseShardRegisterOkPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr || payloadSize < 4u)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		ShardRegisterOkPayload out;
		if (!r.ReadU32(out.shard_id))
			return std::nullopt;
		return out;
	}

	std::vector<uint8_t> BuildShardRegisterOkPacket(uint32_t shard_id, uint32_t requestId)
	{
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteU32(shard_id))
			return {};
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(kOpcodeShardRegisterOk, 0, requestId, 0, payloadBytes))
			return {};
		return builder.Data();
	}

	std::vector<uint8_t> BuildShardRegisterErrorPacket(ShardRegisterErrorCode code, uint32_t requestId)
	{
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteU32(static_cast<uint32_t>(code)))
			return {};
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(kOpcodeShardRegisterError, 0, requestId, 0, payloadBytes))
			return {};
		return builder.Data();
	}

	std::optional<ShardHeartbeatPayload> ParseShardHeartbeatPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr || payloadSize < 16u)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		ShardHeartbeatPayload out;
		if (!r.ReadU32(out.shard_id) || !r.ReadU32(out.current_load) || !r.ReadU64(out.timestamp))
			return std::nullopt;
		// v9 : tableau optionnel de joueurs en queue. Absent pour un heartbeat legacy
		// (Remaining() == 0). Si présent, on lit u16 playerCount puis chaque entrée.
		if (r.Remaining() > 0u)
		{
			uint16_t playerCount = 0;
			if (!r.ReadU16(playerCount))
				return std::nullopt;
			out.players.reserve(playerCount);
			for (uint16_t i = 0; i < playerCount; ++i)
			{
				ShardPlayerPresence p;
				if (!r.ReadU64(p.accountId) || !r.ReadU64(p.characterId)
					|| !r.ReadU32(p.level) || !r.ReadU32(p.zoneId))
					return std::nullopt;
				out.players.push_back(p);
			}
			// ETAPE5.4 — queue de contre-pression : u8 version, u8 longueur, puis les champs.
			// Une version future plus longue reste lisible (on lit les 3 premiers octets des
			// champs, le reste est ignoré). Compatibilité : ce parseur NE DOIT JAMAIS rejeter
			// des octets restants (un shard plus récent peut en ajouter).
			if (r.Remaining() >= 2u)
			{
				uint8_t head[2] = { 0u, 0u };
				if (r.ReadBytes(head, 2u) && head[0] >= 1u && head[1] >= 3u && r.Remaining() >= head[1])
				{
					uint8_t flags = 0;
					uint16_t loadPercent = 0;
					if (r.ReadBytes(&flags, 1u) && r.ReadU16(loadPercent))
					{
						out.hasBackPressure = true;
						out.saturated = (flags & 1u) != 0u;
						out.tickLoadPercent = loadPercent;
					}
				}
			}
		}
		return out;
	}

	std::vector<uint8_t> BuildShardHeartbeatPayload(uint32_t shard_id, uint32_t current_load, uint64_t timestamp,
		const std::vector<ShardPlayerPresence>& players, const ShardBackPressure* backPressure)
	{
		// 16 octets fixes + (si joueurs OU contre-pression) u16 count + 24 octets/joueur
		// + (ETAPE5.4, si contre-pression) u8 version, u8 drapeaux, u16 charge.
		const bool withArray = !players.empty() || backPressure != nullptr;
		const size_t total = (withArray ? (16u + 2u + players.size() * 24u) : 16u) + (backPressure ? 5u : 0u);
		std::vector<uint8_t> buf(total, 0u);
		ByteWriter w(buf.data(), buf.size());
		if (!w.WriteU32(shard_id) || !w.WriteU32(current_load) || !w.WriteU64(timestamp))
			return {};
		if (backPressure != nullptr)
		{
			if (!w.WriteU16(static_cast<uint16_t>(players.size())))
				return {};
			for (const auto& p : players)
			{
				if (!w.WriteU64(p.accountId) || !w.WriteU64(p.characterId)
					|| !w.WriteU32(p.level) || !w.WriteU32(p.zoneId))
					return {};
			}
			// u8 version, u8 longueur des champs qui suivent (3 en v1), u8 drapeaux, u16 charge.
			const uint8_t tail[3] = { 1u, 3u, static_cast<uint8_t>(backPressure->saturated ? 1u : 0u) };
			if (!w.WriteBytes(tail, 3u) || !w.WriteU16(backPressure->tickLoadPercent))
				return {};
			return buf;
		}
		if (!players.empty())
		{
			if (!w.WriteU16(static_cast<uint16_t>(players.size())))
				return {};
			for (const auto& p : players)
			{
				if (!w.WriteU64(p.accountId) || !w.WriteU64(p.characterId)
					|| !w.WriteU32(p.level) || !w.WriteU32(p.zoneId))
					return {};
			}
		}
		return buf;
	}

	std::optional<AdmitCharacterPayload> ParseAdmitCharacterPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr || payloadSize < 16u)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		AdmitCharacterPayload out;
		if (!r.ReadU64(out.account_id) || !r.ReadU64(out.character_id))
			return std::nullopt;
		// TD.5 — character_name optionnel : un master ancien ne l'enverra pas et le payload
		// s'arrête à 16 octets. Dans ce cas, on garde out.character_name vide et le shard
		// retombera sur le fallback "P<clientId>" (comportement legacy).
		if (r.Remaining() > 0u)
		{
			if (!r.ReadString(out.character_name))
				return std::nullopt;
		}
		// TD.6 — gender optionnel : un master sans la migration 0067 ne l'enverra pas. Dans
		// ce cas, le client retombera sur "male" par défaut côté rendu.
		if (r.Remaining() > 0u)
		{
			if (!r.ReadString(out.gender))
				return std::nullopt;
		}
		// Roadmap-7 — guild_id optionnel EN QUEUE (après gender, ne jamais insérer
		// avant les champs optionnels existants) : un master ancien ne l'émet pas
		// → 0 (sans guilde), repli propre côté shard (pas de partage guilde).
		if (r.Remaining() > 0u)
		{
			if (!r.ReadU64(out.guild_id))
				return std::nullopt;
		}
		// ETAPE1.2 — owner_generation optionnel EN QUEUE (après guild_id) : un master
		// ancien ne l'émet pas → 0 (verrou de propriété inconnu, mode legacy).
		if (r.Remaining() > 0u)
		{
			if (!r.ReadU64(out.owner_generation))
				return std::nullopt;
		}
		// ETAPE3.1 — clé de session UDP optionnelle EN QUEUE (après owner_generation),
		// 32 octets ; une clé tronquée est refusée.
		if (r.Remaining() > 0u)
		{
			// Clé tronquée : refus. Octets au-delà de la clé : ignorés (champs futurs).
			if (r.Remaining() < out.udp_session_key.size()
				|| !r.ReadBytes(out.udp_session_key.data(), out.udp_session_key.size()))
				return std::nullopt;
			out.has_udp_session_key = true;
		}
		return out;
	}

	std::vector<uint8_t> BuildAdmitCharacterPacket(uint64_t account_id, uint64_t character_id,
		std::string_view character_name, std::string_view gender, uint64_t guild_id,
		uint64_t owner_generation, const std::array<uint8_t, 32>* udp_session_key)
	{
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteU64(account_id) || !w.WriteU64(character_id))
			return {};
		if (!w.WriteString(character_name))
			return {};
		if (!w.WriteString(gender))
			return {};
		// Roadmap-7 — guilde du compte, champ additif en queue (cf. Parse).
		if (!w.WriteU64(guild_id))
			return {};
		// ETAPE1.2 — génération du verrou de propriété, champ additif en queue.
		if (!w.WriteU64(owner_generation))
			return {};
		// ETAPE3.1 — clé de session UDP du client, champ additif en queue.
		if (udp_session_key != nullptr && !w.WriteBytes(udp_session_key->data(), udp_session_key->size()))
			return {};
		const size_t payloadBytes = w.Offset();
		// Push master→shard, pas de request_id ni session.
		if (!builder.Finalize(kOpcodeMasterToShardAdmitCharacter, 0, 0, 0, payloadBytes))
			return {};
		return builder.Data();
	}

	// ETAPE5.1 — notification de perte de shard (Master → Client, push).
	std::vector<uint8_t> BuildShardLostNotificationPacket(uint32_t shardId, ShardLostReason reason, uint64_t sessionId)
	{
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		const uint8_t reasonByte = static_cast<uint8_t>(reason);
		if (!w.WriteU32(shardId) || !w.WriteBytes(&reasonByte, 1))
			return {};
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(kOpcodeShardLostNotification, 0, 0, sessionId, payloadBytes))
			return {};
		return builder.Data();
	}

	std::optional<ShardLostNotificationPayload> ParseShardLostNotificationPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr || payloadSize < 5u)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		ShardLostNotificationPayload out;
		uint8_t reason = 0;
		if (!r.ReadU32(out.shardId) || !r.ReadBytes(&reason, 1))
			return std::nullopt;
		out.reason = static_cast<ShardLostReason>(reason);
		return out;
	}

	// ETAPE5.3 — ordre d'arrêt ordonné (Master → Shard, push).
	std::vector<uint8_t> BuildMasterToShardShutdownPacket(std::string_view reason)
	{
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		// Motif borné à 200 octets, coupé sur une frontière de caractère UTF-8.
		size_t cut = (std::min)(reason.size(), static_cast<size_t>(200));
		while (cut > 0u && cut < reason.size() && (static_cast<unsigned char>(reason[cut]) & 0xC0u) == 0x80u)
			--cut;
		if (!w.WriteString(reason.substr(0, cut)))
			return {};
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(kOpcodeMasterToShardShutdown, 0, 0, 0, payloadBytes))
			return {};
		return builder.Data();
	}

	std::optional<std::string> ParseMasterToShardShutdownPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr || payloadSize < 2u)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		std::string reason;
		if (!r.ReadString(reason))
			return std::nullopt;
		return reason;
	}

	// ETAPE5.6 — or joint à un courrier (deux phases master / shard).
	std::vector<uint8_t> BuildMailDebitPacket(const MailDebitPayload& p)
	{
		if (p.operationId.empty() || p.operationId.size() > 96u)
			return {};
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteString(p.operationId) || !w.WriteU64(p.characterId) || !w.WriteU64(p.gold))
			return {};
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(kOpcodeMasterToShardMailDebit, 0, 0, 0, payloadBytes))
			return {};
		return builder.Data();
	}

	std::optional<MailDebitPayload> ParseMailDebitPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr || payloadSize < 2u + 16u)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		MailDebitPayload out;
		if (!r.ReadString(out.operationId) || !r.ReadU64(out.characterId) || !r.ReadU64(out.gold))
			return std::nullopt;
		if (out.operationId.empty() || out.operationId.size() > 96u)
			return std::nullopt;
		return out;
	}

	std::vector<uint8_t> BuildMailDebitResultPacket(const MailDebitResultPayload& p)
	{
		if (p.operationId.empty() || p.operationId.size() > 96u)
			return {};
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteString(p.operationId) || !w.WriteBytes(&p.result, 1u))
			return {};
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(kOpcodeShardToMasterMailDebitResult, 0, 0, 0, payloadBytes))
			return {};
		return builder.Data();
	}

	std::optional<MailDebitResultPayload> ParseMailDebitResultPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr || payloadSize < 3u)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		MailDebitResultPayload out;
		if (!r.ReadString(out.operationId) || !r.ReadBytes(&out.result, 1u))
			return std::nullopt;
		if (out.operationId.empty() || out.operationId.size() > 96u)
			return std::nullopt;
		return out;
	}

	std::vector<uint8_t> BuildMailboxPokePacket(uint64_t characterId)
	{
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteU64(characterId))
			return {};
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(kOpcodeMasterToShardMailboxPoke, 0, 0, 0, payloadBytes))
			return {};
		return builder.Data();
	}

	std::optional<uint64_t> ParseMailboxPokePayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr || payloadSize < 8u)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		uint64_t characterId = 0;
		if (!r.ReadU64(characterId) || characterId == 0u)
			return std::nullopt;
		return characterId;
	}

	// ADM.0 — commandes de jeu relayées (Master → Shard 216, Shard → Master 217).
	namespace
	{
		/// Tronque sans couper un caractère UTF-8 (lignes et arguments du wire MJ).
		std::string_view CutUtf8(std::string_view text, size_t maxBytes)
		{
			if (text.size() <= maxBytes)
				return text;
			size_t cut = maxBytes;
			while (cut > 0u && (static_cast<unsigned char>(text[cut]) & 0xC0u) == 0x80u)
				--cut;
			return text.substr(0, cut);
		}
	}

	std::vector<uint8_t> BuildMasterToShardGmCommandPacket(const GmCommandRequestPayload& p)
	{
		if (p.requestId == 0u || p.command.empty() || p.command.size() > kGmCommandMaxNameBytes)
			return {};
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteU64(p.requestId) || !w.WriteU64(p.actorAccountId) || !w.WriteU64(p.actorCharacterId)
			|| !w.WriteBytes(&p.actorRole, 1u)
			|| !w.WriteString(CutUtf8(p.actorName, kGmCommandMaxActorNameBytes))
			|| !w.WriteString(p.command)
			|| !w.WriteString(CutUtf8(p.args, kGmCommandMaxArgsBytes)))
			return {};
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(kOpcodeMasterToShardGmCommand, 0, 0, 0, payloadBytes))
			return {};
		return builder.Data();
	}

	std::optional<GmCommandRequestPayload> ParseGmCommandRequestPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr || payloadSize < 24u + 1u + 6u)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		GmCommandRequestPayload out;
		if (!r.ReadU64(out.requestId) || !r.ReadU64(out.actorAccountId) || !r.ReadU64(out.actorCharacterId)
			|| !r.ReadBytes(&out.actorRole, 1u) || !r.ReadString(out.actorName) || !r.ReadString(out.command)
			|| !r.ReadString(out.args))
			return std::nullopt;
		if (out.requestId == 0u || out.command.empty() || out.command.size() > kGmCommandMaxNameBytes
			|| out.args.size() > kGmCommandMaxArgsBytes || out.actorName.size() > kGmCommandMaxActorNameBytes)
			return std::nullopt;
		return out;
	}

	std::vector<uint8_t> BuildShardToMasterGmCommandResultPacket(const GmCommandResultPayload& p)
	{
		if (p.requestId == 0u)
			return {};
		// Bornes : nombre de lignes, taille unitaire, total du payload.
		std::vector<std::string_view> lines;
		size_t total = 0u;
		bool truncated = false;
		for (const std::string& line : p.lines)
		{
			const std::string_view cut = CutUtf8(line, kGmCommandMaxLineBytes);
			if (lines.size() + 1u >= kGmCommandMaxLines || total + cut.size() + 2u > kGmCommandMaxResultBytes)
			{
				truncated = true;
				break;
			}
			lines.push_back(cut);
			total += cut.size() + 2u;
		}
		static constexpr std::string_view kTruncated = "… (réponse tronquée)";
		if (truncated)
			lines.push_back(kTruncated);
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteU64(p.requestId) || !w.WriteU64(p.actorAccountId) || !w.WriteBytes(&p.status, 1u)
			|| !w.WriteArrayCount(static_cast<uint16_t>(lines.size())))
			return {};
		for (const std::string_view line : lines)
		{
			if (!w.WriteString(line))
				return {};
		}
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(kOpcodeShardToMasterGmCommandResult, 0, 0, 0, payloadBytes))
			return {};
		return builder.Data();
	}

	std::optional<GmCommandResultPayload> ParseGmCommandResultPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr || payloadSize < 16u + 1u + 2u)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		GmCommandResultPayload out;
		uint16_t count = 0;
		if (!r.ReadU64(out.requestId) || !r.ReadU64(out.actorAccountId) || !r.ReadBytes(&out.status, 1u)
			|| !r.ReadArrayCount(count))
			return std::nullopt;
		if (out.requestId == 0u || count > kGmCommandMaxLines)
			return std::nullopt;
		out.lines.reserve(count);
		for (uint16_t i = 0; i < count; ++i)
		{
			std::string line;
			if (!r.ReadString(line) || line.size() > kGmCommandMaxLineBytes)
				return std::nullopt;
			out.lines.push_back(std::move(line));
		}
		return out;
	}

	// v1.0.146 — transfert entre shards (cartes instanciées).
	std::vector<uint8_t> BuildInstanceTransferPacket(uint16_t opcode, const InstanceTransferPayload& p)
	{
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		const uint8_t dir = static_cast<uint8_t>(p.direction);
		if (!w.WriteBytes(&dir, 1) || !w.WriteU64(p.accountId) || !w.WriteU64(p.characterId)
			|| !w.WriteU32(p.sourceShardId) || !w.WriteU32(p.targetShardId) || !w.WriteString(p.templateId)
			|| !w.WriteU64(p.groupKey) || !w.WriteBytes(&p.returnMap, 1)
			|| !w.WriteU32(std::bit_cast<uint32_t>(p.returnX)) || !w.WriteU32(std::bit_cast<uint32_t>(p.returnY))
			|| !w.WriteU32(std::bit_cast<uint32_t>(p.returnZ)))
			return {};
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(opcode, 0, 0, 0, payloadBytes))
			return {};
		return builder.Data();
	}

	std::optional<InstanceTransferPayload> ParseInstanceTransferPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		InstanceTransferPayload out;
		uint8_t dir = 0;
		uint32_t x = 0, y = 0, z = 0;
		if (!r.ReadBytes(&dir, 1) || !r.ReadU64(out.accountId) || !r.ReadU64(out.characterId)
			|| !r.ReadU32(out.sourceShardId) || !r.ReadU32(out.targetShardId) || !r.ReadString(out.templateId)
			|| !r.ReadU64(out.groupKey) || !r.ReadBytes(&out.returnMap, 1) || !r.ReadU32(x) || !r.ReadU32(y) || !r.ReadU32(z))
			return std::nullopt;
		if (dir != static_cast<uint8_t>(InstanceTransferDirection::ToInstance)
			&& dir != static_cast<uint8_t>(InstanceTransferDirection::Return)
			&& dir != static_cast<uint8_t>(InstanceTransferDirection::Rejoin))
			return std::nullopt;
		out.direction = static_cast<InstanceTransferDirection>(dir);
		out.returnX = std::bit_cast<float>(x);
		out.returnY = std::bit_cast<float>(y);
		out.returnZ = std::bit_cast<float>(z);
		if (out.accountId == 0u || out.characterId == 0u || !std::isfinite(out.returnX) || !std::isfinite(out.returnY)
			|| !std::isfinite(out.returnZ))
			return std::nullopt;
		if (out.direction == InstanceTransferDirection::ToInstance && out.templateId.empty())
			return std::nullopt;
		return out;
	}

	std::vector<uint8_t> BuildShardTransferNotificationPacket(const ShardTransferNotificationPayload& p, uint64_t sessionId)
	{
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		const uint8_t reason = static_cast<uint8_t>(p.reason);
		if (!w.WriteU32(p.targetShardId) || !w.WriteString(p.udpEndpoint) || !w.WriteBytes(&reason, 1))
			return {};
		const size_t payloadBytes = w.Offset();
		if (!builder.Finalize(kOpcodeShardTransferNotification, 0, 0, sessionId, payloadBytes))
			return {};
		return builder.Data();
	}

	std::optional<ShardTransferNotificationPayload> ParseShardTransferNotificationPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		ShardTransferNotificationPayload out;
		uint8_t reason = 0;
		if (!r.ReadU32(out.targetShardId) || !r.ReadString(out.udpEndpoint) || !r.ReadBytes(&reason, 1))
			return std::nullopt;
		if (out.targetShardId == 0u || out.udpEndpoint.empty())
			return std::nullopt;
		out.reason = reason == static_cast<uint8_t>(ShardTransferReason::LeaveInstance) ? ShardTransferReason::LeaveInstance
			: ShardTransferReason::EnterInstance;
		return out;
	}

	// Lot 3.4 — groupes tenus par le master.
	namespace
	{
		constexpr uint32_t kMaxGroupWireMembers = 64u;
		constexpr uint32_t kMaxGroupStatsEntries = 512u;

		bool WriteU8(ByteWriter& w, uint8_t v) { return w.WriteBytes(&v, 1); }
		bool ReadU8(ByteReader& r, uint8_t& v) { return r.ReadBytes(&v, 1); }

		bool WriteMember(ByteWriter& w, const GroupMemberWire& m)
		{
			return w.WriteU64(m.characterId) && w.WriteString(m.name) && w.WriteU32(m.shardId)
				&& w.WriteU32(m.currentHealth) && w.WriteU32(m.maxHealth) && w.WriteU32(m.currentMana) && w.WriteU32(m.maxMana);
		}

		bool ReadMember(ByteReader& r, GroupMemberWire& m)
		{
			return r.ReadU64(m.characterId) && r.ReadString(m.name) && r.ReadU32(m.shardId)
				&& r.ReadU32(m.currentHealth) && r.ReadU32(m.maxHealth) && r.ReadU32(m.currentMana) && r.ReadU32(m.maxMana);
		}

		std::vector<uint8_t> FinalizeGroupPacket(PacketBuilder& builder, ByteWriter& w, uint16_t opcode)
		{
			const size_t payloadBytes = w.Offset();
			if (!builder.Finalize(opcode, 0, 0, 0, payloadBytes))
				return {};
			return builder.Data();
		}
	}

	std::vector<uint8_t> BuildGroupCommandPacket(const GroupCommandPayload& p)
	{
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!WriteU8(w, static_cast<uint8_t>(p.op)) || !w.WriteU64(p.accountId) || !w.WriteU64(p.characterId)
			|| !w.WriteString(p.actorName) || !w.WriteString(p.targetName) || !WriteU8(w, p.lootMode))
			return {};
		return FinalizeGroupPacket(builder, w, kOpcodeShardToMasterGroupCommand);
	}

	std::optional<GroupCommandPayload> ParseGroupCommandPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		GroupCommandPayload out;
		uint8_t op = 0;
		if (!ReadU8(r, op) || !r.ReadU64(out.accountId) || !r.ReadU64(out.characterId) || !r.ReadString(out.actorName)
			|| !r.ReadString(out.targetName) || !ReadU8(r, out.lootMode))
			return std::nullopt;
		if (op < static_cast<uint8_t>(GroupCommandOp::Invite) || op > static_cast<uint8_t>(GroupCommandOp::SetLootMode))
			return std::nullopt;
		if (out.characterId == 0u)
			return std::nullopt;
		out.op = static_cast<GroupCommandOp>(op);
		return out;
	}

	std::vector<uint8_t> BuildGroupStatePacket(const GroupStatePayload& p)
	{
		if (p.members.size() > kMaxGroupWireMembers || p.removedCharacterIds.size() > kMaxGroupWireMembers)
			return {};
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteU32(p.groupId) || !w.WriteU64(p.leaderCharacterId) || !WriteU8(w, p.lootMode)
			|| !w.WriteU32(static_cast<uint32_t>(p.members.size())))
			return {};
		for (const GroupMemberWire& m : p.members)
			if (!WriteMember(w, m))
				return {};
		if (!w.WriteU32(static_cast<uint32_t>(p.removedCharacterIds.size())))
			return {};
		for (const uint64_t id : p.removedCharacterIds)
			if (!w.WriteU64(id))
				return {};
		return FinalizeGroupPacket(builder, w, kOpcodeMasterToShardGroupState);
	}

	std::optional<GroupStatePayload> ParseGroupStatePayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		GroupStatePayload out;
		uint32_t count = 0;
		if (!r.ReadU32(out.groupId) || !r.ReadU64(out.leaderCharacterId) || !ReadU8(r, out.lootMode) || !r.ReadU32(count)
			|| count > kMaxGroupWireMembers)
			return std::nullopt;
		out.members.resize(count);
		for (GroupMemberWire& m : out.members)
			if (!ReadMember(r, m))
				return std::nullopt;
		if (!r.ReadU32(count) || count > kMaxGroupWireMembers)
			return std::nullopt;
		out.removedCharacterIds.resize(count);
		for (uint64_t& id : out.removedCharacterIds)
			if (!r.ReadU64(id))
				return std::nullopt;
		return out;
	}

	std::vector<uint8_t> BuildGroupNoticePacket(const GroupNoticePayload& p)
	{
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteU64(p.characterId) || !WriteU8(w, static_cast<uint8_t>(p.kind)) || !w.WriteString(p.text))
			return {};
		return FinalizeGroupPacket(builder, w, kOpcodeMasterToShardGroupNotice);
	}

	std::optional<GroupNoticePayload> ParseGroupNoticePayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		GroupNoticePayload out;
		uint8_t kind = 0;
		if (!r.ReadU64(out.characterId) || !ReadU8(r, kind) || !r.ReadString(out.text) || out.characterId == 0u)
			return std::nullopt;
		out.kind = kind == static_cast<uint8_t>(GroupNoticeKind::InviteFrom) ? GroupNoticeKind::InviteFrom : GroupNoticeKind::Info;
		return out;
	}

	std::vector<uint8_t> BuildGroupStatsPacket(const GroupStatsPayload& p)
	{
		if (p.entries.size() > kMaxGroupStatsEntries)
			return {};
		PacketBuilder builder;
		ByteWriter w = builder.PayloadWriter();
		if (!w.WriteU32(static_cast<uint32_t>(p.entries.size())))
			return {};
		for (const GroupMemberWire& m : p.entries)
			if (!WriteMember(w, m))
				return {};
		return FinalizeGroupPacket(builder, w, kOpcodeShardToMasterGroupStats);
	}

	std::optional<GroupStatsPayload> ParseGroupStatsPayload(const uint8_t* payload, size_t payloadSize)
	{
		if (payload == nullptr)
			return std::nullopt;
		ByteReader r(payload, payloadSize);
		GroupStatsPayload out;
		uint32_t count = 0;
		if (!r.ReadU32(count) || count > kMaxGroupStatsEntries)
			return std::nullopt;
		out.entries.resize(count);
		for (GroupMemberWire& m : out.entries)
			if (!ReadMember(r, m))
				return std::nullopt;
		return out;
	}
}
