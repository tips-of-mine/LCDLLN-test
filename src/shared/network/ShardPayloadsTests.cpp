/**
 * Tests unitaires — round-trip du payload SHARD_HEARTBEAT enrichi (protocole v9).
 * Pur (pas de réseau, pas de DB). Retourne 0 si OK, non-zéro sinon.
 *
 * Couvre :
 *  - heartbeat legacy (0 joueur) : build/parse, players vide.
 *  - heartbeat enrichi (N joueurs) : chaque champ {accountId, characterId, level, zoneId}
 *    fait l'aller-retour.
 */

#include "src/shared/network/CharacterPayloads.h"
#include "src/shared/network/ShardPayloads.h"
#include "src/shared/network/PacketView.h"
#include "src/shared/network/ByteReader.h"

#include <cstdint>
#include <cstdlib>
#include <array>
#include <iostream>
#include <string>
#include <vector>

using engine::network::ShardPlayerPresence;
using engine::network::BuildShardHeartbeatPayload;
using engine::network::ParseShardHeartbeatPayload;

namespace
{
	int s_failCount = 0;
	void Assert(bool cond, const char* msg)
	{
		if (!cond)
		{
			++s_failCount;
			std::cerr << "[FAIL] " << msg << std::endl;
		}
	}
}

static void TestHeartbeatLegacyNoPlayers()
{
	auto buf = BuildShardHeartbeatPayload(7u, 3u, 123456u);
	Assert(buf.size() == 16u, "legacy heartbeat fait 16 octets (pas de tableau joueurs)");
	auto parsed = ParseShardHeartbeatPayload(buf.data(), buf.size());
	Assert(parsed.has_value(), "parse legacy OK");
	if (parsed)
	{
		Assert(parsed->shard_id == 7u, "shard_id round-trip");
		Assert(parsed->current_load == 3u, "current_load round-trip");
		Assert(parsed->timestamp == 123456u, "timestamp round-trip");
		Assert(parsed->players.empty(), "players vide en legacy");
	}
}

static void TestHeartbeatWithPlayers()
{
	std::vector<ShardPlayerPresence> players = {
		{ 1ull, 100ull, 7u, 42u },
		{ 2ull, 200ull, 1u, 0u },
		{ 9999ull, 123456ull, 60u, 1337u },
	};
	auto buf = BuildShardHeartbeatPayload(5u, 3u, 999u, players);
	Assert(buf.size() == 16u + 2u + 3u * 24u, "taille = 16 + 2 + 3*24");
	auto parsed = ParseShardHeartbeatPayload(buf.data(), buf.size());
	Assert(parsed.has_value(), "parse enrichi OK");
	if (parsed)
	{
		Assert(parsed->shard_id == 5u, "shard_id round-trip (enrichi)");
		Assert(parsed->current_load == 3u, "current_load round-trip (enrichi)");
		Assert(parsed->players.size() == 3u, "3 joueurs parsés");
		if (parsed->players.size() == 3u)
		{
			Assert(parsed->players[0].accountId == 1ull && parsed->players[0].characterId == 100ull
				&& parsed->players[0].level == 7u && parsed->players[0].zoneId == 42u, "joueur 0 round-trip complet");
			Assert(parsed->players[2].accountId == 9999ull && parsed->players[2].characterId == 123456ull
				&& parsed->players[2].level == 60u && parsed->players[2].zoneId == 1337u, "joueur 2 round-trip complet");
		}
	}
}

static void TestHeartbeatTruncatedRejected()
{
	// Tableau annoncé (count=1) mais octets joueur tronqués -> parse échoue.
	std::vector<ShardPlayerPresence> players = { { 1ull, 100ull, 7u, 42u } };
	auto buf = BuildShardHeartbeatPayload(5u, 0u, 0u, players);
	buf.resize(buf.size() - 4u); // ampute le dernier u32 (zoneId)
	auto parsed = ParseShardHeartbeatPayload(buf.data(), buf.size());
	Assert(!parsed.has_value(), "payload tronqué rejeté (nullopt)");
}

// Roadmap-7 (2026-07-19) — round-trip complet du push d'admission avec guilde :
// Build (paquet entier) → PacketView (extraction payload) → Parse.
static void TestAdmitCharacterRoundTripWithGuild()
{
	auto pkt = engine::network::BuildAdmitCharacterPacket(42ull, 1337ull, "Aria", "female", 7ull);
	Assert(!pkt.empty(), "admit: build OK");
	engine::network::PacketView view;
	Assert(engine::network::PacketView::Parse(pkt.data(), pkt.size(), view)
		== engine::network::PacketParseResult::Ok, "admit: paquet parsable");
	auto parsed = engine::network::ParseAdmitCharacterPayload(view.Payload(), view.PayloadSize());
	Assert(parsed.has_value(), "admit: parse payload OK");
	if (parsed)
	{
		Assert(parsed->account_id == 42ull, "admit: account_id round-trip");
		Assert(parsed->character_id == 1337ull, "admit: character_id round-trip");
		Assert(parsed->character_name == "Aria", "admit: name round-trip");
		Assert(parsed->gender == "female", "admit: gender round-trip");
		Assert(parsed->guild_id == 7ull, "admit: guild_id round-trip");
	}
}

// Roadmap-7 — compat master ANCIEN (sans guild_id) : payload amputé de ses 16
// derniers octets (u64 guild_id + u64 owner_generation de queue, ETAPE1.2)
// → parse OK, guild_id = 0.
static void TestAdmitCharacterLegacyWithoutGuild()
{
	auto pkt = engine::network::BuildAdmitCharacterPacket(42ull, 1337ull, "Aria", "male", 9ull);
	engine::network::PacketView view;
	Assert(engine::network::PacketView::Parse(pkt.data(), pkt.size(), view)
		== engine::network::PacketParseResult::Ok, "admit legacy: paquet parsable");
	std::vector<uint8_t> legacyPayload(view.Payload(), view.Payload() + view.PayloadSize() - 16u);
	auto parsed = engine::network::ParseAdmitCharacterPayload(legacyPayload.data(), legacyPayload.size());
	Assert(parsed.has_value(), "admit legacy: parse OK sans guild_id");
	if (parsed)
	{
		Assert(parsed->character_name == "Aria", "admit legacy: name intact");
		Assert(parsed->gender == "male", "admit legacy: gender intact");
		Assert(parsed->guild_id == 0ull, "admit legacy: guild_id retombe a 0");
	}
	// Payload minimal 16 octets (master TA.3 d'origine : ni nom, ni genre, ni guilde).
	std::vector<uint8_t> minimal(16u, 0u);
	auto parsedMin = engine::network::ParseAdmitCharacterPayload(minimal.data(), minimal.size());
	Assert(parsedMin.has_value(), "admit legacy: payload 16 octets parse OK");
	if (parsedMin)
	{
		Assert(parsedMin->character_name.empty() && parsedMin->gender.empty()
			&& parsedMin->guild_id == 0ull, "admit legacy 16o: champs optionnels par defaut");
	}
}

// ETAPE1.2 — génération du verrou de propriété : round-trip, et compat master
// sans le champ (payload amputé des 8 derniers octets) → owner_generation = 0,
// guild_id intact.
static void TestAdmitCharacterOwnerGeneration()
{
	auto pkt = engine::network::BuildAdmitCharacterPacket(42ull, 1337ull, "Aria", "female", 7ull, 12ull);
	engine::network::PacketView view;
	Assert(engine::network::PacketView::Parse(pkt.data(), pkt.size(), view)
		== engine::network::PacketParseResult::Ok, "admit owner: paquet parsable");
	auto parsed = engine::network::ParseAdmitCharacterPayload(view.Payload(), view.PayloadSize());
	Assert(parsed.has_value() && parsed->owner_generation == 12ull && parsed->guild_id == 7ull,
		"admit owner: owner_generation round-trip");
	std::vector<uint8_t> withoutGeneration(view.Payload(), view.Payload() + view.PayloadSize() - 8u);
	auto legacy = engine::network::ParseAdmitCharacterPayload(withoutGeneration.data(), withoutGeneration.size());
	Assert(legacy.has_value() && legacy->owner_generation == 0ull && legacy->guild_id == 7ull,
		"admit owner: master sans generation -> 0, guild_id intact");
}

// ETAPE3.1 — clé de session UDP en queue : round-trip, absence (master antérieur),
// queue de mauvaise taille refusée. La requête EnterWorld client -> master porte la
// même queue (même règles).
static void TestAdmitCharacterUdpSessionKey()
{
	std::array<uint8_t, 32> key{};
	for (size_t i = 0; i < key.size(); ++i)
		key[i] = static_cast<uint8_t>(i * 7u + 1u);
	auto pkt = engine::network::BuildAdmitCharacterPacket(42ull, 1337ull, "Aria", "female", 7ull, 12ull, &key);
	engine::network::PacketView view;
	Assert(engine::network::PacketView::Parse(pkt.data(), pkt.size(), view)
		== engine::network::PacketParseResult::Ok, "admit key: paquet parsable");
	auto parsed = engine::network::ParseAdmitCharacterPayload(view.Payload(), view.PayloadSize());
	Assert(parsed.has_value() && parsed->has_udp_session_key && parsed->udp_session_key == key
		&& parsed->owner_generation == 12ull, "admit key: round-trip");
	std::vector<uint8_t> withoutKey(view.Payload(), view.Payload() + view.PayloadSize() - 32u);
	auto legacy = engine::network::ParseAdmitCharacterPayload(withoutKey.data(), withoutKey.size());
	Assert(legacy.has_value() && !legacy->has_udp_session_key && legacy->owner_generation == 12ull,
		"admit key: master sans cle -> pas de cle, generation intacte");
	std::vector<uint8_t> truncatedKey(view.Payload(), view.Payload() + view.PayloadSize() - 1u);
	Assert(!engine::network::ParseAdmitCharacterPayload(truncatedKey.data(), truncatedKey.size()).has_value(),
		"admit key: cle tronquee refusee");

	auto req = engine::network::BuildCharacterEnterWorldRequestPayload(1337ull, "Aria", &key);
	auto parsedReq = engine::network::ParseCharacterEnterWorldRequestPayload(req.data(), req.size());
	Assert(parsedReq.has_value() && parsedReq->hasUdpSessionKey && parsedReq->udpSessionKey == key
		&& parsedReq->characterName == "Aria", "enter world key: round-trip");
	auto reqLegacy = engine::network::BuildCharacterEnterWorldRequestPayload(1337ull, "Aria");
	auto parsedLegacy = engine::network::ParseCharacterEnterWorldRequestPayload(reqLegacy.data(), reqLegacy.size());
	Assert(parsedLegacy.has_value() && !parsedLegacy->hasUdpSessionKey, "enter world key: client sans cle");
	req.pop_back();
	Assert(!engine::network::ParseCharacterEnterWorldRequestPayload(req.data(), req.size()).has_value(),
		"enter world key: cle tronquee refusee");
}

// ETAPE5.1 — notification de perte de shard : aller-retour, opcode, payload tronqué.
static void TestShardLostNotification()
{
	using namespace engine::network;
	auto pkt = BuildShardLostNotificationPacket(9u, ShardLostReason::HeartbeatTimeout, 77ull);
	PacketView view;
	Assert(!pkt.empty() && PacketView::Parse(pkt.data(), pkt.size(), view) == PacketParseResult::Ok, "shard_lost: paquet parsable");
	Assert(view.Opcode() == kOpcodeShardLostNotification && view.RequestId() == 0u, "shard_lost: opcode 211, push (request_id 0)");
	auto parsed = ParseShardLostNotificationPayload(view.Payload(), view.PayloadSize());
	Assert(parsed && parsed->shardId == 9u && parsed->reason == ShardLostReason::HeartbeatTimeout, "shard_lost: round-trip");
	Assert(!ParseShardLostNotificationPayload(view.Payload(), 4u), "shard_lost: payload tronqué refusé");
	Assert(!ParseShardLostNotificationPayload(nullptr, 5u), "shard_lost: payload nul refusé");
}

// ETAPE5.3 — ordre d'arrêt ordonné master → shard : aller-retour, motif tronqué.
static void TestMasterToShardShutdown()
{
	using namespace engine::network;
	auto pkt = BuildMasterToShardShutdownPacket("maintenance");
	PacketView view;
	Assert(!pkt.empty() && PacketView::Parse(pkt.data(), pkt.size(), view) == PacketParseResult::Ok, "shutdown: paquet parsable");
	Assert(view.Opcode() == kOpcodeMasterToShardShutdown && view.RequestId() == 0u, "shutdown: opcode 212, push");
	auto reason = ParseMasterToShardShutdownPayload(view.Payload(), view.PayloadSize());
	Assert(reason && *reason == "maintenance", "shutdown: motif round-trip");
	const std::string longReason(500, 'x');
	auto pkt2 = BuildMasterToShardShutdownPacket(longReason);
	PacketView v2;
	Assert(PacketView::Parse(pkt2.data(), pkt2.size(), v2) == PacketParseResult::Ok, "shutdown: long motif parsable");
	auto r2 = ParseMasterToShardShutdownPayload(v2.Payload(), v2.PayloadSize());
	Assert(r2 && r2->size() == 200u, "shutdown: motif tronqué à 200 octets");
	Assert(!ParseMasterToShardShutdownPayload(nullptr, 0u), "shutdown: payload nul refusé");
}

// ETAPE5.4 — queue de contre-pression du heartbeat : aller-retour, compatibilité.
static void TestHeartbeatBackPressure()
{
	using namespace engine::network;
	ShardBackPressure bp;
	bp.saturated = true;
	bp.tickLoadPercent = 93;
	auto noPlayers = BuildShardHeartbeatPayload(4u, 10u, 99ull, {}, &bp);
	auto a = ParseShardHeartbeatPayload(noPlayers.data(), noPlayers.size());
	Assert(a && a->shard_id == 4u && a->players.empty() && a->hasBackPressure && a->saturated && a->tickLoadPercent == 93u,
		"contre-pression sans joueur : aller-retour");
	std::vector<ShardPlayerPresence> players(2);
	players[0].accountId = 1; players[0].characterId = 11;
	players[1].accountId = 2; players[1].characterId = 22;
	bp.saturated = false;
	auto withPlayers = BuildShardHeartbeatPayload(4u, 10u, 99ull, players, &bp);
	auto b = ParseShardHeartbeatPayload(withPlayers.data(), withPlayers.size());
	Assert(b && b->players.size() == 2u && b->players[1].characterId == 22u && b->hasBackPressure && !b->saturated,
		"contre-pression avec joueurs : aller-retour");
	// Master antérieur : il lit le tableau puis s'arrête (les 4 octets de queue sont ignorés) ;
	// ici on vérifie qu'un heartbeat SANS queue reste sans contre-pression.
	auto legacy = BuildShardHeartbeatPayload(4u, 10u, 99ull, players);
	auto c = ParseShardHeartbeatPayload(legacy.data(), legacy.size());
	Assert(c && c->players.size() == 2u && !c->hasBackPressure, "heartbeat v9 : pas de contre-pression");
	Assert(withPlayers.size() == legacy.size() + 5u, "queue de 5 octets");
	// Lecture « master antérieur » (v9) : 16 octets fixes, u16 count, entrées — la queue
	// est simplement laissée de côté.
	{
		engine::network::ByteReader r(withPlayers.data(), withPlayers.size());
		uint32_t sid = 0, load = 0;
		uint64_t ts = 0;
		uint16_t count = 0;
		bool okOld = r.ReadU32(sid) && r.ReadU32(load) && r.ReadU64(ts) && r.ReadU16(count) && count == 2u;
		for (uint16_t i = 0; okOld && i < count; ++i)
		{
			uint64_t a = 0, ch = 0;
			uint32_t lv = 0, z = 0;
			okOld = r.ReadU64(a) && r.ReadU64(ch) && r.ReadU32(lv) && r.ReadU32(z);
		}
		Assert(okOld && r.Remaining() == 5u, "master v9 : tableau lu, queue ignorée");
	}
	// Version future plus longue : les champs v1 restent lus, le reste est sauté.
	{
		std::vector<uint8_t> future = withPlayers;
		future[future.size() - 4u] = 6u; // longueur 6 (3 octets supplémentaires)
		future[future.size() - 5u] = 2u; // version 2
		future.push_back(0xAA); future.push_back(0xBB); future.push_back(0xCC);
		auto f = ParseShardHeartbeatPayload(future.data(), future.size());
		Assert(f && f->hasBackPressure && !f->saturated && f->tickLoadPercent == 93u, "version future : champs v1 lus");
	}
	// Queue tronquée : pas de contre-pression (le heartbeat reste accepté).
	{
		auto t = ParseShardHeartbeatPayload(withPlayers.data(), withPlayers.size() - 1u);
		Assert(t && t->players.size() == 2u && !t->hasBackPressure, "queue tronquée ignorée");
	}
}

// ETAPE5.6 — or joint à un courrier : prélèvement, réponse, crédit.
static void TestMailTransferPayloads()
{
	using namespace engine::network;
	MailDebitPayload d;
	d.operationId = "mail-42";
	d.characterId = 7u;
	d.gold = 1500u;
	auto pkt = BuildMailDebitPacket(d);
	PacketView v;
	Assert(!pkt.empty() && PacketView::Parse(pkt.data(), pkt.size(), v) == PacketParseResult::Ok
		&& v.Opcode() == kOpcodeMasterToShardMailDebit, "debit: paquet 213");
	auto pd = ParseMailDebitPayload(v.Payload(), v.PayloadSize());
	Assert(pd && pd->operationId == "mail-42" && pd->characterId == 7u && pd->gold == 1500u, "debit: aller-retour");
	MailDebitPayload bad;
	Assert(BuildMailDebitPacket(bad).empty(), "debit: identifiant vide refusé");
	MailDebitResultPayload r;
	r.operationId = "mail-42";
	r.result = 2u;
	auto rp = BuildMailDebitResultPacket(r);
	PacketView rv;
	Assert(PacketView::Parse(rp.data(), rp.size(), rv) == PacketParseResult::Ok && rv.Opcode() == kOpcodeShardToMasterMailDebitResult,
		"result: paquet 214");
	auto pr = ParseMailDebitResultPayload(rv.Payload(), rv.PayloadSize());
	Assert(pr && pr->operationId == "mail-42" && pr->result == 2u, "result: aller-retour");
	Assert(!ParseMailDebitResultPayload(rv.Payload(), 2u), "result: tronqué refusé");
	auto kp = BuildMailboxPokePacket(99u);
	PacketView kv;
	Assert(PacketView::Parse(kp.data(), kp.size(), kv) == PacketParseResult::Ok && kv.Opcode() == kOpcodeMasterToShardMailboxPoke
		&& ParseMailboxPokePayload(kv.Payload(), kv.PayloadSize()) == std::optional<uint64_t>(99u), "poke: aller-retour");
	const uint8_t zero[8] = {};
	Assert(!ParseMailboxPokePayload(zero, 8u), "poke: personnage 0 refusé");
}

// v1.0.146 — transfert entre shards, rôle à l'enregistrement, EnterWorld ciblé.
static void TestInstanceTransferPayloads()
{
	using namespace engine::network;
	InstanceTransferPayload p;
	p.direction = InstanceTransferDirection::ToInstance;
	p.accountId = 7;
	p.characterId = 42;
	p.sourceShardId = 1;
	p.templateId = "salle_echos";
	p.groupKey = 0x1234567890ull;
	p.returnMap = 0;
	p.returnX = 150.25f;
	p.returnY = 22.5f;
	p.returnZ = -3.75f;
	const std::vector<uint8_t> pkt = BuildInstanceTransferPacket(kOpcodeShardToMasterInstanceTransfer, p);
	Assert(!pkt.empty(), "transfert : construit");
	PacketView view;
	const bool viewOk = PacketView::Parse(pkt.data(), pkt.size(), view) == PacketParseResult::Ok;
	Assert(viewOk && view.Opcode() == kOpcodeShardToMasterInstanceTransfer, "transfert : opcode");
	if (viewOk)
	{
		const auto q = ParseInstanceTransferPayload(view.Payload(), view.PayloadSize());
		Assert(q && q->direction == InstanceTransferDirection::ToInstance && q->accountId == 7 && q->characterId == 42
			&& q->sourceShardId == 1 && q->templateId == "salle_echos" && q->groupKey == 0x1234567890ull
			&& q->returnX == 150.25f && q->returnY == 22.5f && q->returnZ == -3.75f, "transfert : aller-retour");
		Assert(!ParseInstanceTransferPayload(view.Payload(), view.PayloadSize() - 1u), "transfert : tronque refuse");
	}
	InstanceTransferPayload bad = p;
	bad.templateId.clear();
	const auto badPkt = BuildInstanceTransferPacket(kOpcodeShardToMasterInstanceTransfer, bad);
	PacketView badView;
	Assert(PacketView::Parse(badPkt.data(), badPkt.size(), badView) == PacketParseResult::Ok
		&& !ParseInstanceTransferPayload(badView.Payload(), badView.PayloadSize()), "transfert : modele vide refuse");
	bad = p;
	bad.direction = InstanceTransferDirection::Return;
	bad.templateId.clear();
	const auto retPkt = BuildInstanceTransferPacket(kOpcodeMasterToShardInstanceArrival, bad);
	PacketView retView;
	Assert(PacketView::Parse(retPkt.data(), retPkt.size(), retView) == PacketParseResult::Ok
		&& ParseInstanceTransferPayload(retView.Payload(), retView.PayloadSize()), "transfert : retour sans modele");

	InstanceTransferPayload rj = p;
	rj.direction = InstanceTransferDirection::Rejoin;
	rj.targetShardId = 1001;
	const auto rjPkt = BuildInstanceTransferPacket(kOpcodeMasterToShardInstanceArrival, rj);
	PacketView rjView;
	Assert(PacketView::Parse(rjPkt.data(), rjPkt.size(), rjView) == PacketParseResult::Ok
		&& ParseInstanceTransferPayload(rjView.Payload(), rjView.PayloadSize())
		&& ParseInstanceTransferPayload(rjView.Payload(), rjView.PayloadSize())->direction == InstanceTransferDirection::Rejoin,
		"transfert : retour a la reconnexion");

	ShardTransferNotificationPayload n{ 3, "10.0.0.5:3845", ShardTransferReason::LeaveInstance };
	const auto nPkt = BuildShardTransferNotificationPacket(n, 99);
	PacketView nView;
	const bool nOk = PacketView::Parse(nPkt.data(), nPkt.size(), nView) == PacketParseResult::Ok;
	Assert(nOk && nView.Opcode() == kOpcodeShardTransferNotification, "notification : opcode");
	if (nOk)
	{
		const auto m = ParseShardTransferNotificationPayload(nView.Payload(), nView.PayloadSize());
		Assert(m && m->targetShardId == 3 && m->udpEndpoint == "10.0.0.5:3845" && m->reason == ShardTransferReason::LeaveInstance,
			"notification : aller-retour");
	}

	// Rôle : octet en queue ; ancien payload (sans octet) = World.
	const auto reg = BuildShardRegisterPayload("inst", "h:1", "h:2", 100, 0, "b", "Instances", ShardGameMode::PvE,
		ShardRuleset::Cooperative, "eu", ShardRole::Instances);
	const auto r1 = ParseShardRegisterPayload(reg.data(), reg.size());
	Assert(r1 && r1->role == ShardRole::Instances && r1->region == "eu", "enregistrement : role Instances");
	const auto r0 = ParseShardRegisterPayload(reg.data(), reg.size() - 1u);
	Assert(r0 && r0->role == ShardRole::World, "enregistrement : ancien shard = World");

	// EnterWorld ciblé : la cible suit la clé ; sans cible, payload historique.
	std::array<uint8_t, 32> key{};
	key[0] = 9;
	const auto ew = BuildCharacterEnterWorldRequestPayload(42, "Wismerhill", &key, 3);
	const auto e1 = ParseCharacterEnterWorldRequestPayload(ew.data(), ew.size());
	Assert(e1 && e1->hasUdpSessionKey && e1->targetShardId == 3, "EnterWorld : cible lue");
	const auto ew0 = BuildCharacterEnterWorldRequestPayload(42, "Wismerhill", &key);
	const auto e0 = ParseCharacterEnterWorldRequestPayload(ew0.data(), ew0.size());
	Assert(e0 && e0->hasUdpSessionKey && e0->targetShardId == 0u && ew0.size() + 4u == ew.size(), "EnterWorld : sans cible");
}

// Lot 3.4 — groupes tenus par le master.
static void TestGroupPayloads()
{
	using namespace engine::network;
	auto parseView = [](const std::vector<uint8_t>& pkt, PacketView& v) {
		return !pkt.empty() && PacketView::Parse(pkt.data(), pkt.size(), v) == PacketParseResult::Ok;
	};
	GroupCommandPayload cmd{ GroupCommandOp::Invite, 7, 42, "Wismerhill", "Pile-ou-Face", 0 };
	PacketView v;
	const std::vector<uint8_t> pk_cmd = BuildGroupCommandPacket(cmd);
	Assert(parseView(pk_cmd, v) && v.Opcode() == kOpcodeShardToMasterGroupCommand, "groupe : commande construite");
	const auto c2 = ParseGroupCommandPayload(v.Payload(), v.PayloadSize());
	Assert(c2 && c2->op == GroupCommandOp::Invite && c2->characterId == 42 && c2->actorName == "Wismerhill"
		&& c2->targetName == "Pile-ou-Face", "groupe : commande aller-retour");
	Assert(!ParseGroupCommandPayload(v.Payload(), v.PayloadSize() - 1u), "groupe : commande tronquee refusee");

	GroupStatePayload st;
	st.groupId = 5;
	st.leaderCharacterId = 42;
	st.lootMode = 1;
	st.members.push_back({ 42, "Wismerhill", 1, 80, 100, 10, 20 });
	st.members.push_back({ 43, "Pile-ou-Face", 1001, 50, 90, 0, 0 });
	st.removedCharacterIds.push_back(44);
	const std::vector<uint8_t> pk_st = BuildGroupStatePacket(st);
	Assert(parseView(pk_st, v) && v.Opcode() == kOpcodeMasterToShardGroupState, "groupe : etat construit");
	const auto s2 = ParseGroupStatePayload(v.Payload(), v.PayloadSize());
	Assert(s2 && s2->groupId == 5 && s2->members.size() == 2 && s2->members[1].shardId == 1001
		&& s2->members[1].currentHealth == 50 && s2->removedCharacterIds == std::vector<uint64_t>{ 44 }, "groupe : etat aller-retour");

	GroupNoticePayload n{ 43, GroupNoticeKind::InviteFrom, "Wismerhill" };
	const std::vector<uint8_t> pk_n = BuildGroupNoticePacket(n);
	Assert(parseView(pk_n, v), "groupe : avis construit");
	const auto n2 = ParseGroupNoticePayload(v.Payload(), v.PayloadSize());
	Assert(n2 && n2->kind == GroupNoticeKind::InviteFrom && n2->text == "Wismerhill", "groupe : avis aller-retour");

	GroupStatsPayload stats;
	stats.entries.push_back({ 42, "", 0, 70, 100, 5, 20 });
	const std::vector<uint8_t> pk_stats = BuildGroupStatsPacket(stats);
	Assert(parseView(pk_stats, v), "groupe : stats construites");
	const auto t2 = ParseGroupStatsPayload(v.Payload(), v.PayloadSize());
	Assert(t2 && t2->entries.size() == 1 && t2->entries[0].currentHealth == 70, "groupe : stats aller-retour");
}

int main()
{
	TestInstanceTransferPayloads();
	TestGroupPayloads();
	TestMailTransferPayloads();
	TestHeartbeatBackPressure();
	TestMasterToShardShutdown();
	TestShardLostNotification();
	TestHeartbeatLegacyNoPlayers();
	TestHeartbeatWithPlayers();
	TestHeartbeatTruncatedRejected();
	TestAdmitCharacterRoundTripWithGuild();
	TestAdmitCharacterLegacyWithoutGuild();
	TestAdmitCharacterOwnerGeneration();
	TestAdmitCharacterUdpSessionKey();
	std::cerr << (s_failCount == 0 ? "[OK] all shard_payloads tests passed\n" : "[FAIL] some tests failed\n");
	return s_failCount == 0 ? 0 : 1;
}
