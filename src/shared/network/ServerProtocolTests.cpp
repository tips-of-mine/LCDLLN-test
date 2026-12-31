// TE.1 — round-trip du protocole UDP gameplay : EncodeInput/DecodeInput (incl. Y + yaw,
// ajoutés en TC.1) + EncodeHello/DecodeHello + rejet d'un paquet tronqué.
// Pattern repo : int main() + assert + std::puts, sans framework. Cible CTest :
// server_protocol_tests (branche UNIX de src/CMakeLists.txt).
//
// Le preset CI Linux est Release (-DNDEBUG) → on neutralise NDEBUG pour que les
// assert mordent réellement.
#ifdef NDEBUG
#	undef NDEBUG
#endif

#include "src/shared/network/ServerProtocol.h"

#include <cassert>
#include <limits>
#include <cstdio>
#include <string>
#include <vector>

using engine::server::DecodeHello;
using engine::server::DecodeInput;
using engine::server::DecodeGoodbye;
using engine::server::EncodeGoodbye;
using engine::server::GoodbyeMessage;
using engine::server::EncodeHello;
using engine::server::EncodeInput;
using engine::server::HelloMessage;
using engine::server::InputMessage;

namespace
{
	/// TC.1 : un Input encodé puis décodé restitue exactement clientId, sequence et la
	/// position 3D + yaw (encodage bit-exact via bit_cast → égalité flottante exacte).
	void TestInputRoundTrip()
	{
		InputMessage in{};
		in.clientId = 7u;
		in.inputSequence = 12345u;
		in.positionMetersX = 12.5f;
		in.positionMetersY = 100.25f;
		in.positionMetersZ = -8.75f;
		in.yawRadians = 1.5708f;
		in.animationState = 9u; // TD.8 : Emote (valeur d'AvatarAnimState)
		in.ackSnapshotSeq = 0xA1B2C3D4u; // ETAPE3.2 : acquittement du dernier snapshot reconstruit
		in.clientTimeMs = 987654u;       // ETAPE3.3 : commande de mouvement
		in.lastJumpMs = 987000u;
		in.lastDodgeMs = 986000u;
		in.moveEpoch = 42u;

		const std::vector<std::byte> packet = EncodeInput(in);
		assert(!packet.empty());

		InputMessage out{};
		assert(DecodeInput(packet, out));
		assert(out.clientId == in.clientId);
		assert(out.inputSequence == in.inputSequence);
		assert(out.positionMetersX == in.positionMetersX);
		assert(out.positionMetersY == in.positionMetersY);
		assert(out.positionMetersZ == in.positionMetersZ);
		assert(out.yawRadians == in.yawRadians);
		assert(out.animationState == in.animationState); // TD.8
		assert(out.ackSnapshotSeq == in.ackSnapshotSeq); // ETAPE3.2
		assert(out.clientTimeMs == in.clientTimeMs && out.lastJumpMs == in.lastJumpMs
			&& out.lastDodgeMs == in.lastDodgeMs && out.moveEpoch == in.moveEpoch); // ETAPE3.3
		std::puts("[OK] TestInputRoundTrip");
	}

	/// Un Input tronqué (payload < 24 octets) est rejeté par DecodeInput.
	void TestInputRejectsTruncated()
	{
		InputMessage in{};
		in.clientId = 1u;
		std::vector<std::byte> packet = EncodeInput(in);
		assert(packet.size() > 4u);
		packet.resize(packet.size() - 1u); // ampute un octet du payload

		InputMessage out{};
		assert(!DecodeInput(packet, out));
		std::puts("[OK] TestInputRejectsTruncated");
	}

	/// Round-trip Hello (clientNonce uint64 = character_id complet, cf. protocole v2+).
	void TestHelloRoundTrip()
	{
		HelloMessage in{};
		in.requestedTickHz = 20u;
		in.requestedSnapshotHz = 10u;
		in.clientNonce = 0x1122334455667788ull;

		const std::vector<std::byte> packet = EncodeHello(in);
		assert(!packet.empty());

		HelloMessage out{};
		assert(DecodeHello(packet, out));
		assert(out.requestedTickHz == in.requestedTickHz);
		assert(out.requestedSnapshotHz == in.requestedSnapshotHz);
		assert(out.clientNonce == in.clientNonce);
		std::puts("[OK] TestHelloRoundTrip");
	}

	// ETAPE3.2 — le format des snapshots (delta sur base acquittée, quantifié) est
	// couvert par snapshot_delta_tests (SnapshotDelta.h).
}

	/// Départ propre : un Goodbye encodé puis décodé restitue le clientId, et un paquet
	/// tronqué (payload != 4 octets) est rejeté par DecodeGoodbye.
	void TestGoodbyeRoundTrip()
	{
		GoodbyeMessage in{};
		in.clientId = 4242u;
		const std::vector<std::byte> packet = EncodeGoodbye(in);
		assert(!packet.empty());

		GoodbyeMessage out{};
		assert(DecodeGoodbye(packet, out));
		assert(out.clientId == in.clientId);

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 1u);
		GoodbyeMessage bad{};
		assert(!DecodeGoodbye(truncated, bad));
		std::puts("[OK] TestGoodbyeRoundTrip");
	}

	/// Combat SP2 (wire v10) — un CombatEvent encodé puis décodé restitue les flags
	/// critique/raté en plus des champs historiques.
	void TestCombatEventRoundTripWithFlags()
	{
		engine::server::CombatEventMessage in{};
		in.attackerEntityId = 0x200000001ull;
		in.targetEntityId = 0x300000005ull;
		in.damage = 75u;
		in.targetCurrentHealth = 25u;
		in.targetMaxHealth = 100u;
		in.targetStateFlags = 0u;
		in.flags = engine::server::kCombatEventFlagCrit;

		const std::vector<std::byte> packet = engine::server::EncodeCombatEvent(in);
		assert(!packet.empty());

		engine::server::CombatEventMessage out{};
		assert(engine::server::DecodeCombatEvent(packet, out));
		assert(out.attackerEntityId == in.attackerEntityId);
		assert(out.targetEntityId == in.targetEntityId);
		assert(out.damage == 75u);
		assert(out.targetCurrentHealth == 25u);
		assert(out.targetMaxHealth == 100u);
		assert(out.flags == engine::server::kCombatEventFlagCrit);

		// Raté : damage 0 + bit miss.
		in.damage = 0u;
		in.flags = engine::server::kCombatEventFlagMiss;
		const std::vector<std::byte> missPacket = engine::server::EncodeCombatEvent(in);
		assert(engine::server::DecodeCombatEvent(missPacket, out));
		assert(out.damage == 0u);
		assert((out.flags & engine::server::kCombatEventFlagMiss) != 0u);

		// Paquet tronqué (ancien format 32 octets) rejeté.
		std::vector<std::byte> truncated = missPacket;
		truncated.resize(truncated.size() - 4u);
		assert(!engine::server::DecodeCombatEvent(truncated, out));
		std::puts("[OK] TestCombatEventRoundTripWithFlags");
	}

	/// Combat SP2 — l'AttackRequest gagne son encodeur côté client : round-trip
	/// contre le décodeur serveur existant.
	void TestAttackRequestRoundTrip()
	{
		engine::server::AttackRequestMessage in{};
		in.clientId = 7u;
		in.targetEntityId = 0x300000005ull;

		const std::vector<std::byte> packet = engine::server::EncodeAttackRequest(in);
		assert(!packet.empty());

		engine::server::AttackRequestMessage out{};
		assert(engine::server::DecodeAttackRequest(packet, out));
		assert(out.clientId == 7u);
		assert(out.targetEntityId == 0x300000005ull);
		std::puts("[OK] TestAttackRequestRoundTrip");
	}

	/// Combat SP2 — round-trip RespawnRequest + rejet d'un payload tronqué.
	void TestRespawnRequestRoundTrip()
	{
		engine::server::RespawnRequestMessage in{};
		in.clientId = 42u;
		in.destination = engine::server::kRespawnDestinationInn; // wire v13

		const std::vector<std::byte> packet = engine::server::EncodeRespawnRequest(in);
		assert(!packet.empty());

		engine::server::RespawnRequestMessage out{};
		assert(engine::server::DecodeRespawnRequest(packet, out));
		assert(out.clientId == 42u);
		assert(out.destination == engine::server::kRespawnDestinationInn);

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 2u);
		assert(!engine::server::DecodeRespawnRequest(truncated, out));

		// Destination hors domaine rejetée (octet 4 du payload, après header 8 o).
		std::vector<std::byte> badDestination = packet;
		badDestination[8 + 4] = static_cast<std::byte>(7);
		assert(!engine::server::DecodeRespawnRequest(badDestination, out));
		std::puts("[OK] TestRespawnRequestRoundTrip");
	}

	/// Combat SP3 (wire v11) — round-trips des messages sorts/auras + rejets tronqués.
	void TestCastRequestRoundTrip()
	{
		engine::server::CastRequestMessage in{};
		in.clientId = 7u;
		in.targetEntityId = 0x300000005ull;
		in.spellId = "melee_frappe_brutale";

		const std::vector<std::byte> packet = engine::server::EncodeCastRequest(in);
		assert(!packet.empty());

		engine::server::CastRequestMessage out{};
		assert(engine::server::DecodeCastRequest(packet, out));
		assert(out.clientId == 7u);
		assert(out.targetEntityId == 0x300000005ull);
		assert(out.spellId == "melee_frappe_brutale");

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 3u);
		assert(!engine::server::DecodeCastRequest(truncated, out));
		std::puts("[OK] TestCastRequestRoundTrip");
	}

	void TestSetActionBarLayoutRoundTrip()
	{
		engine::server::SetActionBarLayoutMessage in{};
		in.clientId = 42u;
		in.slots[0] = "lanceur_trait_de_feu";
		in.slots[1] = "lanceur_nova";
		in.slots[9] = "lanceur_brulure";
		// slots 2..8 restent vides ("")

		const std::vector<std::byte> packet = engine::server::EncodeSetActionBarLayout(in);
		assert(!packet.empty());

		engine::server::SetActionBarLayoutMessage out{};
		assert(engine::server::DecodeSetActionBarLayout(packet, out));
		assert(out.clientId == 42u);
		assert(out.slots[0] == "lanceur_trait_de_feu");
		assert(out.slots[1] == "lanceur_nova");
		assert(out.slots[2].empty());
		assert(out.slots[9] == "lanceur_brulure");

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 2u);
		assert(!engine::server::DecodeSetActionBarLayout(truncated, out));
		std::puts("[OK] TestSetActionBarLayoutRoundTrip");
	}

	void TestActionBarLayoutUpdateRoundTrip()
	{
		engine::server::ActionBarLayoutUpdateMessage in{};
		in.clientId = 7u;
		in.slots[0] = "melee_frappe_brutale";
		in.slots[3] = "melee_cri_de_guerre";

		const std::vector<std::byte> packet = engine::server::EncodeActionBarLayoutUpdate(in);
		assert(!packet.empty());

		engine::server::ActionBarLayoutUpdateMessage out{};
		assert(engine::server::DecodeActionBarLayoutUpdate(packet, out));
		assert(out.clientId == 7u);
		assert(out.slots[0] == "melee_frappe_brutale");
		assert(out.slots[3] == "melee_cri_de_guerre");
		assert(out.slots[1].empty());

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 2u);
		assert(!engine::server::DecodeActionBarLayoutUpdate(truncated, out));
		std::puts("[OK] TestActionBarLayoutUpdateRoundTrip");
	}

	/// Ceinture v2 (2026-07-20) — kinds 99/100 count-prefixed : round-trip à
	/// taille variable (4 et 12 slots), rejet count > 12, rejet tronqué.
	void TestBeltLayoutRoundTripVariableSize()
	{
		// 4 slots (défaut sans ceinture équipée).
		engine::server::SetBeltLayoutMessage in{};
		in.clientId = 42u;
		in.slots = { "item:6002", "", "item:5101", "" };
		const std::vector<std::byte> packet = engine::server::EncodeSetBeltLayout(in);
		assert(!packet.empty());
		engine::server::SetBeltLayoutMessage out{};
		assert(engine::server::DecodeSetBeltLayout(packet, out));
		assert(out.clientId == 42u);
		assert(out.slots.size() == 4u);
		assert(out.slots[0] == "item:6002");
		assert(out.slots[1].empty());
		assert(out.slots[2] == "item:5101");

		// 12 slots (grande ceinture équipée) — kind 100.
		engine::server::BeltLayoutUpdateMessage big{};
		big.clientId = 7u;
		big.slots.assign(12u, std::string{});
		big.slots[11] = "item:6003";
		const std::vector<std::byte> bigPacket = engine::server::EncodeBeltLayoutUpdate(big);
		engine::server::BeltLayoutUpdateMessage bigOut{};
		assert(engine::server::DecodeBeltLayoutUpdate(bigPacket, bigOut));
		assert(bigOut.slots.size() == 12u);
		assert(bigOut.slots[11] == "item:6003");

		// count > 12 : encodé volontairement à 13 → rejeté au décodage.
		engine::server::SetBeltLayoutMessage tooBig{};
		tooBig.clientId = 1u;
		tooBig.slots.assign(13u, std::string{});
		const std::vector<std::byte> tooBigPacket = engine::server::EncodeSetBeltLayout(tooBig);
		engine::server::SetBeltLayoutMessage rejected{};
		assert(!engine::server::DecodeSetBeltLayout(tooBigPacket, rejected));

		// Tronqué : rejeté proprement.
		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 2u);
		assert(!engine::server::DecodeSetBeltLayout(truncated, out));
		std::puts("[OK] TestBeltLayoutRoundTripVariableSize");
	}

	void TestClassProgressionUpdateRoundTrip()
	{
		engine::server::ClassProgressionUpdateMessage in{};
		in.clientId = 55u;
		in.classId  = "guerrier";
		in.knownSkillIds = { "frappe_puissante", "cri_de_guerre", "bouclier_de_fer" };

		const std::vector<std::byte> packet = engine::server::EncodeClassProgressionUpdate(in);
		assert(!packet.empty());

		engine::server::ClassProgressionUpdateMessage out{};
		assert(engine::server::DecodeClassProgressionUpdate(packet, out));
		assert(out.clientId == 55u);
		assert(out.classId == "guerrier");
		assert(out.knownSkillIds.size() == 3u);
		assert(out.knownSkillIds[0] == "frappe_puissante");
		assert(out.knownSkillIds[1] == "cri_de_guerre");
		assert(out.knownSkillIds[2] == "bouclier_de_fer");

		// Paquet tronqué rejeté.
		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 3u);
		assert(!engine::server::DecodeClassProgressionUpdate(truncated, out));
		std::puts("[OK] TestClassProgressionUpdateRoundTrip");
	}

	void TestChooseClassSkillRequestRoundTrip()
	{
		engine::server::ChooseClassSkillRequestMessage in{};
		in.clientId = 12u;
		in.level    = 5u;
		in.skillId  = "frappe_puissante";

		const std::vector<std::byte> packet = engine::server::EncodeChooseClassSkillRequest(in);
		assert(!packet.empty());

		engine::server::ChooseClassSkillRequestMessage out{};
		assert(engine::server::DecodeChooseClassSkillRequest(packet, out));
		assert(out.clientId == 12u);
		assert(out.level    == 5u);
		assert(out.skillId  == "frappe_puissante");

		// Paquet tronqué rejeté.
		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 2u);
		assert(!engine::server::DecodeChooseClassSkillRequest(truncated, out));
		std::puts("[OK] TestChooseClassSkillRequestRoundTrip");
	}

	void TestResourceUpdateRoundTrip()
	{
		engine::server::ResourceUpdateMessage in{};
		in.clientId = 7u;
		in.currentResource = 120u;
		in.maxResource = 200u;

		const std::vector<std::byte> packet = engine::server::EncodeResourceUpdate(in);
		engine::server::ResourceUpdateMessage out{};
		assert(engine::server::DecodeResourceUpdate(packet, out));
		assert(out.clientId == 7u && out.currentResource == 120u && out.maxResource == 200u);

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 2u);
		assert(!engine::server::DecodeResourceUpdate(truncated, out));
		std::puts("[OK] TestResourceUpdateRoundTrip");
	}

	void TestCastBarUpdateRoundTrip()
	{
		engine::server::CastBarUpdateMessage in{};
		in.clientId = 7u;
		in.status = engine::server::kCastBarStatusStart;
		in.durationMs = 1500u;
		in.spellId = "distance_tir_vise";

		const std::vector<std::byte> packet = engine::server::EncodeCastBarUpdate(in);
		engine::server::CastBarUpdateMessage out{};
		assert(engine::server::DecodeCastBarUpdate(packet, out));
		assert(out.status == engine::server::kCastBarStatusStart);
		assert(out.durationMs == 1500u);
		assert(out.spellId == "distance_tir_vise");

		// status hors domaine rejeté. Offset absolu = header 8 octets (magic u32
		// + version u16 + kind u16, cf. kHeaderSize) + 4 (clientId) = 12.
		std::vector<std::byte> badStatus = packet;
		badStatus[8 + 4] = static_cast<std::byte>(9);
		assert(!engine::server::DecodeCastBarUpdate(badStatus, out));
		std::puts("[OK] TestCastBarUpdateRoundTrip");
	}

	void TestAuraUpdateRoundTrip()
	{
		engine::server::AuraUpdateMessage in{};
		in.targetEntityId = 0x300000005ull;
		engine::server::AuraWireEntry dot{};
		dot.spellId = "melee_entaille";
		dot.effectType = 1u; // DamageOverTime
		dot.remainingMs = 6000u;
		dot.stacks = 1u;
		in.auras.push_back(dot);
		engine::server::AuraWireEntry slow{};
		slow.spellId = "tank_coup_de_bouclier";
		slow.effectType = 7u; // SlowMobPercent
		slow.remainingMs = 4000u;
		slow.stacks = 1u;
		in.auras.push_back(slow);

		const std::vector<std::byte> packet = engine::server::EncodeAuraUpdate(in);
		engine::server::AuraUpdateMessage out{};
		assert(engine::server::DecodeAuraUpdate(packet, out));
		assert(out.targetEntityId == in.targetEntityId);
		assert(out.auras.size() == 2u);
		assert(out.auras[0].spellId == "melee_entaille" && out.auras[0].remainingMs == 6000u);
		assert(out.auras[1].effectType == 7u);

		// Liste vide : valide (toutes les auras expirées → le client purge).
		engine::server::AuraUpdateMessage empty{};
		empty.targetEntityId = 42u;
		const std::vector<std::byte> emptyPacket = engine::server::EncodeAuraUpdate(empty);
		assert(engine::server::DecodeAuraUpdate(emptyPacket, out));
		assert(out.targetEntityId == 42u && out.auras.empty());

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 1u);
		assert(!engine::server::DecodeAuraUpdate(truncated, out));
		std::puts("[OK] TestAuraUpdateRoundTrip");
	}

	/// Combat SP4 (wire v12) — round-trip de la table de menace + liste vide + tronqué.
	void TestThreatUpdateRoundTrip()
	{
		engine::server::ThreatUpdateMessage in{};
		in.mobEntityId = 0x300000005ull;
		in.entries.push_back(engine::server::ThreatWireEntry{ 0x200000001ull, 450u });
		in.entries.push_back(engine::server::ThreatWireEntry{ 0x200000002ull, 120u });

		const std::vector<std::byte> packet = engine::server::EncodeThreatUpdate(in);
		engine::server::ThreatUpdateMessage out{};
		assert(engine::server::DecodeThreatUpdate(packet, out));
		assert(out.mobEntityId == in.mobEntityId);
		assert(out.entries.size() == 2u);
		assert(out.entries[0].playerEntityId == 0x200000001ull && out.entries[0].threatValue == 450u);
		assert(out.entries[1].threatValue == 120u);

		// Liste vide = effacement côté client : valide.
		engine::server::ThreatUpdateMessage empty{};
		empty.mobEntityId = 42u;
		assert(engine::server::DecodeThreatUpdate(engine::server::EncodeThreatUpdate(empty), out));
		assert(out.mobEntityId == 42u && out.entries.empty());

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 4u);
		assert(!engine::server::DecodeThreatUpdate(truncated, out));
		std::puts("[OK] TestThreatUpdateRoundTrip");
	}

	/// Combat SP3 (wire v11) — PlayerStats porte désormais profileId en queue.
	void TestPlayerStatsRoundTripWithProfile()
	{
		engine::server::PlayerStatsMessage in{};
		in.clientId = 7u;
		in.maxHealth = 250u;
		in.resource = 120u;
		in.damage = 22u;
		in.accuracy = 82.5f;
		in.resourceKey = "ferveur";
		in.profileId = "sacre";

		const std::vector<std::byte> packet = engine::server::EncodePlayerStats(in);
		engine::server::PlayerStatsMessage out{};
		assert(engine::server::DecodePlayerStats(packet, out));
		assert(out.clientId == 7u && out.maxHealth == 250u && out.resource == 120u);
		assert(out.resourceKey == "ferveur");
		assert(out.profileId == "sacre");
		std::puts("[OK] TestPlayerStatsRoundTripWithProfile");
	}

	/// Correction SP1 — round-trip ForcePosition + rejets (tronqué, reason hors domaine).
	void TestForcePositionRoundTrip()
	{
		engine::server::ForcePositionMessage in{};
		in.clientId = 7u;
		in.positionX = 96.0f;
		in.positionY = 1.5f;
		in.positionZ = 96.0f;
		in.yawRadians = 1.57f;
		in.reason = engine::server::kForcePositionReasonRespawn;
		in.moveEpoch = 0xBEEFu; // ETAPE3.3

		const std::vector<std::byte> packet = engine::server::EncodeForcePosition(in);
		engine::server::ForcePositionMessage out{};
		assert(engine::server::DecodeForcePosition(packet, out));
		assert(out.clientId == 7u);
		assert(out.moveEpoch == 0xBEEFu);
		assert(out.positionX == 96.0f && out.positionY == 1.5f && out.positionZ == 96.0f);
		assert(out.yawRadians == 1.57f);
		assert(out.reason == engine::server::kForcePositionReasonRespawn);

		// Paquet tronqué rejeté.
		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 2u);
		assert(!engine::server::DecodeForcePosition(truncated, out));

		// Reason hors domaine rejeté (octet 20 du payload, après le header 8 o).
		std::vector<std::byte> badReason = packet;
		badReason[8 + 20] = static_cast<std::byte>(9);
		assert(!engine::server::DecodeForcePosition(badReason, out));
		std::puts("[OK] TestForcePositionRoundTrip");
	}

	/// ETAPE3.3 — round-trip MoveCorrection + rejet tronqué.
	void TestMoveCorrectionRoundTrip()
	{
		engine::server::MoveCorrectionMessage in{};
		in.clientId = 9u;
		in.moveEpoch = 3u;
		in.inputSequence = 123456u;
		in.positionX = -12.25f;
		in.positionY = 40.5f;
		in.positionZ = 7.75f;
		in.yawRadians = -1.0f;
		const std::vector<std::byte> packet = engine::server::EncodeMoveCorrection(in);
		engine::server::MoveCorrectionMessage out{};
		assert(engine::server::DecodeMoveCorrection(packet, out));
		assert(out.clientId == 9u && out.moveEpoch == 3u && out.inputSequence == 123456u);
		assert(out.positionX == -12.25f && out.positionY == 40.5f && out.positionZ == 7.75f);
		assert(out.yawRadians == -1.0f);
		std::vector<std::byte> truncated = packet;
		truncated.pop_back();
		assert(!engine::server::DecodeMoveCorrection(truncated, out));
		std::puts("[OK] TestMoveCorrectionRoundTrip");
	}

	/// Validation v12 — round-trip LootNotify (butin auto) + rejet tronqué.
	void TestLootNotifyRoundTrip()
	{
		engine::server::LootNotifyMessage in{};
		in.clientId = 7u;
		in.items.push_back(engine::server::ItemStack{ 2001u, 1u });
		in.items.push_back(engine::server::ItemStack{ 2002u, 3u });

		const std::vector<std::byte> packet = engine::server::EncodeLootNotify(in);
		engine::server::LootNotifyMessage out{};
		assert(engine::server::DecodeLootNotify(packet, out));
		assert(out.clientId == 7u);
		assert(out.items.size() == 2u);
		assert(out.items[0].itemId == 2001u && out.items[0].quantity == 1u);
		assert(out.items[1].itemId == 2002u && out.items[1].quantity == 3u);

		// Paquet tronqué rejeté (count annonce 2 objets, payload amputé).
		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 3u);
		assert(!engine::server::DecodeLootNotify(truncated, out));
		std::puts("[OK] TestLootNotifyRoundTrip");
	}

	/// SP1 quêtes — round-trip QuestAcceptRequest (client→serveur) + rejet tronqué.
	void TestQuestAcceptRequestRoundTrip()
	{
		engine::server::QuestAcceptRequestMessage in{};
		in.clientId = 7u;
		in.questId = "q1";
		in.giverTargetId = "npc:marn";

		const std::vector<std::byte> packet = engine::server::EncodeQuestAcceptRequest(in);
		assert(!packet.empty());

		engine::server::QuestAcceptRequestMessage out{};
		assert(engine::server::DecodeQuestAcceptRequest(packet, out));
		assert(out.clientId == 7u);
		assert(out.questId == "q1");
		assert(out.giverTargetId == "npc:marn");

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 1u);
		assert(!engine::server::DecodeQuestAcceptRequest(truncated, out));
		std::puts("[OK] TestQuestAcceptRequestRoundTrip");
	}

	/// v1.0.125 — round-trip BoatBoardRequest (client→serveur) et BoatAboard (serveur→client)
	/// + rejets (taille, board hors 0..1, bateau 0, valeur non finie) ; les deux genres sont
	/// distincts (un BoatAboard n'est pas décodé comme une demande).
	void TestBoatMessagesRoundTrip()
	{
		engine::server::BoatBoardRequestMessage in{};
		in.clientId = 9u;
		in.boatEntityId = 0x200000123ull;
		in.board = 1;
		std::vector<std::byte> packet = engine::server::EncodeBoatBoardRequest(in);
		engine::server::BoatBoardRequestMessage out{};
		assert(engine::server::DecodeBoatBoardRequest(packet, out));
		assert(out.clientId == 9u && out.boatEntityId == 0x200000123ull && out.board == 1);
		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 1u);
		assert(!engine::server::DecodeBoatBoardRequest(truncated, out));
		in.board = 2;
		assert(!engine::server::DecodeBoatBoardRequest(engine::server::EncodeBoatBoardRequest(in), out));

		engine::server::BoatAboardMessage a{};
		a.clientId = 4u;
		a.moveEpoch = 77;
		a.boatEntityId = 0x200000123ull;
		a.localX = 1.5f; a.localY = 2.5f; a.localZ = -8.0f; a.localYaw = 0.25f;
		packet = engine::server::EncodeBoatAboard(a);
		engine::server::BoatAboardMessage b{};
		assert(engine::server::DecodeBoatAboard(packet, b));
		assert(b.clientId == 4u && b.moveEpoch == 77 && b.boatEntityId == 0x200000123ull
			&& b.localX == 1.5f && b.localY == 2.5f && b.localZ == -8.0f && b.localYaw == 0.25f);
		assert(!engine::server::DecodeBoatBoardRequest(packet, out));
		a.boatEntityId = 0;
		assert(!engine::server::DecodeBoatAboard(engine::server::EncodeBoatAboard(a), b));
		a.boatEntityId = 1;
		a.localX = std::numeric_limits<float>::quiet_NaN();
		assert(!engine::server::DecodeBoatAboard(engine::server::EncodeBoatAboard(a), b));
		std::puts("[OK] TestBoatMessagesRoundTrip");
	}

	/// Lot 3 (08/12/2026) — QuestDelta porte le type et les secondes restantes, QuestGiverList
	/// la raison d'un refus, et QuestAbandonRequest fait l'aller-retour ; tailles contrôlées.
	/// Lot 3 bis — StealthAlert (115) : aller-retour, taille exacte, niveau et état bornés.
	void TestStealthAlertRoundTrip()
	{
		engine::server::StealthAlertMessage m{};
		m.level = 62; m.state = engine::server::StealthAlertState::Spotted; m.secondsToAlarm = 5;
		std::vector<std::byte> packet = engine::server::EncodeStealthAlert(m);
		engine::server::StealthAlertMessage out{};
		assert(engine::server::DecodeStealthAlert(packet, out) && out.level == 62
			&& out.state == engine::server::StealthAlertState::Spotted && out.secondsToAlarm == 5);
		// Niveau borné à l'encodage.
		m.level = 250;
		assert(engine::server::DecodeStealthAlert(engine::server::EncodeStealthAlert(m), out) && out.level == 100);
		// Tronqué, trop long, état inconnu : refusés.
		std::vector<std::byte> truncated(packet.begin(), packet.end() - 1);
		assert(!engine::server::DecodeStealthAlert(truncated, out));
		std::vector<std::byte> longer = packet; longer.push_back(std::byte{ 0 });
		assert(!engine::server::DecodeStealthAlert(longer, out));
		std::vector<std::byte> badState = packet; badState[badState.size() - 2] = std::byte{ 9 };
		assert(!engine::server::DecodeStealthAlert(badState, out));
		std::puts("[OK] TestStealthAlertRoundTrip");
	}

	/// METEO.1 — WeatherUpdate (116) : aller-retour, limite de neige négative, taille et bornes.
	void TestWeatherUpdateRoundTrip()
	{
		engine::server::WeatherUpdateMessage m{};
		m.kind = 3; m.season = 4; m.intensityPct = 80; m.immediate = true;
		m.snowLineM = -100; m.windSpeedMps = 14; m.windYaw256 = 200;
		const std::vector<std::byte> packet = engine::server::EncodeWeatherUpdate(m);
		engine::server::WeatherUpdateMessage out{};
		assert(engine::server::DecodeWeatherUpdate(packet, out) && out == m);
		m.intensityPct = 180;
		assert(engine::server::DecodeWeatherUpdate(engine::server::EncodeWeatherUpdate(m), out) && out.intensityPct == 100);
		std::vector<std::byte> truncated(packet.begin(), packet.end() - 1);
		assert(!engine::server::DecodeWeatherUpdate(truncated, out));
		std::vector<std::byte> badKind = packet; badKind[badKind.size() - 8] = std::byte{ 6 };
		assert(!engine::server::DecodeWeatherUpdate(badKind, out));
		std::puts("[OK] TestWeatherUpdateRoundTrip");
	}

	void TestQuestLot3RoundTrip()
	{
		engine::server::QuestDeltaMessage d{};
		d.clientId = 7u;
		d.status = 5u; // Failed
		d.questId = "oracle_course";
		d.rewardExperience = 120u;
		d.rewardGold = 4u;
		d.steps.push_back({ 6u, "spot:oracle_belvedere", 0u, 1u });
		d.steps.push_back({ 12u, "spot:oracle_autel", 1u, 1u });
		d.rewardItems.push_back({ 2003u, 2u });
		d.kind = 4u;
		d.remainingSeconds = 87u;
		std::vector<std::byte> packet = engine::server::EncodeQuestDelta(d);
		engine::server::QuestDeltaMessage dOut{};
		assert(engine::server::DecodeQuestDelta(packet, dOut));
		assert(dOut.clientId == 7u && dOut.status == 5u && dOut.questId == "oracle_course" && dOut.steps.size() == 2
			&& dOut.steps[1].stepType == 12u && dOut.steps[1].targetId == "spot:oracle_autel" && dOut.rewardItems.size() == 1
			&& dOut.rewardItems[0].itemId == 2003u && dOut.kind == 4u && dOut.remainingSeconds == 87u);
		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 5u); // message d'avant le lot 3 : refusé
		assert(!engine::server::DecodeQuestDelta(truncated, dOut));
		std::vector<std::byte> longer = packet;
		longer.push_back(std::byte{ 0 });
		assert(!engine::server::DecodeQuestDelta(longer, dOut));

		engine::server::QuestGiverListMessage g{};
		g.clientId = 7u;
		g.npcTargetId = "npc:oracle_pretresse";
		g.entries.push_back({ "oracle_course", 0u, 3u }); // proposée mais niveau trop bas
		g.entries.push_back({ "oracle_echos", 1u, 0u });
		packet = engine::server::EncodeQuestGiverList(g);
		engine::server::QuestGiverListMessage gOut{};
		assert(engine::server::DecodeQuestGiverList(packet, gOut));
		assert(gOut.entries.size() == 2 && gOut.entries[0].questId == "oracle_course" && gOut.entries[0].role == 0u
			&& gOut.entries[0].eligibility == 3u && gOut.entries[1].role == 1u && gOut.entries[1].eligibility == 0u);
		truncated = packet;
		truncated.resize(truncated.size() - 1u);
		assert(!engine::server::DecodeQuestGiverList(truncated, gOut));

		engine::server::QuestAbandonRequestMessage a{};
		a.clientId = 7u;
		a.questId = "oracle_course";
		packet = engine::server::EncodeQuestAbandonRequest(a);
		engine::server::QuestAbandonRequestMessage aOut{};
		assert(engine::server::DecodeQuestAbandonRequest(packet, aOut) && aOut.clientId == 7u && aOut.questId == "oracle_course");
		truncated = packet;
		truncated.resize(truncated.size() - 1u);
		assert(!engine::server::DecodeQuestAbandonRequest(truncated, aOut));
		a.questId.clear();
		assert(!engine::server::DecodeQuestAbandonRequest(engine::server::EncodeQuestAbandonRequest(a), aOut));
		// Un abandon n'est pas décodé comme une acceptation.
		engine::server::QuestAcceptRequestMessage accept{};
		assert(!engine::server::DecodeQuestAcceptRequest(packet, accept));
		std::puts("[OK] TestQuestLot3RoundTrip");
	}

	/// SP1 quêtes — round-trip QuestTurnInRequest (client→serveur) + rejet tronqué.
	void TestQuestTurnInRequestRoundTrip()
	{
		engine::server::QuestTurnInRequestMessage in{};
		in.clientId = 9u;
		in.questId = "q2";
		in.npcTargetId = "npc:guard";

		const std::vector<std::byte> packet = engine::server::EncodeQuestTurnInRequest(in);
		assert(!packet.empty());

		engine::server::QuestTurnInRequestMessage out{};
		assert(engine::server::DecodeQuestTurnInRequest(packet, out));
		assert(out.clientId == 9u);
		assert(out.questId == "q2");
		assert(out.npcTargetId == "npc:guard");

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 1u);
		assert(!engine::server::DecodeQuestTurnInRequest(truncated, out));
		std::puts("[OK] TestQuestTurnInRequestRoundTrip");
	}

	/// SP1 quêtes — round-trip QuestGiverList (serveur→client) : 2 entrées (offer + turnin),
	/// liste vide valide, et rejet d'un paquet tronqué.
	void TestQuestGiverListRoundTrip()
	{
		engine::server::QuestGiverListMessage in{};
		in.clientId = 3u;
		in.npcTargetId = "npc:marn";
		in.entries.push_back(engine::server::QuestGiverEntry{ "q1", 0u });
		in.entries.push_back(engine::server::QuestGiverEntry{ "q2", 1u });

		const std::vector<std::byte> packet = engine::server::EncodeQuestGiverList(in);
		assert(!packet.empty());

		engine::server::QuestGiverListMessage out{};
		assert(engine::server::DecodeQuestGiverList(packet, out));
		assert(out.clientId == 3u);
		assert(out.npcTargetId == "npc:marn");
		assert(out.entries.size() == 2u);
		assert(out.entries[0].questId == "q1" && out.entries[0].role == 0u);
		assert(out.entries[1].questId == "q2" && out.entries[1].role == 1u);

		// Liste vide : valide (PNJ sans quête à offrir/rendre pour ce joueur).
		engine::server::QuestGiverListMessage empty{};
		empty.clientId = 3u;
		empty.npcTargetId = "npc:marn";
		assert(engine::server::DecodeQuestGiverList(engine::server::EncodeQuestGiverList(empty), out));
		assert(out.entries.empty());

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 1u);
		assert(!engine::server::DecodeQuestGiverList(truncated, out));
		std::puts("[OK] TestQuestGiverListRoundTrip");
	}

	// Chantier 2 SP-A — équipement.
	void TestEquipRequestRoundTrip()
	{
		engine::server::EquipRequestMessage msg{};
		msg.clientId = 7u;
		msg.itemId = 2004u;
		std::vector<std::byte> packet = engine::server::EncodeEquipRequest(msg);

		engine::server::EquipRequestMessage out{};
		assert(engine::server::DecodeEquipRequest(packet, out));
		assert(out.clientId == 7u);
		assert(out.itemId == 2004u);

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 1u);
		assert(!engine::server::DecodeEquipRequest(truncated, out));
		std::puts("[OK] TestEquipRequestRoundTrip");
	}

	void TestUnequipRequestRoundTrip()
	{
		engine::server::UnequipRequestMessage msg{};
		msg.clientId = 12u;
		msg.slot = 6u; // MainHand
		std::vector<std::byte> packet = engine::server::EncodeUnequipRequest(msg);

		engine::server::UnequipRequestMessage out{};
		assert(engine::server::DecodeUnequipRequest(packet, out));
		assert(out.clientId == 12u);
		assert(out.slot == 6u);

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 1u);
		assert(!engine::server::DecodeUnequipRequest(truncated, out));
		std::puts("[OK] TestUnequipRequestRoundTrip");
	}

	void TestEquipmentUpdateRoundTrip()
	{
		engine::server::EquipmentUpdateMessage msg{};
		msg.clientId = 42u;
		std::vector<engine::server::EquipmentEntry> entries = {
			{1u, 2001u}, // Head
			{2u, 2002u}, // Chest
			{6u, 2004u}, // MainHand
		};
		std::vector<std::byte> packet = engine::server::EncodeEquipmentUpdate(msg, entries);

		engine::server::EquipmentUpdateMessage out{};
		std::vector<engine::server::EquipmentEntry> outEntries;
		assert(engine::server::DecodeEquipmentUpdate(packet, out, outEntries));
		assert(out.clientId == 42u);
		assert(outEntries.size() == 3u);
		assert(outEntries[0].slot == 1u && outEntries[0].itemId == 2001u);
		assert(outEntries[1].slot == 2u && outEntries[1].itemId == 2002u);
		assert(outEntries[2].slot == 6u && outEntries[2].itemId == 2004u);

		// Snapshot vide (tout déséquipé) : valide, 0 entrée.
		engine::server::EquipmentUpdateMessage empty{};
		empty.clientId = 5u;
		assert(engine::server::DecodeEquipmentUpdate(
			engine::server::EncodeEquipmentUpdate(empty, {}), out, outEntries));
		assert(outEntries.empty());

		std::vector<std::byte> truncated = packet;
		truncated.resize(truncated.size() - 1u);
		assert(!engine::server::DecodeEquipmentUpdate(truncated, out, outEntries));
		std::puts("[OK] TestEquipmentUpdateRoundTrip");
	}

	/// Lore v1.0.114 — DiscoveryState : découpage en paquets (premier / dernier), lieux
	/// restitués à l'identique, état vide en un seul paquet, rejet d'un paquet tronqué,
	/// chaîne trop longue tronquée sans couper un caractère UTF-8.
	void TestDiscoveryStateRoundTrip()
	{
		using namespace engine::server;
		std::vector<DiscoveredPlaceWire> places;
		for (int i = 0; i < 7; ++i)
		{
			DiscoveredPlaceWire p;
			p.id = "poi_grotte_" + std::to_string(i);
			p.name = "Grotte " + std::to_string(i);
			p.kind = "grotte";
			p.x = 1000.5f + static_cast<float>(i);
			p.z = -2000.25f;
			p.map = static_cast<uint8_t>(i == 6 ? 1 : 0);
			places.push_back(p);
		}
		const auto packets = EncodeDiscoveryStatePackets(124u, 666u, places);
		assert(packets.size() == 3u); // 3 + 3 + 1 lieux
		std::vector<DiscoveredPlaceWire> got;
		for (size_t k = 0; k < packets.size(); ++k)
		{
			DiscoveryStateMessage m{};
			assert(DecodeDiscoveryState(packets[k], m));
			assert(m.graveyardsVisited == 124u && m.graveyardsTotal == 666u);
			assert(((m.flags & kDiscoveryStateFlagFirst) != 0u) == (k == 0u));
			assert(((m.flags & kDiscoveryStateFlagLast) != 0u) == (k + 1u == packets.size()));
			assert(packets[k].size() <= 1100u);
			got.insert(got.end(), m.places.begin(), m.places.end());
		}
		assert(got.size() == places.size());
		for (size_t i = 0; i < got.size(); ++i)
			assert(got[i].id == places[i].id && got[i].name == places[i].name && got[i].kind == places[i].kind
				&& got[i].x == places[i].x && got[i].z == places[i].z && got[i].map == places[i].map);

		const auto empty = EncodeDiscoveryStatePackets(0u, 0u, {});
		DiscoveryStateMessage m{};
		assert(empty.size() == 1u && DecodeDiscoveryState(empty[0], m) && m.places.empty()
			&& m.flags == (kDiscoveryStateFlagFirst | kDiscoveryStateFlagLast));

		std::vector<std::byte> truncated = packets[0];
		truncated.resize(truncated.size() - 1u);
		assert(!DecodeDiscoveryState(truncated, m));

		// Nom de 200 « é » (400 o) : tronqué à 128 o, soit 64 « é » entiers.
		DiscoveredPlaceWire longName;
		longName.id = "x";
		for (int i = 0; i < 200; ++i) longName.name += "\xc3\xa9";
		const auto one = EncodeDiscoveryStatePackets(1u, 2u, { longName });
		assert(DecodeDiscoveryState(one[0], m) && m.places.size() == 1u && m.places[0].name.size() == 128u);
		// 127 o puis un « é » à cheval sur la limite : coupé avant (127 o).
		longName.name = std::string(127, 'a') + "\xc3\xa9";
		const auto two = EncodeDiscoveryStatePackets(1u, 2u, { longName });
		assert(DecodeDiscoveryState(two[0], m) && m.places[0].name.size() == 127u);
		std::puts("[OK] TestDiscoveryStateRoundTrip");
	}

	/// Boîte à outils (07/12/2026) — rôle d'emote sur l'octet d'état d'animation : aller-retour
	/// de chaque rôle, plage disjointe des états AvatarAnimState, rôle inconnu = Emote générique.
	void TestEmoteRoleWire()
	{
		using namespace engine::server;
		static_assert(kAvatarAnimEmoteRoleBase > static_cast<uint8_t>(AvatarAnimState::SwimForward),
			"les roles d'emote doivent rester au-dessus des etats AvatarAnimState");
		static_assert(EmoteRoleToWire("Sit") == kAvatarAnimEmoteRoleBase + 1, "ordre fige des roles d'emote");
		for (const std::string_view role : kAvatarEmoteRoles)
			assert(EmoteRoleFromWire(EmoteRoleToWire(role)) == role);
		assert(EmoteRoleToWire("Inconnu") == static_cast<uint8_t>(AvatarAnimState::Emote));
		assert(EmoteRoleFromWire(static_cast<uint8_t>(AvatarAnimState::Emote)).empty());
		assert(EmoteRoleFromWire(static_cast<uint8_t>(AvatarAnimState::SwimForward)).empty());
		assert(EmoteRoleFromWire(static_cast<uint8_t>(kAvatarAnimEmoteRoleBase + kAvatarEmoteRoles.size())).empty());
		assert(EmoteRoleFromWire(255).empty());
		std::puts("[OK] TestEmoteRoleWire");
	}

	/// Boîte à outils (07/12/2026) — MechanismState : aller-retour (complet et changements),
	/// troncature à 64 entrées, rejets (drapeau inconnu, identifiant vide, paquet tronqué).
	void TestMechanismStateRoundTrip()
	{
		using namespace engine::server;
		MechanismStateMessage in{};
		in.full = true;
		in.states.push_back({ "salle_echos_levier_alcove", true });
		in.states.push_back({ "salle_echos_herse_alcove", false });
		MechanismStateMessage out{};
		assert(DecodeMechanismState(EncodeMechanismState(in), out));
		assert(out.full && out.states.size() == 2 && out.states[0].id == "salle_echos_levier_alcove"
			&& out.states[0].open && !out.states[1].open);

		MechanismStateMessage empty{};
		assert(DecodeMechanismState(EncodeMechanismState(empty), out));
		assert(!out.full && out.states.empty());

		MechanismStateMessage many{};
		for (int i = 0; i < 80; ++i) many.states.push_back({ "m" + std::to_string(i), true });
		assert(DecodeMechanismState(EncodeMechanismState(many), out));
		assert(out.states.size() == kMaxMechanismStatesWire);

		MechanismStateMessage bad = in;
		bad.states[0].id.clear();
		assert(!DecodeMechanismState(EncodeMechanismState(bad), out));
		auto packet = EncodeMechanismState(in);
		packet.pop_back();
		assert(!DecodeMechanismState(packet, out));
		packet = EncodeMechanismState(in);
		packet.push_back(std::byte{ 0 });
		assert(!DecodeMechanismState(packet, out));
		assert(kMechanismTalkPrefix == "mechanism:");
		std::puts("[OK] TestMechanismStateRoundTrip");
	}

	/// Butin des gros coffres (08/12/2026) — LootRollOffer / LootRollResult : aller-retour,
	/// paquets mal formés, et cible du TalkRequest de réponse.
	void TestLootRollRoundTrip()
	{
		using namespace engine::server;
		LootRollOfferMessage offer{};
		offer.rollId = 0x1122334455ull;
		offer.itemId = 5105u;
		offer.quantity = 2u;
		offer.durationSec = 60u;
		offer.itemName = "Lame des Échos";
		LootRollOfferMessage offerOut{};
		assert(DecodeLootRollOffer(EncodeLootRollOffer(offer), offerOut));
		assert(offerOut.rollId == offer.rollId && offerOut.itemId == 5105u && offerOut.quantity == 2u
			&& offerOut.durationSec == 60u && offerOut.itemName == offer.itemName);
		LootRollOfferMessage badOffer = offer;
		badOffer.rollId = 0u;
		assert(!DecodeLootRollOffer(EncodeLootRollOffer(badOffer), offerOut));
		badOffer = offer;
		badOffer.quantity = 0u;
		assert(!DecodeLootRollOffer(EncodeLootRollOffer(badOffer), offerOut));
		auto packet = EncodeLootRollOffer(offer);
		packet.pop_back();
		assert(!DecodeLootRollOffer(packet, offerOut));
		packet = EncodeLootRollOffer(offer);
		packet.push_back(std::byte{ 0 });
		assert(!DecodeLootRollOffer(packet, offerOut));

		LootRollResultMessage result{};
		result.rollId = 42u;
		result.itemId = 5105u;
		result.quantity = 1u;
		result.winnerChoice = 2u;
		result.winnerDraw = 12u;
		result.winnerName = "Wismerhill";
		result.itemName = "Lame des Échos";
		LootRollResultMessage resultOut{};
		assert(DecodeLootRollResult(EncodeLootRollResult(result), resultOut));
		assert(resultOut.rollId == 42u && resultOut.winnerChoice == 2u && resultOut.winnerDraw == 12u
			&& resultOut.winnerName == "Wismerhill" && resultOut.itemName == result.itemName);
		LootRollResultMessage nobody = result; // tout le monde a passé
		nobody.winnerName.clear();
		nobody.winnerChoice = 0u;
		nobody.winnerDraw = 0u;
		assert(DecodeLootRollResult(EncodeLootRollResult(nobody), resultOut) && resultOut.winnerName.empty());
		LootRollResultMessage badResult = result;
		badResult.winnerChoice = 3u;
		assert(!DecodeLootRollResult(EncodeLootRollResult(badResult), resultOut));
		badResult = result;
		badResult.winnerDraw = 101u;
		assert(!DecodeLootRollResult(EncodeLootRollResult(badResult), resultOut));
		packet = EncodeLootRollResult(result);
		packet.pop_back();
		assert(!DecodeLootRollResult(packet, resultOut));
		// Un paquet de l'autre nature est refusé.
		assert(!DecodeLootRollResult(EncodeLootRollOffer(offer), resultOut));

		uint64_t rollId = 0;
		uint8_t choice = 9;
		assert(MakeLootRollTalkTarget(42u, 2u) == "lootroll:42:2");
		assert(ParseLootRollTalkTarget("42:2", rollId, choice) && rollId == 42u && choice == 2u);
		assert(ParseLootRollTalkTarget("18446744073709551:0", rollId, choice) && choice == 0u);
		assert(!ParseLootRollTalkTarget("42:3", rollId, choice));
		assert(!ParseLootRollTalkTarget("0:1", rollId, choice));
		assert(!ParseLootRollTalkTarget(":1", rollId, choice));
		assert(!ParseLootRollTalkTarget("42", rollId, choice));
		assert(!ParseLootRollTalkTarget("4x2:1", rollId, choice));
		assert(!ParseLootRollTalkTarget("42:1 ", rollId, choice));
		assert(!ParseLootRollTalkTarget("12345678901234567890:1", rollId, choice));
		std::puts("[OK] TestLootRollRoundTrip");
	}

	/// Boîte à outils (06/12/2026) — InstanceProgress : aller-retour, troncature à 8
	/// objectifs, message « inactif », rejets (issue inconnue, avancement > demandé, tronqué).
	void TestInstanceProgressRoundTrip()
	{
		using namespace engine::server;
		InstanceProgressMessage in{};
		in.active = true;
		in.outcome = 1;
		in.title = "la salle des Échos";
		in.objectives.push_back({ "Spectres des Échos", 5, 12 });
		in.objectives.push_back({ "Gardien", 1, 1 });
		InstanceProgressMessage out{};
		assert(DecodeInstanceProgress(EncodeInstanceProgress(in), out));
		assert(out.active && out.outcome == 1 && out.title == in.title && out.objectives.size() == 2);
		assert(out.objectives[0].label == "Spectres des Échos" && out.objectives[0].current == 5
			&& out.objectives[0].required == 12 && out.objectives[1].current == 1);

		InstanceProgressMessage hidden{};
		assert(DecodeInstanceProgress(EncodeInstanceProgress(hidden), out));
		assert(!out.active && out.title.empty() && out.objectives.empty());

		InstanceProgressMessage many = in;
		for (int i = 0; i < 12; ++i) many.objectives.push_back({ "x", 0, 1 });
		assert(DecodeInstanceProgress(EncodeInstanceProgress(many), out));
		assert(out.objectives.size() == kMaxInstanceObjectivesWire);

		InstanceProgressMessage bad = in;
		bad.outcome = 3;
		assert(!DecodeInstanceProgress(EncodeInstanceProgress(bad), out));
		bad = in;
		bad.objectives[0].current = 13;
		assert(!DecodeInstanceProgress(EncodeInstanceProgress(bad), out));
		auto packet = EncodeInstanceProgress(in);
		packet.pop_back();
		assert(!DecodeInstanceProgress(packet, out));
		std::puts("[OK] TestInstanceProgressRoundTrip");
	}

	/// Lore v1.0.114 — DiscoveryEvent : les trois genres, rejet d'un genre inconnu.
	void TestDiscoveryEventRoundTrip()
	{
		using namespace engine::server;
		DiscoveryEventMessage in{};
		in.kind = DiscoveryEventKind::GraveyardVisited;
		in.graveyardsVisited = 125u;
		in.graveyardsTotal = 666u;
		in.id = "hameau_marn";
		DiscoveryEventMessage out{};
		assert(DecodeDiscoveryEvent(EncodeDiscoveryEvent(in), out));
		assert(out.kind == in.kind && out.graveyardsVisited == 125u && out.graveyardsTotal == 666u && out.id == "hameau_marn");

		in.kind = DiscoveryEventKind::PlaceDiscovered;
		in.place.id = "ville_thurvhal";
		in.place.name = "Thurvhal";
		in.place.kind = "ville";
		in.place.x = 12.0f;
		in.place.z = -34.0f;
		in.place.map = 0u;
		assert(DecodeDiscoveryEvent(EncodeDiscoveryEvent(in), out));
		assert(out.kind == DiscoveryEventKind::PlaceDiscovered && out.place.id == "ville_thurvhal"
			&& out.place.name == "Thurvhal" && out.place.x == 12.0f && out.place.z == -34.0f);

		in.kind = DiscoveryEventKind::ExploitUnlocked;
		in.id = "exploit_pelerin_des_666_tombes";
		in.title = "Le P\xc3\xa8lerin des Six Cent Soixante-Six Tombes";
		auto packet = EncodeDiscoveryEvent(in);
		assert(DecodeDiscoveryEvent(packet, out));
		assert(out.kind == DiscoveryEventKind::ExploitUnlocked && out.id == in.id && out.title == in.title);

		packet[8] = static_cast<std::byte>(9); // genre inconnu (1er octet de la charge utile)
		assert(!DecodeDiscoveryEvent(packet, out));
		std::puts("[OK] TestDiscoveryEventRoundTrip");
	}

int main()
{
	TestInputRoundTrip();
	TestInputRejectsTruncated();
	TestGoodbyeRoundTrip();
	TestHelloRoundTrip();
	TestCombatEventRoundTripWithFlags();
	TestAttackRequestRoundTrip();
	TestRespawnRequestRoundTrip();
	TestCastRequestRoundTrip();
	TestSetActionBarLayoutRoundTrip();
	TestBeltLayoutRoundTripVariableSize();
	TestActionBarLayoutUpdateRoundTrip();
	TestClassProgressionUpdateRoundTrip();
	TestChooseClassSkillRequestRoundTrip();
	TestResourceUpdateRoundTrip();
	TestCastBarUpdateRoundTrip();
	TestAuraUpdateRoundTrip();
	TestThreatUpdateRoundTrip();
	TestPlayerStatsRoundTripWithProfile();
	TestForcePositionRoundTrip();
	TestMoveCorrectionRoundTrip();
	TestLootNotifyRoundTrip();
	TestBoatMessagesRoundTrip();
	TestQuestAcceptRequestRoundTrip();
	TestQuestTurnInRequestRoundTrip();
	TestQuestGiverListRoundTrip();
	TestQuestLot3RoundTrip();
	TestStealthAlertRoundTrip();
	TestWeatherUpdateRoundTrip();
	TestEquipRequestRoundTrip();
	TestUnequipRequestRoundTrip();
	TestEquipmentUpdateRoundTrip();
	TestDiscoveryStateRoundTrip();
	TestDiscoveryEventRoundTrip();
	TestInstanceProgressRoundTrip();
	TestMechanismStateRoundTrip();
	TestLootRollRoundTrip();
	TestEmoteRoleWire();
	std::puts("All ServerProtocol tests passed");
	return 0;
}
