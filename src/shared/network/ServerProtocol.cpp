#include "src/shared/network/ServerProtocol.h"

#include "src/shared/net/ChatSystem.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace engine::server
{
	namespace
	{
		/// Wire magic used to reject packets from unrelated clients.
		inline constexpr uint32_t kWireMagic = 0x31525653u;

		/// Fixed packet header size shared by all protocol messages.
		inline constexpr size_t kHeaderSize = 8;

		/// Read one raw byte from a packet buffer.
		uint8_t ReadU8(std::span<const std::byte> bytes, size_t offset)
		{
			return static_cast<uint8_t>(bytes[offset]);
		}

		/// Append one raw byte to a packet buffer.
		void WriteU8(std::vector<std::byte>& outBytes, uint8_t value)
		{
			outBytes.push_back(static_cast<std::byte>(value));
		}

		/// Read a little-endian 16-bit value from a packet buffer.
		uint16_t ReadU16(std::span<const std::byte> bytes, size_t offset)
		{
			return static_cast<uint16_t>(static_cast<uint8_t>(bytes[offset + 0]))
				| (static_cast<uint16_t>(static_cast<uint8_t>(bytes[offset + 1])) << 8);
		}

		/// Read a little-endian 32-bit value from a packet buffer.
		uint32_t ReadU32(std::span<const std::byte> bytes, size_t offset)
		{
			return static_cast<uint32_t>(static_cast<uint8_t>(bytes[offset + 0]))
				| (static_cast<uint32_t>(static_cast<uint8_t>(bytes[offset + 1])) << 8)
				| (static_cast<uint32_t>(static_cast<uint8_t>(bytes[offset + 2])) << 16)
				| (static_cast<uint32_t>(static_cast<uint8_t>(bytes[offset + 3])) << 24);
		}

		/// Read a little-endian 64-bit value from a packet buffer.
		uint64_t ReadU64(std::span<const std::byte> bytes, size_t offset)
		{
			return static_cast<uint64_t>(ReadU32(bytes, offset))
				| (static_cast<uint64_t>(ReadU32(bytes, offset + 4)) << 32);
		}

		/// Read one IEEE-754 float from a packet buffer.
		float ReadF32(std::span<const std::byte> bytes, size_t offset)
		{
			return std::bit_cast<float>(ReadU32(bytes, offset));
		}

		/// Append a little-endian 16-bit value to an output buffer.
		void WriteU16(std::vector<std::byte>& outBytes, uint16_t value)
		{
			outBytes.push_back(static_cast<std::byte>(value & 0xFFu));
			outBytes.push_back(static_cast<std::byte>((value >> 8) & 0xFFu));
		}

		/// Append a little-endian 32-bit value to an output buffer.
		void WriteU32(std::vector<std::byte>& outBytes, uint32_t value)
		{
			outBytes.push_back(static_cast<std::byte>(value & 0xFFu));
			outBytes.push_back(static_cast<std::byte>((value >> 8) & 0xFFu));
			outBytes.push_back(static_cast<std::byte>((value >> 16) & 0xFFu));
			outBytes.push_back(static_cast<std::byte>((value >> 24) & 0xFFu));
		}

		/// Append a little-endian 64-bit value to an output buffer.
		void WriteU64(std::vector<std::byte>& outBytes, uint64_t value)
		{
			WriteU32(outBytes, static_cast<uint32_t>(value & 0xFFFFFFFFull));
			WriteU32(outBytes, static_cast<uint32_t>((value >> 32) & 0xFFFFFFFFull));
		}

		/// Read a sized UTF-8 string from a packet buffer.
		bool ReadSizedString(std::span<const std::byte> bytes, size_t& offset, std::string& outValue)
		{
			if ((offset + 2) > bytes.size())
			{
				return false;
			}

			const uint16_t length = ReadU16(bytes, offset);
			offset += 2;
			if ((offset + length) > bytes.size())
			{
				return false;
			}

			outValue.assign(reinterpret_cast<const char*>(bytes.data() + offset), length);
			offset += length;
			return true;
		}

		/// Append a float to an output buffer using IEEE-754 bit representation.
		void WriteF32(std::vector<std::byte>& outBytes, float value)
		{
			WriteU32(outBytes, std::bit_cast<uint32_t>(value));
		}

		/// Append one sized UTF-8 string to a packet buffer.
		void WriteSizedString(std::vector<std::byte>& outBytes, std::string_view value)
		{
			WriteU16(outBytes, static_cast<uint16_t>(value.size()));
			for (const char ch : value)
			{
				outBytes.push_back(static_cast<std::byte>(static_cast<uint8_t>(ch)));
			}
		}

		/// Append the minimal entity state fields to a packet buffer.
		void WriteEntityState(std::vector<std::byte>& outBytes, const EntityState& state)
		{
			WriteF32(outBytes, state.positionX);
			WriteF32(outBytes, state.positionY);
			WriteF32(outBytes, state.positionZ);
			WriteF32(outBytes, state.yawRadians);
			WriteF32(outBytes, state.velocityX);
			WriteF32(outBytes, state.velocityY);
			WriteF32(outBytes, state.velocityZ);
			WriteU32(outBytes, state.currentHealth);
			WriteU32(outBytes, state.maxHealth);
			WriteU32(outBytes, state.stateFlags);
		}

		/// Validate the common header and return the remaining payload span.
		bool DecodeHeader(std::span<const std::byte> packet, MessageKind expectedKind, std::span<const std::byte>& outPayload)
		{
			if (packet.size() < kHeaderSize)
			{
				return false;
			}

			const uint32_t magic = ReadU32(packet, 0);
			const uint16_t version = ReadU16(packet, 4);
			const MessageKind kind = static_cast<MessageKind>(ReadU16(packet, 6));
			if (magic != kWireMagic || version != kProtocolVersion || kind != expectedKind)
			{
				return false;
			}

			outPayload = packet.subspan(kHeaderSize);
			return true;
		}

		/// Build a packet with the shared protocol header and payload bytes.
		std::vector<std::byte> BeginPacket(MessageKind kind, size_t payloadSize)
		{
			std::vector<std::byte> packet;
			packet.reserve(kHeaderSize + payloadSize);
			WriteU32(packet, kWireMagic);
			WriteU16(packet, kProtocolVersion);
			WriteU16(packet, static_cast<uint16_t>(kind));
			return packet;
		}
	}

	std::vector<std::byte> BeginProtocolMessage(MessageKind kind, size_t payloadSizeHint)
	{
		return BeginPacket(kind, payloadSizeHint);
	}

	bool DecodeProtocolPayload(std::span<const std::byte> packet, MessageKind expectedKind,
		std::span<const std::byte>& outPayload)
	{
		return DecodeHeader(packet, expectedKind, outPayload);
	}

	bool DecodeHello(std::span<const std::byte> packet, HelloMessage& outMessage)
	{
		// Phase 3.7.5 — payload = 12 octets (uint16 tick, uint16 snap, uint64 nonce).
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::Hello, payload) || payload.size() != 12)
		{
			return false;
		}

		outMessage.requestedTickHz = ReadU16(payload, 0);
		outMessage.requestedSnapshotHz = ReadU16(payload, 2);
		outMessage.clientNonce = ReadU64(payload, 4);
		return true;
	}

	std::vector<std::byte> EncodeHello(const HelloMessage& message)
	{
		// Phase 3.7.5 — payload = 12 octets (uint16 + uint16 + uint64).
		std::vector<std::byte> packet = BeginPacket(MessageKind::Hello, 12);
		WriteU16(packet, message.requestedTickHz);
		WriteU16(packet, message.requestedSnapshotHz);
		WriteU64(packet, message.clientNonce);
		return packet;
	}

	bool DecodeInput(std::span<const std::byte> packet, InputMessage& outMessage)
	{
		std::span<const std::byte> payload;
		// ETAPE3.3 — 43 octets : clientId, inputSequence, clientTimeMs, lastJumpMs,
		// lastDodgeMs (5 × 4), moveEpoch (2), x, y, z, yaw (4 × 4), animationState (1),
		// ackSnapshotSeq (4).
		if (!DecodeHeader(packet, MessageKind::Input, payload) || payload.size() != 43)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		outMessage.inputSequence = ReadU32(payload, 4);
		outMessage.clientTimeMs = ReadU32(payload, 8);
		outMessage.lastJumpMs = ReadU32(payload, 12);
		outMessage.lastDodgeMs = ReadU32(payload, 16);
		outMessage.moveEpoch = ReadU16(payload, 20);
		outMessage.positionMetersX = ReadF32(payload, 22);
		outMessage.positionMetersY = ReadF32(payload, 26);
		outMessage.positionMetersZ = ReadF32(payload, 30);
		outMessage.yawRadians = ReadF32(payload, 34);
		outMessage.animationState = ReadU8(payload, 38);
		outMessage.ackSnapshotSeq = ReadU32(payload, 39);
		return true;
	}

	std::vector<std::byte> EncodeInput(const InputMessage& message)
	{
		// ETAPE3.3 — payload 43 octets (cf. DecodeInput).
		std::vector<std::byte> packet = BeginPacket(MessageKind::Input, 43);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.inputSequence);
		WriteU32(packet, message.clientTimeMs);
		WriteU32(packet, message.lastJumpMs);
		WriteU32(packet, message.lastDodgeMs);
		WriteU16(packet, message.moveEpoch);
		WriteF32(packet, message.positionMetersX);
		WriteF32(packet, message.positionMetersY);
		WriteF32(packet, message.positionMetersZ);
		WriteF32(packet, message.yawRadians);
		WriteU8(packet, message.animationState);
		WriteU32(packet, message.ackSnapshotSeq);
		return packet;
	}

	std::vector<std::byte> EncodeGoodbye(const GoodbyeMessage& message)
	{
		// Départ propre : payload 4 octets (clientId). Pas de bump de version — un shard
		// qui ne gère pas cet opcode l'ignore simplement (fallback timeout d'inactivité).
		std::vector<std::byte> packet = BeginPacket(MessageKind::Goodbye, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodeGoodbye(std::span<const std::byte> packet, GoodbyeMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::Goodbye, payload) || payload.size() != 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	bool PeekMessageKind(std::span<const std::byte> packet, MessageKind& outKind)
	{
		if (packet.size() < kHeaderSize)
		{
			return false;
		}

		const uint32_t magic = ReadU32(packet, 0);
		const uint16_t version = ReadU16(packet, 4);
		if (magic != kWireMagic || version != kProtocolVersion)
		{
			return false;
		}

		outKind = static_cast<MessageKind>(ReadU16(packet, 6));
		return true;
	}

	bool DecodeWelcome(std::span<const std::byte> packet, WelcomeMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::Welcome, payload) || payload.size() != 8)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		outMessage.tickHz = ReadU16(payload, 4);
		outMessage.snapshotHz = ReadU16(payload, 6);
		return true;
	}

	bool DecodeZoneChange(std::span<const std::byte> packet, ZoneChangeMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ZoneChange, payload) || payload.size() != 16)
		{
			return false;
		}

		outMessage.zoneId = ReadU32(payload, 0);
		outMessage.spawnPositionX = std::bit_cast<float>(ReadU32(payload, 4));
		outMessage.spawnPositionY = std::bit_cast<float>(ReadU32(payload, 8));
		outMessage.spawnPositionZ = std::bit_cast<float>(ReadU32(payload, 12));
		return true;
	}

	bool DecodeAttackRequest(std::span<const std::byte> packet, AttackRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::AttackRequest, payload) || payload.size() != 12)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		outMessage.targetEntityId = ReadU64(payload, 4);
		return true;
	}

	std::vector<std::byte> EncodeLootNotify(const LootNotifyMessage& message)
	{
		// Validation v12 — payload : clientId (4) + count (1) + count × (itemId 4 + quantity 4).
		const size_t count = std::min<size_t>(message.items.size(), 255u);
		std::vector<std::byte> packet = BeginPacket(MessageKind::LootNotify, 5 + count * 8);
		WriteU32(packet, message.clientId);
		WriteU8(packet, static_cast<uint8_t>(count));
		for (size_t i = 0; i < count; ++i)
		{
			WriteU32(packet, message.items[i].itemId);
			WriteU32(packet, message.items[i].quantity);
		}
		return packet;
	}

	bool DecodeLootNotify(std::span<const std::byte> packet, LootNotifyMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::LootNotify, payload) || payload.size() < 5)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		const uint8_t count = ReadU8(payload, 4);
		if (payload.size() != 5u + static_cast<size_t>(count) * 8u)
		{
			return false;
		}
		outMessage.items.clear();
		outMessage.items.reserve(count);
		for (uint8_t i = 0; i < count; ++i)
		{
			ItemStack item{};
			item.itemId = ReadU32(payload, 5 + static_cast<size_t>(i) * 8);
			item.quantity = ReadU32(payload, 9 + static_cast<size_t>(i) * 8);
			outMessage.items.push_back(item);
		}
		return true;
	}

	std::vector<std::byte> EncodePickupRequest(const PickupRequestMessage& message)
	{
		// Payload fixe : clientId (4) + lootBagEntityId (8) = 12 octets (miroir du décodeur).
		std::vector<std::byte> packet = BeginPacket(MessageKind::PickupRequest, 12);
		WriteU32(packet, message.clientId);
		WriteU64(packet, message.lootBagEntityId);
		return packet;
	}

	bool DecodePickupRequest(std::span<const std::byte> packet, PickupRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::PickupRequest, payload) || payload.size() != 12)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		outMessage.lootBagEntityId = ReadU64(payload, 4);
		return true;
	}

	bool DecodeTalkRequest(std::span<const std::byte> packet, TalkRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TalkRequest, payload) || payload.size() < 6)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		if (!ReadSizedString(payload, offset, outMessage.targetId) || offset != payload.size())
		{
			return false;
		}

		return !outMessage.targetId.empty();
	}

	std::vector<std::byte> EncodeTalkRequest(const TalkRequestMessage& message)
	{
		const size_t payloadSize = 4u + 2u + message.targetId.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::TalkRequest, payloadSize);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.targetId);
		return packet;
	}

	std::vector<std::byte> EncodeWelcome(const WelcomeMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::Welcome, 8);
		WriteU32(packet, message.clientId);
		WriteU16(packet, message.tickHz);
		WriteU16(packet, message.snapshotHz);
		return packet;
	}

	std::vector<std::byte> EncodePlayerStats(const PlayerStatsMessage& message)
	{
		// R1-B — payload : 5 u32 (clientId, maxHealth, resource, stamina, damage) + 9 f32
		// (accuracy, range, critRate, critMult, speedWalk, speedRun, speedSprint, perception,
		// stealth) + 1 chaîne taillée (resourceKey, préfixe u16). Estimation pour reserve.
		std::vector<std::byte> packet = BeginPacket(
			MessageKind::PlayerStats, 5 * 4 + 9 * 4 + 2 + message.resourceKey.size());
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.maxHealth);
		WriteU32(packet, message.resource);
		WriteU32(packet, message.stamina);
		WriteU32(packet, message.damage);
		WriteF32(packet, message.accuracy);
		WriteF32(packet, message.range);
		WriteF32(packet, message.critRate);
		WriteF32(packet, message.critMult);
		WriteF32(packet, message.speedWalk);
		WriteF32(packet, message.speedRun);
		WriteF32(packet, message.speedSprint);
		WriteF32(packet, message.perception);
		WriteF32(packet, message.stealth);
		WriteSizedString(packet, message.resourceKey);
		// Combat SP3 (wire v11) : profil de classe en queue (chaîne préfixée u16).
		WriteSizedString(packet, message.profileId);
		return packet;
	}

	bool DecodePlayerStats(std::span<const std::byte> packet, PlayerStatsMessage& outMessage)
	{
		std::span<const std::byte> payload;
		// Taille fixe minimale : 5 u32 + 9 f32 + 2 octets de préfixe de chaîne = 58 octets.
		if (!DecodeHeader(packet, MessageKind::PlayerStats, payload) || payload.size() < 58)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		outMessage.maxHealth = ReadU32(payload, 4);
		outMessage.resource = ReadU32(payload, 8);
		outMessage.stamina = ReadU32(payload, 12);
		outMessage.damage = ReadU32(payload, 16);
		outMessage.accuracy = ReadF32(payload, 20);
		outMessage.range = ReadF32(payload, 24);
		outMessage.critRate = ReadF32(payload, 28);
		outMessage.critMult = ReadF32(payload, 32);
		outMessage.speedWalk = ReadF32(payload, 36);
		outMessage.speedRun = ReadF32(payload, 40);
		outMessage.speedSprint = ReadF32(payload, 44);
		outMessage.perception = ReadF32(payload, 48);
		outMessage.stealth = ReadF32(payload, 52);
		size_t offset = 56;
		if (!ReadSizedString(payload, offset, outMessage.resourceKey))
		{
			return false;
		}
		// Combat SP3 (wire v11) : profil de classe en queue.
		if (!ReadSizedString(payload, offset, outMessage.profileId))
		{
			return false;
		}
		if (offset != payload.size())
		{
			return false;
		}
		return true;
	}

	std::vector<std::byte> EncodeSpawn(const SpawnEntity& entity)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::Spawn, 52);
		WriteU64(packet, entity.entityId);
		WriteU32(packet, entity.archetypeId);
		WriteEntityState(packet, entity.state);
		return packet;
	}

	std::vector<std::byte> EncodeDespawn(const DespawnEntity& entity)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::Despawn, 8);
		WriteU64(packet, entity.entityId);
		return packet;
	}

	std::vector<std::byte> EncodeZoneChange(const ZoneChangeMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::ZoneChange, 16);
		WriteU32(packet, message.zoneId);
		WriteF32(packet, message.spawnPositionX);
		WriteF32(packet, message.spawnPositionY);
		WriteF32(packet, message.spawnPositionZ);
		return packet;
	}

	std::vector<std::byte> EncodeCombatEvent(const CombatEventMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::CombatEvent, 32);
		WriteU64(packet, message.attackerEntityId);
		WriteU64(packet, message.targetEntityId);
		WriteU32(packet, message.damage);
		WriteU32(packet, message.targetCurrentHealth);
		WriteU32(packet, message.targetMaxHealth);
		WriteU32(packet, message.targetStateFlags);
		// Combat SP2 (wire v10) : flags critique/raté en queue de payload (32 → 36 o).
		WriteU32(packet, message.flags);
		return packet;
	}

	bool DecodeCombatEvent(std::span<const std::byte> packet, CombatEventMessage& outMessage)
	{
		std::span<const std::byte> payload;
		// Combat SP2 (wire v10) : payload passe de 32 à 36 octets (champ flags).
		if (!DecodeHeader(packet, MessageKind::CombatEvent, payload) || payload.size() != 36)
		{
			return false;
		}

		outMessage.attackerEntityId = ReadU64(payload, 0);
		outMessage.targetEntityId = ReadU64(payload, 8);
		outMessage.damage = ReadU32(payload, 16);
		outMessage.targetCurrentHealth = ReadU32(payload, 20);
		outMessage.targetMaxHealth = ReadU32(payload, 24);
		outMessage.targetStateFlags = ReadU32(payload, 28);
		outMessage.flags = ReadU32(payload, 32);
		return true;
	}

	std::vector<std::byte> EncodeAttackRequest(const AttackRequestMessage& message)
	{
		// Combat SP2 — symétrique de DecodeAttackRequest (payload 12 octets) ;
		// jusqu'ici seul le serveur décodait, le client n'émettait pas.
		std::vector<std::byte> packet = BeginPacket(MessageKind::AttackRequest, 12);
		WriteU32(packet, message.clientId);
		WriteU64(packet, message.targetEntityId);
		return packet;
	}

	std::vector<std::byte> EncodeRespawnRequest(const RespawnRequestMessage& message)
	{
		// Wire v13 — payload : clientId (4) + destination (1) = 5 octets.
		std::vector<std::byte> packet = BeginPacket(MessageKind::RespawnRequest, 5);
		WriteU32(packet, message.clientId);
		WriteU8(packet, message.destination);
		return packet;
	}

	bool DecodeRespawnRequest(std::span<const std::byte> packet, RespawnRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::RespawnRequest, payload) || payload.size() != 5)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		outMessage.destination = ReadU8(payload, 4);
		return outMessage.destination <= kRespawnDestinationInn;
	}

	std::vector<std::byte> EncodeBoatBoardRequest(const BoatBoardRequestMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::BoatBoardRequest, 13u);
		WriteU32(packet, message.clientId);
		WriteU64(packet, message.boatEntityId);
		WriteU8(packet, message.board);
		return packet;
	}

	bool DecodeBoatBoardRequest(std::span<const std::byte> packet, BoatBoardRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::BoatBoardRequest, payload) || payload.size() != 13u)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.boatEntityId = ReadU64(payload, 4);
		outMessage.board = ReadU8(payload, 12);
		return outMessage.board <= 1u;
	}

	std::vector<std::byte> EncodeBoatAboard(const BoatAboardMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::BoatAboard, 30u);
		WriteU32(packet, message.clientId);
		WriteU16(packet, message.moveEpoch);
		WriteU64(packet, message.boatEntityId);
		WriteF32(packet, message.localX);
		WriteF32(packet, message.localY);
		WriteF32(packet, message.localZ);
		WriteF32(packet, message.localYaw);
		return packet;
	}

	bool DecodeBoatAboard(std::span<const std::byte> packet, BoatAboardMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::BoatAboard, payload) || payload.size() != 30u)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.moveEpoch = ReadU16(payload, 4);
		outMessage.boatEntityId = ReadU64(payload, 6);
		outMessage.localX = ReadF32(payload, 14);
		outMessage.localY = ReadF32(payload, 18);
		outMessage.localZ = ReadF32(payload, 22);
		outMessage.localYaw = ReadF32(payload, 26);
		return outMessage.boatEntityId != 0u && std::isfinite(outMessage.localX) && std::isfinite(outMessage.localY)
			&& std::isfinite(outMessage.localZ) && std::isfinite(outMessage.localYaw);
	}

	std::vector<std::byte> EncodeCastRequest(const CastRequestMessage& message)
	{
		// Combat SP3 — payload : clientId (4) + targetEntityId (8) + spellId (2 + N).
		std::vector<std::byte> packet = BeginPacket(MessageKind::CastRequest, 14 + message.spellId.size());
		WriteU32(packet, message.clientId);
		WriteU64(packet, message.targetEntityId);
		WriteSizedString(packet, message.spellId);
		return packet;
	}

	bool DecodeCastRequest(std::span<const std::byte> packet, CastRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::CastRequest, payload) || payload.size() < 14)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		outMessage.targetEntityId = ReadU64(payload, 4);
		size_t offset = 12;
		// Borne dure défensive : un spellId fait < 64 octets (ids snake_case).
		if (!ReadSizedString(payload, offset, outMessage.spellId)
			|| outMessage.spellId.empty()
			|| outMessage.spellId.size() > 64u
			|| offset != payload.size())
		{
			return false;
		}
		return true;
	}

	std::vector<std::byte> EncodeSetActionBarLayout(const SetActionBarLayoutMessage& message)
	{
		// Grimoire — payload : clientId (4) + 10 chaînes préfixées u16 (slots).
		size_t hint = 4;
		for (const std::string& slot : message.slots)
		{
			hint += 2 + slot.size();
		}
		std::vector<std::byte> packet = BeginPacket(MessageKind::SetActionBarLayout, hint);
		WriteU32(packet, message.clientId);
		for (const std::string& slot : message.slots)
		{
			WriteSizedString(packet, slot);
		}
		return packet;
	}

	bool DecodeSetActionBarLayout(std::span<const std::byte> packet, SetActionBarLayoutMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::SetActionBarLayout, payload) || payload.size() < 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		for (std::string& slot : outMessage.slots)
		{
			// Borne dure défensive : un spellId fait < 64 octets (ids snake_case).
			if (!ReadSizedString(payload, offset, slot) || slot.size() > 64u)
			{
				return false;
			}
		}
		if (offset != payload.size())
		{
			return false;
		}
		return true;
	}

	std::vector<std::byte> EncodeActionBarLayoutUpdate(const ActionBarLayoutUpdateMessage& message)
	{
		size_t hint = 4;
		for (const std::string& slot : message.slots)
		{
			hint += 2 + slot.size();
		}
		std::vector<std::byte> packet = BeginPacket(MessageKind::ActionBarLayoutUpdate, hint);
		WriteU32(packet, message.clientId);
		for (const std::string& slot : message.slots)
		{
			WriteSizedString(packet, slot);
		}
		return packet;
	}

	bool DecodeActionBarLayoutUpdate(std::span<const std::byte> packet, ActionBarLayoutUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ActionBarLayoutUpdate, payload) || payload.size() < 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		for (std::string& slot : outMessage.slots)
		{
			if (!ReadSizedString(payload, offset, slot) || slot.size() > 64u)
			{
				return false;
			}
		}
		if (offset != payload.size())
		{
			return false;
		}
		return true;
	}

	// Roadmap-3 (2026-07-19) / Ceinture v2 (2026-07-20) — kinds 99/100 :
	// clientId u32 + count u16 (≤ 12) + count chaînes préfixées u16 (jetons
	// "item:<id>" bornés 64 o). Modèle count-prefixed d'EquipmentUpdate ;
	// count autoritaire = capacité active (ceinture équipée, défaut 4).

	namespace
	{
		/// Ceinture v2 — encode le payload commun des kinds 99/100 (clientId +
		/// count + slots). \param kind SetBeltLayout ou BeltLayoutUpdate.
		std::vector<std::byte> EncodeBeltSlots(MessageKind kind, uint32_t clientId,
			const std::vector<std::string>& slots)
		{
			size_t hint = 4 + 2;
			for (const std::string& slot : slots)
			{
				hint += 2 + slot.size();
			}
			std::vector<std::byte> packet = BeginPacket(kind, hint);
			WriteU32(packet, clientId);
			WriteU16(packet, static_cast<uint16_t>(slots.size()));
			for (const std::string& slot : slots)
			{
				WriteSizedString(packet, slot);
			}
			return packet;
		}

		/// Ceinture v2 — décode le payload commun des kinds 99/100. Rejette
		/// count > 12 (borne dure du design) et toute chaîne > 64 octets.
		bool DecodeBeltSlots(std::span<const std::byte> payload, uint32_t& outClientId,
			std::vector<std::string>& outSlots)
		{
			if (payload.size() < 6)
			{
				return false;
			}
			outClientId = ReadU32(payload, 0);
			const uint16_t count = ReadU16(payload, 4);
			if (count > 12u)
			{
				return false;
			}
			outSlots.clear();
			outSlots.resize(count);
			size_t offset = 6;
			for (std::string& slot : outSlots)
			{
				if (!ReadSizedString(payload, offset, slot) || slot.size() > 64u)
				{
					return false;
				}
			}
			return offset == payload.size();
		}
	}

	std::vector<std::byte> EncodeSetBeltLayout(const SetBeltLayoutMessage& message)
	{
		return EncodeBeltSlots(MessageKind::SetBeltLayout, message.clientId, message.slots);
	}

	bool DecodeSetBeltLayout(std::span<const std::byte> packet, SetBeltLayoutMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::SetBeltLayout, payload))
		{
			return false;
		}
		return DecodeBeltSlots(payload, outMessage.clientId, outMessage.slots);
	}

	std::vector<std::byte> EncodeBeltLayoutUpdate(const BeltLayoutUpdateMessage& message)
	{
		return EncodeBeltSlots(MessageKind::BeltLayoutUpdate, message.clientId, message.slots);
	}

	bool DecodeBeltLayoutUpdate(std::span<const std::byte> packet, BeltLayoutUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::BeltLayoutUpdate, payload))
		{
			return false;
		}
		return DecodeBeltSlots(payload, outMessage.clientId, outMessage.slots);
	}

	std::vector<std::byte> EncodeClassProgressionUpdate(const ClassProgressionUpdateMessage& message)
	{
		// SP-B — payload : clientId (4) + classId (u16+str) + count (u16) + N skillIds (u16+str).
		size_t hint = 4 + 2 + message.classId.size() + 2;
		for (const std::string& skillId : message.knownSkillIds)
		{
			hint += 2 + skillId.size();
		}
		std::vector<std::byte> packet = BeginPacket(MessageKind::ClassProgressionUpdate, hint);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.classId);
		WriteU16(packet, static_cast<uint16_t>(message.knownSkillIds.size()));
		for (const std::string& skillId : message.knownSkillIds)
		{
			WriteSizedString(packet, skillId);
		}
		return packet;
	}

	bool DecodeClassProgressionUpdate(std::span<const std::byte> packet, ClassProgressionUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ClassProgressionUpdate, payload) || payload.size() < 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		// Lecture classId
		if (!ReadSizedString(payload, offset, outMessage.classId) || outMessage.classId.size() > 64u)
		{
			return false;
		}
		// Lecture count (u16) + borne défensive
		if ((offset + 2) > payload.size())
		{
			return false;
		}
		const uint16_t count = ReadU16(payload, offset);
		offset += 2;
		if (count > 256u)
		{
			return false;
		}
		outMessage.knownSkillIds.clear();
		outMessage.knownSkillIds.reserve(count);
		for (uint16_t i = 0; i < count; ++i)
		{
			std::string skillId;
			if (!ReadSizedString(payload, offset, skillId) || skillId.size() > 64u)
			{
				return false;
			}
			outMessage.knownSkillIds.push_back(std::move(skillId));
		}
		if (offset != payload.size())
		{
			return false;
		}
		return true;
	}

	std::vector<std::byte> EncodeChooseClassSkillRequest(const ChooseClassSkillRequestMessage& message)
	{
		// SP-B — payload : clientId (4) + level (4) + skillId (u16+str).
		const size_t hint = 4 + 4 + 2 + message.skillId.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::ChooseClassSkillRequest, hint);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.level);
		WriteSizedString(packet, message.skillId);
		return packet;
	}

	bool DecodeChooseClassSkillRequest(std::span<const std::byte> packet, ChooseClassSkillRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ChooseClassSkillRequest, payload) || payload.size() < 8)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.level    = ReadU32(payload, 4);
		size_t offset = 8;
		if (!ReadSizedString(payload, offset, outMessage.skillId)
			|| outMessage.skillId.empty()
			|| outMessage.skillId.size() > 64u)
		{
			return false;
		}
		if (offset != payload.size())
		{
			return false;
		}
		return true;
	}

	std::vector<std::byte> EncodeResourceUpdate(const ResourceUpdateMessage& message)
	{
		// Combat SP3 — payload fixe 12 octets.
		std::vector<std::byte> packet = BeginPacket(MessageKind::ResourceUpdate, 12);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.currentResource);
		WriteU32(packet, message.maxResource);
		return packet;
	}

	bool DecodeResourceUpdate(std::span<const std::byte> packet, ResourceUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ResourceUpdate, payload) || payload.size() != 12)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		outMessage.currentResource = ReadU32(payload, 4);
		outMessage.maxResource = ReadU32(payload, 8);
		return true;
	}

	std::vector<std::byte> EncodeCastBarUpdate(const CastBarUpdateMessage& message)
	{
		// Combat SP3 — payload : clientId (4) + status (1) + durationMs (4) + spellId (2 + N).
		std::vector<std::byte> packet = BeginPacket(MessageKind::CastBarUpdate, 11 + message.spellId.size());
		WriteU32(packet, message.clientId);
		WriteU8(packet, message.status);
		WriteU32(packet, message.durationMs);
		WriteSizedString(packet, message.spellId);
		return packet;
	}

	bool DecodeCastBarUpdate(std::span<const std::byte> packet, CastBarUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::CastBarUpdate, payload) || payload.size() < 11)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		outMessage.status = ReadU8(payload, 4);
		outMessage.durationMs = ReadU32(payload, 5);
		size_t offset = 9;
		if (!ReadSizedString(payload, offset, outMessage.spellId)
			|| outMessage.spellId.size() > 64u
			|| offset != payload.size())
		{
			return false;
		}
		return outMessage.status <= kCastBarStatusCancel;
	}

	std::vector<std::byte> EncodeThreatUpdate(const ThreatUpdateMessage& message)
	{
		// Combat SP4 — payload : mobEntityId (8) + count (1) + n × (playerEntityId 8 + threat 4).
		std::vector<std::byte> packet = BeginPacket(MessageKind::ThreatUpdate, 9 + message.entries.size() * 12);
		WriteU64(packet, message.mobEntityId);
		WriteU8(packet, static_cast<uint8_t>(std::min<size_t>(message.entries.size(), 0xFFu)));
		for (const ThreatWireEntry& entry : message.entries)
		{
			WriteU64(packet, entry.playerEntityId);
			WriteU32(packet, entry.threatValue);
		}
		return packet;
	}

	bool DecodeThreatUpdate(std::span<const std::byte> packet, ThreatUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ThreatUpdate, payload) || payload.size() < 9)
		{
			return false;
		}

		outMessage.mobEntityId = ReadU64(payload, 0);
		const size_t entryCount = static_cast<size_t>(ReadU8(payload, 8));
		if (payload.size() != 9 + entryCount * 12)
		{
			return false;
		}

		outMessage.entries.clear();
		outMessage.entries.resize(entryCount);
		size_t offset = 9;
		for (size_t index = 0; index < entryCount; ++index)
		{
			outMessage.entries[index].playerEntityId = ReadU64(payload, offset);
			outMessage.entries[index].threatValue = ReadU32(payload, offset + 8);
			offset += 12;
		}
		return true;
	}

	std::vector<std::byte> EncodeForcePosition(const ForcePositionMessage& message)
	{
		// Correction SP1 — payload fixe : clientId (4) + x/y/z/yaw (4×4) + reason (1) = 21 o.
		// ETAPE3.3 — + moveEpoch (2) = 23 o.
		std::vector<std::byte> packet = BeginPacket(MessageKind::ForcePosition, 23);
		WriteU32(packet, message.clientId);
		WriteF32(packet, message.positionX);
		WriteF32(packet, message.positionY);
		WriteF32(packet, message.positionZ);
		WriteF32(packet, message.yawRadians);
		WriteU8(packet, message.reason);
		WriteU16(packet, message.moveEpoch);
		return packet;
	}

	bool DecodeForcePosition(std::span<const std::byte> packet, ForcePositionMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ForcePosition, payload) || payload.size() != 23)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		outMessage.positionX = ReadF32(payload, 4);
		outMessage.positionY = ReadF32(payload, 8);
		outMessage.positionZ = ReadF32(payload, 12);
		outMessage.yawRadians = ReadF32(payload, 16);
		outMessage.reason = ReadU8(payload, 20);
		outMessage.moveEpoch = ReadU16(payload, 21);
		return outMessage.reason <= kForcePositionReasonTeleport;
	}

	std::vector<std::byte> EncodeGmStateUpdate(const GmStateUpdateMessage& message)
	{
		// ADM.1 — payload fixe : clientId (4) + flags (4) + speedMultiplier (4) = 12 o.
		std::vector<std::byte> packet = BeginPacket(MessageKind::GmStateUpdate, 12);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.flags);
		WriteF32(packet, message.speedMultiplier);
		return packet;
	}

	bool DecodeGmStateUpdate(std::span<const std::byte> packet, GmStateUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::GmStateUpdate, payload) || payload.size() != 12)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.flags = ReadU32(payload, 4);
		outMessage.speedMultiplier = ReadF32(payload, 8);
		return std::isfinite(outMessage.speedMultiplier) && outMessage.speedMultiplier >= 0.0f
			&& outMessage.speedMultiplier <= 100.0f;
	}

	namespace
	{
		/// Lore v1.0.114 — tronque \p text à \p maxBytes octets sans couper un caractère
		/// UTF-8 (recule jusqu'au début du caractère coupé).
		std::string_view TruncateUtf8(std::string_view text, size_t maxBytes)
		{
			if (text.size() <= maxBytes)
				return text;
			size_t n = maxBytes;
			while (n > 0u && (static_cast<uint8_t>(text[n]) & 0xC0u) == 0x80u)
				--n;
			return text.substr(0, n);
		}

		/// Lore v1.0.114 — ajoute un lieu découvert (id, nom, genre, x, z, carte).
		void WriteDiscoveredPlace(std::vector<std::byte>& out, const DiscoveredPlaceWire& place)
		{
			WriteSizedString(out, TruncateUtf8(place.id, 96u));
			WriteSizedString(out, TruncateUtf8(place.name, 128u));
			WriteSizedString(out, TruncateUtf8(place.kind, 48u));
			WriteF32(out, place.x);
			WriteF32(out, place.z);
			WriteU8(out, place.map);
		}

		/// Lore v1.0.114 — lit un lieu découvert à \p offset (avancé). \return false si
		/// le paquet est trop court, si une coordonnée n'est pas finie ou si la carte est
		/// inconnue (> 1).
		bool ReadDiscoveredPlace(std::span<const std::byte> payload, size_t& offset, DiscoveredPlaceWire& out)
		{
			if (!ReadSizedString(payload, offset, out.id) || !ReadSizedString(payload, offset, out.name)
				|| !ReadSizedString(payload, offset, out.kind) || offset + 9u > payload.size())
				return false;
			out.x = ReadF32(payload, offset);
			out.z = ReadF32(payload, offset + 4u);
			out.map = ReadU8(payload, offset + 8u);
			offset += 9u;
			return std::isfinite(out.x) && std::isfinite(out.z) && out.map <= 1u && !out.id.empty();
		}
	}

	std::vector<std::vector<std::byte>> EncodeDiscoveryStatePackets(uint16_t graveyardsVisited,
		uint16_t graveyardsTotal, const std::vector<DiscoveredPlaceWire>& places)
	{
		std::vector<std::vector<std::byte>> packets;
		size_t next = 0;
		do
		{
			const size_t count = std::min(kMaxDiscoveryPlacesPerPacket, places.size() - next);
			uint8_t flags = 0;
			if (next == 0u)
				flags |= kDiscoveryStateFlagFirst;
			if (next + count >= places.size())
				flags |= kDiscoveryStateFlagLast;
			std::vector<std::byte> packet = BeginPacket(MessageKind::DiscoveryState, 6u + count * 64u);
			WriteU8(packet, flags);
			WriteU16(packet, graveyardsVisited);
			WriteU16(packet, graveyardsTotal);
			WriteU8(packet, static_cast<uint8_t>(count));
			for (size_t i = 0; i < count; ++i)
				WriteDiscoveredPlace(packet, places[next + i]);
			packets.push_back(std::move(packet));
			next += count;
		} while (next < places.size());
		return packets;
	}

	bool DecodeDiscoveryState(std::span<const std::byte> packet, DiscoveryStateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::DiscoveryState, payload) || payload.size() < 6u)
			return false;
		outMessage.flags = ReadU8(payload, 0);
		outMessage.graveyardsVisited = ReadU16(payload, 1);
		outMessage.graveyardsTotal = ReadU16(payload, 3);
		const uint8_t count = ReadU8(payload, 5);
		if (count > kMaxDiscoveryPlacesPerPacket)
			return false;
		outMessage.places.clear();
		outMessage.places.resize(count);
		size_t offset = 6u;
		for (DiscoveredPlaceWire& place : outMessage.places)
			if (!ReadDiscoveredPlace(payload, offset, place))
				return false;
		return offset == payload.size();
	}

	std::vector<std::byte> EncodeDiscoveryEvent(const DiscoveryEventMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::DiscoveryEvent, 64u);
		WriteU8(packet, static_cast<uint8_t>(message.kind));
		WriteU16(packet, message.graveyardsVisited);
		WriteU16(packet, message.graveyardsTotal);
		WriteSizedString(packet, TruncateUtf8(message.id, 96u));
		WriteSizedString(packet, TruncateUtf8(message.title, 256u));
		if (message.kind == DiscoveryEventKind::PlaceDiscovered)
			WriteDiscoveredPlace(packet, message.place);
		return packet;
	}

	bool DecodeDiscoveryEvent(std::span<const std::byte> packet, DiscoveryEventMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::DiscoveryEvent, payload) || payload.size() < 5u)
			return false;
		const uint8_t kind = ReadU8(payload, 0);
		if (kind < static_cast<uint8_t>(DiscoveryEventKind::GraveyardVisited)
			|| kind > static_cast<uint8_t>(DiscoveryEventKind::ExploitUnlocked))
			return false;
		outMessage.kind = static_cast<DiscoveryEventKind>(kind);
		outMessage.graveyardsVisited = ReadU16(payload, 1);
		outMessage.graveyardsTotal = ReadU16(payload, 3);
		size_t offset = 5u;
		if (!ReadSizedString(payload, offset, outMessage.id) || !ReadSizedString(payload, offset, outMessage.title))
			return false;
		outMessage.place = DiscoveredPlaceWire{};
		if (outMessage.kind == DiscoveryEventKind::PlaceDiscovered
			&& !ReadDiscoveredPlace(payload, offset, outMessage.place))
			return false;
		return offset == payload.size();
	}

	std::vector<std::byte> EncodeStealthAlert(const StealthAlertMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::StealthAlert, 3u);
		WriteU8(packet, message.level > 100u ? uint8_t{ 100 } : message.level);
		WriteU8(packet, static_cast<uint8_t>(message.state));
		WriteU8(packet, message.secondsToAlarm);
		return packet;
	}

	bool DecodeStealthAlert(std::span<const std::byte> packet, StealthAlertMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::StealthAlert, payload) || payload.size() != 3u)
		{
			return false;
		}
		const uint8_t level = ReadU8(payload, 0);
		const uint8_t state = ReadU8(payload, 1);
		if (level > 100u || state > static_cast<uint8_t>(StealthAlertState::General))
		{
			return false;
		}
		outMessage.level = level;
		outMessage.state = static_cast<StealthAlertState>(state);
		outMessage.secondsToAlarm = ReadU8(payload, 2);
		return true;
	}

	std::vector<std::byte> EncodeWeatherUpdate(const WeatherUpdateMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::WeatherUpdate, 8u);
		WriteU8(packet, message.kind);
		WriteU8(packet, message.season);
		WriteU8(packet, message.intensityPct > 100u ? uint8_t{ 100 } : message.intensityPct);
		WriteU8(packet, message.immediate ? 1u : 0u);
		WriteU16(packet, static_cast<uint16_t>(message.snowLineM));
		WriteU8(packet, message.windSpeedMps);
		WriteU8(packet, message.windYaw256);
		return packet;
	}

	bool DecodeWeatherUpdate(std::span<const std::byte> packet, WeatherUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::WeatherUpdate, payload) || payload.size() != 8u)
		{
			return false;
		}
		const uint8_t kind = ReadU8(payload, 0);
		const uint8_t season = ReadU8(payload, 1);
		const uint8_t intensity = ReadU8(payload, 2);
		if (kind > 5u || season > 4u || intensity > 100u)
		{
			return false;
		}
		outMessage.kind = kind;
		outMessage.season = season;
		outMessage.intensityPct = intensity;
		outMessage.immediate = ReadU8(payload, 3) != 0u;
		outMessage.snowLineM = static_cast<int16_t>(ReadU16(payload, 4));
		outMessage.windSpeedMps = ReadU8(payload, 6);
		outMessage.windYaw256 = ReadU8(payload, 7);
		return true;
	}

	std::vector<std::byte> EncodeInstanceProgress(const InstanceProgressMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::InstanceProgress, 64u);
		const size_t count = std::min(message.objectives.size(), kMaxInstanceObjectivesWire);
		WriteU8(packet, message.active ? 1u : 0u);
		WriteU8(packet, message.outcome);
		WriteSizedString(packet, TruncateUtf8(message.title, 96u));
		WriteU8(packet, static_cast<uint8_t>(count));
		for (size_t i = 0; i < count; ++i)
		{
			const InstanceObjectiveWire& o = message.objectives[i];
			WriteSizedString(packet, TruncateUtf8(o.label, 96u));
			WriteU16(packet, o.current);
			WriteU16(packet, o.required);
		}
		return packet;
	}

	bool DecodeInstanceProgress(std::span<const std::byte> packet, InstanceProgressMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::InstanceProgress, payload) || payload.size() < 5u)
			return false;
		const uint8_t active = ReadU8(payload, 0);
		const uint8_t outcome = ReadU8(payload, 1);
		if (active > 1u || outcome > 2u)
			return false;
		InstanceProgressMessage message{};
		message.active = active == 1u;
		message.outcome = outcome;
		size_t offset = 2u;
		if (!ReadSizedString(payload, offset, message.title) || offset + 1u > payload.size())
			return false;
		const uint8_t count = ReadU8(payload, offset);
		offset += 1u;
		if (count > kMaxInstanceObjectivesWire)
			return false;
		message.objectives.reserve(count);
		for (uint8_t i = 0; i < count; ++i)
		{
			InstanceObjectiveWire o{};
			if (!ReadSizedString(payload, offset, o.label) || offset + 4u > payload.size())
				return false;
			o.current = ReadU16(payload, offset);
			o.required = ReadU16(payload, offset + 2u);
			offset += 4u;
			if (o.current > o.required)
				return false;
			message.objectives.push_back(std::move(o));
		}
		if (offset != payload.size())
			return false;
		outMessage = std::move(message);
		return true;
	}

	std::vector<std::byte> EncodeMechanismState(const MechanismStateMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::MechanismState, 64u);
		const size_t count = std::min(message.states.size(), kMaxMechanismStatesWire);
		WriteU8(packet, message.full ? 1u : 0u);
		WriteU16(packet, static_cast<uint16_t>(count));
		for (size_t i = 0; i < count; ++i)
		{
			WriteSizedString(packet, TruncateUtf8(message.states[i].id, 96u));
			WriteU8(packet, message.states[i].open ? 1u : 0u);
		}
		return packet;
	}

	bool DecodeMechanismState(std::span<const std::byte> packet, MechanismStateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::MechanismState, payload) || payload.size() < 3u)
			return false;
		const uint8_t full = ReadU8(payload, 0);
		const uint16_t count = ReadU16(payload, 1);
		if (full > 1u || count > kMaxMechanismStatesWire)
			return false;
		MechanismStateMessage message{};
		message.full = full == 1u;
		message.states.reserve(count);
		size_t offset = 3u;
		for (uint16_t i = 0; i < count; ++i)
		{
			MechanismStateWire s{};
			if (!ReadSizedString(payload, offset, s.id) || s.id.empty() || offset + 1u > payload.size())
				return false;
			const uint8_t open = ReadU8(payload, offset);
			offset += 1u;
			if (open > 1u)
				return false;
			s.open = open == 1u;
			message.states.push_back(std::move(s));
		}
		if (offset != payload.size())
			return false;
		outMessage = std::move(message);
		return true;
	}

	std::vector<std::byte> EncodeLootRollOffer(const LootRollOfferMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::LootRollOffer, 48u);
		WriteU64(packet, message.rollId);
		WriteU32(packet, message.itemId);
		WriteU32(packet, message.quantity);
		WriteU16(packet, message.durationSec);
		WriteSizedString(packet, TruncateUtf8(message.itemName, 96u));
		return packet;
	}

	bool DecodeLootRollOffer(std::span<const std::byte> packet, LootRollOfferMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::LootRollOffer, payload) || payload.size() < 18u)
			return false;
		LootRollOfferMessage message{};
		message.rollId = ReadU64(payload, 0);
		message.itemId = ReadU32(payload, 8);
		message.quantity = ReadU32(payload, 12);
		message.durationSec = ReadU16(payload, 16);
		size_t offset = 18u;
		if (message.rollId == 0u || message.itemId == 0u || message.quantity == 0u
			|| !ReadSizedString(payload, offset, message.itemName) || offset != payload.size())
			return false;
		outMessage = std::move(message);
		return true;
	}

	std::vector<std::byte> EncodeLootRollResult(const LootRollResultMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::LootRollResult, 64u);
		WriteU64(packet, message.rollId);
		WriteU32(packet, message.itemId);
		WriteU32(packet, message.quantity);
		WriteU8(packet, message.winnerChoice);
		WriteU8(packet, message.winnerDraw);
		WriteSizedString(packet, TruncateUtf8(message.winnerName, 64u));
		WriteSizedString(packet, TruncateUtf8(message.itemName, 96u));
		return packet;
	}

	bool DecodeLootRollResult(std::span<const std::byte> packet, LootRollResultMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::LootRollResult, payload) || payload.size() < 18u)
			return false;
		LootRollResultMessage message{};
		message.rollId = ReadU64(payload, 0);
		message.itemId = ReadU32(payload, 8);
		message.quantity = ReadU32(payload, 12);
		message.winnerChoice = ReadU8(payload, 16);
		message.winnerDraw = ReadU8(payload, 17);
		size_t offset = 18u;
		if (message.rollId == 0u || message.winnerChoice > 2u || message.winnerDraw > 100u
			|| !ReadSizedString(payload, offset, message.winnerName)
			|| !ReadSizedString(payload, offset, message.itemName) || offset != payload.size())
			return false;
		outMessage = std::move(message);
		return true;
	}

	std::string MakeLootRollTalkTarget(uint64_t rollId, uint8_t choice)
	{
		return std::string(kLootRollTalkPrefix) + std::to_string(rollId) + ":" + std::to_string(static_cast<unsigned>(choice));
	}

	bool ParseLootRollTalkTarget(std::string_view afterPrefix, uint64_t& outRollId, uint8_t& outChoice)
	{
		// « <rollId>:<choix> » : chiffres seulement, rollId ≤ 19 chiffres (pas de débordement).
		const size_t colon = afterPrefix.find(':');
		if (colon == std::string_view::npos || colon == 0u || colon > 19u || colon + 2u != afterPrefix.size())
			return false;
		uint64_t rollId = 0;
		for (size_t i = 0; i < colon; ++i)
		{
			const char ch = afterPrefix[i];
			if (ch < '0' || ch > '9')
				return false;
			rollId = rollId * 10u + static_cast<uint64_t>(ch - '0');
		}
		const char choice = afterPrefix[colon + 1u];
		if (rollId == 0u || choice < '0' || choice > '2')
			return false;
		outRollId = rollId;
		outChoice = static_cast<uint8_t>(choice - '0');
		return true;
	}

	std::vector<std::byte> EncodeMoveCorrection(const MoveCorrectionMessage& message)
	{
		// ETAPE3.3 — payload fixe : clientId (4) + moveEpoch (2) + inputSequence (4)
		// + x/y/z/yaw (4×4) = 26 o.
		std::vector<std::byte> packet = BeginPacket(MessageKind::MoveCorrection, 26);
		WriteU32(packet, message.clientId);
		WriteU16(packet, message.moveEpoch);
		WriteU32(packet, message.inputSequence);
		WriteF32(packet, message.positionX);
		WriteF32(packet, message.positionY);
		WriteF32(packet, message.positionZ);
		WriteF32(packet, message.yawRadians);
		return packet;
	}

	bool DecodeMoveCorrection(std::span<const std::byte> packet, MoveCorrectionMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::MoveCorrection, payload) || payload.size() != 26)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.moveEpoch = ReadU16(payload, 4);
		outMessage.inputSequence = ReadU32(payload, 6);
		outMessage.positionX = ReadF32(payload, 10);
		outMessage.positionY = ReadF32(payload, 14);
		outMessage.positionZ = ReadF32(payload, 18);
		outMessage.yawRadians = ReadF32(payload, 22);
		return true;
	}

	std::vector<std::byte> EncodeAuraUpdate(const AuraUpdateMessage& message)
	{
		// Combat SP3 — payload : targetEntityId (8) + count (1) puis par aura :
		// spellId (2 + N) + effectType (1) + remainingMs (4) + stacks (1).
		size_t payloadSize = 9;
		for (const AuraWireEntry& aura : message.auras)
		{
			payloadSize += 2 + aura.spellId.size() + 6;
		}
		std::vector<std::byte> packet = BeginPacket(MessageKind::AuraUpdate, payloadSize);
		WriteU64(packet, message.targetEntityId);
		WriteU8(packet, static_cast<uint8_t>(std::min<size_t>(message.auras.size(), 0xFFu)));
		for (const AuraWireEntry& aura : message.auras)
		{
			WriteSizedString(packet, aura.spellId);
			WriteU8(packet, aura.effectType);
			WriteU32(packet, aura.remainingMs);
			WriteU8(packet, aura.stacks);
		}
		return packet;
	}

	bool DecodeAuraUpdate(std::span<const std::byte> packet, AuraUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::AuraUpdate, payload) || payload.size() < 9)
		{
			return false;
		}

		outMessage.targetEntityId = ReadU64(payload, 0);
		const size_t auraCount = static_cast<size_t>(ReadU8(payload, 8));
		size_t offset = 9;
		outMessage.auras.clear();
		outMessage.auras.reserve(auraCount);
		for (size_t index = 0; index < auraCount; ++index)
		{
			AuraWireEntry aura{};
			if (!ReadSizedString(payload, offset, aura.spellId)
				|| aura.spellId.empty()
				|| aura.spellId.size() > 64u)
			{
				outMessage.auras.clear();
				return false;
			}
			if (offset + 6u > payload.size())
			{
				outMessage.auras.clear();
				return false;
			}
			aura.effectType = ReadU8(payload, offset);
			offset += 1;
			aura.remainingMs = ReadU32(payload, offset);
			offset += 4;
			aura.stacks = ReadU8(payload, offset);
			offset += 1;
			outMessage.auras.push_back(std::move(aura));
		}

		return offset == payload.size();
	}

	std::vector<std::byte> EncodeInventoryDelta(const InventoryDeltaMessage& message, std::span<const ItemStack> items)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::InventoryDelta, 6 + (items.size() * 8));
		WriteU32(packet, message.clientId);
		WriteU16(packet, static_cast<uint16_t>(items.size()));
		for (const ItemStack& item : items)
		{
			WriteU32(packet, item.itemId);
			WriteU32(packet, item.quantity);
		}
		return packet;
	}

	bool DecodeInventoryDelta(std::span<const std::byte> packet, InventoryDeltaMessage& outMessage, std::vector<ItemStack>& outItems)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::InventoryDelta, payload) || payload.size() < 6)
		{
			return false;
		}

		outMessage.clientId = ReadU32(payload, 0);
		const size_t itemCount = static_cast<size_t>(ReadU16(payload, 4));
		const size_t expectedPayloadSize = 6 + (itemCount * 8);
		if (payload.size() != expectedPayloadSize)
		{
			return false;
		}

		outItems.clear();
		outItems.resize(itemCount);
		size_t offset = 6;
		for (size_t index = 0; index < itemCount; ++index)
		{
			ItemStack& item = outItems[index];
			item.itemId = ReadU32(payload, offset + 0);
			item.quantity = ReadU32(payload, offset + 4);
			offset += 8;
		}

		return true;
	}

	// ---- Chantier 2 SP-A : équipement ----

	std::vector<std::byte> EncodeEquipRequest(const EquipRequestMessage& message)
	{
		// Payload fixe : clientId (4) + itemId (4) = 8 octets (miroir du décodeur).
		std::vector<std::byte> packet = BeginPacket(MessageKind::EquipRequest, 8);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.itemId);
		return packet;
	}

	bool DecodeEquipRequest(std::span<const std::byte> packet, EquipRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::EquipRequest, payload) || payload.size() != 8)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.itemId = ReadU32(payload, 4);
		return true;
	}

	std::vector<std::byte> EncodeUnequipRequest(const UnequipRequestMessage& message)
	{
		// Payload fixe : clientId (4) + slot (1) = 5 octets.
		std::vector<std::byte> packet = BeginPacket(MessageKind::UnequipRequest, 5);
		WriteU32(packet, message.clientId);
		WriteU8(packet, message.slot);
		return packet;
	}

	bool DecodeUnequipRequest(std::span<const std::byte> packet, UnequipRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::UnequipRequest, payload) || payload.size() != 5)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.slot = ReadU8(payload, 4);
		return true;
	}

	std::vector<std::byte> EncodeEquipmentUpdate(const EquipmentUpdateMessage& message, std::span<const EquipmentEntry> entries)
	{
		// Payload : clientId (4) + count (2) + count × [slot (1) + itemId (4)].
		std::vector<std::byte> packet = BeginPacket(MessageKind::EquipmentUpdate, 6 + (entries.size() * 5));
		WriteU32(packet, message.clientId);
		WriteU16(packet, static_cast<uint16_t>(entries.size()));
		for (const EquipmentEntry& entry : entries)
		{
			WriteU8(packet, entry.slot);
			WriteU32(packet, entry.itemId);
		}
		return packet;
	}

	bool DecodeEquipmentUpdate(std::span<const std::byte> packet, EquipmentUpdateMessage& outMessage, std::vector<EquipmentEntry>& outEntries)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::EquipmentUpdate, payload) || payload.size() < 6)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		const size_t count = static_cast<size_t>(ReadU16(payload, 4));
		const size_t expectedPayloadSize = 6 + (count * 5);
		if (payload.size() != expectedPayloadSize)
		{
			return false;
		}
		outEntries.clear();
		outEntries.resize(count);
		size_t offset = 6;
		for (size_t index = 0; index < count; ++index)
		{
			EquipmentEntry& entry = outEntries[index];
			entry.slot = ReadU8(payload, offset + 0);
			entry.itemId = ReadU32(payload, offset + 1);
			offset += 5;
		}
		return true;
	}

	std::vector<std::byte> EncodeQuestDelta(const QuestDeltaMessage& message)
	{
		size_t payloadSize = 4 + 1 + 2 + message.questId.size() + 4 + 4 + 1 + 2;
		for (const QuestDeltaStep& step : message.steps)
		{
			payloadSize += 1 + 2 + step.targetId.size() + 4 + 4;
		}
		payloadSize += message.rewardItems.size() * 8;
		payloadSize += 1 + 4; // lot 3 : type de quête, secondes restantes

		std::vector<std::byte> packet = BeginPacket(MessageKind::QuestDelta, payloadSize);
		WriteU32(packet, message.clientId);
		packet.push_back(static_cast<std::byte>(message.status));
		WriteSizedString(packet, message.questId);
		WriteU32(packet, message.rewardExperience);
		WriteU32(packet, message.rewardGold);
		packet.push_back(static_cast<std::byte>(static_cast<uint8_t>(message.steps.size())));
		for (const QuestDeltaStep& step : message.steps)
		{
			packet.push_back(static_cast<std::byte>(step.stepType));
			WriteSizedString(packet, step.targetId);
			WriteU32(packet, step.currentCount);
			WriteU32(packet, step.requiredCount);
		}
		WriteU16(packet, static_cast<uint16_t>(message.rewardItems.size()));
		for (const ItemStack& item : message.rewardItems)
		{
			WriteU32(packet, item.itemId);
			WriteU32(packet, item.quantity);
		}
		packet.push_back(static_cast<std::byte>(message.kind));
		WriteU32(packet, message.remainingSeconds);
		return packet;
	}

	bool DecodeQuestDelta(std::span<const std::byte> packet, QuestDeltaMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::QuestDelta, payload) || payload.size() < 16)
		{
			return false;
		}

		size_t offset = 0;
		outMessage.clientId = ReadU32(payload, offset);
		offset += 4;
		outMessage.status = static_cast<uint8_t>(payload[offset]);
		offset += 1;
		if (!ReadSizedString(payload, offset, outMessage.questId))
		{
			return false;
		}

		if ((offset + 9) > payload.size())
		{
			return false;
		}

		outMessage.rewardExperience = ReadU32(payload, offset);
		offset += 4;
		outMessage.rewardGold = ReadU32(payload, offset);
		offset += 4;

		const size_t stepCount = static_cast<size_t>(static_cast<uint8_t>(payload[offset]));
		offset += 1;
		outMessage.steps.clear();
		outMessage.steps.reserve(stepCount);
		for (size_t index = 0; index < stepCount; ++index)
		{
			if (offset >= payload.size())
			{
				outMessage.steps.clear();
				return false;
			}

			QuestDeltaStep step{};
			step.stepType = static_cast<uint8_t>(payload[offset]);
			offset += 1;
			if (!ReadSizedString(payload, offset, step.targetId) || (offset + 8) > payload.size())
			{
				outMessage.steps.clear();
				return false;
			}

			step.currentCount = ReadU32(payload, offset);
			offset += 4;
			step.requiredCount = ReadU32(payload, offset);
			offset += 4;
			outMessage.steps.push_back(std::move(step));
		}

		if ((offset + 2) > payload.size())
		{
			outMessage.steps.clear();
			return false;
		}

		const size_t rewardItemCount = static_cast<size_t>(ReadU16(payload, offset));
		offset += 2;
		// Lot 3 : les objets de récompense sont suivis du type (1) et des secondes restantes (4).
		if ((offset + (rewardItemCount * 8) + 5) != payload.size())
		{
			outMessage.steps.clear();
			return false;
		}

		outMessage.rewardItems.clear();
		outMessage.rewardItems.resize(rewardItemCount);
		for (size_t index = 0; index < rewardItemCount; ++index)
		{
			ItemStack& item = outMessage.rewardItems[index];
			item.itemId = ReadU32(payload, offset + 0);
			item.quantity = ReadU32(payload, offset + 4);
			offset += 8;
		}
		outMessage.kind = static_cast<uint8_t>(payload[offset]);
		offset += 1;
		outMessage.remainingSeconds = ReadU32(payload, offset);

		return true;
	}

	// Lot 3 — abandon d'une quête (client→serveur).

	std::vector<std::byte> EncodeQuestAbandonRequest(const QuestAbandonRequestMessage& message)
	{
		const size_t payloadSize = 4u + 2u + message.questId.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::QuestAbandonRequest, payloadSize);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.questId);
		return packet;
	}

	bool DecodeQuestAbandonRequest(std::span<const std::byte> packet, QuestAbandonRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::QuestAbandonRequest, payload) || payload.size() < 6)
		{
			return false;
		}

		size_t offset = 0;
		outMessage.clientId = ReadU32(payload, offset);
		offset += 4;
		return ReadSizedString(payload, offset, outMessage.questId) && offset == payload.size()
			&& !outMessage.questId.empty();
	}

	// SP1 quêtes — cycle de vie complet (giver-list, accept, turn-in). Wire v13->v14.

	std::vector<std::byte> EncodeQuestAcceptRequest(const QuestAcceptRequestMessage& message)
	{
		const size_t payloadSize = 4u + 2u + message.questId.size() + 2u + message.giverTargetId.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::QuestAcceptRequest, payloadSize);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.questId);
		WriteSizedString(packet, message.giverTargetId);
		return packet;
	}

	bool DecodeQuestAcceptRequest(std::span<const std::byte> packet, QuestAcceptRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::QuestAcceptRequest, payload) || payload.size() < 8)
		{
			return false;
		}

		size_t offset = 0;
		outMessage.clientId = ReadU32(payload, offset);
		offset += 4;
		if (!ReadSizedString(payload, offset, outMessage.questId))
		{
			return false;
		}
		if (!ReadSizedString(payload, offset, outMessage.giverTargetId) || offset != payload.size())
		{
			return false;
		}

		return true;
	}

	std::vector<std::byte> EncodeQuestTurnInRequest(const QuestTurnInRequestMessage& message)
	{
		const size_t payloadSize = 4u + 2u + message.questId.size() + 2u + message.npcTargetId.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::QuestTurnInRequest, payloadSize);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.questId);
		WriteSizedString(packet, message.npcTargetId);
		return packet;
	}

	bool DecodeQuestTurnInRequest(std::span<const std::byte> packet, QuestTurnInRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::QuestTurnInRequest, payload) || payload.size() < 8)
		{
			return false;
		}

		size_t offset = 0;
		outMessage.clientId = ReadU32(payload, offset);
		offset += 4;
		if (!ReadSizedString(payload, offset, outMessage.questId))
		{
			return false;
		}
		if (!ReadSizedString(payload, offset, outMessage.npcTargetId) || offset != payload.size())
		{
			return false;
		}

		return true;
	}

	std::vector<std::byte> EncodeQuestGiverList(const QuestGiverListMessage& message)
	{
		size_t payloadSize = 4u + 2u + message.npcTargetId.size() + 2u;
		for (const QuestGiverEntry& entry : message.entries)
		{
			payloadSize += 2u + entry.questId.size() + 1u + 1u; // lot 3 : + raison du refus
		}

		std::vector<std::byte> packet = BeginPacket(MessageKind::QuestGiverList, payloadSize);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.npcTargetId);
		WriteU16(packet, static_cast<uint16_t>(message.entries.size()));
		for (const QuestGiverEntry& entry : message.entries)
		{
			WriteSizedString(packet, entry.questId);
			packet.push_back(static_cast<std::byte>(entry.role));
			packet.push_back(static_cast<std::byte>(entry.eligibility));
		}
		return packet;
	}

	bool DecodeQuestGiverList(std::span<const std::byte> packet, QuestGiverListMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::QuestGiverList, payload) || payload.size() < 8)
		{
			return false;
		}

		size_t offset = 0;
		outMessage.clientId = ReadU32(payload, offset);
		offset += 4;
		if (!ReadSizedString(payload, offset, outMessage.npcTargetId))
		{
			return false;
		}

		if ((offset + 2) > payload.size())
		{
			return false;
		}
		const uint16_t count = ReadU16(payload, offset);
		offset += 2;

		outMessage.entries.clear();
		outMessage.entries.reserve(count);
		for (uint16_t index = 0; index < count; ++index)
		{
			QuestGiverEntry entry{};
			if (!ReadSizedString(payload, offset, entry.questId))
			{
				outMessage.entries.clear();
				return false;
			}
			if ((offset + 2) > payload.size())
			{
				outMessage.entries.clear();
				return false;
			}
			entry.role = static_cast<uint8_t>(payload[offset]);
			offset += 1;
			entry.eligibility = static_cast<uint8_t>(payload[offset]);
			offset += 1;
			outMessage.entries.push_back(std::move(entry));
		}

		return offset == payload.size();
	}

	std::vector<std::byte> EncodeEventState(const EventStateMessage& message)
	{
		size_t payloadSize = 4 + 1 + 2 + 2 + 4 + 4 + 2 + message.eventId.size() + 2 + message.notificationText.size() + 4 + 4 + 2;
		payloadSize += message.rewardItems.size() * 8;

		std::vector<std::byte> packet = BeginPacket(MessageKind::EventState, payloadSize);
		WriteU32(packet, message.zoneId);
		packet.push_back(static_cast<std::byte>(message.status));
		WriteU16(packet, message.phaseIndex);
		WriteU16(packet, message.phaseCount);
		WriteU32(packet, message.progressCurrent);
		WriteU32(packet, message.progressRequired);
		WriteSizedString(packet, message.eventId);
		WriteSizedString(packet, message.notificationText);
		WriteU32(packet, message.rewardExperience);
		WriteU32(packet, message.rewardGold);
		WriteU16(packet, static_cast<uint16_t>(message.rewardItems.size()));
		for (const ItemStack& item : message.rewardItems)
		{
			WriteU32(packet, item.itemId);
			WriteU32(packet, item.quantity);
		}
		return packet;
	}

	bool DecodeEventState(std::span<const std::byte> packet, EventStateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::EventState, payload) || payload.size() < 25)
		{
			return false;
		}

		size_t offset = 0;
		outMessage.zoneId = ReadU32(payload, offset);
		offset += 4;
		outMessage.status = static_cast<uint8_t>(payload[offset]);
		offset += 1;
		if ((offset + 12) > payload.size())
		{
			return false;
		}

		outMessage.phaseIndex = ReadU16(payload, offset);
		offset += 2;
		outMessage.phaseCount = ReadU16(payload, offset);
		offset += 2;
		outMessage.progressCurrent = ReadU32(payload, offset);
		offset += 4;
		outMessage.progressRequired = ReadU32(payload, offset);
		offset += 4;
		if (!ReadSizedString(payload, offset, outMessage.eventId)
			|| !ReadSizedString(payload, offset, outMessage.notificationText)
			|| (offset + 10) > payload.size())
		{
			return false;
		}

		outMessage.rewardExperience = ReadU32(payload, offset);
		offset += 4;
		outMessage.rewardGold = ReadU32(payload, offset);
		offset += 4;
		const size_t rewardItemCount = static_cast<size_t>(ReadU16(payload, offset));
		offset += 2;
		if ((offset + (rewardItemCount * 8)) != payload.size())
		{
			return false;
		}

		outMessage.rewardItems.clear();
		outMessage.rewardItems.resize(rewardItemCount);
		for (size_t index = 0; index < rewardItemCount; ++index)
		{
			ItemStack& item = outMessage.rewardItems[index];
			item.itemId = ReadU32(payload, offset + 0);
			item.quantity = ReadU32(payload, offset + 4);
			offset += 8;
		}

		return true;
	}

	inline constexpr uint16_t kMaxChatPayloadUtf8Bytes = 256;
	inline constexpr uint16_t kMaxChatSenderDisplayUtf8Bytes = 48;

	std::vector<std::byte> EncodeChatSend(const ChatSendRequestMessage& message)
	{
		const uint16_t textLength = static_cast<uint16_t>(message.text.size());
		std::vector<std::byte> packet = BeginPacket(MessageKind::ChatSend, 4 + 1 + 8 + 2 + textLength);
		WriteU32(packet, message.clientId);
		WriteU8(packet, message.channel);
		WriteU64(packet, message.whisperTargetEntityId);
		WriteSizedString(packet, message.text);
		return packet;
	}

	bool DecodeChatSend(std::span<const std::byte> packet, ChatSendRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ChatSend, payload) || payload.size() < 15)
		{
			return false;
		}

		size_t offset = 0;
		outMessage.clientId = ReadU32(payload, offset);
		offset += 4;
		outMessage.channel = ReadU8(payload, offset);
		offset += 1;
		outMessage.whisperTargetEntityId = ReadU64(payload, offset);
		offset += 8;
		if (!ReadSizedString(payload, offset, outMessage.text))
		{
			return false;
		}

		if (outMessage.text.size() > kMaxChatPayloadUtf8Bytes)
		{
			return false;
		}

		if (offset != payload.size())
		{
			return false;
		}

		return true;
	}

	std::vector<std::byte> EncodeChatRelay(const ChatRelayMessage& message)
	{
		const uint16_t senderLength = static_cast<uint16_t>(message.senderDisplay.size());
		const uint16_t textLength = static_cast<uint16_t>(message.text.size());
		std::vector<std::byte> packet = BeginPacket(MessageKind::ChatRelay, 1 + 8 + 8 + 2 + senderLength + 2 + textLength);
		WriteU8(packet, message.channel);
		WriteU64(packet, message.senderEntityId);
		WriteU64(packet, message.timestampUnixMs);
		WriteSizedString(packet, message.senderDisplay);
		WriteSizedString(packet, message.text);
		return packet;
	}

	std::vector<std::byte> EncodeServerNotify(const std::string& text, uint64_t timestampUnixMs)
	{
		ChatRelayMessage msg{};
		msg.channel = engine::net::ToWire(engine::net::ChatChannel::Server);
		msg.senderEntityId = 0;
		msg.timestampUnixMs = timestampUnixMs;
		msg.senderDisplay = "[Serveur]";
		msg.text = text;
		return EncodeChatRelay(msg);
	}

	bool DecodeChatRelay(std::span<const std::byte> packet, ChatRelayMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ChatRelay, payload) || payload.size() < 18)
		{
			return false;
		}

		size_t offset = 0;
		outMessage.channel = ReadU8(payload, offset);
		offset += 1;
		outMessage.senderEntityId = ReadU64(payload, offset);
		offset += 8;
		outMessage.timestampUnixMs = ReadU64(payload, offset);
		offset += 8;
		if (!ReadSizedString(payload, offset, outMessage.senderDisplay))
		{
			return false;
		}

		if (outMessage.senderDisplay.size() > kMaxChatSenderDisplayUtf8Bytes)
		{
			return false;
		}

		if (!ReadSizedString(payload, offset, outMessage.text))
		{
			return false;
		}

		if (outMessage.text.size() > kMaxChatPayloadUtf8Bytes)
		{
			return false;
		}

		if (offset != payload.size())
		{
			return false;
		}

		return true;
	}

	inline constexpr uint8_t kMinEmoteWireId = 1;
	inline constexpr uint8_t kMaxEmoteWireId = 8;

	std::vector<std::byte> EncodeEmoteRelay(const EmoteRelayMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::EmoteRelay, 14);
		WriteU64(packet, message.actorEntityId);
		WriteU8(packet, message.emoteId);
		WriteU8(packet, message.flags);
		WriteU32(packet, message.serverTick);
		return packet;
	}

	bool DecodeEmoteRelay(std::span<const std::byte> packet, EmoteRelayMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::EmoteRelay, payload) || payload.size() != 14)
		{
			return false;
		}

		outMessage.actorEntityId = ReadU64(payload, 0);
		outMessage.emoteId = ReadU8(payload, 8);
		outMessage.flags = ReadU8(payload, 9);
		outMessage.serverTick = ReadU32(payload, 10);
		if (outMessage.emoteId < kMinEmoteWireId || outMessage.emoteId > kMaxEmoteWireId)
		{
			return false;
		}

		return true;
	}

	// -------------------------------------------------------------------------
	// M32.1 — Friend system encode / decode
	// -------------------------------------------------------------------------

	/// Maximum byte length accepted for a player name field in friend packets.
	inline constexpr size_t kMaxFriendNameUtf8Bytes = 64u;

	std::vector<std::byte> EncodeFriendRequest(const FriendRequestMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::FriendRequest, 4 + 2 + message.targetName.size());
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.targetName);
		return packet;
	}

	bool DecodeFriendRequest(std::span<const std::byte> packet, FriendRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::FriendRequest, payload) || payload.size() < 6)
			return false;

		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		if (!ReadSizedString(payload, offset, outMessage.targetName))
			return false;
		if (outMessage.targetName.empty() || outMessage.targetName.size() > kMaxFriendNameUtf8Bytes)
			return false;
		if (offset != payload.size())
			return false;
		return true;
	}

	std::vector<std::byte> EncodeFriendRequestNotify(const FriendRequestNotifyMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::FriendRequestNotify, 2 + message.requesterName.size());
		WriteSizedString(packet, message.requesterName);
		return packet;
	}

	bool DecodeFriendRequestNotify(std::span<const std::byte> packet, FriendRequestNotifyMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::FriendRequestNotify, payload) || payload.size() < 2)
			return false;

		size_t offset = 0;
		if (!ReadSizedString(payload, offset, outMessage.requesterName))
			return false;
		if (outMessage.requesterName.empty() || outMessage.requesterName.size() > kMaxFriendNameUtf8Bytes)
			return false;
		if (offset != payload.size())
			return false;
		return true;
	}

	std::vector<std::byte> EncodeFriendAccept(const FriendAcceptMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::FriendAccept, 4 + 2 + message.requesterName.size());
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.requesterName);
		return packet;
	}

	bool DecodeFriendAccept(std::span<const std::byte> packet, FriendAcceptMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::FriendAccept, payload) || payload.size() < 6)
			return false;

		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		if (!ReadSizedString(payload, offset, outMessage.requesterName))
			return false;
		if (outMessage.requesterName.empty() || outMessage.requesterName.size() > kMaxFriendNameUtf8Bytes)
			return false;
		if (offset != payload.size())
			return false;
		return true;
	}

	std::vector<std::byte> EncodeFriendDecline(const FriendDeclineMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::FriendDecline, 4 + 2 + message.requesterName.size());
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.requesterName);
		return packet;
	}

	bool DecodeFriendDecline(std::span<const std::byte> packet, FriendDeclineMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::FriendDecline, payload) || payload.size() < 6)
			return false;

		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		if (!ReadSizedString(payload, offset, outMessage.requesterName))
			return false;
		if (outMessage.requesterName.empty() || outMessage.requesterName.size() > kMaxFriendNameUtf8Bytes)
			return false;
		if (offset != payload.size())
			return false;
		return true;
	}

	std::vector<std::byte> EncodeFriendRemove(const FriendRemoveMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::FriendRemove, 4 + 2 + message.friendName.size());
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.friendName);
		return packet;
	}

	bool DecodeFriendRemove(std::span<const std::byte> packet, FriendRemoveMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::FriendRemove, payload) || payload.size() < 6)
			return false;

		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		if (!ReadSizedString(payload, offset, outMessage.friendName))
			return false;
		if (outMessage.friendName.empty() || outMessage.friendName.size() > kMaxFriendNameUtf8Bytes)
			return false;
		if (offset != payload.size())
			return false;
		return true;
	}

	std::vector<std::byte> EncodeFriendListSync(const FriendListSyncMessage& message)
	{
		// Per entry: u16 name length + name bytes + u8 presenceStatus + u8 isPendingInbound
		size_t payloadSize = 2; // u16 entry count
		for (const auto& e : message.friends)
			payloadSize += 2 + e.name.size() + 1 + 1;

		std::vector<std::byte> packet = BeginPacket(MessageKind::FriendListSync, payloadSize);
		WriteU16(packet, static_cast<uint16_t>(message.friends.size()));
		for (const auto& e : message.friends)
		{
			WriteSizedString(packet, e.name);
			WriteU8(packet, static_cast<uint8_t>(e.presenceStatus));
			WriteU8(packet, e.isPendingInbound ? 1u : 0u);
		}
		return packet;
	}

	bool DecodeFriendListSync(std::span<const std::byte> packet, FriendListSyncMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::FriendListSync, payload) || payload.size() < 2)
			return false;

		const uint16_t count = ReadU16(payload, 0);
		size_t offset = 2;
		outMessage.friends.clear();
		outMessage.friends.reserve(count);
		for (uint16_t i = 0; i < count; ++i)
		{
			FriendListEntry entry;
			if (!ReadSizedString(payload, offset, entry.name))
				return false;
			if (entry.name.empty() || entry.name.size() > kMaxFriendNameUtf8Bytes)
				return false;
			if ((offset + 2) > payload.size())
				return false;
			entry.presenceStatus     = static_cast<PresenceStatus>(ReadU8(payload, offset));
			entry.isPendingInbound   = ReadU8(payload, offset + 1) != 0;
			offset += 2;
			outMessage.friends.push_back(std::move(entry));
		}
		if (offset != payload.size())
			return false;
		return true;
	}

	std::vector<std::byte> EncodeFriendStatusUpdate(const FriendStatusUpdateMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::FriendStatusUpdate, 2 + message.friendName.size() + 1);
		WriteSizedString(packet, message.friendName);
		WriteU8(packet, static_cast<uint8_t>(message.presenceStatus));
		return packet;
	}

	bool DecodeFriendStatusUpdate(std::span<const std::byte> packet, FriendStatusUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::FriendStatusUpdate, payload) || payload.size() < 3)
			return false;

		size_t offset = 0;
		if (!ReadSizedString(payload, offset, outMessage.friendName))
			return false;
		if (outMessage.friendName.empty() || outMessage.friendName.size() > kMaxFriendNameUtf8Bytes)
			return false;
		if (offset >= payload.size())
			return false;
		outMessage.presenceStatus = static_cast<PresenceStatus>(ReadU8(payload, offset));
		++offset;
		if (offset != payload.size())
			return false;
		return true;
	}

	// -------------------------------------------------------------------------
	// M32.2 — Party system encode / decode
	// -------------------------------------------------------------------------

	namespace
	{
		/// Maximum byte length of a party member display name (e.g. "P65535\0" safety cap).
		inline constexpr size_t kMaxPartyNameUtf8Bytes = 64;
	}

	std::vector<std::byte> EncodePartyInvite(const PartyInviteMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::PartyInvite,
		    4 + 2 + message.targetName.size());
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.targetName);
		return packet;
	}

	bool DecodePartyInvite(std::span<const std::byte> packet, PartyInviteMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::PartyInvite, payload) || payload.size() < 6)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		if (!ReadSizedString(payload, offset, outMessage.targetName))
			return false;
		if (outMessage.targetName.empty() || outMessage.targetName.size() > kMaxPartyNameUtf8Bytes)
			return false;
		if (offset != payload.size())
			return false;
		return true;
	}

	std::vector<std::byte> EncodePartyInviteNotify(const PartyInviteNotifyMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::PartyInviteNotify,
		    2 + message.inviterName.size());
		WriteSizedString(packet, message.inviterName);
		return packet;
	}

	bool DecodePartyInviteNotify(std::span<const std::byte> packet, PartyInviteNotifyMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::PartyInviteNotify, payload) || payload.size() < 2)
			return false;
		size_t offset = 0;
		if (!ReadSizedString(payload, offset, outMessage.inviterName))
			return false;
		if (outMessage.inviterName.empty() || outMessage.inviterName.size() > kMaxPartyNameUtf8Bytes)
			return false;
		if (offset != payload.size())
			return false;
		return true;
	}

	std::vector<std::byte> EncodePartyAccept(const PartyAcceptMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::PartyAccept, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodePartyAccept(std::span<const std::byte> packet, PartyAcceptMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::PartyAccept, payload) || payload.size() != 4)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodePartyDecline(const PartyDeclineMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::PartyDecline, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodePartyDecline(std::span<const std::byte> packet, PartyDeclineMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::PartyDecline, payload) || payload.size() != 4)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodePartyKick(const PartyKickMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::PartyKick,
		    4 + 2 + message.targetName.size());
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.targetName);
		return packet;
	}

	bool DecodePartyKick(std::span<const std::byte> packet, PartyKickMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::PartyKick, payload) || payload.size() < 6)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		if (!ReadSizedString(payload, offset, outMessage.targetName))
			return false;
		if (outMessage.targetName.empty() || outMessage.targetName.size() > kMaxPartyNameUtf8Bytes)
			return false;
		if (offset != payload.size())
			return false;
		return true;
	}

	std::vector<std::byte> EncodePartyUpdate(const PartyUpdateMessage& message)
	{
		// Layout: u32 partyId + u32 leaderId + u8 lootMode + u8 memberCount
		//         + for each member: u32 clientId + u32 hp + u32 maxHp + u32 mana + u32 maxMana
		//                            + u16 nameLen + name
		size_t payloadSize = 4 + 4 + 1 + 1;
		for (const auto& m : message.members)
			payloadSize += 4 + 4 + 4 + 4 + 4 + 2 + m.displayName.size();

		std::vector<std::byte> packet = BeginPacket(MessageKind::PartyUpdate, payloadSize);
		WriteU32(packet, message.partyId);
		WriteU32(packet, message.leaderId);
		WriteU8(packet, static_cast<uint8_t>(message.lootMode));
		WriteU8(packet, static_cast<uint8_t>(message.members.size()));
		for (const auto& m : message.members)
		{
			WriteU32(packet, m.clientId);
			WriteU32(packet, m.currentHealth);
			WriteU32(packet, m.maxHealth);
			WriteU32(packet, m.currentMana);
			WriteU32(packet, m.maxMana);
			WriteSizedString(packet, m.displayName);
		}
		return packet;
	}

	bool DecodePartyUpdate(std::span<const std::byte> packet, PartyUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::PartyUpdate, payload) || payload.size() < 10)
			return false;

		outMessage.partyId  = ReadU32(payload, 0);
		outMessage.leaderId = ReadU32(payload, 4);
		outMessage.lootMode = static_cast<WireLootMode>(ReadU8(payload, 8));
		const uint8_t memberCount = ReadU8(payload, 9);
		size_t offset = 10;
		outMessage.members.clear();
		outMessage.members.reserve(memberCount);
		for (uint8_t i = 0; i < memberCount; ++i)
		{
			if (offset + 4 + 4 + 4 + 4 + 4 + 2 > payload.size())
				return false;
			PartyMemberEntry e{};
			e.clientId      = ReadU32(payload, offset);      offset += 4;
			e.currentHealth = ReadU32(payload, offset);      offset += 4;
			e.maxHealth     = ReadU32(payload, offset);      offset += 4;
			e.currentMana   = ReadU32(payload, offset);      offset += 4;
			e.maxMana       = ReadU32(payload, offset);      offset += 4;
			if (!ReadSizedString(payload, offset, e.displayName))
				return false;
			if (e.displayName.size() > kMaxPartyNameUtf8Bytes)
				return false;
			outMessage.members.push_back(std::move(e));
		}
		if (offset != payload.size())
			return false;
		return true;
	}

	std::vector<std::byte> EncodePartyLootMode(const PartyLootModeMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::PartyLootMode, 4 + 1);
		WriteU32(packet, message.clientId);
		WriteU8(packet, static_cast<uint8_t>(message.lootMode));
		return packet;
	}

	bool DecodePartyLootMode(std::span<const std::byte> packet, PartyLootModeMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::PartyLootMode, payload) || payload.size() != 5)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.lootMode = static_cast<WireLootMode>(ReadU8(payload, 4));
		return true;
	}

	std::vector<std::byte> EncodePartyLeave(const PartyLeaveMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::PartyLeave, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodePartyLeave(std::span<const std::byte> packet, PartyLeaveMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::PartyLeave, payload) || payload.size() != 4)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodeWalletUpdate(const WalletUpdateMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::WalletUpdate, 20);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.gold);
		WriteU32(packet, message.honor);
		WriteU32(packet, message.badges);
		WriteU32(packet, message.premiumCurrency);
		return packet;
	}

	bool DecodeWalletUpdate(std::span<const std::byte> packet, WalletUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::WalletUpdate, payload) || payload.size() != 20)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.gold = ReadU32(payload, 4);
		outMessage.honor = ReadU32(payload, 8);
		outMessage.badges = ReadU32(payload, 12);
		outMessage.premiumCurrency = ReadU32(payload, 16);
		return true;
	}

	std::vector<std::byte> EncodePlayerXpUpdate(const PlayerXpUpdateMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::PlayerXpUpdate, 16);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.level);
		WriteU32(packet, message.xpIntoLevel);
		WriteU32(packet, message.xpForNextLevel);
		return packet;
	}

	bool DecodePlayerXpUpdate(std::span<const std::byte> packet, PlayerXpUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::PlayerXpUpdate, payload) || payload.size() != 16)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.level = ReadU32(payload, 4);
		outMessage.xpIntoLevel = ReadU32(payload, 8);
		outMessage.xpForNextLevel = ReadU32(payload, 12);
		return true;
	}

	std::vector<std::byte> EncodeShopOpen(const ShopOpenMessage& message)
	{
		const uint16_t offerCount = static_cast<uint16_t>(
			std::min<size_t>(message.offers.size(), static_cast<size_t>(kMaxShopOffersPerPacket)));
		const size_t payloadSize = 4 + 2 + message.displayName.size() + 2 + (static_cast<size_t>(offerCount) * 12u);
		std::vector<std::byte> packet = BeginPacket(MessageKind::ShopOpen, payloadSize);
		WriteU32(packet, message.vendorId);
		WriteSizedString(packet, message.displayName);
		WriteU16(packet, offerCount);
		for (uint16_t i = 0; i < offerCount; ++i)
		{
			WriteU32(packet, message.offers[i].itemId);
			WriteU32(packet, message.offers[i].buyPrice);
			WriteU32(packet, message.offers[i].stock);
		}
		return packet;
	}

	bool DecodeShopOpen(std::span<const std::byte> packet, ShopOpenMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ShopOpen, payload) || payload.size() < 8)
		{
			return false;
		}
		outMessage.vendorId = ReadU32(payload, 0);
		size_t offset = 4;
		if (!ReadSizedString(payload, offset, outMessage.displayName))
		{
			return false;
		}
		if ((offset + 2) > payload.size())
		{
			return false;
		}
		const uint16_t offerCount = ReadU16(payload, offset);
		offset += 2;
		if (offerCount > kMaxShopOffersPerPacket)
		{
			return false;
		}
		const size_t need = offset + (static_cast<size_t>(offerCount) * 12u);
		if (payload.size() != need)
		{
			return false;
		}
		outMessage.offers.clear();
		outMessage.offers.reserve(offerCount);
		for (uint16_t i = 0; i < offerCount; ++i)
		{
			ShopOfferWire row{};
			row.itemId = ReadU32(payload, offset);
			offset += 4;
			row.buyPrice = ReadU32(payload, offset);
			offset += 4;
			row.stock = ReadU32(payload, offset);
			offset += 4;
			outMessage.offers.push_back(row);
		}
		return true;
	}

	std::vector<std::byte> EncodeShopBuyRequest(const ShopBuyRequestMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::ShopBuyRequest, 16);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.vendorId);
		WriteU32(packet, message.itemId);
		WriteU32(packet, message.quantity);
		return packet;
	}

	bool DecodeShopBuyRequest(std::span<const std::byte> packet, ShopBuyRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ShopBuyRequest, payload) || payload.size() != 16)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.vendorId = ReadU32(payload, 4);
		outMessage.itemId = ReadU32(payload, 8);
		outMessage.quantity = ReadU32(payload, 12);
		return true;
	}

	std::vector<std::byte> EncodeShopSellRequest(const ShopSellRequestMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::ShopSellRequest, 16);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.vendorId);
		WriteU32(packet, message.itemId);
		WriteU32(packet, message.quantity);
		return packet;
	}

	bool DecodeShopSellRequest(std::span<const std::byte> packet, ShopSellRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ShopSellRequest, payload) || payload.size() != 16)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.vendorId = ReadU32(payload, 4);
		outMessage.itemId = ReadU32(payload, 8);
		outMessage.quantity = ReadU32(payload, 12);
		return true;
	}

	std::vector<std::byte> EncodeAuctionBrowseRequest(const AuctionBrowseRequestMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::AuctionBrowseRequest, 24);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.minPrice);
		WriteU32(packet, message.maxPrice);
		WriteU32(packet, message.itemIdFilter);
		WriteU32(packet, message.sortMode);
		WriteU32(packet, message.maxRows);
		return packet;
	}

	bool DecodeAuctionBrowseRequest(std::span<const std::byte> packet, AuctionBrowseRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::AuctionBrowseRequest, payload) || payload.size() != 24)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.minPrice = ReadU32(payload, 4);
		outMessage.maxPrice = ReadU32(payload, 8);
		outMessage.itemIdFilter = ReadU32(payload, 12);
		outMessage.sortMode = ReadU32(payload, 16);
		outMessage.maxRows = ReadU32(payload, 20);
		return true;
	}

	std::vector<std::byte> EncodeAuctionBrowseResult(const AuctionBrowseResultMessage& message)
	{
		const uint32_t rowCount = static_cast<uint32_t>(
			std::min<size_t>(message.rows.size(), static_cast<size_t>(kMaxAuctionBrowseRowsWire)));
		const size_t payloadSize = 8u + (static_cast<size_t>(rowCount) * 28u);
		std::vector<std::byte> packet = BeginPacket(MessageKind::AuctionBrowseResult, payloadSize);
		WriteU32(packet, message.clientId);
		WriteU32(packet, rowCount);
		for (uint32_t i = 0; i < rowCount; ++i)
		{
			const AuctionListingWireRow& r = message.rows[i];
			WriteU32(packet, r.listingId);
			WriteU32(packet, r.itemId);
			WriteU32(packet, r.quantity);
			WriteU32(packet, r.startBid);
			WriteU32(packet, r.buyoutPrice);
			WriteU32(packet, r.currentBid);
			WriteU32(packet, r.expiresAtTick);
		}
		return packet;
	}

	bool DecodeAuctionBrowseResult(std::span<const std::byte> packet, AuctionBrowseResultMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::AuctionBrowseResult, payload) || payload.size() < 8)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		const uint32_t rowCount = ReadU32(payload, 4);
		if (rowCount > kMaxAuctionBrowseRowsWire)
		{
			return false;
		}
		const size_t need = 8u + (static_cast<size_t>(rowCount) * 28u);
		if (payload.size() != need)
		{
			return false;
		}
		outMessage.rows.clear();
		outMessage.rows.reserve(rowCount);
		size_t offset = 8;
		for (uint32_t i = 0; i < rowCount; ++i)
		{
			AuctionListingWireRow r{};
			r.listingId = ReadU32(payload, offset);
			offset += 4;
			r.itemId = ReadU32(payload, offset);
			offset += 4;
			r.quantity = ReadU32(payload, offset);
			offset += 4;
			r.startBid = ReadU32(payload, offset);
			offset += 4;
			r.buyoutPrice = ReadU32(payload, offset);
			offset += 4;
			r.currentBid = ReadU32(payload, offset);
			offset += 4;
			r.expiresAtTick = ReadU32(payload, offset);
			offset += 4;
			outMessage.rows.push_back(r);
		}
		return true;
	}

	std::vector<std::byte> EncodeAuctionListItemRequest(const AuctionListItemRequestMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::AuctionListItemRequest, 24);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.itemId);
		WriteU32(packet, message.quantity);
		WriteU32(packet, message.startBid);
		WriteU32(packet, message.buyoutPrice);
		WriteU32(packet, message.durationHours);
		return packet;
	}

	bool DecodeAuctionListItemRequest(std::span<const std::byte> packet, AuctionListItemRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::AuctionListItemRequest, payload) || payload.size() != 24)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.itemId = ReadU32(payload, 4);
		outMessage.quantity = ReadU32(payload, 8);
		outMessage.startBid = ReadU32(payload, 12);
		outMessage.buyoutPrice = ReadU32(payload, 16);
		outMessage.durationHours = ReadU32(payload, 20);
		return true;
	}

	std::vector<std::byte> EncodeAuctionBidRequest(const AuctionBidRequestMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::AuctionBidRequest, 12);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.listingId);
		WriteU32(packet, message.bidAmount);
		return packet;
	}

	bool DecodeAuctionBidRequest(std::span<const std::byte> packet, AuctionBidRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::AuctionBidRequest, payload) || payload.size() != 12)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.listingId = ReadU32(payload, 4);
		outMessage.bidAmount = ReadU32(payload, 8);
		return true;
	}

	std::vector<std::byte> EncodeAuctionBuyoutRequest(const AuctionBuyoutRequestMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::AuctionBuyoutRequest, 8);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.listingId);
		return packet;
	}

	bool DecodeAuctionBuyoutRequest(std::span<const std::byte> packet, AuctionBuyoutRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::AuctionBuyoutRequest, payload) || payload.size() != 8)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.listingId = ReadU32(payload, 4);
		return true;
	}

	// -------------------------------------------------------------------------
	// M35.3 — Direct player-to-player trade codec
	// -------------------------------------------------------------------------

	namespace
	{
		/// Encode one TradeSideWire into an output buffer (variable-length).
		void WriteTradeSide(std::vector<std::byte>& out, const TradeSideWire& side)
		{
			const uint8_t count = static_cast<uint8_t>(
				std::min(side.items.size(), static_cast<size_t>(kMaxTradeItemSlots)));
			WriteU32(out, side.clientId);
			WriteU32(out, side.goldAmount);
			WriteU8(out, side.locked);
			WriteU8(out, side.confirmed);
			WriteU8(out, count);
			for (uint8_t i = 0; i < count; ++i)
			{
				WriteU32(out, side.items[i].itemId);
				WriteU32(out, side.items[i].quantity);
			}
		}

		/// Decode one TradeSideWire from an offset into a payload span (variable-length).
		bool ReadTradeSide(std::span<const std::byte> payload, size_t& offset, TradeSideWire& outSide)
		{
			if ((offset + 11) > payload.size())
			{
				return false;
			}
			outSide.clientId   = ReadU32(payload, offset);     offset += 4;
			outSide.goldAmount = ReadU32(payload, offset);     offset += 4;
			outSide.locked     = ReadU8(payload, offset);      offset += 1;
			outSide.confirmed  = ReadU8(payload, offset);      offset += 1;
			const uint8_t count = ReadU8(payload, offset);     offset += 1;
			if (count > kMaxTradeItemSlots)
			{
				return false;
			}
			if ((offset + static_cast<size_t>(count) * 8) > payload.size())
			{
				return false;
			}
			outSide.items.resize(count);
			for (uint8_t i = 0; i < count; ++i)
			{
				outSide.items[i].itemId   = ReadU32(payload, offset); offset += 4;
				outSide.items[i].quantity = ReadU32(payload, offset); offset += 4;
			}
			return true;
		}
	} // anonymous namespace

	std::vector<std::byte> EncodeTradeRequest(const TradeRequestMessage& message)
	{
		const size_t nameLen = message.targetName.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeRequest, 4 + 2 + nameLen);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.targetName);
		return packet;
	}

	bool DecodeTradeRequest(std::span<const std::byte> packet, TradeRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeRequest, payload) || payload.size() < 6)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		return ReadSizedString(payload, offset, outMessage.targetName);
	}

	std::vector<std::byte> EncodeTradeRequestNotify(const TradeRequestNotifyMessage& message)
	{
		const size_t nameLen = message.initiatorName.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeRequestNotify, 2 + nameLen);
		WriteSizedString(packet, message.initiatorName);
		return packet;
	}

	bool DecodeTradeRequestNotify(std::span<const std::byte> packet, TradeRequestNotifyMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeRequestNotify, payload) || payload.size() < 2)
		{
			return false;
		}
		size_t offset = 0;
		return ReadSizedString(payload, offset, outMessage.initiatorName);
	}

	std::vector<std::byte> EncodeTradeAccept(const TradeAcceptMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeAccept, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodeTradeAccept(std::span<const std::byte> packet, TradeAcceptMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeAccept, payload) || payload.size() != 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodeTradeDecline(const TradeDeclineMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeDecline, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodeTradeDecline(std::span<const std::byte> packet, TradeDeclineMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeDecline, payload) || payload.size() != 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodeTradeAddItem(const TradeAddItemMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeAddItem, 12);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.itemId);
		WriteU32(packet, message.quantity);
		return packet;
	}

	bool DecodeTradeAddItem(std::span<const std::byte> packet, TradeAddItemMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeAddItem, payload) || payload.size() != 12)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		outMessage.itemId   = ReadU32(payload, 4);
		outMessage.quantity = ReadU32(payload, 8);
		return true;
	}

	std::vector<std::byte> EncodeTradeSetGold(const TradeSetGoldMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeSetGold, 8);
		WriteU32(packet, message.clientId);
		WriteU32(packet, message.goldAmount);
		return packet;
	}

	bool DecodeTradeSetGold(std::span<const std::byte> packet, TradeSetGoldMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeSetGold, payload) || payload.size() != 8)
		{
			return false;
		}
		outMessage.clientId   = ReadU32(payload, 0);
		outMessage.goldAmount = ReadU32(payload, 4);
		return true;
	}

	std::vector<std::byte> EncodeTradeLock(const TradeLockMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeLock, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodeTradeLock(std::span<const std::byte> packet, TradeLockMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeLock, payload) || payload.size() != 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodeTradeConfirm(const TradeConfirmMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeConfirm, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodeTradeConfirm(std::span<const std::byte> packet, TradeConfirmMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeConfirm, payload) || payload.size() != 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodeTradeCancel(const TradeCancelMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeCancel, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodeTradeCancel(std::span<const std::byte> packet, TradeCancelMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeCancel, payload) || payload.size() != 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodeTradeWindowUpdate(const TradeWindowUpdateMessage& message)
	{
		/// Layout: [self side][other side][reviewTicksRemaining:4]
		const uint8_t selfCount  = static_cast<uint8_t>(
			std::min(message.self.items.size(),  static_cast<size_t>(kMaxTradeItemSlots)));
		const uint8_t otherCount = static_cast<uint8_t>(
			std::min(message.other.items.size(), static_cast<size_t>(kMaxTradeItemSlots)));
		/// Side wire size: clientId(4) + goldAmount(4) + locked(1) + confirmed(1) + count(1) + items(8*n)
		const size_t selfSize  = 11 + static_cast<size_t>(selfCount)  * 8;
		const size_t otherSize = 11 + static_cast<size_t>(otherCount) * 8;
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeWindowUpdate, selfSize + otherSize + 4);
		WriteTradeSide(packet, message.self);
		WriteTradeSide(packet, message.other);
		WriteU32(packet, message.reviewTicksRemaining);
		return packet;
	}

	bool DecodeTradeWindowUpdate(std::span<const std::byte> packet, TradeWindowUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeWindowUpdate, payload) || payload.size() < 26)
		{
			return false;
		}
		size_t offset = 0;
		if (!ReadTradeSide(payload, offset, outMessage.self))
		{
			return false;
		}
		if (!ReadTradeSide(payload, offset, outMessage.other))
		{
			return false;
		}
		if ((offset + 4) > payload.size())
		{
			return false;
		}
		outMessage.reviewTicksRemaining = ReadU32(payload, offset);
		return true;
	}

	std::vector<std::byte> EncodeTradeComplete(const TradeCompleteMessage& message)
	{
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeComplete, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodeTradeComplete(std::span<const std::byte> packet, TradeCompleteMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeComplete, payload) || payload.size() != 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodeTradeCancelled(const TradeCancelledMessage& message)
	{
		const size_t reasonLen = message.reason.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::TradeCancelled, 2 + reasonLen);
		WriteSizedString(packet, message.reason);
		return packet;
	}

	bool DecodeTradeCancelled(std::span<const std::byte> packet, TradeCancelledMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::TradeCancelled, payload) || payload.size() < 2)
		{
			return false;
		}
		size_t offset = 0;
		return ReadSizedString(payload, offset, outMessage.reason);
	}

	// -------------------------------------------------------------------------
	// M36.1 — Gathering / harvesting resource nodes codec
	// -------------------------------------------------------------------------

	std::vector<std::byte> EncodeHarvestRequest(const HarvestRequestMessage& message)
	{
		/// Layout: clientId(4) + nodeEntityId(8)
		std::vector<std::byte> packet = BeginPacket(MessageKind::HarvestRequest, 12);
		WriteU32(packet, message.clientId);
		WriteU64(packet, message.nodeEntityId);
		return packet;
	}

	bool DecodeHarvestRequest(std::span<const std::byte> packet, HarvestRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::HarvestRequest, payload) || payload.size() != 12)
		{
			return false;
		}
		outMessage.clientId     = ReadU32(payload, 0);
		outMessage.nodeEntityId = ReadU64(payload, 4);
		return true;
	}

	std::vector<std::byte> EncodeHarvestStart(const HarvestStartMessage& message)
	{
		/// Layout: nodeEntityId(8) + harvestDurationTicks(4)
		std::vector<std::byte> packet = BeginPacket(MessageKind::HarvestStart, 12);
		WriteU64(packet, message.nodeEntityId);
		WriteU32(packet, message.harvestDurationTicks);
		return packet;
	}

	bool DecodeHarvestStart(std::span<const std::byte> packet, HarvestStartMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::HarvestStart, payload) || payload.size() != 12)
		{
			return false;
		}
		outMessage.nodeEntityId         = ReadU64(payload, 0);
		outMessage.harvestDurationTicks = ReadU32(payload, 8);
		return true;
	}

	std::vector<std::byte> EncodeHarvestComplete(const HarvestCompleteMessage& message)
	{
		/// Layout: nodeEntityId(8)
		std::vector<std::byte> packet = BeginPacket(MessageKind::HarvestComplete, 8);
		WriteU64(packet, message.nodeEntityId);
		return packet;
	}

	bool DecodeHarvestComplete(std::span<const std::byte> packet, HarvestCompleteMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::HarvestComplete, payload) || payload.size() != 8)
		{
			return false;
		}
		outMessage.nodeEntityId = ReadU64(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodeHarvestCancelRequest(const HarvestCancelRequestMessage& message)
	{
		/// Layout: clientId(4)
		std::vector<std::byte> packet = BeginPacket(MessageKind::HarvestCancelRequest, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodeHarvestCancelRequest(std::span<const std::byte> packet, HarvestCancelRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::HarvestCancelRequest, payload) || payload.size() != 4)
		{
			return false;
		}
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodeHarvestCancelled(const HarvestCancelledMessage& message)
	{
		/// Layout: nodeEntityId(8) + reason(1)
		std::vector<std::byte> packet = BeginPacket(MessageKind::HarvestCancelled, 9);
		WriteU64(packet, message.nodeEntityId);
		WriteU8(packet, static_cast<uint8_t>(message.reason));
		return packet;
	}

	bool DecodeHarvestCancelled(std::span<const std::byte> packet, HarvestCancelledMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::HarvestCancelled, payload) || payload.size() != 9)
		{
			return false;
		}
		outMessage.nodeEntityId = ReadU64(payload, 0);
		outMessage.reason       = static_cast<HarvestCancelReason>(ReadU8(payload, 8));
		return true;
	}

	// -------------------------------------------------------------------------
	// M36.2 — Crafting / profession skill system codec
	// -------------------------------------------------------------------------

	namespace
	{
		/// Encode one ProfessionWireEntry into an output buffer.
		void WriteProfessionEntry(std::vector<std::byte>& out, const ProfessionWireEntry& e)
		{
			WriteSizedString(out, e.professionKey);
			WriteU32(out, e.skillLevel);
			WriteU8(out, e.isPrimary);
		}

		/// Read one ProfessionWireEntry from \p payload at \p offset.
		bool ReadProfessionEntry(std::span<const std::byte> payload, size_t& offset, ProfessionWireEntry& out)
		{
			if (!ReadSizedString(payload, offset, out.professionKey)) return false;
			if ((offset + 5) > payload.size()) return false;
			out.skillLevel = ReadU32(payload, offset); offset += 4;
			out.isPrimary  = ReadU8(payload, offset);  offset += 1;
			return true;
		}

		/// Encoded size (bytes) of one ProfessionWireEntry.
		size_t ProfessionEntrySize(const ProfessionWireEntry& e)
		{
			return 2 + e.professionKey.size() + 4 + 1; // len(2) + key + skill(4) + isPrimary(1)
		}

		/// Encode one CraftRecipeWireRow into an output buffer.
		void WriteRecipeWireRow(std::vector<std::byte>& out, const CraftRecipeWireRow& r)
		{
			WriteSizedString(out, r.recipeId);
			WriteU32(out, r.skillRequired);
			WriteU32(out, r.outputItemId);
			WriteU32(out, r.outputQuantity);
		}

		/// Read one CraftRecipeWireRow from \p payload at \p offset.
		bool ReadRecipeWireRow(std::span<const std::byte> payload, size_t& offset, CraftRecipeWireRow& out)
		{
			if (!ReadSizedString(payload, offset, out.recipeId)) return false;
			if ((offset + 12) > payload.size()) return false;
			out.skillRequired  = ReadU32(payload, offset); offset += 4;
			out.outputItemId   = ReadU32(payload, offset); offset += 4;
			out.outputQuantity = ReadU32(payload, offset); offset += 4;
			return true;
		}
	} // anonymous namespace

	std::vector<std::byte> EncodeLearnProfessionRequest(const LearnProfessionRequestMessage& message)
	{
		/// Layout: clientId(4) + professionKey(2+n) + asPrimary(1)
		const size_t keyLen = message.professionKey.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::LearnProfessionRequest, 4 + 2 + keyLen + 1);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.professionKey);
		WriteU8(packet, message.asPrimary);
		return packet;
	}

	bool DecodeLearnProfessionRequest(std::span<const std::byte> packet, LearnProfessionRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::LearnProfessionRequest, payload) || payload.size() < 7)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		if (!ReadSizedString(payload, offset, outMessage.professionKey)) return false;
		if (offset >= payload.size()) return false;
		outMessage.asPrimary = ReadU8(payload, offset);
		return true;
	}

	std::vector<std::byte> EncodeProfessionUpdate(const ProfessionUpdateMessage& message)
	{
		/// Layout: clientId(4) + count(1) + entries(variable)
		size_t payloadSize = 4 + 1;
		for (const ProfessionWireEntry& e : message.professions)
			payloadSize += ProfessionEntrySize(e);
		std::vector<std::byte> packet = BeginPacket(MessageKind::ProfessionUpdate, payloadSize);
		WriteU32(packet, message.clientId);
		WriteU8(packet, static_cast<uint8_t>(std::min(message.professions.size(), static_cast<size_t>(255u))));
		for (const ProfessionWireEntry& e : message.professions)
			WriteProfessionEntry(packet, e);
		return packet;
	}

	bool DecodeProfessionUpdate(std::span<const std::byte> packet, ProfessionUpdateMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::ProfessionUpdate, payload) || payload.size() < 5)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		const uint8_t count = ReadU8(payload, 4);
		size_t offset = 5;
		outMessage.professions.clear();
		outMessage.professions.reserve(count);
		for (uint8_t i = 0; i < count; ++i)
		{
			ProfessionWireEntry e;
			if (!ReadProfessionEntry(payload, offset, e)) return false;
			outMessage.professions.push_back(std::move(e));
		}
		return true;
	}

	std::vector<std::byte> EncodeCraftRecipeListRequest(const CraftRecipeListRequestMessage& message)
	{
		/// Layout: clientId(4) + professionKey(2+n)
		const size_t keyLen = message.professionKey.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::CraftRecipeListRequest, 4 + 2 + keyLen);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.professionKey);
		return packet;
	}

	bool DecodeCraftRecipeListRequest(std::span<const std::byte> packet, CraftRecipeListRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::CraftRecipeListRequest, payload) || payload.size() < 6)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		return ReadSizedString(payload, offset, outMessage.professionKey);
	}

	std::vector<std::byte> EncodeCraftRecipeListResult(const CraftRecipeListResultMessage& message)
	{
		/// Layout: clientId(4) + professionKey(2+n) + rowCount(2) + rows(variable)
		size_t payloadSize = 4 + 2 + message.professionKey.size() + 2;
		for (const CraftRecipeWireRow& r : message.recipes)
			payloadSize += 2 + r.recipeId.size() + 12;
		std::vector<std::byte> packet = BeginPacket(MessageKind::CraftRecipeListResult, payloadSize);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.professionKey);
		const uint16_t count = static_cast<uint16_t>(std::min(message.recipes.size(), static_cast<size_t>(kMaxCraftRecipeListRows)));
		WriteU16(packet, count);
		for (uint16_t i = 0; i < count; ++i)
			WriteRecipeWireRow(packet, message.recipes[i]);
		return packet;
	}

	bool DecodeCraftRecipeListResult(std::span<const std::byte> packet, CraftRecipeListResultMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::CraftRecipeListResult, payload) || payload.size() < 8)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		if (!ReadSizedString(payload, offset, outMessage.professionKey)) return false;
		if ((offset + 2) > payload.size()) return false;
		const uint16_t count = ReadU16(payload, offset); offset += 2;
		if (count > kMaxCraftRecipeListRows) return false;
		outMessage.recipes.clear();
		outMessage.recipes.reserve(count);
		for (uint16_t i = 0; i < count; ++i)
		{
			CraftRecipeWireRow row;
			if (!ReadRecipeWireRow(payload, offset, row)) return false;
			outMessage.recipes.push_back(std::move(row));
		}
		return true;
	}

	std::vector<std::byte> EncodeCraftRequest(const CraftRequestMessage& message)
	{
		/// Layout: clientId(4) + recipeId(2+n)
		const size_t idLen = message.recipeId.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::CraftRequest, 4 + 2 + idLen);
		WriteU32(packet, message.clientId);
		WriteSizedString(packet, message.recipeId);
		return packet;
	}

	bool DecodeCraftRequest(std::span<const std::byte> packet, CraftRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::CraftRequest, payload) || payload.size() < 6)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		size_t offset = 4;
		return ReadSizedString(payload, offset, outMessage.recipeId);
	}

	std::vector<std::byte> EncodeCraftStart(const CraftStartMessage& message)
	{
		/// Layout: recipeId(2+n) + durationTicks(4)
		const size_t idLen = message.recipeId.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::CraftStart, 2 + idLen + 4);
		WriteSizedString(packet, message.recipeId);
		WriteU32(packet, message.durationTicks);
		return packet;
	}

	bool DecodeCraftStart(std::span<const std::byte> packet, CraftStartMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::CraftStart, payload) || payload.size() < 6)
			return false;
		size_t offset = 0;
		if (!ReadSizedString(payload, offset, outMessage.recipeId)) return false;
		if ((offset + 4) > payload.size()) return false;
		outMessage.durationTicks = ReadU32(payload, offset);
		return true;
	}

	std::vector<std::byte> EncodeCraftComplete(const CraftCompleteMessage& message)
	{
		/// Layout: recipeId(2+n) + skillGained(1) + newSkillLevel(4) + qualityTier(1) [M36.3]
		const size_t idLen = message.recipeId.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::CraftComplete, 2 + idLen + 1 + 4 + 1);
		WriteSizedString(packet, message.recipeId);
		WriteU8(packet, message.skillGained);
		WriteU32(packet, message.newSkillLevel);
		WriteU8(packet, message.qualityTier);
		return packet;
	}

	bool DecodeCraftComplete(std::span<const std::byte> packet, CraftCompleteMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::CraftComplete, payload) || payload.size() < 8)
			return false;
		size_t offset = 0;
		if (!ReadSizedString(payload, offset, outMessage.recipeId)) return false;
		if ((offset + 6) > payload.size()) return false;
		outMessage.skillGained   = ReadU8(payload, offset);  offset += 1;
		outMessage.newSkillLevel = ReadU32(payload, offset);  offset += 4;
		outMessage.qualityTier   = ReadU8(payload, offset);
		return true;
	}

	std::vector<std::byte> EncodeCraftCancelRequest(const CraftCancelRequestMessage& message)
	{
		/// Layout: clientId(4)
		std::vector<std::byte> packet = BeginPacket(MessageKind::CraftCancelRequest, 4);
		WriteU32(packet, message.clientId);
		return packet;
	}

	bool DecodeCraftCancelRequest(std::span<const std::byte> packet, CraftCancelRequestMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::CraftCancelRequest, payload) || payload.size() != 4)
			return false;
		outMessage.clientId = ReadU32(payload, 0);
		return true;
	}

	std::vector<std::byte> EncodeCraftCancelled(const CraftCancelledMessage& message)
	{
		/// Layout: recipeId(2+n)
		const size_t idLen = message.recipeId.size();
		std::vector<std::byte> packet = BeginPacket(MessageKind::CraftCancelled, 2 + idLen);
		WriteSizedString(packet, message.recipeId);
		return packet;
	}

	bool DecodeCraftCancelled(std::span<const std::byte> packet, CraftCancelledMessage& outMessage)
	{
		std::span<const std::byte> payload;
		if (!DecodeHeader(packet, MessageKind::CraftCancelled, payload) || payload.size() < 2)
			return false;
		size_t offset = 0;
		return ReadSizedString(payload, offset, outMessage.recipeId);
	}
}
