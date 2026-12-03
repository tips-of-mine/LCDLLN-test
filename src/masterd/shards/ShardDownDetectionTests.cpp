/**
 * M22.3: Integration test for shard down detection.
 * EvictStaleHeartbeats(timeout, as_of) marks shards offline and invokes shard_down callback.
 * STAB.10: Tests for Online/Degraded transitions and SelectShard excluding Degraded.
 * No external test framework; returns 0 if all pass, non-zero on first failure.
 */

#include "src/masterd/shards/ShardRegistry.h"
#include "src/masterd/shards/ShardTransferRegistry.h"
#include "src/shared/core/Log.h"

#include <chrono>
#include <cstdlib>
#include <iostream>

namespace
{
	static int s_failCount = 0;

	void Assert(bool cond, const char* msg)
	{
		if (!cond)
		{
			++s_failCount;
			std::cerr << "[FAIL] " << msg << std::endl;
		}
	}
}

using namespace engine::server;

static void TestEvictStaleHeartbeatsMarksOfflineAndInvokesCallback()
{
	engine::core::LogSettings logSettings;
	logSettings.level = engine::core::LogLevel::Info;
	logSettings.console = false;
	engine::core::Log::Init(logSettings);

	ShardRegistry reg;
	auto t0 = std::chrono::steady_clock::now();
	auto idOpt = reg.RegisterShard("s1", "ep1", "", 100, "eu");
	Assert(idOpt.has_value(), "RegisterShard returns id");
	uint32_t shardId = *idOpt;

	bool callbackInvoked = false;
	uint32_t callbackShardId = 0;
	reg.SetShardDownCallback([&](uint32_t sid) {
		callbackInvoked = true;
		callbackShardId = sid;
	});

	// As-of t0+5s, timeout 2s => threshold = t0+3. last_heartbeat was set at register (~t0), so shard is stale.
	reg.EvictStaleHeartbeats(2, t0 + std::chrono::seconds(5));

	auto info = reg.GetShard(shardId);
	Assert(info.has_value(), "GetShard returns entry");
	Assert(info->state == ShardState::Offline, "Shard state is Offline after EvictStaleHeartbeats");
	Assert(callbackInvoked, "Shard down callback was invoked");
	Assert(callbackShardId == shardId, "Callback received correct shard_id");

	engine::core::Log::Shutdown();
}

/// STAB.10: Shard Online → load >= threshold → Degraded after UpdateHeartbeat.
static void TestOnlineToDegradedWhenLoadAboveThreshold()
{
	engine::core::LogSettings logSettings;
	logSettings.level = engine::core::LogLevel::Info;
	logSettings.console = false;
	engine::core::Log::Init(logSettings);

	ShardRegistry reg;
	reg.SetDegradedLoadThreshold(0.90);
	auto idOpt = reg.RegisterShard("s1", "ep1", "", 100, "eu");
	Assert(idOpt.has_value(), "RegisterShard returns id");
	uint32_t shardId = *idOpt;
	// First heartbeat: Registering → Online
	reg.UpdateHeartbeat(shardId, 50);
	auto info = reg.GetShard(shardId);
	Assert(info.has_value() && info->state == ShardState::Online, "Shard is Online after first heartbeat");
	// Second heartbeat: load 95/100 = 0.95 >= 0.90 → Degraded
	reg.UpdateHeartbeat(shardId, 95);
	info = reg.GetShard(shardId);
	Assert(info.has_value(), "GetShard returns entry");
	Assert(info->state == ShardState::Degraded, "Shard is Degraded when load/cap >= threshold");

	engine::core::Log::Shutdown();
}

/// STAB.10: Shard Degraded → load < threshold → Online after UpdateHeartbeat.
static void TestDegradedToOnlineWhenLoadBelowThreshold()
{
	engine::core::LogSettings logSettings;
	logSettings.level = engine::core::LogLevel::Info;
	logSettings.console = false;
	engine::core::Log::Init(logSettings);

	ShardRegistry reg;
	reg.SetDegradedLoadThreshold(0.90);
	auto idOpt = reg.RegisterShard("s1", "ep1", "", 100, "eu");
	Assert(idOpt.has_value(), "RegisterShard returns id");
	uint32_t shardId = *idOpt;
	reg.UpdateHeartbeat(shardId, 95);
	auto info = reg.GetShard(shardId);
	Assert(info.has_value() && info->state == ShardState::Degraded, "Shard is Degraded");
	reg.UpdateHeartbeat(shardId, 80);
	info = reg.GetShard(shardId);
	Assert(info.has_value(), "GetShard returns entry");
	Assert(info->state == ShardState::Online, "Shard recovered to Online when load/cap < threshold");

	engine::core::Log::Shutdown();
}

/// STAB.10: Shard Degraded → timeout heartbeat → Offline via EvictStaleHeartbeats.
static void TestDegradedToOfflineOnHeartbeatTimeout()
{
	engine::core::LogSettings logSettings;
	logSettings.level = engine::core::LogLevel::Info;
	logSettings.console = false;
	engine::core::Log::Init(logSettings);

	ShardRegistry reg;
	reg.SetDegradedLoadThreshold(0.90);
	auto t0 = std::chrono::steady_clock::now();
	auto idOpt = reg.RegisterShard("s1", "ep1", "", 100, "eu");
	Assert(idOpt.has_value(), "RegisterShard returns id");
	uint32_t shardId = *idOpt;
	reg.UpdateHeartbeat(shardId, 95);
	auto info = reg.GetShard(shardId);
	Assert(info.has_value() && info->state == ShardState::Degraded, "Shard is Degraded");
	// EvictStaleHeartbeats: as_of t0+5s, timeout 2s => threshold t0+3; last_heartbeat at register (~t0) => stale
	reg.EvictStaleHeartbeats(2, t0 + std::chrono::seconds(5));
	info = reg.GetShard(shardId);
	Assert(info.has_value(), "GetShard returns entry");
	Assert(info->state == ShardState::Offline, "Degraded shard goes Offline on heartbeat timeout");

	engine::core::Log::Shutdown();
}

/// STAB.10: SelectShard does not return a Degraded shard.
static void TestSelectShardExcludesDegraded()
{
	engine::core::LogSettings logSettings;
	logSettings.level = engine::core::LogLevel::Info;
	logSettings.console = false;
	engine::core::Log::Init(logSettings);

	ShardRegistry reg;
	reg.SetDegradedLoadThreshold(0.90);
	auto id1Opt = reg.RegisterShard("s1", "ep1", "", 100, "eu");
	auto id2Opt = reg.RegisterShard("s2", "ep2", "", 100, "eu");
	Assert(id1Opt.has_value() && id2Opt.has_value(), "Both shards registered");
	uint32_t shard1 = *id1Opt;
	uint32_t shard2 = *id2Opt;
	reg.UpdateHeartbeat(shard1, 10);
	reg.UpdateHeartbeat(shard2, 95);
	auto info1 = reg.GetShard(shard1);
	auto info2 = reg.GetShard(shard2);
	Assert(info1.has_value() && info2.has_value(), "GetShard returns both entries");
	Assert(info1->state == ShardState::Online && info2->state == ShardState::Degraded, "s1 Online, s2 Degraded");
	auto selected = reg.SelectShard();
	Assert(selected.has_value(), "SelectShard returns a shard");
	Assert(selected->shard_id == shard1, "SelectShard returns Online shard, not Degraded");

	engine::core::Log::Shutdown();
}

/// ETAPE5.1 : un shard déclaré mort qui redonne signe de vie redevient Online (et sélectionnable).
static void TestOfflineShardReturnsOnlineOnHeartbeat()
{
	engine::core::LogSettings logSettings;
	logSettings.level = engine::core::LogLevel::Info;
	logSettings.console = false;
	engine::core::Log::Init(logSettings);

	ShardRegistry reg;
	auto t0 = std::chrono::steady_clock::now();
	auto idOpt = reg.RegisterShard("s1", "ep1", "", 100, "eu");
	Assert(idOpt.has_value(), "RegisterShard returns id");
	const uint32_t shardId = *idOpt;
	int downCount = 0;
	reg.SetShardDownCallback([&](uint32_t) { ++downCount; });
	reg.EvictStaleHeartbeats(2, t0 + std::chrono::seconds(5));
	Assert(reg.GetShard(shardId)->state == ShardState::Offline, "shard mort");
	Assert(!reg.SelectShard().has_value(), "shard mort non sélectionnable");
	Assert(reg.UpdateHeartbeat(shardId, 10), "heartbeat d'un shard mort accepté");
	Assert(reg.GetShard(shardId)->state == ShardState::Online, "shard revenu : Online");
	Assert(reg.SelectShard().has_value(), "shard revenu : sélectionnable");
	// Il peut mourir de nouveau (le rappel est rejoué).
	reg.EvictStaleHeartbeats(2, std::chrono::steady_clock::now() + std::chrono::seconds(5));
	Assert(downCount == 2, "seconde mort : rappel rejoué");

	engine::core::Log::Shutdown();
}

/// ETAPE5.4 : contre-pression — un shard saturé passe Degraded (non sélectionnable), puis revient.
static void TestSaturatedShardIsDegraded()
{
	engine::core::LogSettings logSettings;
	logSettings.level = engine::core::LogLevel::Info;
	logSettings.console = false;
	engine::core::Log::Init(logSettings);

	ShardRegistry reg;
	auto idOpt = reg.RegisterShard("s1", "ep1", "", 100, "eu");
	Assert(idOpt.has_value(), "RegisterShard returns id");
	const uint32_t shardId = *idOpt;
	reg.UpdateHeartbeat(shardId, 5, false);
	Assert(reg.GetShard(shardId)->state == ShardState::Online, "peu chargé : Online");
	reg.UpdateHeartbeat(shardId, 5, true);
	Assert(reg.GetShard(shardId)->state == ShardState::Degraded && reg.GetShard(shardId)->saturated, "saturé : Degraded");
	Assert(!reg.SelectShard().has_value(), "saturé : non sélectionnable");
	reg.UpdateHeartbeat(shardId, 5); // réenregistrement : saturation conservée
	Assert(reg.GetShard(shardId)->state == ShardState::Degraded && reg.GetShard(shardId)->saturated, "réenregistrement : reste saturé");
	reg.UpdateHeartbeat(shardId, 5, false);
	Assert(reg.GetShard(shardId)->state == ShardState::Online && !reg.GetShard(shardId)->saturated, "plus saturé : Online");

	engine::core::Log::Shutdown();
}

/// FIX.3 : un réenregistrement (même nom) doit remplacer les endpoints annoncés.
/// Cas réel du 28/10/2026 : shard relancé avec un endpoint UDP alors que le master
/// gardait l'entrée initiale sans UDP => clients envoyés sur le port TCP.
static void TestReregisterUpdatesEndpoints()
{
	engine::core::LogSettings logSettings;
	logSettings.level = engine::core::LogLevel::Info;
	logSettings.console = false;
	engine::core::Log::Init(logSettings);

	ShardRegistry reg;
	auto idOpt = reg.RegisterShard("s1", "127.0.0.1:3843", "", 100, "eu");
	Assert(idOpt.has_value(), "FIX.3 RegisterShard returns id");
	// Le même nom est refusé par RegisterShard (le handler bascule alors en réenregistrement).
	Assert(!reg.RegisterShard("s1", "x", "y", 1).has_value(), "FIX.3 duplicate name rejected");
	Assert(reg.UpdateShardAnnouncement(*idOpt, "10.0.4.133:3843", "10.0.4.133:27015", 200, "fr-west", "",
		engine::network::ShardGameMode::PvP, engine::network::ShardRuleset::Hardcore), "FIX.3 update returns true");
	auto info = reg.GetShard(*idOpt);
	Assert(info.has_value(), "FIX.3 GetShard");
	Assert(info->endpoint == "10.0.4.133:3843", "FIX.3 endpoint TCP mis a jour");
	Assert(info->udp_endpoint == "10.0.4.133:27015", "FIX.3 endpoint UDP mis a jour");
	Assert(info->max_capacity == 200, "FIX.3 capacite mise a jour");
	Assert(info->region == "fr-west", "FIX.3 region mise a jour");
	Assert(info->display_name == "s1", "FIX.3 nom public vide => repli sur le nom technique");
	Assert(info->game_mode == engine::network::ShardGameMode::PvP, "FIX.3 game_mode mis a jour");
	Assert(!reg.UpdateShardAnnouncement(999, "", "", 0, "", "", engine::network::ShardGameMode::PvE,
		engine::network::ShardRuleset::Cooperative), "FIX.3 shard inconnu => false");

	engine::core::Log::Shutdown();
}

// v1.0.146 — rôle Instances : jamais choisi pour un royaume ; transferts en attente.
static void TestInstanceShardRoleAndTransfers()
{
	using engine::network::ShardRole;
	ShardRegistry reg;
	// Shard d'instances enregistré AVANT le monde : il ne prend pas l'identifiant 1.
	const auto i = reg.RegisterShard("instances", "ep2", "u2", 100, "eu", {}, engine::network::ShardGameMode::PvE,
		engine::network::ShardRuleset::Cooperative, ShardRole::Instances);
	const auto w = reg.RegisterShard("monde", "ep1", "u1", 100, "eu");
	Assert(w && i, "role : deux shards enregistres");
	if (!w || !i)
		return;
	Assert(*w == 1u && *i > engine::server::kInstanceShardIdBase, "role : plage d'identifiants propre aux instances");
	reg.UpdateHeartbeat(*w, 50);
	reg.UpdateHeartbeat(*i, 0);
	reg.SetShardConnection(*i, 77);
	const auto sel = reg.SelectShard();
	Assert(sel && sel->shard_id == *w, "role : SelectShard ignore le shard d'instances meme moins charge");
	const auto inst = reg.SelectInstanceShard();
	Assert(inst && inst->shard_id == *i && inst->role == ShardRole::Instances, "role : SelectInstanceShard");
	Assert(reg.FindShardByConnection(77) == *i && !reg.FindShardByConnection(78), "role : shard par connexion");

	engine::server::ShardTransferRegistry t;
	t.Add(42, 7, *i, 1000);
	Assert(!t.Consume(42, 8, *i, 1001), "transfert : autre compte refuse");
	Assert(!t.Consume(42, 7, *w, 1001), "transfert : autre shard refuse");
	Assert(t.Consume(42, 7, *i, 1001), "transfert : consomme");
	Assert(!t.Consume(42, 7, *i, 1002), "transfert : usage unique");
	t.Add(43, 7, *i, 1000);
	Assert(!t.Consume(43, 7, *i, 1000 + engine::server::ShardTransferRegistry::kTransferTtlMs + 1), "transfert : expire");
	Assert(t.Count() == 0u, "transfert : expire retire");
}

int main()
{
	TestInstanceShardRoleAndTransfers();
	TestReregisterUpdatesEndpoints();
	TestSaturatedShardIsDegraded();
	TestOfflineShardReturnsOnlineOnHeartbeat();
	TestEvictStaleHeartbeatsMarksOfflineAndInvokesCallback();
	TestOnlineToDegradedWhenLoadAboveThreshold();
	TestDegradedToOnlineWhenLoadBelowThreshold();
	TestDegradedToOfflineOnHeartbeatTimeout();
	TestSelectShardExcludesDegraded();
	return s_failCount != 0 ? 1 : 0;
}
